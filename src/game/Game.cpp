#include "game/GameInternal.hpp"
#include "diagnostics/VerificationConfig.hpp"
#include "game/Game.hpp"
#include "diagnostics/Profiling.hpp"

#include <array>
#include <cstdlib>
#include <cstdint>
#include <stdexcept>

namespace GomokuGame {

thread_local GameTiming* timing = nullptr;

} // namespace GomokuGame

using GomokuGame::Timer;
using GomokuGame::timing;
using GomokuGame::dirs;

GameTiming* Game::setTiming(GameTiming* next) {
    auto* previous = timing;
    timing = next;
    return previous;
}

namespace {

// geometrie constante des captures.
struct CaptureRay {
    std::uint8_t x1, y1;
    std::uint8_t x2, y2;
    std::uint8_t x3, y3;
};

struct CaptureRays {
    std::array<CaptureRay, 8> rays{};
    std::uint8_t count = 0;
};

constexpr auto makeCaptureGeometry() {
    std::array<CaptureRays, Game::SIZE * Game::SIZE> result{};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {

            auto& entry = result[y * Game::SIZE + x];

            // Conserver l'ordre deterministe.
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {

                    if (dx == 0 && dy == 0)
                        continue;

                    const int x3 = x + 3 * dx;
                    const int y3 = y + 3 * dy;

                    if (x3 < 0 || x3 >= Game::SIZE || y3 < 0 || y3 >= Game::SIZE)
                        continue;

                    entry.rays[entry.count++] = {static_cast<std::uint8_t>(x + dx),
                                                 static_cast<std::uint8_t>(y + dy),
                                                 static_cast<std::uint8_t>(x + 2 * dx),
                                                 static_cast<std::uint8_t>(y + 2 * dy),
                                                 static_cast<std::uint8_t>(x3),
                                                 static_cast<std::uint8_t>(y3)};
                }
            }
        }
    }

    return result;
}

constexpr auto captureGeometry = makeCaptureGeometry();

static_assert(sizeof(CaptureRay) == 6);
static_assert(sizeof(CaptureRays) == 49);

} // namespace

int Game::capturePairs(Move move, int player, MoveChanges* changes) {
    Timer timer(timing ? &timing->captures : nullptr);

    const int other = 3 - player;
    int removed = 0;

    const auto& ownRows = player == 1 ? blackRows_ : whiteRows_;

    const auto& enemyRows = other == 1 ? blackRows_ : whiteRows_;

    const auto& geometry = captureGeometry[move.y * SIZE + move.x];

    for (unsigned i = 0; i < geometry.count; ++i) {

        const auto& ray = geometry.rays[i];

        if ((enemyRows[ray.y1] & (1U << ray.x1)) && (enemyRows[ray.y2] & (1U << ray.x2)) &&
            (ownRows[ray.y3] & (1U << ray.x3))) {

            clearKnownStone(ray.x1, ray.y1, 3 - player);
            clearKnownStone(ray.x2, ray.y2, 3 - player);

            if (changes) {
                changes->cells[changes->count++] = {ray.x1, ray.y1};

                changes->cells[changes->count++] = {ray.x2, ray.y2};
            }

            removed += 2;
        }
    }

    captures[player] += removed;
    return removed;
}

namespace {

bool containsFive(const Game::Rows& rows) {
    for (int y = 0; y < Game::SIZE; ++y) {
        const std::uint32_t a = rows[y];

        // Horizontal : cinq bits consecutifs.
        if ((a & (a >> 1) & (a >> 2) & (a >> 3) & (a >> 4)) != 0)
            return true;

        if (y + 4 >= Game::SIZE)
            continue;

        const std::uint32_t b = rows[y + 1];
        const std::uint32_t c = rows[y + 2];
        const std::uint32_t d = rows[y + 3];
        const std::uint32_t e = rows[y + 4];

        // Vertical.
        if ((a & b & c & d & e) != 0)
            return true;

        // Diagonale vers la droite.
        if ((a & (b >> 1) & (c >> 2) & (d >> 3) & (e >> 4)) != 0)
            return true;

        // Diagonale vers la gauche.
        if ((a & (b << 1) & (c << 2) & (d << 3) & (e << 4)) != 0)
            return true;
    }

    return false;
}

} // namespace

