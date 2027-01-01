#include "screen.h"
#include "layers.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
// Eight dots, a byte for each, the leftmost first.
struct Spread {
    u64 at[256]{};
    constexpr Spread() { for (int b = 0; b < 256; b++) for (int k = 0; k < 8; k++) at[b] |= u64(b >> (7 - k) & 1) << (8 * k); }
};
constexpr Spread spread;

u64 numbers(u8 blue, u8 red, u8 green, u8 bright) { return spread.at[blue] | spread.at[red] << 1 | spread.at[green] << 2 | spread.at[bright] << 3; }

// Has a line (four planes of 80 bytes) a dot of one of these colours? The game lets one glow all the time that is hardly anywhere.
bool hasColour(const u8 *line, u32 which) {
    u64 p[4][Screen::Line / 8];
    std::memcpy(p, line, sizeof p);
    for (int n = 0; n < 16; n++) {
        if (!(which >> n & 1)) continue;
        u64 any = 0, without[4];
        for (int i = 0; i < 4; i++) without[i] = n >> i & 1 ? 0 : ~u64(0);
        for (int i = 0; i < Screen::Line / 8; i++) any |= (p[0][i] ^ without[0]) & (p[1][i] ^ without[1]) & (p[2][i] ^ without[2]) & (p[3][i] ^ without[3]);
        if (any) return true;
    }
    return false;
}

constexpr bool single(int low) { return low >= 9 && low < 12; }      // rows of characters that take one cell, not two
constexpr u8 White = 0xE1;
}

void Screen::reset() {
    std::memset(dots_, 0, sizeof dots_);
    shown_ = drawn_ = pen_ = tileAt_ = 0;
    std::memset(tile_, 0, sizeof tile_);
    for (int i = 0; i < 16; i++) for (int part = 0; part < 3; part++) colours_[i][part] = i >> part & 1 ? (i & 8 ? 15 : 7) : 0;
    for (Strip &s : strips_) s = {};
    strips_[0] = {0, Height};
    std::memset(characters_, 0, sizeof characters_);
    std::memset(attributes_, White, sizeof attributes_);
    firstCell_ = 0;
}

// ---- planes

// What would be written behind the end of a plane gets into the next one, as far as the original had one there.
template <class From> void Screen::store(int plane, u32 at, int bytes, From from) {
    if (at + u32(bytes) > PlaneSize) {
        for (int i = 0; i < bytes; i++) {
            const u32 o = at + u32(i);
            if (o < PlaneSize) write(Plane(plane), u16(o), from(i));
            else if (plane < Green) write(Plane(plane + 1), u16(o - PlaneSize), from(i));
        }
        return;
    }
#ifdef B3_LAYERS
    if (layers::writes == layers::Nowhere) return;
    {
        u8 *const marks = layers::marks[drawn_] + at, *const field = layers::field[drawn_][plane] + at;
        const bool dots = (pen_ & 0xC0) == PenDots, inField = layers::writes == layers::Field;
        for (int i = 0; i < bytes; i++) {
            const u8 v = from(i), these = dots ? v : 0xFF;
            if (inField) { marks[i] &= u8(~these); field[i] = v; } else marks[i] |= these;
        }
    }
#endif
    if (!(pen_ & PenAll)) {
        u8 *const to = dots_[drawn_][plane] + at;
        for (int i = 0; i < bytes; i++) to[i] = from(i);
        return;
    }
    for (int p = 0; p < 4; p++) {
        if (pen_ >> p & 1) continue;
        u8 *const to = dots_[drawn_][p] + at;
        const u8 tile = tile_[p];
        if ((pen_ & 0xC0) == PenDots) for (int i = 0; i < bytes; i++) { const u8 v = from(i); to[i] = u8((to[i] & ~v) | (tile & v)); }
        else std::memset(to, tile, std::size_t(bytes));
    }
}
void Screen::write(Plane p, u16 at, u8 dots) { store(p, at, 1, [dots](int) { return dots; }); }
void Screen::put(Plane p, u16 at, const u8 *from, int bytes) { store(p, at, bytes, [from](int i) { return from[i]; }); }
void Screen::fill(Plane p, u16 at, u8 dots, int bytes) { store(p, at, bytes, [dots](int) { return dots; }); }

