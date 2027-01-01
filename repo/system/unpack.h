// Falcom's two packings. A stream is a list of chunks: a word (size of the chunk with itself), data, and a byte
// that is 0 behind the last chunk. A chunk whose first data byte is 0 is packed with single flag bits, others with codes.
#pragma once
#include "resident.h"

namespace resident {
struct Unpacked { Address source, target; };            // both behind the last byte used

// Memory may overlap in the way the game uses it (source above the target).
Unpacked unpackStream(const Memory &, Address source, Address target);
}
