#include "memory/Transposition.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using Bound = TranspositionTable::Bound;

    TranspositionTable tt;

    assert(tt.ways() == 2);
    assert(tt.bytes() == 1024 * 1024);
    assert(sizeof(TranspositionTable::Entry) == 16);

    const std::uint64_t stride = tt.bucketCount();

    const std::uint64_t a = 0;
    const std::uint64_t b = a + stride;
    const std::uint64_t c = b + stride;
    const std::uint64_t d = c + stride;

    assert(tt.find(a) == nullptr);

    // Both slots must be used before replacement.
    assert(tt.store(a, 8, 100, Bound::Exact, {9, 9}));
    assert(tt.store(b, 4, 50, Bound::Lower, {8, 9}));

    assert(tt.find(a));
    assert(tt.find(b));

    std::cout << "TWO_WAY_COLLISION=PASS\n";

    // A shallower third entry must be rejected.
    assert(!tt.store(c, 3, 20, Bound::Upper, {7, 9}));

    assert(tt.find(a));
    assert(tt.find(b));
    assert(!tt.find(c));

    std::cout << "SHALLOW_COLLISION_REJECTED=PASS\n";

    // Replace the least deep entry.
    assert(tt.store(c, 5, 80, Bound::Exact, {7, 9}));

    assert(tt.find(a));
    assert(!tt.find(b));
    assert(tt.find(c));

    std::cout << "DEPTH_REPLACEMENT=PASS\n";

    // Equal-depth replacement is allowed.
    assert(tt.store(d, 5, 90, Bound::Lower, {6, 9}));

    assert(tt.find(a));
    assert(!tt.find(c));
    assert(tt.find(d));

    // Matching keys must not be duplicated.
    assert(!tt.store(a, 7, 0, Bound::Exact, {9, 8}));
    assert(tt.find(a)->score == 100);

    assert(tt.store(a, 8, 120, Bound::Lower, {9, 8}));
    assert(tt.find(a)->score == 120);
    assert(tt.find(a)->bound == Bound::Lower);
    assert(tt.find(a)->bestMove.x == 9);
    assert(tt.find(a)->bestMove.y == 8);

    assert(tt.find(d));

    assert(tt.store(a, 10, -500, Bound::Upper, {8, 8}));
    assert(tt.find(a)->depth == 10);
    assert(tt.find(a)->score == -500);
    assert(tt.find(a)->bound == Bound::Upper);

    std::cout << "MATCHING_KEY_UPDATE=PASS\n";

    // Invalid depths and coordinates must not
    // modify existing entries.
    assert(!tt.store(a, -1, 0, Bound::Exact, {9, 9}));
    assert(!tt.store(a, 128, 0, Bound::Exact, {9, 9}));
    assert(!tt.store(a, 10, 0, Bound::Exact, {128, 9}));

    assert(tt.find(a)->score == -500);

    std::cout << "INVALID_ENTRY_REJECTED=PASS\n";

    // Depth policy never ages entries.
    for (int depth = 1; depth <= 127; ++depth)
        tt.beginDepth(depth);

    assert(tt.generation() == 0);
    assert(tt.find(a));

    tt.clear();

    assert(!tt.find(a));
    assert(!tt.find(b));
    assert(!tt.find(c));
    assert(!tt.find(d));

    assert(tt.bytes() == 1024 * 1024);

    tt.release();

    assert(!tt.allocated());
    assert(tt.bytes() == 0);
    assert(!tt.find(a));
    assert(!tt.store(a, 8, 100, Bound::Exact, {9, 9}));

    tt.allocate();

    assert(tt.allocated());
    assert(tt.bytes() == 1024 * 1024);
    assert(!tt.find(a));

    std::cout << "TT_STORAGE_LIFECYCLE=PASS\n";
    std::cout << "TT_DEPTH_REGRESSION=PASS\n";
}
