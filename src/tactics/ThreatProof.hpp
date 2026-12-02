#pragma once

#include "game/Game.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>
#include <utility>

namespace ThreatProof {

using Clock = std::chrono::steady_clock;

enum class Status { NotProven, Proven, Exhausted };

struct Limits {
    int plies = 5;
    std::uint64_t maxProbes = 300000;

    bool (*cancelled)() noexcept = nullptr;

    Clock::time_point deadline = Clock::time_point::max();
};

struct Result {
    Status status = Status::NotProven;
    Move move{};
    int maxWinningPlies = 0;

    std::uint64_t probes = 0;
    std::uint64_t attackNodes = 0;
    std::uint64_t defenseNodes = 0;
    std::uint64_t legalReplies = 0;
    std::uint64_t immediateWins = 0;

    bool proven() const noexcept {
        return status == Status::Proven;
    }
};

inline constexpr int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

inline bool validPlayer(int player) {
    return player == 1 || player == 2;
}

inline bool empty(const Game& game, Move move) {
    return game.inside(move.x, move.y) && game.cell(move.x, move.y) == 0;
}

inline int cell(const Game& game, int x, int y) {
    return game.inside(x, y) ? game.cell(x, y) : 3;
}

// Existing breakable alignments must not be ignored.

inline bool existingFive(const Game& game, int player) {
    const auto& rows = player == 1 ? game.blackRows() : game.whiteRows();

    for (int y = 0; y < Game::SIZE; ++y) {
        const auto a = rows[y];

        if (a & (a >> 1) & (a >> 2) & (a >> 3) & (a >> 4))
            return true;

        if (y + 4 >= Game::SIZE)
            continue;

        const auto b = rows[y + 1];
        const auto c = rows[y + 2];
        const auto d = rows[y + 3];
        const auto e = rows[y + 4];

        if (a & b & c & d & e)
            return true;

        if (a & (b >> 1) & (c >> 2) & (d >> 3) & (e >> 4))
            return true;

        if (a & (b << 1) & (c << 2) & (d << 3) & (e << 4))
            return true;
    }

    return false;
}

struct Shape {
    int alignment = 1;
    int pairs = 0;

