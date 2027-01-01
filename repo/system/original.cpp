#include "original.h"
#include "b3game.h"
#include "begins.h"

namespace resident {
bool Original::there() const { return pc98::begins(b3_ram(segment, from), std::size_t(to - from)) == sum; }
}
