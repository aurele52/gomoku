#pragma once

#include "memory/Transposition.hpp"
#include <memory>
#include <optional>
#include <cstddef>
#include <cstdint>

class SharedTranspositionTable {
public:
    using Entry = TranspositionTable::Entry;
    using Bound = TranspositionTable::Bound;

    explicit SharedTranspositionTable(std::size_t megabytes = 8);

    ~SharedTranspositionTable();

    SharedTranspositionTable(const SharedTranspositionTable&) = delete;

    SharedTranspositionTable& operator=(const SharedTranspositionTable&) = delete;

    std::optional<Entry> probe(std::uint64_t key) const;

    bool store(std::uint64_t key, int depth, int score, Bound bound, Move bestMove);

    // Uniquement hors recherche active.
    // Le proprietaire doit avoir rejoint les workers.
    void clear();

    std::size_t capacity() const noexcept;
    std::size_t bytes() const noexcept;
    std::size_t bucketCount() const noexcept;

    std::size_t lockCount() const noexcept;
    std::size_t lockBytes() const noexcept;

    bool storageAligned() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
