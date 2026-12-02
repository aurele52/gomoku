#include "parallel/Parallel.hpp"
#include "common/TTLockTest.hpp"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

using TT = SharedTranspositionTable;
using Bound = TT::Bound;

static unsigned checks = 0;

static void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);

    ++checks;
}

int main(int argc, char** argv) {
    GomokuTests::configureTTLockTest(argc, argv);
    GomokuParallel::setTTLockForTests("atomic128");

#if defined(__clang__) && defined(__x86_64__) && defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)

    TT table(1);

    require(table.capacity() == 65536, "Capacity");
    require(table.bytes() == 1048576, "Bytes");
    require(table.lockCount() == 0, "Lock count");
    require(table.lockBytes() == 0, "Lock bytes");
    require(table.storageAligned(), "Alignment");
    require(!table.probe(0), "Initial empty key");

    unsigned roundtrips = 0;

    for (std::uint64_t key :
         {std::uint64_t(0), std::uint64_t(1), std::uint64_t(0x8000000000000000ULL),
          std::numeric_limits<std::uint64_t>::max()}) {
        for (int score : {std::numeric_limits<int>::min(), -1000000001, -1, 0, 1, 1000000001,
                          std::numeric_limits<int>::max()}) {
            for (int depth : {0, 1, 5, 63, 127}) {
                for (Bound bound : {Bound::Exact, Bound::Lower, Bound::Upper}) {
                    for (const Move move : {Move{-128, 127}, Move{-1, -1}, Move{0, 0}, Move{18, 18},
                                            Move{127, -128}}) {
                        // Un bucket distinct par test.
                        // Conserver les bits hauts de la cle.
                        const std::uint64_t unique = (key & ~std::uint64_t(16383)) | roundtrips;

                        require(table.store(unique, depth, score, bound, move),
                                "Atomic store failed");

                        const auto entry = table.probe(unique);

                        require(bool(entry), "Atomic probe failed");

                        require(entry->key == unique, "Key encoding");

                        require(entry->score == score, "Score encoding");

                        require(entry->depth == depth, "Depth encoding");

                        require(entry->bound == bound, "Bound encoding");

                        const Move decoded = entry->bestMove;

                        require(decoded.x == move.x && decoded.y == move.y, "Move encoding");

                        require(entry->generation == 0, "Generation encoding");

                        ++roundtrips;
                    }
                }
            }
        }
    }

    table.clear();

    require(!table.probe(0), "Clear key zero");

    std::cout << "ATOMIC128_ROUNDTRIPS=" << roundtrips << '\n'
              << "ATOMIC128_ENCODING_CHECKS=" << checks << '\n'
              << "ATOMIC128_ENCODING=PASS\n";

#else

    bool rejected = false;

    try {
        TT unsupported(1);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    require(rejected, "Unsupported atomic backend accepted");

    std::cout << "ATOMIC128_UNSUPPORTED_REJECTED=PASS\n";

#endif

    GomokuParallel::setTTLockForTests("");

    TT fallback(1);

    require(
#if defined(__clang__) && defined(__x86_64__) && defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)
        fallback.lockCount() == 0,
#else
        fallback.lockCount() == 4096,
#endif
        "Incorrect default TT lock count");

    std::cout << "ATOMIC128_CONFIG_TEST=PASS\n";

    return 0;
}