u8 Screen::read(Plane p, u16 at) { u8 v; get(p, at, &v, 1); return v; }
void Screen::get(Plane plane, u16 at, u8 *to, int bytes) {
    for (int i = 0; i < bytes; i++) {
        u32 o = at + u32(i);
        int p = plane;
        if (o >= PlaneSize) { if (p >= Green) { to[i] = 0; continue; } p++; o -= PlaneSize; }
        if ((pen_ & 0xC0) != PenAll) { to[i] = dots_[drawn_][p][o]; continue; }
        u8 same = 0xFF;                                                   // the pen compares: 1 where all its planes have the tile's dot
        for (int k = 0; k < 4; k++) if (!(pen_ >> k & 1)) same &= u8(~(dots_[drawn_][k][o] ^ tile_[k]));
        to[i] = same;
    }
}

void Screen::scroll(const Strip *strips, int count) {
    for (int i = 0; i < count && i < 4; i++) strips_[i] = {strips[i].start, u16(strips[i].lines & 0x3FF)};
}

// ---- characters

void Screen::ownCharacter(u16 jis, const u8 *dots) {
    if ((((jis >> 8) - 0x20) & 0x7E) != 0x56) return;                       // the others are fixed
    newCharacters_ = true;
    u8 *const to = const_cast<u8 *>(character(jis));
    for (int line = 0; line < 16; line++) { to[line] = dots[line * 2]; to[line + WideHalf] = dots[line * 2 + 1]; }
}

bool Screen::readCharacters(const std::string &file) {
    constexpr std::size_t Side = 2048 / 8, Picture = 2048 * Side, Head = 62;
    newCharacters_ = true;
    FILE *const f = std::fopen(file.c_str(), "rb");
    if (!f) return false;
    std::vector<u8> d(Head + Picture);
    const std::size_t n = std::fread(d.data(), 1, d.size(), f);
    std::fclose(f);
    if (n < d.size() || d[0] != 'B' || d[1] != 'M') return false;
    const u32 at = u32(d[10] | d[11] << 8);
    if (at + Picture > d.size()) return false;
    const auto dots = [&](int x, int y) { return u8(~d[at + std::size_t(2047 - y) * Side + std::size_t(x)]); };           // eight dots; black is ink
    for (int c = 0; c < 256; c++) for (int y = 0; y < 16; y++) narrow_[c * 16 + y] = dots(c, y);
    for (int c = 0x80; c < 0x8F; c++) for (int y = 0; y < 16; y++) {      // blocks: 80-87 grow from below, 87 is full, 88-8E grow from the left. The films hide with 87 what is beside the picture
        if (c < 0x88 ? y >= 16 - (c - 0x7F) * 2 : true) narrow_[c * 16 + y] = c < 0x88 ? 0xFF : u8(0xFF << (0x8F - c));
    }
    for (int row = 1; row < 0x60; row++) for (int low = 0x20; low < 0x80; low++) for (int y = 0; y < 16; y++) for (int half = 0; half < 2; half++)
        wide_[low << 12 | row << 4 | half << 11 | y] = dots(row * 2 + half, low * 16 + y);
    for (int c = 0x21; c < 0xE0; c++) {                                   // half width characters at 29xx, 2Axx: this font has them only in the 8 dot set
        if (c == 0x7F) { c = 0xA0; continue; }
        u8 *const to = const_cast<u8 *>(character(u16(0x2900 + c + (c > 0x7F ? 0x80 : 0))));
        if (std::all_of(to, to + 16, [](u8 v) { return !v; })) std::memcpy(to, narrow_ + c * 16, 16);
    }
    return true;
}

// ---- the finished picture

