// The view of the dungeon and the small map.
//
// The view is made of tiles of 16 x 16 dots, 20 x 20 of them. A square of the map is a picture of 4 x 4 tiles for the floor
// or wall as it stands there and 4 x 4 more for what rises above it, seen from the hero's side (other pictures for each of
// the four sides); creatures and things are pictures of 4 x 4 tiles as well.
// First the numbers of the tiles are put together in a field of 22 x 22 words (Scratch::cells), column by column. Where a picture
// with holes comes over another one, a new tile is made of both; tiles 0 to 255 are kept free for these. Only then those tiles
// go to the screen that have changed since the page was drawn last.
#include "painter.h"
#include "layers.h"
#include <cstring>
#include <utility>

namespace draw {
constexpr int FieldSize = Scratch::FieldSize, FieldCells = Scratch::FieldCells, LandSize = 28, ViewSize = 20;
constexpr u16 Nothing = 0xFFFF, DarkTile = 0x100, NewTilesMost = 0x100;
constexpr u16 Seen = 0x8000;                   // mark in a cell while looking for what can be seen
enum BlendMode : u8 { Plain, Hidden, Frozen, Hit, HitHard, Furious };

using s8 = std::int8_t;
using s16 = std::int16_t;

// ---- one square of the ground: where its picture is, 4 lines of 4 + 4 tiles in the shape segment
u16 Painter::groundPicture(u8 y, u8 x) {
    if (y > 31 || x > 31) return floor.border();
    const u8 cell = floor.ground[x * 32 + y], turned = u8(cell - creatures[0].facing) & 3;
    return u16(((cell & 0xFC) | turned) << 6);
}

// ---- what a new tile looks like. White dots (all planes) of the upper one are holes

static void blend(u8 mode, const u8 *below, const u8 *above, u8 *to) {
    for (int i = 0; i < 32; i++) {
        auto a = [&](int plane) { return above[i + plane * 32]; };
        u8 blue = a(0), red = a(1), green = a(2), bright = a(3);
        u8 solid = u8(~(blue & red & green & bright));
        auto put = [&](int plane, u8 dots) { to[i + plane * 32] = u8((below[i + plane * 32] & ~solid) | dots); };
        switch (mode) {
        case Hidden:                           // only its black lines
            solid = u8(~(blue | red | green | bright));
            put(0, blue & solid); put(1, red & solid); put(2, green & solid); put(3, bright & solid);
            break;
        case Frozen:                           // in black and grey
            put(0, 0); put(1, 0); put(2, 0); put(3, (blue | red | green | bright) & solid);
            break;
        case Hit: case HitHard:
            put(0, u8(mode == Hit ? blue : ~blue) & solid); put(1, solid); put(2, solid); put(3, bright & solid);
            break;
        case Furious: {                        // two of the colours are exchanged for others
            blue &= solid; red &= solid; green &= solid; bright &= solid;
            const u8 yellow = u8(~(blue | bright) & red & green);
            blue |= yellow;
            green &= u8(~yellow);
            const u8 pink = u8(~green & blue & red & bright);
            red |= pink;
            blue &= u8(~pink);
            bright &= u8(~pink);
            put(0, blue); put(1, red); put(2, green); put(3, bright);
            break;
        }
        default:
            put(0, blue & solid); put(1, red & solid); put(2, green & solid); put(3, bright & solid);
        }
    }
}

// The tile that shows `above` over `below`.
u16 Painter::merge(u16 below, u16 above) {
    if (below >= 0x100 && below < course.wallsEnd) return below;   // nothing covers a wall
    const u8 kind = above < Scratch::Tiles ? own.tileKinds[above] : u8(0x80), mode = course.blend;
    if (kind & 0x80) return below;
    if (!kind && mode == Plain) return above;
    const u16 next = course.newTiles;
    if (next >= NewTilesMost) return below;
    u16 *const base = own.newBase, *const top = own.newTop;
    u8 *const to = tileDots(next);
    if (!kind && mode == Hit) {
        base[next] = Nothing;                  // never found again
        const u8 *const from = tileDots(above);
        memcpy(to, from, 32);
        memset(to + 32, 0xFF, 64);
        memcpy(to + 96, from + 96, 32);
    } else {
        const u16 wanted = u16(mode << 13 | above);
        for (u16 i = 0; i < next; i++) if (base[i] == below && top[i] == wanted) return i;
        base[next] = below;
        top[next] = wanted;
        s.hold();
        blend(mode, tileDots(below), tileDots(above), to);
    }
    course.newTiles += 1;
    s.release();
    return next;
}

// ---- things and creatures. A place counts four steps to the square

bool Painter::outOfView(u8 y, u8 x) {
    const u16 steps = w(u16(at::CornerSteps + creatures[0].facing * 2)), corner = course.viewCorner.number();
    auto outside = [](u8 place, u8 step, u8 from) {
        place += step;
        if (place & 0x80) place = 0x7F;
        return s8(place) < s8(from) || s8(place - from) >= 24;
    };
    return outside(x, high(steps), high(corner)) || outside(y, low(steps), low(corner));
}

// Where a step of the map lies in the field, turned so that the hero looks up; null if it is not there.
static u16 *cellAt(Painter &p, u8 y, u8 x) {
    const u16 corner = p.course.viewCorner.number();
    x -= high(corner);
    y -= low(corner);
    if (x >= ViewSize || y >= ViewSize) return nullptr;
    const u8 last = ViewSize - 1, mirroredX = u8(last - x), mirroredY = u8(last - y);
    switch (p.creatures[0].facing & 3) {
    case 1: x = std::exchange(y, mirroredX); break;
    case 2: x = mirroredX; y = mirroredY; break;
    case 3: y = std::exchange(x, mirroredY); break;
    }
    return p.own.cells + (x + 1) * FieldSize + y + 1;
}

static void spriteAt(Painter &p, u16 picture, u8 y, u8 x) {
    const u16 table = u16(at::SpriteTables + p.creatures[0].facing * 8);       // first tile, step to the next, to the next row
    const u16 next = p.w(table + 2), row = p.course.tileRowStep;
    const u8 *const shapes = p.segment(p.w(at::ShapeSegment));
    u16 from = u16((picture << 5) + p.w(table));
    for (int i = 0; i < 4; i++, x++) {
        u16 tile = from;
        for (int k = 0; k < 4; k++, tile += next)
            if (u16 *const cell = cellAt(p, u8(y + k), x)) {
                const u16 at = u16(tile + 0x4000);
                *cell = p.merge(*cell, word(shapes[at], shapes[u16(at + 1)]));
            }
        from += row;
    }
}

void Painter::sprite(u16 record, u16 picture, u8 y, u8 x) {
    const u16 table = u16(at::SpriteTables + creatures[0].facing * 8);
    course.tileRowStep = w(table + 4);
    if (!(creatureAt(record).flags & 4)) {                    // pictures turned to the hero's side begin at another corner
        y += b(table + 6);
        x += b(table + 7);
    }
    spriteAt(*this, picture, y, x);
}
static void thing(Painter &p, u16 picture, u8 y, u8 x) {
#ifdef B3_LAYERS
    layers::add({0, picture, y, x, Plain, 1});
#endif
    if (p.outOfView(y, x)) return;
    const u16 table = u16(at::SpriteTables + p.creatures[0].facing * 8);
    p.course.tileRowStep = p.w(table + 4);
    spriteAt(p, picture, u8(y + p.b(table + 6)), u8(x + p.b(table + 7)));
}

void Painter::creature(u16 record, u16 picture, u8 y, u8 x) {
#ifdef B3_LAYERS
    {
        const u8 is = creatureAt(record).state, other = course.tick & 1, up = !(creatureAt(record).flags & 4);
        u8 mode = course.blend;
        if (mode < Hit) mode = is & 0x40 ? Frozen : is & 0x10 ? Hidden : record == at::Creatures && self.fury ? Furious : mode;
        layers::add({record, picture, y, x, mode, up});
        if (is & 0x20) layers::add({record, u16(0x1D8 + other), y, x, Plain, up});
        if (floor.land == 0x10 && record == at::Creatures) layers::add({record, u16(0x1C0 + other), y, x, Plain, up});
    }
#endif
    if (outOfView(y, x)) return;
    const u8 state = creatureAt(record).state, flicker = course.tick & 1;
    if (course.blend < Hit) {
        if (state & 0x40) course.blend = Frozen;
        else if (state & 0x10) course.blend = Hidden;
        else if (record == at::Creatures && self.fury) course.blend = Furious;
    }
    sprite(record, picture, y, x);
    course.blend = Plain;
    if (state & 0x20) sprite(record, u16(0x1D8 + flicker), y, x);                                        // shield
    if (floor.land == 0x10 && record == at::Creatures) sprite(record, u16(0x1C0 + flicker), y, x); // the hero in this area
}

// Its picture as the hero sees it: a series , a step in it, and the side.
static u16 pictureOf(Painter &p, u16 record) {
    const u8 series = p.creatureAt(record).picture, step = p.creatureAt(record).kind;
    if (!step) return series;                  // looks alike from everywhere
    return u16(u8(series + step) * 4 | ((p.creatureAt(record).facing - p.creatures[0].facing) & 3));
}
static void creatureFlickering(Painter &p, u16 record, u16 picture, u8 y, u8 x) {      // hit: drawn once in other colours
    p.course.blend = p.creatureAt(record).state & 8 ? HitHard : Hit;
    p.creature(record, picture, y, x);
    p.course.blend = Plain;
    p.creatureAt(record).state &= 0xF3;
}
static void drawCreature(Painter &p, u16 record) {
    u8 y = p.creatureAt(record).place.y, x = p.creatureAt(record).place.x;
    if (p.creatureAt(record).state & 1) {                 // leaning forward
        const u16 step = p.w(u16(at::HalfSteps + (p.creatureAt(record).facing & 3) * 2));
        y += low(step);
        x += high(step);
    }
    const u16 picture = pictureOf(p, record);
    if (p.creatureAt(record).state & 0x0C) creatureFlickering(p, record, picture, y, x);
    else p.creature(record, picture, y, x);
}

// Creatures from the back to the front, each once; bit 7 of the mode marks those that are done.
static void creaturesInOrder(Painter &p) {
    for (;;) {
        const u16 table = u16(at::LastInFront + p.creatures[0].facing * 4);
        const u8 none = p.b(table + 1);
        u8 furthest = p.b(table);
        const u16 coordinate = p.w(table + 2);
        u16 found = 0, who = at::Creatures;
        for (int i = 0; i < at::SolidCreatures; i++, who += at::CreatureSize) {
            const state::Creature &c = p.creatures[i];
            if (c.flags & 0x80 || c.mode & 0xA0) continue;
            const u8 there = reinterpret_cast<const u8 *>(&c)[coordinate];
            if (none ? there > furthest : there < furthest) continue;
            if (there == furthest && c.mode & 0x40) continue;          // lies below others on the same square
            furthest = there;
            found = who;
        }
        if (furthest == none) return;
        p.creatureAt(found).mode |= 0x80;
        if (!(p.creatureAt(found).kind & 0x80)) drawCreature(p, found);
    }
}

// ---- what can be seen: everything that hangs together with the hero's square, up to the walls around it.
// The original fills the field with a stack of its own and gives up when that comes too near to the end of its room;
// everything keeps its marks then and nothing is darkened.

namespace {
class Sight {
public:
    Sight(Painter &p, u16 stack) : p_(p), walls_(s16(u16(p.course.wallsEnd))), stack_(stack) {}

