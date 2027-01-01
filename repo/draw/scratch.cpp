#include "scratch.h"
#include "../machine/memory.h"
#include <cstring>

namespace draw {
Scratch &scratch() { static Scratch one; return one; }

void PointerDots::blackAndWhite(const u8 *picture) {
    for (int i = 0; i < 4 * Lines; i++) std::memcpy(shape[0] + i * Bytes, picture + (i < Lines ? i : Lines + i % Lines) * 2, 2);
    shift();
}
void PointerDots::coloured(const u8 *picture) {
    for (int i = 0; i < 4 * Lines; i++) std::memcpy(shape[0] + i * Bytes, picture + i * 2, 2);
    shift();
}
void PointerDots::shift() {
    for (int i = 0; i < 4 * Lines; i++) {
        const u8 *const first = shape[0] + i * Bytes;
        const std::uint32_t dots = std::uint32_t(first[0] << 8 | first[1]) << 16;
        for (int by = 0; by < 16; by++)
            for (int k = 0; k < Bytes; k++) shape[by][i * Bytes + k] = u8(dots >> by >> (24 - k * 8));
    }
}

void Scratch::forgetView() { std::memset(cells + FieldCells, 0xFF, 2 * FieldCells * sizeof *cells); }
void Scratch::forgetMaps() { std::memset(smallMap, 0xFF, sizeof smallMap); std::memset(wholeMap, 0xFF, sizeof wholeMap); }
void Scratch::forgetModes() { std::memset(modes, 0xFF, sizeof modes); }

namespace {
template <class S, class Each> void places(S &s, Each each) {
    each(memory::saved::ShiftedShape, s.pointer.shape, sizeof s.pointer.shape);
    each(memory::saved::UnderPointer, s.pointer.under, sizeof s.pointer.under);
    each(memory::saved::NextUnderPointer, s.pointer.nextUnder, sizeof s.pointer.nextUnder);
    each(memory::saved::TileKinds, s.tileKinds, sizeof s.tileKinds);
    each(memory::saved::SmallMapSeen, s.smallMap, sizeof s.smallMap);
    each(memory::saved::WholeMapSeen, s.wholeMap, sizeof s.wholeMap);
    each(memory::saved::ModesSeen, s.modes, sizeof s.modes);
}
}
void Scratch::keep(u8 *data) const { places(*this, [=](u16 at, const void *own, std::size_t n) { std::memcpy(data + at, own, n); }); }
void Scratch::bring(const u8 *data) {
    places(*this, [=](u16 at, void *own, std::size_t n) { std::memcpy(own, data + at, n); });
    forgetView();                              // both pages are drawn anew
}
}
