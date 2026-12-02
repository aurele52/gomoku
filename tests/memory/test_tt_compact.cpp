#define CHECK_PACKED_MOVE

#include "memory/Transposition.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>

using TT = TranspositionTable;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

int main() {
    TT tt;

    using Depth = decltype(TT::Entry{}.depth);

    const int maximum = std::numeric_limits<Depth>::max();

    constexpr std::uint64_t key = 42;

    require(tt.store(key, 10, -123, TT::Bound::Exact, {9, 9}), "Initial store failed");

    require(!tt.store(key, -1, 456, TT::Bound::Lower, {1, 1}), "Negative depth accepted");

    require(!tt.store(key, maximum + 1, 456, TT::Bound::Lower, {1, 1}), "Depth overflow accepted");

    auto entry = tt.find(key);

    require(entry && entry->depth == 10 && entry->score == -123 && entry->bestMove.x == 9 &&
                entry->bestMove.y == 9,
            "Invalid store corrupted entry");

    require(tt.store(key, maximum, 100, TT::Bound::Upper, {-1, -1}), "Maximum depth rejected");

    entry = tt.find(key);

    require(entry && entry->depth == maximum && entry->bestMove.x == -1 && entry->bestMove.y == -1,
            "Maximum depth or sentinel corrupted");

#ifdef CHECK_PACKED_MOVE

    tt.clear();

    require(tt.store(key, 10, 99, TT::Bound::Exact, {18, 18}), "Valid move rejected");

    for (int n :
         {-129, 128, 256, -256, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}) {
        require(!tt.store(key, 11, 42, TT::Bound::Exact, {n, 9}), "Invalid X truncated");

        require(!tt.store(key, 11, 42, TT::Bound::Exact, {9, n}), "Invalid Y truncated");

        const auto* old = tt.find(key);

        require(old && old->score == 99 && old->depth == 10 && old->bestMove.x == 18 &&
                    old->bestMove.y == 18,
                "Invalid move corrupted TT");
    }

    const Move decoded = tt.find(key)->bestMove;

    require(decoded.x == 18 && decoded.y == 18, "Move decoding failed");

    static_assert(sizeof(TT::Entry) == 16);
    static_assert(sizeof(Move) == 8);
    static_assert(std::is_trivially_copyable<TT::Entry>::value);

#endif

    std::cout << "ENTRY_BYTES=" << sizeof(TT::Entry) << '\n'
              << "MOVE_BYTES=" << sizeof(Move) << '\n'
              << "MAX_DEPTH=" << maximum << '\n'
              << "TT_LIMITS=PASS\n";
}
