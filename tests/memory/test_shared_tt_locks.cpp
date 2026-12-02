
#include "parallel/Parallel.hpp"
#include "common/TTLockTest.hpp"

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

static bool rejected(const char* mode) {
    GomokuParallel::setTTLockForTests(mode);

    try {
        SharedTranspositionTable tt(2);
    } catch (const std::invalid_argument&) {
        return true;
    }

    return false;
}

static void verifyStorage(const char* mode, std::size_t expectedLocks) {
    GomokuParallel::setTTLockForTests(mode);

    SharedTranspositionTable tt(2);

    assert(tt.bytes() == 2 * 1024 * 1024);
    assert(tt.lockCount() == expectedLocks);
    assert(tt.storageAligned());

    using Bound = SharedTranspositionTable::Bound;

    assert(tt.store(42, 5, 120, Bound::Exact, {9, 9}));

    const auto entry = tt.probe(42);

    assert(entry);
    assert(entry->key == 42);
    assert(entry->depth == 5);
    assert(entry->score == 120);
    assert(entry->bound == Bound::Exact);

    assert(!tt.store(42, 4, 0, Bound::Lower, {8, 9}));

    assert(tt.probe(42)->score == 120);

    tt.clear();

    assert(!tt.probe(42));
}

int main(int argc, char** argv) {
    GomokuTests::configureTTLockTest(argc, argv);
    GomokuParallel::setTTLockForTests("");

    SharedTranspositionTable defaultTT(2);

#if defined(__clang__) && defined(__x86_64__) && defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)

    assert(defaultTT.lockCount() == 0);

    verifyStorage("atomic128", 0);

#else

    assert(defaultTT.lockCount() == 4096);
    assert(rejected("atomic128"));

#endif

    verifyStorage("mutex", 4096);

    assert(rejected("spin"));
    assert(rejected("invalid"));
    assert(rejected("atomic64"));

    GomokuParallel::setTTLockForTests("");

    std::cout << "TT_LOCK_CONFIG_TEST=PASS\n";
}
