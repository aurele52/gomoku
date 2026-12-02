#pragma once

#include <cstdlib>
#include <cerrno>
#include <cstddef>
#include <stdexcept>

#include "game/Game.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>
#include <string>

class TranspositionTable {
public:
    enum class Bound : std::uint8_t { Exact, Lower, Upper };

    // Representation compacte reservee a la TT.
    struct StoredMove {
        std::int8_t x = -1;
        std::int8_t y = -1;

        StoredMove& operator=(Move move) {
            x = static_cast<std::int8_t>(move.x);
            y = static_cast<std::int8_t>(move.y);
            return *this;
        }

        operator Move() const {
            return {static_cast<int>(x), static_cast<int>(y)};
        }
    };

    static_assert(sizeof(StoredMove) == 2);

    struct Entry {
        std::uint64_t key = 0;
        int score = 0;
        StoredMove bestMove{};
        std::int8_t depth = -1;
        Bound bound : 2;
        std::uint8_t generation : 6;

        Entry() noexcept : bound(Bound::Exact), generation(0) {
        }
    };

    static_assert(sizeof(Entry) == 16);

    static constexpr std::size_t SIZE = 1 << 16;

    explicit TranspositionTable(bool allocateStorage = true, std::size_t overrideKiB = 0)
        : configuredCapacity_(checkedCapacity(overrideKiB)),
          entries_(allocateStorage ? configuredCapacity_ : 0) {
    }

    static constexpr std::size_t configuredEntries() {
        return SIZE;
    }

    std::size_t configuredCapacity() const noexcept {
        return configuredCapacity_;
    }

    bool allocated() const noexcept {
        return !entries_.empty();
    }

    void allocate() {
        if (!allocated())
            entries_.resize(configuredCapacity_);
    }

    void release() noexcept {
        std::vector<Entry>().swap(entries_);
    }

    constexpr std::size_t ways() const noexcept {
        return 2;
    }

    std::size_t bucketCount() const noexcept {
        return entries_.size() / ways();
    }

    std::size_t capacity() const noexcept {
        return entries_.size();
    }

    std::size_t bytes() const noexcept {
        return entries_.size() * sizeof(Entry);
    }

    void clear() {
        std::fill(entries_.begin(), entries_.end(), Entry{});
    }

    // Compatibility with the existing search lifecycle.
    // The Depth policy does not age its entries.
    void beginDepth(int) noexcept {
    }

    unsigned generation() const noexcept {
        return 0;
    }

    const Entry* find(std::uint64_t key) const {
        if (!allocated())
            return nullptr;

        const auto first = bucketStart(key);

        for (std::size_t i = 0; i < ways(); ++i) {
            const Entry& entry = entries_[first + i];

            if (entry.depth >= 0 && entry.key == key)
                return &entry;
        }

        return nullptr;
    }

    bool store(std::uint64_t key, int depth, int score, Bound bound, Move bestMove) {
        if (!allocated() || depth < 0 || depth > std::numeric_limits<std::int8_t>::max())
            return false;

        if (bestMove.x < -128 || bestMove.x > 127 || bestMove.y < -128 || bestMove.y > 127)
            return false;

        const auto first = bucketStart(key);

        Entry* empty = nullptr;
        Entry* victim = nullptr;

        for (std::size_t i = 0; i < ways(); ++i) {
            Entry& entry = entries_[first + i];

            if (entry.depth < 0) {
                if (!empty)
                    empty = &entry;
                continue;
            }

            // Update matching keys before using empty slots.
            if (entry.key == key) {
                if (entry.depth > depth)
                    return false;

                writeEntry(entry, key, depth, score, bound, bestMove);

                return true;
            }

            if (!victim || entry.depth < victim->depth)
                victim = &entry;
        }

        Entry* target = empty ? empty : victim;

        if (!target || target->depth > depth)
            return false;

        writeEntry(*target, key, depth, score, bound, bestMove);

        return true;
    }

private:
    static std::size_t checkedCapacity(std::size_t kib) {
        if (kib == 0)
            return SIZE;

        if (kib < 64 || kib > 1024 || (kib & (kib - 1)) != 0)
            throw std::invalid_argument("Local TT KiB must be power of two 64..1024");

        return kib * 1024 / sizeof(Entry);
    }

    std::size_t bucketStart(std::uint64_t key) const noexcept {
        return static_cast<std::size_t>(key & (bucketCount() - 1)) * ways();
    }

    static void writeEntry(Entry& entry, std::uint64_t key, int depth, int score, Bound bound,
                           Move bestMove) noexcept {
        entry.key = key;
        entry.depth = static_cast<std::int8_t>(depth);
        entry.score = score;
        entry.bound = bound;
        entry.bestMove = bestMove;
        entry.generation = 0;
    }

    std::size_t configuredCapacity_;
    std::vector<Entry> entries_;
};
