#pragma once

#include <cstdint>

struct TimingBucket {
    std::uint64_t nanoseconds = 0;
    std::uint64_t calls = 0;
};

struct GameTiming {
    // cout des transitions reversibles.
    TimingBucket apply;
    TimingBucket undo;
    TimingBucket undoSingle;
    TimingBucket undoCapture;

    TimingBucket captures;
    TimingBucket doubleThree;
    TimingBucket terminal;
    TimingBucket defensiveCaptures;

    // inclus dans terminal ou
    // defensiveCaptures selon l'appelant.
    TimingBucket fiveAnywhere;
};

struct SearchTiming {
    TimingBucket candidates;

    // sous-couts de la generation.
    TimingBucket candidateGather;
    TimingBucket candidatePriority;
    TimingBucket candidateSort;
    TimingBucket candidateOutput;
    TimingBucket copies;
    TimingBucket plays;
    TimingBucket heuristic;

    // cout cache separe.
    TimingBucket cacheCopies;
    TimingBucket cacheUpdates;

    // restauration du cache reversible.
    TimingBucket cacheUndo;

    GameTiming rules;
};