    // Number of existing friendly stones in
    // the strongest unblocked five-cell window.
    int preparation = 0;
};

inline Shape geometry(const Game& game, Move move, int player, bool preparations) {
    Shape result;

    const int opponent = 3 - player;

    for (const auto& dir : directions) {
        int alignment = 1;

        for (int sign : {-1, 1}) {
            const int dx = sign * dir[0];
            const int dy = sign * dir[1];

            int x = move.x + dx;
            int y = move.y + dy;

            while (cell(game, x, y) == player) {
                ++alignment;

                x += dx;
                y += dy;
            }

            if (cell(game, move.x + dx, move.y + dy) == opponent &&
                cell(game, move.x + 2 * dx, move.y + 2 * dy) == opponent &&
                cell(game, move.x + 3 * dx, move.y + 3 * dy) == player)
                ++result.pairs;
        }

        result.alignment = std::max(result.alignment, alignment);

        if (!preparations)
            continue;

        for (int start = -4; start <= 0; ++start) {
            int own = 0;
            bool blocked = false;

            for (int k = start; k < start + 5; ++k) {
                if (k == 0)
                    continue;

                const int value = cell(game, move.x + k * dir[0], move.y + k * dir[1]);

                if (value == opponent || value == 3) {
                    blocked = true;
                    break;
                }

                own += value == player;
            }

            if (!blocked)
                result.preparation = std::max(result.preparation, own);
        }
    }

    return result;
}

inline bool possibleImmediateWin(const Game& game, Move move, int player, bool alreadyFive) {
    if (!empty(game, move))
        return false;

    if (alreadyFive || game.captures[player] >= 10)
        return true;

    const auto shape = geometry(game, move, player, false);

    return shape.alignment >= 5 || game.captures[player] + 2 * shape.pairs >= 10;
}

using WinMasks = std::array<std::uint32_t, Game::SIZE>;

inline WinMasks immediateMasks(const Game& game, int player, bool alreadyFive) {
    constexpr std::uint32_t FULL = (std::uint32_t{1} << Game::SIZE) - 1;

    const auto& own = player == 1 ? game.blackRows() : game.whiteRows();

    const auto& enemy = player == 1 ? game.whiteRows() : game.blackRows();

    WinMasks result{};

    auto shifted = [](const auto& rows, int y, int dx) -> std::uint32_t {
        if (y < 0 || y >= Game::SIZE)
            return 0;

        const auto bits = static_cast<std::uint32_t>(rows[y]);

        return dx >= 0 ? bits >> dx : bits << (-dx);
    };

    for (int y = 0; y < Game::SIZE; ++y) {
        const std::uint32_t available = FULL & ~(own[y] | enemy[y]);

        if (alreadyFive || game.captures[player] >= 10) {
            result[y] = available;
            continue;
        }

        if (!available)
            continue;

        std::uint32_t possible = 0;

        for (const auto& dir : directions) {
            std::array<std::uint32_t, 9> lines{};

            // Translate neighboring friendly stones
            // onto the row of the candidate move.

            for (int k = -4; k <= 4; ++k) {
                if (!k)
                    continue;

                lines[k + 4] = shifted(own, y + k * dir[1], k * dir[0]);
            }

            // All five possible locations of the
            // new stone within a five-cell window.

            for (int first = -4; first <= 0; ++first) {
                std::uint32_t window = available;

                for (int k = first; k < first + 5; ++k) {
                    if (k)
                        window &= lines[k + 4];
                }

                possible |= window;
            }

            // Include every geometric capture.
            // Exact capture totals are checked later.

            for (int sign : {-1, 1}) {
                const int dx = sign * dir[0];
                const int dy = sign * dir[1];

                possible |= shifted(enemy, y + dy, dx) & shifted(enemy, y + 2 * dy, 2 * dx) &
                            shifted(own, y + 3 * dy, 3 * dx);
            }
        }

        result[y] = possible & available;
    }

    return result;
}

class Solver {
public:
    Solver(int attacker, Limits limits) : attacker_(attacker), limits_(limits) {
        if (!validPlayer(attacker_) || limits_.plies < 1 || limits_.plies > 15 ||
            limits_.plies % 2 == 0)
            throw std::invalid_argument("Invalid VCF parameters");
    }

    Result solve(const Game& game, const std::vector<Move>& roots) {
        result_ = Result{};
        exhausted_ = false;

        if (game.winner != 0)
            return result_;

        for (const auto& candidate : rank(game, roots)) {
            if (stop())
                break;

            if (tryAttack(game, candidate.move, limits_.plies))
                return proven(candidate.move);
        }

        return finish();
    }

    Result verify(const Game& game, Move move) {
        result_ = Result{};
        exhausted_ = false;

        if (game.winner != 0 || !empty(game, move))
            return result_;

        if (tryAttack(game, move, limits_.plies))
            return proven(move);

        return finish();
    }

private:
    struct Ranked {
        Move move;
        int priority;
    };

    int attacker_;
    Limits limits_;
    Result result_{};
    bool exhausted_ = false;

    Result proven(Move move) {
        result_.status = Status::Proven;
        result_.move = move;
        result_.maxWinningPlies = limits_.plies;
        return result_;
    }

    Result finish() {
        result_.status = exhausted_ ? Status::Exhausted : Status::NotProven;

        return result_;
    }

    bool stop() {
        if (exhausted_)
            return true;

        if ((limits_.cancelled && limits_.cancelled()) || result_.probes >= limits_.maxProbes ||
            Clock::now() >= limits_.deadline) {
            exhausted_ = true;
            return true;
        }

        return false;
    }

    bool play(const Game& game, Move move, int player, Game& next) {
        if (!empty(game, move) || stop())
            return false;

        ++result_.probes;

        next = game;
        return next.play(move, player);
    }

    static std::vector<Move> allMoves(const Game& game) {
        std::vector<Move> moves;

        for (int y = 0; y < Game::SIZE; ++y)
            for (int x = 0; x < Game::SIZE; ++x)
                if (game.cell(x, y) == 0)
                    moves.push_back({x, y});

        return moves;
    }

