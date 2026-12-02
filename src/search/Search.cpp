#include "search/Search.hpp"

#include <algorithm>
#include <cstdlib>

int Search::defaultBudgetMs_ = 0;

void Search::setDefaultBudgetMs(int milliseconds) {
    defaultBudgetMs_ = std::max(0, milliseconds);
}

Search::Search(int depth, bool profile, bool useTT, bool allocatePrivateTT,
               std::size_t privateTTKiB)
    : depth_(std::max(1, depth)), profile_(profile), useTT_(useTT),
      table_(useTT && allocatePrivateTT, privateTTKiB) {
}