namespace {

bool referenceHasFiveAnywhere(const Game& game, int player) {
    constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (int y = 0; y < Game::SIZE; ++y) {
        for (int x = 0; x < Game::SIZE; ++x) {
            if (game.cell(x, y) != player)
                continue;

            for (const auto& dir : directions) {
                const int dx = dir[0];
                const int dy = dir[1];

                // Une fenetre de cinq doit rester
                // entierement dans le plateau.
                if (!game.inside(x + 4 * dx, y + 4 * dy))
                    continue;

                if (game.cell(x + dx, y + dy) == player &&
                    game.cell(x + 2 * dx, y + 2 * dy) == player &&
                    game.cell(x + 3 * dx, y + 3 * dy) == player &&
                    game.cell(x + 4 * dx, y + 4 * dy) == player)
                    return true;
            }
        }
    }

    return false;
}

} // namespace

bool Game::hasFiveAnywhere(int player) const {
    Timer timer(timing ? &timing->fiveAnywhere : nullptr);

    if (player == 1)
        return containsFive(blackRows_);

    if (player == 2)
        return containsFive(whiteRows_);

    return false;
}

bool Game::canBreakFiveByCapture(int owner) const {
    Timer timer(timing ? &timing->defensiveCaptures : nullptr);

    const int other = 3 - owner;
    Game::Rows tested{};

    // simuler uniquement le bitboard
    // du joueur dont le cinq doit etre casse.
    const auto& ownerRows = owner == 1 ? blackRows_ : whiteRows_;

    // Implementation de reference disponible uniquement
    // pour les validations differentielles.
    constexpr bool verifyDefensiveCapture = GomokuDiagnostics::verifyAlgorithms;

    const auto& anchors = other == 1 ? blackRows_ : whiteRows_;

    for (int ay = 0; ay < SIZE; ++ay) {

        std::uint32_t occupied = anchors[ay];

        while (occupied != 0) {

            const int ax = __builtin_ctz(occupied);
            occupied &= occupied - 1U;

            const auto& geometry = captureGeometry[ay * SIZE + ax];

            // Parcours inverse pour conserver
            // l'ordre deterministe depuis l'ancre.
            for (int i = geometry.count - 1; i >= 0; --i) {

                const auto& ray = geometry.rays[i];

                const int x = ray.x3;
                const int y = ray.y3;

                if (cell(x, y) != 0 || (tested[y] & (1U << x)))
                    continue;

                if (cell(ray.x1, ray.y1) != owner || cell(ray.x2, ray.y2) != owner)
                    continue;

                tested[y] |= 1U << x;

                // La pose du defenseur ne modifie
                // pas le bitboard du proprietaire.
                Game::Rows remaining = ownerRows;

                int removed = 0;

                {
                    Timer captureTimer(timing ? &timing->captures : nullptr);

                    const auto& rays = captureGeometry[y * SIZE + x];

                    // Rechercher toutes les captures
                    // depuis la case de defense.
                    for (int j = 0; j < rays.count; ++j) {
                        const auto& r = rays.rays[j];

                        const std::uint32_t bit1 = 1U << r.x1;

                        const std::uint32_t bit2 = 1U << r.x2;

                        const std::uint32_t bit3 = 1U << r.x3;

                        if (!(remaining[r.y1] & bit1) || !(remaining[r.y2] & bit2) ||
                            !(anchors[r.y3] & bit3))
                            continue;

                        remaining[r.y1] &= ~bit1;
                        remaining[r.y2] &= ~bit2;

                        removed += 2;
                    }
                }

                bool breaksFive = false;

                if (removed > 0) {
                    if (captures[other] + removed >= 10) {
                        breaksFive = true;
                    } else {
                        Timer fiveTimer(timing ? &timing->fiveAnywhere : nullptr);

                        breaksFive = !containsFive(remaining);
                    }
                }

                // Comparer exactement le nombre de
                // captures et le bitboard resultant.
                if (verifyDefensiveCapture) {
                    Game next = *this;

                    next.setCell(x, y, other);

                    const int referenceRemoved = next.capturePairs({x, y}, other);

                    const auto& referenceRows = owner == 1 ? next.blackRows_ : next.whiteRows_;

                    const bool referenceBreaks =
                        referenceRemoved > 0 &&
                        (next.captures[other] >= 10 || !next.hasFiveAnywhere(owner));

                    if (referenceRemoved != removed || referenceRows != remaining ||
                        referenceBreaks != breaksFive)
                        throw std::logic_error("defensive capture mismatch");
                }

                if (breaksFive)
                    return true;
            }
        }
    }

    return false;
}