void Screen::make() {
    u16 colours[16];
    u32 newColours = 0;
    for (int i = 0; i < 16; i++) {
        const int blue = colours_[i][0] * 17, red = colours_[i][1] * 17, green = colours_[i][2] * 17;
        colours[i] = u16((red >> 3) << 11 | (green >> 2) << 5 | blue >> 3);
        newColours |= u32(colours[i] != madeColours_[i]) << i;
    }
    const bool shownBefore = lettersShown_;
    bool all = false;
    if (std::memcmp(attributes_, madeAttributes_, sizeof attributes_)) {
        std::memcpy(madeAttributes_, attributes_, sizeof attributes_);
        ink_ = std::any_of(attributes_, attributes_ + Cells, [](u8 a) { return a & 1; });
        all = true;
    }
    lettersShown_ = ink_;
    all |= lettersShown_ != shownBefore || (lettersShown_ && newCharacters_);
    newCharacters_ &= !lettersShown_;
    std::memcpy(madeColours_, colours, sizeof colours);

    bool newText[Rows]{}, again[Height]{};
    if (lettersShown_) for (int row = 0; row < Rows; row++) {
        Letters now;
        for (int column = 0; column < Columns; column++) {
            const int cell = (firstCell_ + row * Columns + column) % Cells;
            now.characters[column] = characters_[cell];
            now.attributes[column] = attributes_[cell];
        }
        if (!std::memcmp(&now, &madeText_[row], sizeof now)) continue;
        madeText_[row] = now;
        newText[row] = true;
        inkInRow_[row] = std::any_of(now.attributes, now.attributes + Columns, [](u8 a) { return a & 1; });
    }
    makeLines(colours, all, newColours, newText, again);
    if (lettersShown_) makeLetters(again);
}

void Screen::makeLines(const u16 *colours, bool all, u32 newColours, const bool *newText, bool *again) {
    const u8 (&page)[4][PlaneSize] = dots_[shown_];
    int strip = 0, inStrip = 0;
    for (int y = 0; y < Height; y++) {
        while (strip < 3 && inStrip >= strips_[strip].lines) { strip++; inStrip = 0; }
        const u32 line = (strips_[strip].start * 2u + u32(inStrip++) * Line) % PlaneSize;
        u16 *const to = pixels_ + y * Width;
        u8 *const was = madeLines_[y];
        const auto eight = [&](u32 x, u32 at) {
            u64 dots = numbers(page[0][at], page[1][at], page[2][at], page[3][at]);
            for (int k = 0; k < 8; k++, dots >>= 8) to[x * 8 + u32(k)] = colours[dots & 15];
        };
        if (line <= PlaneSize - Line) {
            const u8 *const p[4] = {page[0] + line, page[1] + line, page[2] + line, page[3] + line};
            bool same = !all && !newText[y / 16] && !(newColours && hasColour(was, newColours));
            if (same && !lettersIn(y)) {                                  // no letters: only the bytes that differ
                for (u32 x = 0; x < Line; x += 8) {
                    bool these = true;
                    for (u32 i = 0; i < 4 && these; i++) these = !std::memcmp(was + Line * i + x, p[i] + x, 8);
                    if (these) continue;
                    for (u32 i = 0; i < 4; i++) std::memcpy(was + Line * i + x, p[i] + x, 8);
                    for (u32 k = x; k < x + 8; k++) eight(k, line + k);
                }
                continue;
            }
            for (int i = 0; i < 4; i++) if (std::memcmp(was + Line * i, p[i], Line)) { std::memcpy(was + Line * i, p[i], Line); same = false; }
            if (same) continue;
        } else std::memset(was, 0x5A, sizeof madeLines_[y]);              // it goes round the end: always made again
        again[y] = true;
        for (u32 x = 0; x < Line; x++) eight(x, (line + x) % PlaneSize);
    }
}