    bool look() {
        setRow(11 * RowBytes);
        u16 at = 11 * RowBytes + 32;
        for (int tries = 4;; at -= 2) {
            u16 cells = 1;
            if (open(at) && scan(at, cells)) break;
            if (!--tries) return true;
        }
        push(0, 0, 0);
        const u16 left = extend(from_);
        push(u16(found_ + left), left_, RowBytes);
        return fill(u16(found_ + left), left_, u16(-RowBytes));
    }

private:
    static constexpr u16 RowBytes = FieldSize * 2, FieldBytes = FieldCells * 2, StackEnd = 0x600;
    Painter &p_;
    const s16 walls_;
    u16 stack_;                                // where the original's stack pointer would be
    u16 rowStart_ = 0, rowEnd_ = 0;
    u16 from_ = 0, to_ = 0, found_ = 0, left_ = 0;   // the open cells found last: first one, end, number; where they begin after extend()
    struct Piece { u16 cells, at, down; };
    Piece pieces_[128];
    int count_ = 0;

    u16 &cell(u16 at) { return p_.own.cells[at / 2]; }
    bool open(u16 at) { return s16(u16(cell(at))) >= walls_; }     // marked cells are negative, so they do not count
    void mark(u16 at) { cell(at) = cell(at) | Seen; }
    void setRow(u16 start) { rowStart_ = start; rowEnd_ = u16(start + RowBytes); }
    void push(u16 cells, u16 at, u16 down) { pieces_[count_++] = {cells, at, down}; stack_ -= 6; }
    bool full() const { return stack_ < StackEnd; }

