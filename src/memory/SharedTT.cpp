#include "parallel/Parallel.hpp"
#include "game/Game.hpp"
#include <memory>

#ifdef __linux__
#endif

#include <string>
#include <cstdlib>

#include <atomic>
#include <mutex>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>
#include "memory/SharedTTConfig.hpp"

// ===== concurrent transposition table =====

#include <array>
#include <cstdint>

#if defined(__i386__) || defined(__x86_64__)
#include <immintrin.h>
#endif

namespace GomokuParallel {

// configuration lue a la construction.
// Aucun getenv pendant les acces TT.

#if defined(__clang__) && defined(__x86_64__) && defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)
#define GOMOKU_TT_ATOMIC128_AVAILABLE 1
#else
#define GOMOKU_TT_ATOMIC128_AVAILABLE 0
#endif

TTLockMode requestedTTLockMode() {
    const char* env = ttLockTestOverride.c_str();

    if (!env || !*env) {
#if GOMOKU_TT_ATOMIC128_AVAILABLE
        return TTLockMode::Atomic128;
#else
        return TTLockMode::Mutex;
#endif
    }

    const std::string value(env);

    if (value == "mutex")
        return TTLockMode::Mutex;

    if (value == "atomic128") {
#if GOMOKU_TT_ATOMIC128_AVAILABLE
        return TTLockMode::Atomic128;
#else
        throw std::invalid_argument("atomic128 requires lock-free Clang CX16 build");
#endif
    }

    throw std::invalid_argument("TT lock mode must be "
                                "mutex or atomic128");
}

} // namespace GomokuParallel

namespace {

using GomokuParallel::TTLockMode;
using GomokuParallel::requestedTTLockMode;

[[maybe_unused]] inline void ttCpuRelax() noexcept {
#if defined(__i386__) || defined(__x86_64__)
    _mm_pause();
#else
    std::this_thread::yield();
#endif
}

} // namespace

struct SharedTranspositionTable::Impl {
    static constexpr std::size_t WAYS = 4;
    static constexpr std::size_t LOCKS = 4096;

    // Une ligne de cache par bucket sur notre CPU.
    // C++17 garantit l'allocation sur-alignee.
    struct alignas(64) Bucket {
        std::array<Entry, WAYS> entries{};
    };

    // Eviter le false sharing entre les mutex.

    struct alignas(64) Stripe {
        std::mutex mutex;

        void lock() {
            mutex.lock();
        }

        void unlock() noexcept {
            mutex.unlock();
        }
    };

    static_assert(alignof(Stripe) == 64);

#if GOMOKU_TT_ATOMIC128_AVAILABLE

    struct alignas(16) AtomicWord {
        std::uint64_t key = 0;
        std::uint64_t payload = 0;
    };

    using AtomicCell = std::atomic<AtomicWord>;

    struct alignas(64) AtomicBucket {
        std::array<AtomicCell, WAYS> entries;

        AtomicBucket() noexcept {
            for (auto& cell : entries)
                cell.store(AtomicWord{}, std::memory_order_relaxed);
        }
    };

    static_assert(sizeof(AtomicWord) == 16);
    static_assert(sizeof(AtomicCell) == 16);
    static_assert(alignof(AtomicCell) >= 16);
    static_assert(sizeof(AtomicBucket) == 64);
    static_assert(alignof(AtomicBucket) == 64);

    static_assert(AtomicCell::is_always_lock_free, "Atomic128 must be genuinely lock-free");

    static_assert(sizeof(int) == 4);

    static AtomicWord encode(const Entry& entry) noexcept {
        const std::uint64_t score = static_cast<std::uint32_t>(entry.score);

        const Move move = entry.bestMove;

        const std::uint64_t x = static_cast<unsigned>(move.x + 128);

        const std::uint64_t y = static_cast<unsigned>(move.y + 128);

        const std::uint64_t depth = static_cast<unsigned>(entry.depth + 1);

        const std::uint64_t bound = static_cast<unsigned>(entry.bound);

        const std::uint64_t generation = entry.generation;

        return {entry.key,
                score | (x << 32) | (y << 40) | (depth << 48) | (bound << 56) | (generation << 58)};
    }

    static Entry decode(AtomicWord word) noexcept {
        Entry entry;

        entry.key = word.key;

        const std::uint32_t bits = static_cast<std::uint32_t>(word.payload);

        // Conversion signee explicite, sans
        // conversion hors plage implementation-defined.

        entry.score = bits <= 2147483647U
                          ? static_cast<int>(bits)
                          : static_cast<int>(static_cast<std::int64_t>(bits) - 4294967296LL);

        entry.bestMove = Move{static_cast<int>((word.payload >> 32) & 255) - 128,
                              static_cast<int>((word.payload >> 40) & 255) - 128};

        entry.depth = static_cast<std::int8_t>(static_cast<int>((word.payload >> 48) & 255) - 1);

        entry.bound = static_cast<Bound>((word.payload >> 56) & 3);

        entry.generation = static_cast<std::uint8_t>((word.payload >> 58) & 63);

        return entry;
    }