void Screen::makeLetters(const bool *again) {
    for (int row = 0; row < Rows; row++) {
        if (!std::memchr(again + row * 16, 1, 16)) continue;
        const Letters &text = madeText_[row];
        for (int column = 0; column < Columns; column++) {
            const u8 a = text.attributes[column];
            if (!(a & 1)) continue;
            const u16 character = text.characters[column];
            const u8 low = u8(character), high = u8(character >> 8);
            const u8 *glyph;
            if (high && low & 0x7F) {
                glyph = wide_ + ((high & 0x7F) << 12 | (low & 0x7F) << 4);
                if (!single(low & 0x7F)) {                                // two cells: the second one shows the right half
                    int run = 0;
                    for (int c = column - 1; c >= 0; c--, run++) {
                        const u16 before = text.characters[c];
                        if (!(before >> 8) || !(before & 0x7F) || single(before & 0x7F)) break;
                    }
                    if (run & 1) glyph += WideHalf;
                }
            } else {
                if ((!low || low == ' ') && !(a & 0x1C)) continue;
                glyph = narrow_ + low * 16;
            }
            const u16 ink = u16((a & 0x40 ? 0xF800 : 0) | (a & 0x80 ? 0x07E0 : 0) | (a & 0x20 ? 0x001F : 0));
            for (int y = 0; y < 16; y++) {
                if (!again[row * 16 + y]) continue;
                u8 dots = character ? glyph[y] : 0;
                if (a & 8 && y == 15) dots = 0xFF;
                if (a & 0x10) dots |= 0x08;
                if (a & 4) dots = u8(~dots);
                u16 *const to = pixels_ + (row * 16 + y) * Width + column * 8;
                for (int k = 0; k < 8; k++) if (dots >> (7 - k) & 1) to[k] = ink;
            }
        }
    }
}

// ---- saved games

void Screen::keep(Kept &k, u8 *text, u8 *own) const {
    k = Kept();
    k.pen = pen_; k.tileAt = tileAt_; k.shown = shown_; k.drawn = drawn_;
    std::memcpy(k.tile, tile_, sizeof tile_);
    std::memcpy(k.colours, colours_, sizeof colours_);
    const auto word = [](u8 *to, int v) { to[0] = u8(v); to[1] = u8(v >> 8); };
    word(k.textFrom, firstCell_);
    word(k.textFrom + 2, Height * 16);
    for (int i = 0; i < 4; i++) { word(k.strips + 4 * i, strips_[i].start); word(k.strips + 4 * i + 2, strips_[i].lines << 4); }
    for (int i = 0; i < Cells; i++) { word(text + 2 * i, characters_[i]); word(text + 2 * (Cells + i), attributes_[i]); }
    for (int l = 0; l < 128; l++, own += 64) { std::memcpy(own, wide_ + (l << 12 | 0x560), 32); std::memcpy(own + 32, wide_ + (l << 12 | 0xD60), 32); }
}
void Screen::bring(const Kept &k, const u8 *text, const u8 *own) {
    pen_ = k.pen; tileAt_ = k.tileAt; shown_ = k.shown & 1; drawn_ = k.drawn & 1;
    std::memcpy(tile_, k.tile, sizeof tile_);
    for (int i = 0; i < 16; i++) for (int part = 0; part < 3; part++) colours_[i][part] = k.colours[i][part] & 15;
    const auto word = [](const u8 *from) { return u16(from[0] | from[1] << 8); };
    firstCell_ = word(k.textFrom);
    for (int i = 0; i < 4; i++) strips_[i] = {word(k.strips + 4 * i), u16(word(k.strips + 4 * i + 2) >> 4 & 0x3FF)};
    for (int i = 0; i < Cells; i++) { characters_[i] = word(text + 2 * i); attributes_[i] = text[2 * (Cells + i)]; }
    for (int l = 0; l < 128; l++, own += 64) { std::memcpy(wide_ + (l << 12 | 0x560), own, 32); std::memcpy(wide_ + (l << 12 | 0xD60), own + 32, 32); }
    newCharacters_ = true;
}
void Screen::bringPlane(int page, int plane, const u8 *from) { std::memcpy(dots_[page][plane], from, PlaneSize); }
