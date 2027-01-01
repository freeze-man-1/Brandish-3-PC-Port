// The game's picture: two pages of 640x400 dots, one of which is drawn on while the other is seen, sixteen colours out of 4096,
// letters above it, and the characters they are made of. Game, films, title menu and pointer all draw here.
// A dot's colour number is kept as one bit in each of four planes, for that is how the game's own pictures are made.
#pragma once
#include <cstdint>
#include <string>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s64 = std::int64_t;

class Screen {
public:
    // One bit of a colour number: Blue 1, Red 2, Green 4, Bright 8.
    enum Plane : u8 { Blue, Red, Green, Bright };
    static constexpr Plane Planes[] = {Blue, Red, Green, Bright};
    static constexpr int Width = 640, Height = 400;
    static constexpr int Line = 80;                // bytes from one line to the next, eight dots each, the leftmost in bit 7
    static constexpr u32 PlaneSize = 0x8000;
    static constexpr u16 Cells = 0x1000, Columns = 80, Rows = 25;

    // The game's pace comes from the time that drawing takes: `time` gets less with all that is done here.
    // `free`: what goes on beside the game's own course, such as the pointer, may draw now.
    explicit Screen(bool &free) : free_(free) {}
    void reset();                                  // black, with the colours and the letters' attributes of a machine just switched on

    // ---- pages: there are two, 0 and 1
    void drawPage(u8 page) { drawn_ = page & 1; }       // the one that is written and read from now on
    void showPage(u8 page) { shown_ = page & 1; }       // the one to be seen
    int drawnPage() const { return drawn_; }
    int shownPage() const { return shown_; }

    // ---- the planes of the page drawn on. `at` counts bytes from the top left corner
    u8 read(Plane, u16 at);
    void write(Plane, u16 at, u8 dots);
    void get(Plane, u16 at, u8 *to, int bytes);
    void put(Plane, u16 at, const u8 *from, int bytes);
    void fill(Plane, u16 at, u8 dots, int bytes);
    const u8 *plane(int page, int plane) const { return dots_[page][plane]; }

    // ---- the pen writes one colour into several planes at once. While there is one, it does not matter which plane is named above
    static constexpr u8 PenOff = 0, PenDots = 0xC0, PenAll = 0x80;   // PenDots: only where a 1 is written; PenAll: all eight dots
    void penMode(u8 mode) { pen_ = mode; tileAt_ = 0; } // one of these, plus one bit for each plane to be left alone
    void penTile(u8 dots) { tile_[tileAt_++ & 3] = dots; }                       // what the next plane gets (blue, red, green, bright, blue ...)
    void pen(u8 colour, u8 planes = 0x0F, u8 mode = PenDots) {
        penMode(u8(mode | (~planes & 0x0F)));
        for (int i = 0; i < 4; i++) penTile(colour >> i & 1 ? 0xFF : 0);
    }

    // ---- colours: each part 0-15
    void colour(u8 number, u8 blue, u8 red, u8 green) {
        u8 *const c = colours_[number & 15];
        c[0] = blue & 15; c[1] = red & 15; c[2] = green & 15;
       
    }
    using Colours = u8[16][3];                     // blue, red, green
    const Colours &colours() const { return colours_; }

    // ---- letters above the picture: 80x25 cells are seen. A character is a JIS code with its bytes the other way round, less 20h (or ASCII);
    // attribute: bit 0 is there, 2 negative, 3 underlined, 4 line at its side, 5 blue, 6 red, 7 green
    void text(u16 cell, u16 character) { if (cell < Cells) characters_[cell] = character; }
    void textAttribute(u16 cell, u8 attribute) { if (cell < Cells) attributes_[cell] = attribute; }
    u16 textAt(u16 cell) const { return characters_[cell]; }
    void textFrom(u16 cell) { firstCell_ = cell; }  // the one in the top left corner; there are more than fit
    bool lettersIn(int y) const { return lettersShown_ && inkInRow_[y / 16]; }                // of the picture last made: are there any in this line?

    // ---- characters: 16 lines of dots, those of the left half and, WideHalf further, those of the right one
    static constexpr int WideHalf = 0x800;
    bool readCharacters(const std::string &bmp);   // 2048x2048 picture of all of them
    const u8 *character(u16 jis) const { return wide_ + ((jis & 0x7F) << 12 | (((jis >> 8) - 0x20) & 0x7F) << 4); }
    void ownCharacter(u16 jis, const u8 *dots);    // one of the game's own (rows 76h, 77h): 16 lines, left and right byte

    // ---- which line of the planes is at the top of the picture (films)
    struct Strip { u16 start, lines; };            // start in words of two bytes; a strip of the picture so many lines high
    void scroll(const Strip *strips, int count);

    // ---- drawing that must not be interrupted by the pointer
    void hold() { free_ = false; }
    void release() { free_ = true; }
    bool held() const { return !free_; }

    void make();                                   // the picture as it is now, see pixels()
    const u16 *pixels() const { return pixels_; }  // 640x400, RGB 565

    // ---- in saved games, as they always were
    struct Kept {
        u8 pen = 0, tileAt = 0, tile[4]{};
        u8 shown = 0, drawn = 0, unused1[2]{}, colours[16][3]{};
        u8 unused2[8]{}, textFrom[16]{}, strips[16]{};               // for each of four strips: start, lines * 16
        u8 unused3 = 0, textOn = 1;
    };
    static constexpr std::size_t TextBytes = 4 * Cells, OwnBytes = 128 * 64;
    void keep(Kept &, u8 *text, u8 *own) const;    // text: characters, then attributes, a word for each
    void bring(const Kept &, const u8 *text, const u8 *own);
    void bringPlane(int page, int plane, const u8 *from);

private:
    bool &free_;
    template <class From> void store(int plane, u32 at, int bytes, From from);
    void makeLines(const u16 *colours, bool all, u32 newColours, const bool *newText, bool *again);
    void makeLetters(const bool *again);

    u8 dots_[2][4][PlaneSize]{};
    u8 shown_ = 0, drawn_ = 0, pen_ = PenOff, tileAt_ = 0, tile_[4]{};
    u8 colours_[16][3]{};
    Strip strips_[4]{};
    u16 characters_[Cells]{}, firstCell_ = 0;
    u8 attributes_[Cells]{}, wide_[0x80000]{}, narrow_[0x1000]{};

    // what the picture was last made of: only lines that differ are made again
    struct Letters { u16 characters[Columns]; u8 attributes[Columns]; };
    u16 pixels_[Width * Height]{}, madeColours_[16]{1};
    u8 madeLines_[Height][4 * Line]{}, madeAttributes_[Cells]{};
    Letters madeText_[Rows]{};
    bool lettersShown_ = false, ink_ = false, newCharacters_ = true, inkInRow_[Rows]{};
};

Screen &b3m_screen();                              // the one there is (../machine/core.cpp)
