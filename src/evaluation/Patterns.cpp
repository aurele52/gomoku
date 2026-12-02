#include "evaluation/EvaluationInternal.hpp"
#include "evaluation/Evaluation.hpp"
#include "game/Game.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace Evaluation::Detail {

namespace {

// Valeur d'un alignement continu.
// Les extrémités ouvertes augmentent sa valeur.
int runScore(int length, int open) {
    if (length >= 5)
        return 400000;
    if (open == 0)
        return 0;

    if (length == 4)
        return open == 2 ? weights().fourOpen : weights().fourHalf;
    if (length == 3)
        return open == 2 ? weights().threeOpen : 300;
    if (length == 2)
        return open == 2 ? 90 : 15;

    return open == 2 ? 3 : 1;
}

// Evalue une séquence de pierres consécutives.
void addRun(const int* line, int n, int start, int end, Features& features) {
    int left = 0;
    int right = 0;

    for (int i = start - 1; i >= 0 && line[i] == 0; --i)
        ++left;

    for (int i = end; i < n && line[i] == 0; ++i)
        ++right;

    int length = end - start;

    // L'alignement doit disposer d'assez de place
    // pour atteindre cinq pierres.
    if (length < 5 && length + left + right < 5)
        return;

    int open = (left > 0) + (right > 0);

    features.patterns += runScore(length, open);

    if (length == 4 && open == 2)
        ++features.openFours;

    if (length == 3 && left > 0 && right > 0 && (left >= 2 || right >= 2))
        ++features.freeThrees;
}

struct Window4 {
    int capture1 = 0;
    int capture2 = 0;
};

struct Window5 {
    int score1 = 0;
    int score2 = 0;
};

struct Window6 {
    int score1 = 0;
    int score2 = 0;
    int three1 = 0;
    int three2 = 0;
};

// Décode quatre cases en base 3.
// Détecte les captures potentielles.
constexpr Window4 makeWindow4(int code) {
    int cells[4]{};

    for (int i = 3; i >= 0; --i) {
        cells[i] = code % 3;
        code /= 3;
    }

    Window4 result{};

    for (int player = 1; player <= 2; ++player) {
        int other = 3 - player;

        bool pair = cells[1] == other && cells[2] == other;

        bool capture = pair && ((cells[0] == player && cells[3] == 0) ||
                                (cells[0] == 0 && cells[3] == player));

        if (capture) {
            if (player == 1)
                result.capture1 = 1;
            else
                result.capture2 = 1;
        }
    }

    return result;
}

// Détecte les alignements discontinus.
// Exemple : XX.XX ou X.XXX.
constexpr Window5 makeWindow5(int code) {
    int cells[5]{};

    for (int i = 4; i >= 0; --i) {
        cells[i] = code % 3;
        code /= 3;
    }

    Window5 result{};

    for (int player = 1; player <= 2; ++player) {
        int stones = 0;
        int groups = 0;
        int enemy = 0;
        bool previous = false;

        for (int i = 0; i < 5; ++i) {
            enemy += cells[i] == 3 - player;

            bool owned = cells[i] == player;
            stones += owned;

            if (owned && !previous)
                ++groups;

            previous = owned;
        }

        int score = 0;

        if (enemy == 0 && groups >= 2) {
            if (stones == 4)
                score = weights().brokenFour;
            else if (stones == 3)
                // Trois discontinus evalues par
                // les fenetres de six.
                score = 0;
            else if (stones == 2)
                score = 12;
        }

        if (player == 1)
            result.score1 = score;
        else
            result.score2 = score;
    }

    return result;
}

// Détecte les trois libres discontinus
// pouvant devenir un quatre ouvert.
constexpr Window6 makeWindow6(int code) {
    int cells[6]{};

    for (int i = 5; i >= 0; --i) {
        cells[i] = code % 3;
        code /= 3;
    }

    Window6 result{};

    if (cells[0] != 0 || cells[5] != 0)
        return result;

    for (int player = 1; player <= 2; ++player) {
        bool first =
            cells[1] == player && cells[2] == player && cells[3] == 0 && cells[4] == player;

        bool second =
            cells[1] == player && cells[2] == 0 && cells[3] == player && cells[4] == player;

        if (first || second) {
            if (player == 1) {
                result.score1 = weights().brokenThree;
                result.three1 = 1;
            } else {
                result.score2 = weights().brokenThree;
                result.three2 = 1;
            }
        }
    }

    return result;
}

// Les tables sont calculées à la compilation.
template <typename T, int N, typename Generator>
constexpr std::array<T, N> generateWindows(Generator fn) {
    std::array<T, N> result{};

    for (int i = 0; i < N; ++i)
        result[i] = fn(i);

    return result;
}

constexpr auto window4 = generateWindows<Window4, 81>(makeWindow4);

constexpr auto window5 = generateWindows<Window5, 243>(makeWindow5);

constexpr auto window6 = generateWindows<Window6, 729>(makeWindow6);

} // namespace

