// The bytes of a piece of the original, known by their sum: C++ takes its place only where it lies unchanged.
#pragma once
#include "resident.h"

namespace resident {
struct Original {
    u16 segment, from, to;                              // to: behind the last byte
    u32 sum;
    bool there() const;
};
}
