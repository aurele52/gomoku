#pragma once

#include <iosfwd>

struct SearchTrace;

namespace Inspector {

void traceJson(std::ostream& out, const SearchTrace& trace);

} // namespace Inspector