// Analyse une ligne complète.
// Les motifs sont lus depuis les tables précalculées.
void scanEncodedLine(std::uint32_t code, int count, Features (&features)[3], const int* line) {
    // Memoisation des contributions de chaque ligne.
    // La cle exacte contient sa longueur et son contenu.
    // contributions compactes dans la memoisation.
    struct MemoEntry {
        std::uint64_t key = 0;
        Evaluation::PackedLineFeatures player1{};
        Evaluation::PackedLineFeatures player2{};
    };

    static_assert(sizeof(MemoEntry) == 24, "MemoEntry must occupy twenty-four bytes");

    static thread_local std::array<MemoEntry, 8192> memo{};

    // 3^19 - 1 tient dans un uint32_t.
    // La longueur fait partie de la cle exacte.
    const std::uint64_t key = (static_cast<std::uint64_t>(count) << 32) | code;

    // Le hash sert uniquement a choisir une case.
    // L'egalite de la cle est toujours verifiee.
    const std::size_t slot = static_cast<std::size_t>((key * 11400714819323198485ULL) >> 51);

    MemoEntry& cached = memo[slot];

    if (cached.key == key) {
        features[1].patterns += cached.player1.patterns;
        features[1].freeThrees += cached.player1.freeThrees;
        features[1].openFours += cached.player1.openFours;
        features[1].captureMoves += cached.player1.captureMoves;

        features[2].patterns += cached.player2.patterns;
        features[2].freeThrees += cached.player2.freeThrees;
        features[2].openFours += cached.player2.openFours;
        features[2].captureMoves += cached.player2.captureMoves;

        return;
    }

    // decoder seulement si la cle
    // n'existe pas dans la memoisation.
    std::array<int, Game::SIZE> decoded;

    if (!line) {
        std::uint32_t remaining = code;

        for (int i = count - 1; i >= 0; --i) {
            decoded[i] = remaining % 3U;
            remaining /= 3U;
        }

        line = decoded.data();
    }

    // Memoriser des contributions, pas les totaux.
    const Features before1 = features[1];
    const Features before2 = features[2];

    // Alignements continus.
    for (int i = 0; i < count;) {
        int player = line[i];

        if (player == 0) {
            ++i;
            continue;
        }

        int start = i;

        while (i < count && line[i] == player)
            ++i;

        addRun(line, count, start, i, features[player]);
    }

    // Fenêtres glissantes de 4, 5 et 6 cases.
    int code4 = 0;
    int code5 = 0;
    int code6 = 0;

    for (int i = 0; i < count; ++i) {
        int cell = line[i];

        code4 = (code4 % 27) * 3 + cell;
        code5 = (code5 % 81) * 3 + cell;
        code6 = (code6 % 243) * 3 + cell;

        if (i >= 3) {
            const auto& match = window4[code4];

            features[1].captureMoves += match.capture1;

            features[2].captureMoves += match.capture2;
        }

        if (i >= 4) {
            const auto& match = window5[code5];

            features[1].patterns += match.score1;

            features[2].patterns += match.score2;
        }

        if (i >= 5) {
            const auto& match = window6[code6];

            features[1].patterns += match.score1;

            features[2].patterns += match.score2;

            features[1].freeThrees += match.three1;
            features[2].freeThrees += match.three2;
        }
    }
    cached.player1.patterns = features[1].patterns - before1.patterns;
    cached.player1.freeThrees = features[1].freeThrees - before1.freeThrees;
    cached.player1.openFours = features[1].openFours - before1.openFours;
    cached.player1.captureMoves = features[1].captureMoves - before1.captureMoves;

    cached.player2.patterns = features[2].patterns - before2.patterns;
    cached.player2.freeThrees = features[2].freeThrees - before2.freeThrees;
    cached.player2.openFours = features[2].openFours - before2.openFours;
    cached.player2.captureMoves = features[2].captureMoves - before2.captureMoves;

    cached.key = key;
}

// Extraction initiale ou evaluation complete.
// Renvoie aussi la cle exacte de la ligne.
std::uint32_t scanLine(const Game& game, int x, int y, int dx, int dy, Features (&features)[3]) {
    std::array<int, Game::SIZE> line;
    int count = 0;
    std::uint32_t code = 0;

    while (game.inside(x, y)) {
        const int cell = game.cell(x, y);

        line[count++] = cell;
        code = code * 3U + static_cast<std::uint32_t>(cell);

        x += dx;
        y += dy;
    }

    scanEncodedLine(code, count, features, line.data());

    return code;
}

} // namespace Evaluation::Detail
