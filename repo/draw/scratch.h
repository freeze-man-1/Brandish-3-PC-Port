// What the drawing only notes for itself: the pointer's dots and what it covers, the view as it is put together, and what
// each page shows by now. The original had all this in its data segment; saved games still have it there.
#pragma once
#include <cstdint>

namespace draw {
using u8 = std::uint8_t;
using u16 = std::uint16_t;

// The pointer is 16 lines of 16 dots: a mask and three planes. It is kept 32 dots wide, moved by 0 to 15 dots.
struct PointerDots {
    static constexpr int Lines = 16, Bytes = 4, Part = Lines * Bytes, Size = 4 * Part;
    u8 shape[16][Size]{};
    u8 under[Size]{}, nextUnder[Size]{};       // what it covers on the page that is seen, and on the next one: four planes

    void blackAndWhite(const u8 *picture);     // 32 bytes mask, 32 bytes that all three planes have
    void coloured(const u8 *picture);          // mask, blue, red, green
    void shift();                              // makes the moved ones of the first
};

struct Scratch {
    static constexpr int FieldSize = 22, FieldCells = FieldSize * FieldSize, NewTiles = 0x100, Tiles = 0xA80;

    PointerDots pointer;
    u8 glyph[16][2]{};                         // the letter being printed

    // Numbers of tiles, column by column: the view under work, then what page 0 and page 1 show.
    u16 cells[3 * FieldCells]{};
    u16 newBase[NewTiles]{}, newTop[NewTiles]{};                 // of what the new tiles of this picture are made
    u8 tileKinds[Tiles]{};                     // for each tile: 0 full, 1 with holes, 80 empty

    // what is on both pages by now
    u8 smallMap[0x140]{}, wholeMap[32 * 32]{};
    u16 modes[9]{};                            // of the buttons and states in the panel: first tile

    static int shown(u8 page) { return page ? 2 * FieldCells : FieldCells; }           // from a cell to the same one of this page
    void forgetView();
    void forgetMaps();
    void forgetModes();

    // The places in the data segment of a saved game.
    void keep(u8 *data) const;
    void bring(const u8 *data);
};
Scratch &scratch();                            // the one there is
}
