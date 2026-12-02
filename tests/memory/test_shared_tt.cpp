#include "common/Assertions.hpp"
#include "common/TTLockTest.hpp"
#include "parallel/Parallel.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using TT = SharedTranspositionTable;
using Bound = TT::Bound;

static void unitTests() {
    for (std::size_t mb : {1, 2, 4, 8, 16, 32}) {
        TT table(mb);

        require(table.bytes() == mb * 1024 * 1024, "Wrong TT size");

        require(table.capacity() == mb * 65536, "Wrong TT capacity");

        require(table.storageAligned(), "Unaligned TT buckets");

        const char* lockMode = (GomokuParallel::ttLockTestOverride.empty()
                                    ? nullptr
                                    : GomokuParallel::ttLockTestOverride.c_str());

        const bool atomicMode = lockMode && std::string(lockMode) == "atomic128";

        require(table.lockCount() == (atomicMode ? 0U : 4096U), "Wrong lock count");

        if (atomicMode)
            require(table.lockBytes() == 0, "Unexpected atomic lock allocation");

        require(!table.probe(0), "New TT not empty");

        std::cout << "SHARED_TT_CAPACITY MB=" << mb << " bytes=" << table.bytes()
                  << " lock_bytes=" << table.lockBytes() << " aligned=1 PASS\n";
    }

    TT table(1);

    const auto stride = table.bucketCount();

    // Quatre cles distinctes dans le meme bucket.
    for (int i = 0; i < 4; ++i) {
        require(table.store(i * stride, 5 + i, 100 + i, Bound::Exact, {8, 9}),
                "Cannot populate bucket");
    }

    for (int i = 0; i < 4; ++i) {
        const auto value = table.probe(i * stride);

        require(value && value->key == i * stride && value->depth == 5 + i &&
                    value->score == 100 + i,
                "Wrong stored entry");
    }

    require(!table.probe(4 * stride), "False collision hit");

    require(!table.store(4 * stride, 2, 40, Bound::Exact, {8, 9}), "Shallow collision accepted");

    require(table.store(4 * stride, 12, 200, Bound::Exact, {8, 9}), "Deep collision rejected");

    require(!table.probe(0), "Wrong collision victim");

    for (int i = 1; i < 4; ++i) {
        require(bool(table.probe(i * stride)), "Neighbour evicted");
    }

    const auto old = table.probe(4 * stride);

    require(old && old->score == 200, "Missing collision entry");

    require(!table.store(4 * stride, 12, 150, Bound::Lower, {8, 9}), "Exact overwritten");

    require(table.store(4 * stride, 13, 250, Bound::Lower, {8, 9}), "Deeper result rejected");

    require(!table.store(4 * stride, 13, 240, Bound::Lower, {8, 9}), "Weaker bound accepted");

    require(table.store(4 * stride, 13, 260, Bound::Lower, {8, 9}), "Stronger bound rejected");

    require(old->score == 200 && old->depth == 12, "Probe did not return independent copy");

    const auto newer = table.probe(4 * stride);

    require(newer && newer->score == 260 && newer->depth == 13, "Update not visible");

    require(!table.store(0, -1, 0, Bound::Exact, {8, 9}), "Invalid depth accepted");

    require(!table.store(0, 128, 0, Bound::Exact, {8, 9}), "Invalid depth accepted");

    require(!table.store(0, 5, 0, Bound::Exact, {128, 9}), "Invalid move accepted");

    require(!table.store(0, 5, 0, static_cast<Bound>(3), {8, 9}), "Invalid bound accepted");

    table.clear();

    for (int i = 0; i < 5; ++i) {
        require(!table.probe(i * stride), "Clear left entry");
    }

    // La copie doit survivre au clear.
    require(newer->score == 260, "Snapshot corrupted by clear");

    for (std::size_t mb : {0, 3, 12, 129, 256}) {
        bool rejected = false;

        try {
            TT invalid(mb);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }

        require(rejected, "Invalid capacity accepted");
    }

    std::cout << "SHARED_TT_COLLISION=PASS\n"
              << "SHARED_TT_BOUND_QUALITY=PASS\n"
              << "SHARED_TT_SNAPSHOT=PASS\n"
              << "SHARED_TT_CLEAR=PASS\n"
              << "SHARED_TT_INVALID=PASS\n"
              << "SHARED_TT_UNIT=PASS\n";
}

// Generer un contenu verifiable a partir de la cle.
// Une lecture partiellement ecrite ne peut pas
// passer les verifications de tous les champs.

static int expectedScore(std::uint64_t key) {
    return static_cast<int>((key ^ (key >> 32)) % 1000000000ULL);
}

static int expectedDepth(std::uint64_t key) {
    return 1 + static_cast<int>((key >> 8) % 20);
}

static Move expectedMove(std::uint64_t key) {
    return {static_cast<int>(key % 19), static_cast<int>((key >> 16) % 19)};
}

static Bound expectedBound(std::uint64_t key) {
    return static_cast<Bound>((key >> 24) % 3);
}