    bool findWin(const Game& game, Move preferred, Move& winning) {
        if (stop())
            return false;

        if (empty(game, preferred)) {
            Game child;

            if (play(game, preferred, attacker_, child) && child.winner == attacker_) {
                winning = preferred;
                ++result_.immediateWins;
                return true;
            }
        }

        const bool alreadyFive = existingFive(game, attacker_);

        const auto masks = immediateMasks(game, attacker_, alreadyFive);

        for (int y = 0; y < Game::SIZE; ++y) {
            auto bits = masks[y];

            while (bits) {
                if (stop())
                    return false;

                const int x = __builtin_ctz(bits);
                bits &= bits - 1;

                if (x == preferred.x && y == preferred.y)
                    continue;

                const Move move{x, y};

                if (!possibleImmediateWin(game, move, attacker_, alreadyFive))
                    continue;

                Game child;

                if (play(game, move, attacker_, child) && child.winner == attacker_) {
                    winning = move;
                    ++result_.immediateWins;
                    return true;
                }
            }
        }

        return false;
    }

    std::vector<Ranked> rank(const Game& game, const std::vector<Move>& moves) {
        std::vector<Ranked> result;

        const bool alreadyFive = existingFive(game, attacker_);

        bool seen[Game::SIZE][Game::SIZE] = {};

        for (Move move : moves) {
            if (stop())
                return {};

            if (!empty(game, move) || seen[move.y][move.x])
                continue;

            seen[move.y][move.x] = true;

            const auto shape = geometry(game, move, attacker_, true);

            const bool immediate = alreadyFive || shape.alignment >= 5 ||
                                   game.captures[attacker_] + 2 * shape.pairs >= 10;

            if (!immediate && shape.preparation < 3 && shape.pairs == 0)
                continue;

            const int priority = (immediate ? 1000 : 0) + 16 * shape.preparation + 4 * shape.pairs;

            result.push_back({move, priority});
        }

        std::stable_sort(result.begin(), result.end(),
                         [](const Ranked& a, const Ranked& b) { return a.priority > b.priority; });

        return result;
    }

    // OR node: one proven attack is sufficient.

    bool attack(const Game& game, int remaining, Move preferred) {
        if (stop())
            return false;

        ++result_.attackNodes;

        if (game.winner != 0)
            return game.winner == attacker_;

        if (remaining <= 0)
            return false;

        Move immediate{};

        if (findWin(game, preferred, immediate))
            return true;

        if (stop() || remaining < 3)
            return false;

        for (const auto& candidate : rank(game, allMoves(game))) {
            if (stop())
                return false;

            if (tryAttack(game, candidate.move, remaining))
                return true;
        }

        return false;
    }

    bool tryAttack(const Game& game, Move move, int remaining) {
        if (remaining < 1 || stop())
            return false;

        Game child;

        if (!play(game, move, attacker_, child))
            return false;

        if (child.winner != 0)
            return child.winner == attacker_;

        if (remaining < 3)
            return false;

        Move finishMove{};

        const bool immediateThreat = findWin(child, Move{}, finishMove);

        if (stop() || !immediateThreat)
            return false;

        return defend(child, remaining - 1, finishMove);
    }

    // AND node: every legal defense must be refuted.
    // Distant captures and counter-wins remain included.

    bool defend(const Game& game, int remaining, Move preferred) {
        if (stop() || remaining < 1)
            return false;

        ++result_.defenseNodes;

        const int defender = 3 - attacker_;

        auto replies = allMoves(game);

        auto first = std::find_if(replies.begin(), replies.end(), [&](Move move) {
            return move.x == preferred.x && move.y == preferred.y;
        });

        if (first != replies.end())
            std::rotate(replies.begin(), first, first + 1);

        std::uint64_t legal = 0;

        for (Move reply : replies) {
            if (stop())
                return false;

            Game child;

            if (!play(game, reply, defender, child)) {
                if (exhausted_)
                    return false;
                continue;
            }

            ++legal;
            ++result_.legalReplies;

            if (child.winner == attacker_)
                continue;

            if (child.winner != 0)
                return false;

            if (!attack(child, remaining - 1, preferred))
                return false;
        }

        return legal > 0 && !exhausted_;
    }
};

inline Result solve(const Game& game, int attacker, const std::vector<Move>& moves, Limits limits) {
    return Solver(attacker, limits).solve(game, moves);
}

inline Result verify(const Game& game, int attacker, Move move, Limits limits) {
    return Solver(attacker, limits).verify(game, move);
}

} // namespace ThreatProof