bool Game::isFull() const {
    constexpr std::uint32_t full = (1U << SIZE) - 1U;

    for (int y = 0; y < SIZE; ++y) {
        if ((blackRows_[y] | whiteRows_[y]) != full)
            return false;
    }

    return true;
}

// Detecter les alignements des deux joueurs
// en un seul parcours du plateau.
namespace {

std::uint8_t fiveFlags(const Game& game) {
    const Game::Rows& one = game.blackRows();
    const Game::Rows& two = game.whiteRows();

    std::uint8_t flags = 0;

    if (containsFive(one))
        flags |= 1U << 1;

    if (containsFive(two))
        flags |= 1U << 2;

    return flags;
}

bool verifyFiveEnabled() {
    constexpr bool enabled = GomokuDiagnostics::verifyAlgorithms;

    return enabled;
}

} // namespace

namespace {

// Seuls les alignements traversant le coup
// peuvent avoir ete crees par cette pose.

inline bool fiveInMask(unsigned mask) {
    const unsigned pairs = mask & (mask >> 1);
    const unsigned fours = pairs & (pairs >> 2);

    return (fours & (mask >> 4)) != 0;
}
bool localFive(const Game& game, Move move, int player) {

    const auto& rows = player == 1 ? game.blackRows() : game.whiteRows();

    const unsigned mask = ((rows[move.y] << 4) >> move.x) & 511U;

    if (fiveInMask(mask))
        return true;

    for (const auto& dir : dirs) {

        if (dir[1] == 0)
            continue;

        int count = 1;

        for (int sign : {-1, 1}) {

            const int dx = sign * dir[0];
            const int dy = sign * dir[1];

            int x = move.x + dx;
            int y = move.y + dy;

            while (game.inside(x, y) && game.cell(x, y) == player) {

                if (++count >= 5)
                    return true;

                x += dx;
                y += dy;
            }
        }
    }

    return false;
}

} // namespace

bool Game::play(Move move, int player, MoveChanges* changes) {
    if (changes)
        changes->count = 0;
    if (winner != 0 || (player != 1 && player != 2) || !inside(move.x, move.y) ||
        cell(move.x, move.y) != 0)
        return false;

    const std::uint8_t previousFiveFlags = cachedFiveFlags_;

    placeKnownEmpty(move.x, move.y, player);
    ++turns;

    if (changes)
        changes->cells[changes->count++] = move;

    int removed = capturePairs(move, player, changes);

    // Exception du sujet : un coup qui capture
    // une paire peut introduire un double trois.
    if (removed == 0 && freeThreeCount(move, player) >= 2) {

        clearKnownStone(move.x, move.y, player);
        cachedFiveFlags_ = previousFiveFlags;
        --turns;

        // Coup interdit : aucune modification valide.
        if (changes)
            changes->count = 0;

        return false;
    }

    {
        Timer timer(timing ? &timing->terminal : nullptr);

        const int other = 3 - player;

        if (captures[player] >= 10) {
            winner = player;
        } else {
            std::uint8_t fives;

            if (previousFiveFlags == 0xffU) {
                // Position importee ou modifiee.
                fives = fiveFlags(*this);
            } else {
                fives = previousFiveFlags;

                const unsigned ownBit = 1U << player;
                const unsigned enemyBit = 1U << other;

                // Une pose peut uniquement creer
                // un nouvel alignement du joueur actif.
                if (!(fives & ownBit) && localFive(*this, move, player)) {
                    fives |= ownBit;
                }

                // Une capture peut supprimer un cinq
                // adverse, mais jamais en creer un.
                if (removed > 0 && (fives & enemyBit)) {
                    if (!hasFiveAnywhere(other))
                        fives &= ~enemyBit;
                }
            }

            cachedFiveFlags_ = fives;

            const bool otherFive = (fives & (1U << other)) != 0;

            const bool playerFive = (fives & (1U << player)) != 0;

            // Comparer avec le calcul de reference.
            // Desactiver cette verification pour mesurer.
            if (verifyFiveEnabled()) {
                if (otherFive != referenceHasFiveAnywhere(*this, other) ||
                    playerFive != referenceHasFiveAnywhere(*this, player))
                    throw std::logic_error("Five detection mismatch");
            }

            if (otherFive) {
                // Le cinq adverse a subsiste au coup.
                winner = other;
            } else if (playerFive && !canBreakFiveByCapture(player)) {
                winner = player;
            } else if (isFull()) {
                winner = 3;
            }
        }
    }

    return true;
}