static void verify(const TT::Entry& entry, std::uint64_t key) {
    const Move actual = entry.bestMove;
    const Move expected = expectedMove(key);

    require(entry.key == key, "Torn key");
    require(entry.score == expectedScore(key), "Torn score");
    require(entry.depth == expectedDepth(key), "Torn depth");
    require(entry.bound == expectedBound(key), "Torn bound");
    require(actual.x == expected.x && actual.y == expected.y, "Torn move");
}

static void stress(unsigned threads, unsigned operations, bool collisionMode) {
    TT table(8);

    std::atomic<unsigned> ready{0};
    std::atomic<bool> start{false};

    struct Counters {
        std::uint64_t probes = 0;
        std::uint64_t hits = 0;
        std::uint64_t stores = 0;
        std::uint64_t accepted = 0;
    };

    std::vector<Counters> counters(threads);
    std::vector<std::exception_ptr> errors(threads);
    std::vector<std::thread> workers;

    workers.reserve(threads);

    const auto stride = table.bucketCount();

    auto work = [&](unsigned id) {
        ready.fetch_add(1, std::memory_order_release);

        while (!start.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }

        try {
            std::mt19937_64 rng(124501 + id);

            auto& count = counters[id];

            for (unsigned i = 0; i < operations; ++i) {
                const std::uint64_t value = rng();

                // Mode collision : seulement 64 buckets.
                // Mode normal : large ensemble de cles.
                const std::uint64_t key =
                    collisionMode ? (value % 64) + stride * ((value >> 8) % 512) : value % 262144;

                if ((value >> 40) & 1) {
                    ++count.stores;

                    if (table.store(key, expectedDepth(key), expectedScore(key), expectedBound(key),
                                    expectedMove(key))) {
                        ++count.accepted;
                    }
                } else {
                    ++count.probes;

                    const auto entry = table.probe(key);

                    if (entry) {
                        verify(*entry, key);
                        ++count.hits;
                    }
                }
            }
        } catch (...) {
            errors[id] = std::current_exception();
        }
    };

    try {
        for (unsigned i = 0; i < threads; ++i)
            workers.emplace_back(work, i);
    } catch (...) {
        start.store(true, std::memory_order_release);

        for (auto& worker : workers)
            worker.join();

        throw;
    }

    while (ready.load(std::memory_order_acquire) != threads) {
        std::this_thread::yield();
    }

    const auto began = std::chrono::steady_clock::now();

    start.store(true, std::memory_order_release);

    for (auto& worker : workers)
        worker.join();

    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();

    for (const auto& error : errors) {
        if (error)
            std::rethrow_exception(error);
    }

    Counters total;

    for (const auto& count : counters) {
        total.probes += count.probes;
        total.hits += count.hits;
        total.stores += count.stores;
        total.accepted += count.accepted;
    }

    require(total.probes + total.stores == std::uint64_t(threads) * operations, "Lost operations");

    require(total.hits > 0 && total.accepted > 0, "Insufficient stress coverage");

    std::cout << "SHARED_TT_STRESS"
              << " T" << threads << " collision=" << collisionMode
              << " operations=" << total.probes + total.stores << " probes=" << total.probes
              << " hits=" << total.hits << " stores=" << total.stores
              << " accepted=" << total.accepted
              << " Mops=" << (total.probes + total.stores) / seconds / 1000000.0 << " PASS\n";

    // Seulement apres la barriere des workers.
    table.clear();

    require(!table.probe(0), "Clear after stress failed");
}

// Tester les mises a jour concurrentes de la meme
// cle avec des bornes inferieures croissantes.
// Le score maximal doit etre conserve.

static void sameKeyTest(unsigned threads) {
    TT table(1);

    std::vector<std::thread> workers;

    for (unsigned id = 0; id < threads; ++id) {
        workers.emplace_back([&, id] {
            for (unsigned i = 0; i < 10000; ++i) {
                const int score = static_cast<int>(id * 10000 + i);

                table.store(123456789, 8, score, Bound::Lower, {8, 9});
            }
        });
    }

    for (auto& worker : workers)
        worker.join();

    const auto entry = table.probe(123456789);

    require(entry && entry->depth == 8 && entry->bound == Bound::Lower &&
                entry->score == static_cast<int>(threads * 10000 - 1),
            "Concurrent strongest bound lost");

    std::cout << "SHARED_TT_SAME_KEY T" << threads << " PASS\n";
}

int main(int argc, char** argv) {
    GomokuTests::configureTTLockTest(argc, argv);
    unsigned operations = 500000;

    if (argc > 1)
        operations = std::stoul(argv[1]);

    unitTests();

    for (unsigned threads : {1, 2, 4, 8, 12}) {
        stress(threads, operations, false);
        stress(threads, operations, true);
    }

    sameKeyTest(4);
    sameKeyTest(8);
    sameKeyTest(12);

    std::cout << "SHARED_TT_TEST=PASS\n";

    return 0;
}