    // Deux entrees d'une meme cle peuvent
    // exceptionnellement coexister lorsque des
    // insertions concurrentes choisissent des slots
    // distincts. Selectionner la plus utile.
    //
    // Une TT reste un cache : pas de garantie
    // transactionnelle a l'echelle du bucket.

    static bool betterSnapshot(const Entry& candidate, const Entry& current) noexcept {
        const int a = priority(candidate.depth, candidate.bound);

        const int b = priority(current.depth, current.bound);

        if (a != b)
            return a > b;

        if (candidate.bound == current.bound) {
            if (candidate.bound == Bound::Lower)
                return candidate.score > current.score;

            if (candidate.bound == Bound::Upper)
                return candidate.score < current.score;
        }

        return false;
    }

    std::optional<Entry> atomicProbe(std::uint64_t key) const {
        const auto& bucket = atomicBuckets[index(key)];

        std::optional<Entry> result;

        for (const auto& cell : bucket.entries) {
            const Entry entry = decode(cell.load(std::memory_order_relaxed));

            if (entry.depth < 0 || entry.key != key)
                continue;

            if (!result || betterSnapshot(entry, *result))
                result = entry;
        }

        return result;
    }

    bool atomicStore(std::uint64_t key, int depth, int score, Bound bound, Move bestMove) {
        auto& bucket = atomicBuckets[index(key)];

        Entry desired;

        desired.key = key;
        desired.depth = static_cast<std::int8_t>(depth);
        desired.score = score;
        desired.bound = bound;
        desired.bestMove = bestMove;
        desired.generation = 0;

        const AtomicWord encoded = encode(desired);

        // Une ecriture refusee ne compromet pas
        // la correction de Negamax.
        constexpr unsigned MAX_ATTEMPTS = 8;

        for (unsigned attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
            std::array<AtomicWord, WAYS> words{};
            std::array<Entry, WAYS> entries{};

            int matching = -1;
            int empty = -1;
            int victim = -1;

            for (std::size_t i = 0; i < WAYS; ++i) {
                words[i] = bucket.entries[i].load(std::memory_order_relaxed);

                entries[i] = decode(words[i]);

                const auto& entry = entries[i];
                const int id = static_cast<int>(i);

                if (entry.depth < 0) {
                    if (empty < 0)
                        empty = id;

                    continue;
                }

                if (entry.key == key) {
                    if (matching < 0 || betterSnapshot(entry, entries[matching]))
                        matching = id;

                    continue;
                }

                if (victim < 0 || priority(entry.depth, entry.bound) <
                                      priority(entries[victim].depth, entries[victim].bound))
                    victim = id;
            }

            int target = -1;

            if (matching >= 0) {
                if (!acceptMatching(entries[matching], depth, score, bound))
                    return false;

                target = matching;
            } else if (empty >= 0) {
                target = empty;
            } else if (victim >= 0) {
                if (priority(depth, bound) < priority(entries[victim].depth, entries[victim].bound))
                    return false;

                target = victim;
            }

            if (target < 0)
                return false;

            AtomicWord expected = words[target];

            if (bucket.entries[target].compare_exchange_strong(
                    expected, encoded, std::memory_order_relaxed, std::memory_order_relaxed))
                return true;

            // Une autre recherche a modifie le slot.
            // Ne jamais ecraser sans reevaluer.
            ttCpuRelax();
        }

        return false;
    }

#endif

    static_assert(sizeof(Entry) == 16);
    static_assert(sizeof(Bucket) == 64);
    static_assert(alignof(Bucket) == 64);
    static_assert((LOCKS & (LOCKS - 1)) == 0);

    static std::size_t checkedBuckets(std::size_t mb) {
        if (mb == 0 || mb > 128 || (mb & (mb - 1)) != 0)
            throw std::invalid_argument("Shared TT MB must be power of two 1..128");

        return mb * 1024 * 1024 / sizeof(Bucket);
    }

    explicit Impl(std::size_t mb)
        : mode(requestedTTLockMode()), count(checkedBuckets(mb)),
          buckets(mode == TTLockMode::Atomic128 ? 0 : count),
          stripes(mode == TTLockMode::Atomic128 ? nullptr : std::make_unique<Stripe[]>(LOCKS)) {

#if GOMOKU_TT_ATOMIC128_AVAILABLE
        if (mode == TTLockMode::Atomic128) {
            atomicBuckets = std::make_unique<AtomicBucket[]>(count);

            return;
        }
#endif
    }

    std::size_t index(std::uint64_t key) const noexcept {
        return static_cast<std::size_t>(key & (count - 1));
    }

    Stripe& stripe(std::size_t index) const noexcept {
        return stripes[index & (LOCKS - 1)];
    }

    // Politique qualitative de remplacement.
    // La generation sera integree ulterieurement.
    static int priority(int depth, Bound bound) noexcept {
        return depth * 2 + (bound == Bound::Exact ? 1 : 0);
    }