    // The first open cells among so many from here on; the wall at their end is seen, too.
    bool scan(u16 at, u16 &cells) {
        found_ = 0;
        while (!open(at)) {
            mark(at);
            if (!--cells) { to_ = at; return false; }
            at += 2;
        }
        from_ = at;
        do {
            found_++;
            mark(at);
            at += 2;
            if (at >= rowEnd_) { to_ = at; return true; }
        } while (open(at));
        mark(at);
        to_ = at;
        return true;
    }
    // More of them to the left.
    u16 extend(u16 at) {
        u16 more = 0;
        for (;;) {
            at -= 2;
            if (s16(at) < s16(rowStart_)) break;
            const bool free = open(at);
            mark(at);
            if (!free) break;
            more++;
        }
        left_ = u16(at + 2);
        return more;
    }

    bool fill(u16 cells, u16 at, u16 down) {
        for (;;) {
            at += down;
            bool further = false;
            if (!(at & 0x8000) && at < FieldBytes) {
                setRow(u16(at / RowBytes * RowBytes));
                const u16 before = cells;
                if (scan(at, cells)) {
                    u16 left = 0;
                    left_ = from_;
                    if (cells == before) left = extend(from_);
                    if (full()) return false;
                    push(u16(found_ + left), left_, down);
                    if (left >= 2) {           // further to the left than the row before: back that way
                        if (full()) return false;
                        push(u16(left - 1), left_, u16(-down));
                    }
                    for (;;) {
                        const u16 beyond = u16(found_ - cells + 1);
                        if (beyond < 3) break;
                        if (!(beyond & 0x8000)) {              // further to the right: back that way
                            cells++;
                            at = u16(from_ + cells * 2);
                            cells = u16(found_ - cells);
                            down = u16(-down);
                            further = true;
                            break;
                        }
                        cells = u16(cells - found_ - 1);       // more openings in the same row
                        const u16 next = u16(to_ + 2);
                        if (next >= rowEnd_ || !scan(next, cells)) break;
                        if (full()) return false;
                        push(found_, from_, down);
                    }
                }
            }
            if (further) continue;
            const Piece piece = pieces_[--count_];
            stack_ += 6;
            if (!piece.down) return true;
            cells = piece.cells;
            at = piece.at;
            down = piece.down;
        }
    }
};
}

static void darkenUnseen(Painter &p, u16 stack) {
    if (!Sight(p, stack).look()) return;
    for (int i = 0; i < FieldCells; i++) {
        u16 &cell = p.own.cells[i];
        cell = cell & Seen ? cell & ~Seen : DarkTile;
    }
}

// ---- the whole view

// Two fields of tiles: what stands on the squares, what rises above them.
static u16 lower[LandSize * LandSize], upper[LandSize * LandSize];

// Squares around the hero: 7 columns of 8; the upper halves belong to the square behind.
static void layLand(Painter &p, u8 y, u8 x, u16 alongColumn, u16 toNextColumn) {
    const u8 *const shapes = p.segment(p.w(at::ShapeSegment));
    auto put = [&](u16 *field, int column, int row, u16 picture) {
        for (int i = 0; i < 4; i++) memcpy(field + (column * 4 + i) * LandSize + row * 4, shapes + u16(picture + i * 16), 8);
    };
    for (int column = 0; column < 7; column++, x += low(toNextColumn), y += high(toNextColumn)) {
        u8 atY = y, atX = x;
        for (int row = 0; row < 8; row++, atX += low(alongColumn), atY += high(alongColumn)) {
            const u16 picture = p.groundPicture(atY, atX);
            if (row > 0) put(upper, column, row - 1, picture);
            if (row < 7) put(lower, column, row, u16(picture + 8));
        }
    }
}

void Painter::composeView() {
#ifdef B3_LAYERS
    layers::spriteCount = 0;
#endif
    u8 y = creatures[0].place.y, x = creatures[0].place.x;
    if (course.ghost) {                        // the earth quakes
        const u16 step = w(u16(at::GhostSteps + (course.ghost & 3) * 2));
        y += low(step);
        x += high(step);
    }
    // For each facing: first square (x, y), steps along a column and to the next one, where the view begins in the square, corner of the view.
    const u8 facing = creatures[0].facing;
    const u16 table = u16(at::ViewTables + (facing << 4));
    course.viewCorner = {u8(y + b(table + 9)), u8(x + b(table + 8))};
    layLand(*this, u8((y >> 2) + b(table + 1)), u8((x >> 2) + b(table)), w(table + 2), w(table + 4));

    auto within = [](u8 step, u8 begin) { const u8 v = u8((step & 3) + begin); return v & 0x80 ? u8(-v) : v; };
    u8 column = within(x, b(table + 6)), row = within(y, b(table + 7));
    if (facing & 1) std::swap(column, row);
    const u16 first = u16(column * LandSize + row), walls = course.wallsEnd;
    auto land = [&](const u16 *field, int i, int k) { return field[first + i * LandSize + k]; };
    auto cell = [&](int i, int k) -> u16 & { return own.cells[i * FieldSize + k]; };
    for (int i = 0; i < FieldSize; i++)
        for (int k = 0; k < FieldSize; k++) cell(i, k) = land(upper, i, k) < walls ? land(upper, i, k) : land(lower, i, k);
    darkenUnseen(*this, u16(stack - 2 - 2 - 16 - 10));

    for (const auto &l : items.field.ground) if (!(l.thing.item & 0x80)) thing(*this, u16(0x120 + s8(b(u16(at::Items + l.thing.item * 16 + 1)))), l.y, l.x);

    u16 record = at::Creatures;                // what lies flat on the ground
    for (int i = 0; i < at::SolidCreatures; i++, record += at::CreatureSize)
        if (!(creatureAt(record).flags & 0x80) && creatureAt(record).mode & 0x20) drawCreature(*this, record);
    creaturesInOrder(*this);
    for (int i = 0; i < at::SolidCreatures; i++) creatures[i].mode &= 0x7F;

    record = at::Effects;
    for (int i = 0; i < at::EffectCount; i++, record += at::CreatureSize) {
        if (creatureAt(record).flags & 0x80) continue;
        const u8 atY = creatureAt(record).place.y, atX = creatureAt(record).place.x;
        const u16 picture = pictureOf(*this, record);
        if (creatureAt(record).state & 0x0C) creatureFlickering(*this, record, picture, atY, atX);
        else {
#ifdef B3_LAYERS
            layers::add({record, picture, atY, atX, course.blend, !(creatureAt(record).flags & 4)});
#endif
            if (!outOfView(atY, atX)) sprite(record, picture, atY, atX);
        }
    }
    for (int i = 0; i < FieldSize; i++)        // walls and arches over everything
        for (int k = 0; k < FieldSize; k++) cell(i, k) = merge(cell(i, k), land(upper, i, k));
}

// A second layer of tiles that some maps lay over the view.
void Painter::overlay() {
    for (int i = 0; i < ViewSize; i++)
        for (int k = 0; k < ViewSize; k++) {
            const u16 tile = w(u16(at::Overlay + (i * ViewSize + k) * 2));
            u16 &cell = own.cells[(i + 1) * FieldSize + k + 1];
            if (low(tile) != 0xFF) cell = merge(cell, tile);
        }
}

// The new view goes to the page that is not seen; each page has its own list of what is on it.
void Painter::sendView() {
    s.hold();
    console.hurried = 1;
    flipDrawn();
    s.release();
    const int shown = Scratch::shown(console.pageDrawn);
    for (int i = 0; i < ViewSize; i++)
        for (int k = 0; k < ViewSize; k++) {
            u16 *const cell = own.cells + (i + 1) * FieldSize + k + 1;
            const u16 number = *cell;
            if (number >= 0x100 && number == cell[shown]) continue;   // new tiles look different each time
            cell[shown] = number;
            B3_WRITES_AS(Field);
            tile(number, u16(0x514 + i * 2 + k * 0x500));
        }
#ifdef B3_LAYERS
    if (layers::sent) layers::sent(console.pageDrawn);
#endif
}

// ---- the view as a whole

void Painter::darken(u16 colour) {
    pen(high(colour), low(colour));
    for (int i = 0; i < 320; i++) s.fill(Screen::Blue, u16(0x514 + i * Screen::Line), 0xFF, 40);
    penDone();
    own.forgetView();
}
void Painter::coverView(u16 number) {
    B3_WHOLE_MAP(false);
    const u8 *dots = tileDots(number);
    u8 line[40];
    for (const auto plane : Screen::Planes)
        for (int i = 0; i < 16; i++, dots += 2) {
            for (int k = 0; k < 40; k++) line[k] = dots[k & 1];
            for (int k = 0; k < ViewSize; k++) s.put(plane, u16(0x514 + (i + k * 16) * Screen::Line), line, sizeof line);
        }
    own.forgetView();
}

// Shows the fields for walking with the mouse.
void Painter::smallFrames() {
    console.pointerLeft = 1;
    pen(8);
    s.release();
    struct Side { u16 at; int lines; };
    for (const Side side : {Side{0x1BA5, 56}, {0x1BAB, 56}, {0x2D25, 32}, {0x2D2B, 32}, {0x3725, 160}, {0x372B, 160}, {0x3E9D, 136}, {0x3EB3, 136}})
        for (int i = 0; i < side.lines; i++) s.write(Screen::Blue, u16(side.at + i * Screen::Line), 0x80);
    struct Edge { u16 at; int bytes; };
    for (const Edge edge : {Edge{0x1BA5, 6}, {0x3865, 6}, {0x5025, 6}, {0x5F25, 6}, {0x3E9D, 8}, {0x5C9D, 8}, {0x3EAB, 8}, {0x5CAB, 8}, {0x49E5, 6}})
        s.fill(Screen::Blue, edge.at, 0xFF, edge.bytes);
    penDone();
    console.pointerLeft = 0;
}

// ---- tiles

// 0 full, 1 with holes, 80 empty.
void Painter::tileKinds(u16 first, u16 count) {
    for (; count; count--, first++) {
        const u8 *const dots = tileDots(first);
        u8 all = 0xFF, any = 0;
        for (int i = 0; i < 32; i++) {
            const u8 white = dots[i] & dots[i + 32] & dots[i + 64] & dots[i + 96];
            all &= white;
            any |= white;
        }
        if (first < Scratch::Tiles) own.tileKinds[first] = !any ? 0 : all == 0xFF ? 0x80 : 1;
    }
}
void Painter::renumber(u16 number, u16 from, u16 count, u16 by) {
    u8 *const p = segment(number);
    for (; count; count--, from += 2) Word(p + from) += by;
}

// Up to four pictures of the ground change their tiles from time to time: four states each.
void Painter::moveWater() {
    const u16 wait = u16(course.waterWait - 1);
    course.waterWait = wait;
    if (!(wait & 0x8000)) return;
    course.waterWait = floor.waterPace;
    const u16 phase = u16(course.waterPhase + 1) & 3;
    course.waterPhase = phase;
    for (int i = 0; i < 4; i++) {
        const u8 picture = course.waterTiles[i];
        if (picture != 0xFF) memcpy(segment(w(at::ShapeSegment)) + picture * 0x100, data_ + at::WaterPictures + i * 0x400 + phase * 0x100, 0x100);
    }
}

// ---- the small map: 17 x 17 squares around the hero, 8 x 8 dots each

namespace {
constexpr u8 Inner = 0x3C;                     // the four dots in the middle, on the four lines in the middle
template <class On> void eightLines(Painter &p, u16 place, On dots) { for (int i = 0; i < 8; i++) p.s.write(Screen::Blue, u16(place + i * Screen::Line), dots(i)); }

// One square: 0-7 one colour (0 not seen, 7 unknown), 8 floor, 9-F a mark of the player's, 10-13 the hero.
template <class Pages> void mapSquare(Painter &p, u8 what, u16 place, Pages onPages) {
    what &= 0x7F;
    auto full = [&] { eightLines(p, place, [](int) { return u8(0xFF); }); };
    auto inner = [&] { for (int i = 2; i < 6; i++) p.s.write(Screen::Blue, u16(place + i * Screen::Line), Inner); };
    p.s.hold();
    if (what >= 0x10) {
        p.s.pen(0);
        onPages(full);
        p.s.pen(0x0F);
        const u16 arrow = u16(at::MapFont + (what & 3) * 8);
        onPages([&] { eightLines(p, place, [&](int i) { return p.b(u16(arrow + i)); }); });
    } else if (what >= 8) {
        p.s.pen(what == 8 ? 8 : what & 7);
        onPages(full);
        p.s.pen(what == 8 ? 2 : 0);
        onPages(inner);
    } else {
        p.s.pen(what);
        onPages(full);
    }
    p.penDone();
}
}

void Painter::smallMap() {
    const u16 x = console.shownX, y = console.shownY;
    if (y <= 0xF0 || (x < 0x260 && x > 0x90)) console.pointerLeft = 1;
    hidePointer();
    auto corner = [](u8 place) { const int square = (place >> 2) - 8; return square < 0 ? 0 : square > 15 ? 15 : square; };
    const u16 first = u16(corner(creatures[0].target.x) * 32 + corner(creatures[0].target.y));
    course.mapCorner = first;
    const auto onOtherAndThis = [&](auto draw) {
        for (const u8 other : {u8(1), u8(0)}) {
            s.penMode(Screen::PenDots);
            s.drawPage(console.pageDrawn ^ other);
            draw();
        }
    };
    u8 *seen = own.smallMap;
    for (int i = 0; i < 17; i++)
        for (int k = 0; k < 17; k++, seen++) {
            const u8 what = this->seen(u16(first + i * 32 + k));
            if (what == *seen) continue;
            *seen = what;
            mapSquare(*this, what, u16(0x5001 + i + k * 0x280), onOtherAndThis);
        }
    showPointer();
    console.pointerLeft = 0;
}

// The hero stands on another square, or has turned.
void Painter::heroOnMap() {
    const u16 square = u16((creatures[0].place.x >> 2) * 32 + (creatures[0].place.y >> 2));
    const u8 facing = creatures[0].facing;
    const u16 before = course.mapRedraw;
    if (course.mapFacing == facing && before == square) return;
    course.mapFacing = facing;
    course.mapRedraw = square;
    if (before != Nothing) seen(before) = course.mapUnder;
    u8 &there = seen(square);
    const u8 under = there & 0x7F;
    there = u8(0x10 + facing);
    course.mapUnder = under == 8 ? 0x8A : under == 7 ? 0x80 : u8(under | 0x80);
    smallMap();
}
void Painter::heroOffMap() {
    const u16 before = course.mapRedraw;
    course.mapRedraw = Nothing;
    if (before == Nothing) return;
    seen(before) = course.mapUnder;
    smallMap();
}

// The whole map on its own screen.
void Painter::wholeMap() {
    for (int i = 0; i < 32; i++)
        for (int k = 0; k < 32; k++) {
            const u8 what = floor.seen[i * 32 + k];
            u8 &seen = own.wholeMap[i * 32 + k];
            if (what == seen) continue;
            seen = what;
            mapSquare(*this, what, u16(0x1698 + i + k * 0x280), [](auto draw) { draw(); });
        }
}

// ---- the row of 16 marks: a line above and below the chosen one

void Painter::marker() { if (course.markerMode == 1) markerNow(); }
void Painter::markerNow() {
    const u8 chosen = self.marker, before = course.markerShown;
    course.markerShown = chosen;
    if (before == chosen) return;
    auto lines = [&](u8 which, u8 colour) {
        pen(colour);
        s.write(Screen::Blue, u16(0x4A12 + which), 0xFE);
        s.write(Screen::Blue, u16(0x4A12 + which + 0x370), 0xFE);
    };
    for (int page = 0; page < 2; page++) {
        flipDrawn();
        if (before < 0x10) lines(before, 0);
        lines(chosen, 0x0F);
        s.penMode(Screen::PenDots);
    }
    penDone();
}
void Painter::bigMarker() {
    const u8 chosen = self.marker, before = course.markerShownBig;
    course.markerShownBig = chosen;
    if (before == chosen) return;
    auto lines = [&](u8 which, u8 colour) {
        pen(colour);
        for (const u16 line : {u16(0), u16(0x50), u16(0x500), u16(0x550)}) s.fill(Screen::Blue, u16(0x0EC8 + which * 2 + line), 0xFF, 2);
    };
    if (before < 0x10) lines(before, 0);
    lines(chosen, 0x0F);
    s.penMode(Screen::PenDots);
    penDone();
}

// The marks are kept below the visible part of each page and copied over the name of the place.
void Painter::showMarkers() {
    auto copy = [&](Screen::Plane plane) {
        u8 line[16];
        for (int i = 0; i < 12; i++) {
            s.get(plane, u16(0x7D01 + i * 16), line, 16);
            s.put(plane, u16(0x4A12 + i * Screen::Line), line, 16);
        }
    };
    flipDrawn();
    for (const auto plane : Screen::Planes) copy(plane);
    flipDrawn();
    for (const auto plane : Screen::Planes) copy(plane);
    markerNow();
}
void Painter::hideMarkers() {
    course.markerShown = 0xFF;
    onBothPages([&] { blockOfWords(0x4A12, 8, 12, 1, 0x0F); });
}
void Painter::keepMarkers() {
    for (const auto plane : Screen::Planes)
        for (int page = 0; page < 2; page++) {
            u8 line[16];
            flipDrawn();
            for (int i = 0; i < 16; i++) {
                s.get(plane, u16(0x4A12 + i * Screen::Line), line, 16);
                s.put(plane, u16(0x7D01 + i * 16), line, 16);
            }
        }
}
}