    static bool acceptMatching(const Entry& old, int depth, int score, Bound bound) noexcept {
        if (old.depth != depth)
            return depth > old.depth;

        if (old.bound == Bound::Exact && bound != Bound::Exact)
            return false;

        if (bound == Bound::Exact)
            return true;

        if (old.bound == bound) {
            if (bound == Bound::Lower)
                return score >= old.score;

            if (bound == Bound::Upper)
                return score <= old.score;
        }

        return true;
    }

    TTLockMode mode;
    std::size_t count;

    std::vector<Bucket> buckets;
    std::unique_ptr<Stripe[]> stripes;

#if GOMOKU_TT_ATOMIC128_AVAILABLE
    std::unique_ptr<AtomicBucket[]> atomicBuckets;
#endif
};

SharedTranspositionTable::SharedTranspositionTable(std::size_t megabytes)
    : impl_(std::make_unique<Impl>(megabytes)) {
}

SharedTranspositionTable::~SharedTranspositionTable() = default;

std::optional<SharedTranspositionTable::Entry>
SharedTranspositionTable::probe(std::uint64_t key) const {
#if GOMOKU_TT_ATOMIC128_AVAILABLE
    if (impl_->mode == TTLockMode::Atomic128)
        return impl_->atomicProbe(key);
#endif

    const auto index = impl_->index(key);

    std::lock_guard<Impl::Stripe> guard(impl_->stripe(index));

    const auto& bucket = impl_->buckets[index];

    for (const auto& entry : bucket.entries) {
        if (entry.depth >= 0 && entry.key == key)
            return entry;
    }

    return std::nullopt;
}

bool SharedTranspositionTable::store(std::uint64_t key, int depth, int score, Bound bound,
                                     Move bestMove) {
    if (depth < 0 || depth > std::numeric_limits<std::int8_t>::max())
        return false;

    if (bestMove.x < -128 || bestMove.x > 127 || bestMove.y < -128 || bestMove.y > 127)
        return false;

    if (bound != Bound::Exact && bound != Bound::Lower && bound != Bound::Upper)
        return false;

#if GOMOKU_TT_ATOMIC128_AVAILABLE
    if (impl_->mode == TTLockMode::Atomic128)
        return impl_->atomicStore(key, depth, score, bound, bestMove);
#endif

    const auto index = impl_->index(key);

    std::lock_guard<Impl::Stripe> guard(impl_->stripe(index));

    auto& bucket = impl_->buckets[index];

    Entry* matching = nullptr;
    Entry* empty = nullptr;
    Entry* victim = nullptr;

    for (auto& entry : bucket.entries) {
        if (entry.depth < 0) {
            if (!empty)
                empty = &entry;

            continue;
        }

        if (entry.key == key) {
            matching = &entry;
            break;
        }

        if (!victim ||
            Impl::priority(entry.depth, entry.bound) < Impl::priority(victim->depth, victim->bound))
            victim = &entry;
    }

    Entry* target = nullptr;

    if (matching) {
        if (!Impl::acceptMatching(*matching, depth, score, bound))
            return false;

        target = matching;
    } else if (empty) {
        target = empty;
    } else if (victim) {
        if (Impl::priority(depth, bound) < Impl::priority(victim->depth, victim->bound))
            return false;

        target = victim;
    }

    if (!target)
        return false;

    Entry value;

    value.key = key;
    value.depth = static_cast<std::int8_t>(depth);
    value.score = score;
    value.bound = bound;
    value.bestMove = bestMove;
    value.generation = 0;

    *target = value;

    return true;
}

void SharedTranspositionTable::clear() {
    // Preconditions : aucun worker actif.

#if GOMOKU_TT_ATOMIC128_AVAILABLE
    if (impl_->mode == TTLockMode::Atomic128) {
        for (std::size_t i = 0; i < impl_->count; ++i) {
            for (auto& cell : impl_->atomicBuckets[i].entries) {
                cell.store(Impl::AtomicWord{}, std::memory_order_relaxed);
            }
        }

        return;
    }
#endif

    for (auto& bucket : impl_->buckets)
        bucket = Impl::Bucket{};
}

std::size_t SharedTranspositionTable::capacity() const noexcept {
    return impl_->count * Impl::WAYS;
}

std::size_t SharedTranspositionTable::bytes() const noexcept {
    return impl_->count * sizeof(Impl::Bucket);
}

std::size_t SharedTranspositionTable::bucketCount() const noexcept {
    return impl_->count;
}

std::size_t SharedTranspositionTable::lockCount() const noexcept {
    return impl_->mode == TTLockMode::Atomic128 ? 0 : Impl::LOCKS;
}

std::size_t SharedTranspositionTable::lockBytes() const noexcept {
    return lockCount() * sizeof(Impl::Stripe);
}

bool SharedTranspositionTable::storageAligned() const noexcept {
#if GOMOKU_TT_ATOMIC128_AVAILABLE
    if (impl_->mode == TTLockMode::Atomic128) {
        return reinterpret_cast<std::uintptr_t>(impl_->atomicBuckets.get()) %
                   alignof(Impl::AtomicBucket) ==
               0;
    }
#endif

    const auto address = reinterpret_cast<std::uintptr_t>(impl_->buckets.data());

    return address % alignof(Impl::Bucket) == 0;
}
