// What stands over the wide view while the player walks: life, magic, level and strengths, the small map, the things in use.
// Everything comes out of the game's memory, its letters and pictures too.
#include "../repo/rules/ownfloor.h"
#include "engine.h"
#include "hudparts.h"
#include "randomize.h"
#include "../repo/rules/team.h"
#include "../repo/draw/places.h"
#include "../repo/draw/layers.h"
#include "../repo/rules/maps.h"
#include "../repo/machine/state.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

extern "C" std::uint8_t mem[];

namespace engine {
namespace hudparts {
namespace at = draw::at;
using memory::CodeSegment, memory::DataSegment;
constexpr Colour Empty{52, 44, 44}, Rim{196, 184, 160};
struct Bar { Colour light, middle, dark; };
constexpr Bar Red{{255, 170, 120}, {216, 60, 40}, {130, 24, 20}}, Blue{{150, 200, 255}, {50, 100, 224}, {20, 40, 140}}, Orange{{255, 206, 110}, {240, 140, 30}, {170, 80, 10}},
    Healing{{255, 230, 150}, {226, 120, 60}, {150, 60, 30}};
constexpr int Squares = 17, Slots = 6, SlotWide = 40;

HudPart parts[HudParts] = {{10, 8, 196, 58, {}, 0}, {490, 8, 142, 152, {}, 0}, {390, 350, Slots * SlotWide, 42, {}, 0}, {256, 8, 128, 30, {}, 0}, {160, 308, 320, 36, {}, 0}, {0, 0, 8, 8, {}, 0}, {192, 72, 256, 256, {}, 0}};
HudPart *to;                                                   // the one under work
float light;                                                   // 0 to 1: the game's colours fade when it goes from map to map

u8 b(unsigned a) { return *state::now().find(mem + DataSegment * 16, u16(a)); }
u16 w(unsigned a) { return u16(b(a) | b(a + 1) << 8); }

void dot(int x, int y, Colour c) {
    if (x < 0 || y < 0 || x >= to->wide || y >= to->high) return;
    u8 *const d = &to->dots[std::size_t((y * to->wide + x) * 4)];
    for (int i = 0; i < 3; i++) d[i] = u8(float(c[std::size_t(i)]) * light);
    d[3] = 255;
}
Colour ofGame(int n) {                                         // these have faded already
    Colour c;
    for (int i = 0; i < 3; i++) c[std::size_t(i)] = light > 0 ? std::min(255, int(colours()[n * 3 + i] * 255 / light + .5f)) : 0;
    return c;
}
void box(int x, int y, int wide, int high, Colour c) { for (int k = 0; k < high; k++) for (int i = 0; i < wide; i++) dot(x + i, y + k, c); }

int letter(u8 c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= '!' && c < '0' ? c + 4 : 0x24; }
// The game's small letters have none of these.
const u8 *ownLetter(char c) {
    static constexpr u8 Loud[10] = {0, 0x18, 0x18, 0x18, 0x18, 0x18, 0, 0x18, 0x18, 0}, Asks[10] = {0, 0x3C, 0x66, 0x06, 0x0C, 0x18, 0, 0x18, 0x18, 0},
        Comma[10] = {0, 0, 0, 0, 0, 0, 0, 0x18, 0x18, 0x30}, High[10] = {0, 0x18, 0x18, 0x30, 0, 0, 0, 0, 0, 0}, Colon[10] = {0, 0, 0x18, 0x18, 0, 0, 0x18, 0x18, 0, 0};
    return c == '!' ? Loud : c == '?' ? Asks : c == ',' ? Comma : c == '\'' ? High : c == ':' ? Colon : nullptr;
}
void text(int x, int y, const std::string &s, Colour c) {      // with a dark edge all around: it has to be read on sand and ice, too
    for (const bool edge : {true, false})
        for (std::size_t i = 0; i < s.size(); i++)
            for (int k = 0; k < 10; k++) {
                const u8 *const own = ownLetter(s[i]);
                const u8 dots = own ? own[k] : b(unsigned(at::SmallFont + letter(u8(s[i])) * 20 + k));
                for (int n = 0; n < 8; n++) {
                    if (!(dots >> (7 - n) & 1)) continue;
                    const int px = x + int(i) * 8 + n, py = y + k;
                    if (edge) box(px - 1, py - 1, 3, 3, Black); else dot(px, py, c);
                }
            }
}
void textTo(int right, int y, const std::string &s, Colour c) { text(right - int(s.size()) * 8, y, s, c); }
void bar(int x, int y, int wide, int high, int part, int whole, const Bar &c) {
    box(x - 1, y - 1, wide + 2, high + 2, Black);
    box(x, y, wide, high, Empty);
    if (part <= 0 || whole <= 0) return;
    const int n = std::clamp(part * wide / whole, 1, wide);
    box(x, y, n, high, c.middle);
    box(x, y, n, 1, c.light);
    if (high > 3) box(x, y + high - 1, n, 1, c.dark);
}

void strengths() {
    const bool healing = w(at::Owed), stronger = b(at::PowerTime);
    auto two = [](int y, const char *name, int now, int most, const Bar &c) {
        text(2, y, name, Gold);
        textTo(192, y, std::to_string(now) + "/" + std::to_string(most), White);
        bar(3, y + 12, 188, 5, now, most, c);
    };
    two(2, "LIFE", w(at::Life), w(at::MostLife), healing ? Healing : Red);
    two(21, "MAGIC", w(at::Magic), w(at::MostMagic), Blue);
    const u8 *const sizes = mem + CodeSegment * 16 + 0xD70E;   // so many hundredths to the next point, for each of the three
    const struct { const char *name; unsigned from; int whole; } four[] = {{"LV", at::Level, 99}, {"STR", at::Strength, sizes[0] - 1}, {"INT", at::Intellect, sizes[1] - 1}, {"MGR", at::Resist, sizes[2] - 1}};
    int x = 2;
    for (const auto &f : four) {
        const std::string value = std::to_string(b(f.from));
        const int letters = int(std::strlen(f.name)) * 8, wide = letters + 2 + std::max(16, int(value.size()) * 8);
        text(x, 41, f.name, Gold);
        textTo(x + wide, 41, value, f.from == at::Strength && stronger ? Warning : White);
        bar(x + 1, 53, wide - 2, 3, b(f.from + 1), f.whole, Orange);
        x += wide + 8;
    }
}

// Doors and chests that the hero has found locked. The game does not keep that, so it stands in a file beside the settings:
// hero, map, square and the game's own clock at that time. A saved game from before that, or a new one, does not know of it.
struct Lock { int hero, map, cell; std::uint32_t since; };
constexpr int DoorLocked = 0x24, ChestLocked = 0x20;
constexpr std::size_t MostLocks = 4096;
std::vector<Lock> locks;
std::string locksFile;

std::uint32_t played() { return state::now().course.playTime; }
int lockAt(int cell) { const int what = state::now().floor.ground[cell & 0x3FF] >> 2; return what == DoorLocked || what == ChestLocked ? what : 0; }
bool remember(const Lock &l) {                                 // true: this is new
    for (Lock &o : locks)
        if (o.hero == l.hero && o.map == l.map && o.cell == l.cell) {
            if (o.since <= l.since) return false;
            o.since = l.since;
            return true;
        }
    if (locks.size() >= MostLocks) return false;
    locks.push_back(l);
    return true;
}
void note(int cell) {
    const Lock l{heroKey(), b(at::MapNumber), cell, played()};
    if (!remember(l)) return;
    if (std::FILE *const f = std::fopen(locksFile.c_str(), "a")) {
        std::fprintf(f, "%d %d %d %u\n", l.hero, l.map, l.cell, unsigned(l.since));
        std::fclose(f);
    }
}
// Strange walls and floors, and the stones that are switches: nobody sees more in them before he has looked at them.
enum Heights { WayThrough = 7, WayStaysOpen = 8, OddWall = 9, OddFloor = 10, SwitchA = 0x2C, SwitchB = 0x2D, OddStone = 0x34, DoorShut = 0x25, WeakWall = 0x36, SwitchC = 0x38, SwitchD = 0x39 };
int oddAt(int cell) {
    const int what = state::now().floor.ground[cell & 0x3FF] >> 2, map = b(at::MapNumber);
    return what == OddWall || what == OddFloor || (what == OddStone && map >= 49 && map <= 51) ? what : 0;
}
void lookedAt() { if (const int cell = w(at::AheadCell); cell < 1024 && oddAt(cell)) note(cell); }
void foundLocked() { if (const int cell = w(at::AheadCell); cell < 1024 && lockAt(cell)) note(cell); }
bool noted(int cell) {
    const int who = heroKey();
    for (const Lock &l : locks) if (l.hero == who && l.map == b(at::MapNumber) && l.cell == cell && l.since <= played()) return true;
    return false;
}
template <class Do> void eachLock(Do act) {                      // on this map, still locked
    const int who = heroKey();
    for (const Lock &l : locks) if (l.hero == who && l.map == b(at::MapNumber) && l.since <= played()) if (const int what = lockAt(l.cell)) act(l.cell, what);
}
std::vector<Found> finds() {
    std::vector<Found> all;
    const bool things = setting("finds") == 1, doors = setting("newdoors") == 1;
    if (!things && !doors) return all;
    const int map = b(at::MapNumber);
    const bool woods = map >= 20 && map <= 22;                 // ways through the thicket in place of doors
    const u8 *const ground = state::now().floor.ground;
    // the square beside it: 0 north, 1 east, 2 south, 3 west; -1 outside
    auto beside = [](int cell, int way) {
        const int x = (cell >> 5) + (way == 1) - (way == 3), y = (cell & 31) + (way == 2) - (way == 0);
        return x < 0 || y < 0 || x > 31 || y > 31 ? -1 : x * 32 + y;
    };
    auto known = [&](int cell) { return cell >= 0 && seenAt(unsigned(cell)) != Unseen; };
    auto stoodAt = [&](int cell) { return known(cell) && ground[cell] >> 2 < state::now().course.walkHeight; };                 // he may have stood there and seen it from the front
    for (int cell = 0; cell < 1024; cell++) {
        const int what = ground[cell] >> 2, turn = ground[cell] & 3;
        if (what < WayThrough || !known(cell)) continue;
        const int front = beside(cell, turn), back = beside(cell, turn ^ 2);
        if (things) {
            if (what == WeakWall && (stoodAt(front) || stoodAt(back))) all.push_back({cell, Find::Crack});
            else if ((((what == SwitchC || what == SwitchD) && map != 23) || ((what == SwitchA && map >= 9 && map <= 11) || (what == SwitchB && map == 11))) && stoodAt(front)) all.push_back({cell, Find::Switch});
            else if (oddAt(cell) && noted(cell)) all.push_back({cell, what == OddWall ? Find::StrangeWall : what == OddFloor ? Find::StrangeFloor : Find::Switch});
        }
        if (doors && (what == WayThrough || what == WayStaysOpen || what == DoorShut || what == DoorLocked) && !(what == DoorLocked && noted(cell))
            && ((stoodAt(front) && back >= 0 && !known(back)) || (stoodAt(back) && front >= 0 && !known(front)))) all.push_back({cell, woods ? Find::Way : Find::Door});
    }
    return all;
}
const char *nameOf(Find f) {
    static constexpr const char *Names[] = {"CRACKED WALL", "SWITCH", "STRANGE WALL", "STRANGE FLOOR", "DOOR, NOT ENTERED", "WAY, NOT TAKEN"};
    return Names[int(f)];
}
void findSign(int x, int y, Find f) {
    static constexpr const char *Dots[][8] = {
        {"ssssk.ss", "sssk.sss", "ssk..sss", "sssk.kss", "ss.kk.ks", "s.k.sk.s", ".kssss.k", "ssssssss"},
        {"........", ".rr.....", ".rrw....", "...ww...", "....ww..", "..gggggg", "..gooog.", "........"},
        {"........", "..wwww..", ".ww..ww.", "....ww..", "...ww...", "........", "...ww...", "........"},
        {"........", "..rrrr..", ".rr..rr.", "....rr..", "...rr...", "........", "...rr...", "........"},
        {".oooooo.", ".ouuuuo.", ".ouuuuo.", ".ouuuuo.", ".ouuugo.", ".ouuuuo.", ".ouuuuo.", ".ouuuuo."},
        {"..nnnn..", ".nnnnnn.", "nn....nn", "nn....nn", "nn....nn", "nn....nn", "nn....nn", "nn....nn"}};
    box(x, y, 8, 8, Black);
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (const char s = Dots[int(f)][r][c]; s != '.' && s != 'k')
        dot(x + c, y + r, s == 'w' ? White : s == 'g' ? Gold : s == 'o' ? Orange.middle : s == 'r' ? Red.light : s == 'u' ? Colour{140, 84, 44} : s == 'n' ? Colour{90, 210, 100} : Colour{176, 170, 176});
}
// The name of what is before the hero or else beside him, at most a square away.
const char *nameHere(const std::vector<Found> &all) {
    constexpr int StepX[] = {0, 1, 0, -1}, StepY[] = {-1, 0, 1, 0};
    const int looks = view().facing & 3;
    const float x = float(view().x) / 4 + float(StepX[looks]) * .5f, y = float(view().y) / 4 + float(StepY[looks]) * .5f;
    const char *best = nullptr;
    float most = 1.3f * 1.3f;
    auto offer = [&](int cell, const char *name) {
        const float dx = float(cell >> 5) - x, dy = float(cell & 31) - y, far = dx * dx + dy * dy;
        if (far < most) { most = far; best = name; }
    };
    for (const Found &f : all) offer(f.cell, nameOf(f.what));
    if (setting("newdoors") == 1) eachLock([&](int cell, int what) { offer(cell, what == DoorLocked ? "LOCKED DOOR" : "LOCKED CHEST"); });
    return best;
}
void lockSign(int x, int y, bool door) {
    static constexpr const char *Door[] = {"..wwww..", ".ww..ww.", ".w....w.", ".w....w.", "gggggggg", "ggg..ggg", "ggg..ggg", "oooooooo"},
        *Chest[] = {".oooooo.", "oggggggo", "oooooooo", "........", "ggg..ggg", "ggg..ggg", "gggggggg", "oooooooo"};
    box(x, y, 8, 8, Black);
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (const char s = (door ? Door : Chest)[r][c]; s != '.') dot(x + c, y + r, s == 'w' ? White : s == 'g' ? Gold : Orange.middle);
}

unsigned heroCell() {                                          // where he is on the map of 32 x 32, or none
    const unsigned n = w(at::MapRedraw);
    return n < 1024 ? n : 1024;
}
int seenAt(unsigned cell) { return (cell == heroCell() ? b(at::MapUnder) : state::now().floor.seen[cell & 0x3FF]) & 0x7F; }
// Shops, healers and the like. The map's program knows the squares that answer when the hero looks at them; what they answer with
// is known by name. A place gets its sign when the hero has seen its square; the two that are hidden, when he has been inside.
constexpr Sign signs[] = {{"", {}},
    {"SHOP", {"..ooo....", "...o.....", "..ggg....", ".ggggg...", "gggoggg..", "ggooogg..", "gggoggg..", "ggggggg..", ".ggggg..."}},
    {"WEAPONS", {".......ww", "......wsw", ".....wsw.", "....wsw..", "g..wsw...", ".gwsw....", "..gw.....", ".o.g.....", "o...g...."}},
    {"MAGIC SHOP", {"....g....", "....g....", "...ggg...", ".ggwwwgg.", "gggwwwggg", ".ggwwwgg.", "...ggg...", "....g....", "....g...."}},
    {"TOOLS", {"...ooo...", "...www...", "....w....", "...w.w...", "..w...w..", ".wbbbbbw.", ".wbbbbbw.", ".wbbbbbw.", "..wwwww.."}},
    {"HEALER", {"...www...", "...wrw...", "...wrw...", "wwwwrwwww", "wrrrrrrrw", "wwwwrwwww", "...wrw...", "...wrw...", "...www..."}},
    {"INN", {".........", "o........", "o........", "oww......", "owwbbbbb.", "obbbbbbbo", "ooooooooo", "o.......o", "o.......o"}},
    {"SPRING", {"....b....", "....b....", "...bbb...", "..bbbbb..", ".bbwbbbb.", ".bwbbbbb.", ".bwbbbbb.", "..bbbbb..", "...bbb..."}},
    {"CARDS", {".wwwwwww.", ".wwwrwww.", ".wwrrrww.", ".wrrrrrw.", ".wrrrrrw.", ".wwrrrww.", ".wwwrwww.", ".wwwwwww.", "........."}},
    {"SLOTS", {"ggggggggg", "gwwwwwwwg", "gwrrrrrwg", "gwwwwrwwg", "gwwwrwwwg", "gwwrwwwwg", "gwwrwwwwg", "gwwwwwwwg", "ggggggggg"}},
    {"PRIZES", {"rr.....rr", ".rr...rr.", "..rr.rr..", "...ggg...", "..ggwgg..", ".ggwwggg.", "..gggwg..", "...ggg...", "........."}},
    {"ARENA", {"w.......w", "ww.....ww", ".ww...ww.", "..ww.ww..", "...www...", "..ww.ww..", "gww...wwg", ".g.....g.", "o.g...g.o"}},
    {"COIN GAME", {"...ggg...", ".ggooogg.", ".googgog.", "goggggggg", "gogggggog", "goggggggg", ".googgog.", ".ggooogg.", "...ggg..."}},
    {"FERRY", {"....w....", "....ww...", "....www..", "....wwww.", "....w....", "ooooooooo", ".ooooooo.", "..ooooo..", "b.b.b.b.b"}}};
struct Answer { const char *puzzle; Kind what; };
constexpr Answer answers[] = {{"weaponShop", Kind::Weapons}, {"magicShop", Kind::Magic}, {"toolShop", Kind::Tools}, {"shopInTown", Kind::Weapons}, {"shopWithMusic", Kind::Magic}, {"shopWithStore", Kind::Tools},
    {"wanderingTrader", Kind::Shop}, {"traderOnTheWay", Kind::Shop}, {"creatureTrades", Kind::Shop}, {"shopOfTwoTexts", Kind::Shop}, {"shopThatLooksAtItself", Kind::Shop}, {"lastShop", Kind::Shop},
    {"shopBehindTheWall", Kind::Shop}, {"shopBehindTheDoor", Kind::Shop}, {"healer", Kind::Healer}, {"inn", Kind::Inn}, {"spring", Kind::Spring}, {"cardTable", Kind::Cards}, {"otherCardTable", Kind::Cards},
    {"threeReels", Kind::Reels}, {"prizesForMedals", Kind::Prizes}, {"entersArena", Kind::Arena}, {"guessing", Kind::Coins}, {"passage", Kind::Ferry}, {"ferry", Kind::Ferry}};
std::vector<Place> places;

u8 code(unsigned a) { return mem[CodeSegment * 16 + (a & 0xFFFF)]; }
u16 codeWord(unsigned a) { return u16(code(a) | code(a + 1) << 8); }
void lookForPlaces() {
    constexpr unsigned CreatureSize = at::CreatureSize;
    constexpr u8 Gone = 0x80;
    places.clear();
    if (setting("places") != 1) return;
    if (rules::ownfloor::marked(state::now().story.unknown64)) return;      // no shops of the floor whose number it has
    const u8 map = b(at::MapNumber);
    for (const rules::TouchList &list : rules::touchListsOf(map))
        for (const rules::TouchedSquare &t : list.squares) {
            if (t.what != rules::MapTouch::Own || !t.puzzle || t.who & 0x68) continue;
            const std::string_view name = rules::nameOf(*t.puzzle);
            const Answer *const a = std::find_if(std::begin(answers), std::end(answers), [&](const Answer &one) { return name == one.puzzle; });
            if (a == std::end(answers)) continue;
            const auto numbers = rules::numbersAt(t.at[0], t.at[1]);
            auto number = [&](int i) { return codeWord(numbers[std::size_t(i)]); };
            u16 square = rules::squareOf(mem + CodeSegment * 16, t);
            if (t.who & 4) {                                   // where somebody stands, four steps to a square
                if (square < at::Creatures || square >= at::Creatures + 32 * CreatureSize || b(at::Creatures + (square - at::Creatures) / CreatureSize * CreatureSize) & Gone) continue;
                square = w(square) >> 2 & 0x3F3F;
            }
            const int x = square >> 8, y = square & 0xFF, cell = x * 32 + y;
            if (x > 31 || y > 31) continue;
            // nobody there who would answer
            if (name == "passage" && (!(b(number(0)) & code(numbers[1])) || b(number(2)))) continue;
            if ((name == "guessing" || name == "ferry") && b(number(0)) & Gone) continue;
            if (const u8 own = name == "shopBehindTheWall" ? 0x0C : name == "shopBehindTheDoor" ? 0x13 : 0) {
                if (state::now().shop.number == own && !noted(cell)) note(cell);
                if (!noted(cell)) continue;
            } else if (seenAt(unsigned(cell)) == Unseen) continue;
            bool together = false;
            for (Place &p : places) {
                if (p.what != a->what || std::fabs(p.x - float(x)) > 3 || std::fabs(p.y - float(y)) > 3) continue;
                p.x = (p.x * float(p.squares) + float(x)) / float(p.squares + 1);
                p.y = (p.y * float(p.squares) + float(y)) / float(p.squares + 1);
                p.squares++;
                together = true;
                break;
            }
            if (!together) places.push_back({float(x), float(y), a->what, 1});
        }
}
template <class Do> void eachPlace(Do act) { for (const Place &p : places) act(p); }
Kind nearest() {                                               // to the hero, a few squares at most
    float most = 4.5f * 4.5f;
    Kind what = Kind::None;
    for (const Place &p : places) {
        const float dx = p.x - float(view().x) / 4, dy = p.y - float(view().y) / 4, far = dx * dx + dy * dy;
        if (far < most) { most = far; what = p.what; }
    }
    return what;
}
void drawSign(int x, int y, const Sign &sign) {
    auto each = [&](auto act) { for (int r = 0; r < 9; r++) for (int c = 0; c < 9; c++) if (const char s = sign.dots[r][c]; s != '.') act(x + c - 4, y + r - 4, s); };
    each([](int px, int py, char) { box(px - 1, py - 1, 3, 3, Black); });
    each([](int px, int py, char s) { dot(px, py, s == 'w' ? White : s == 'g' ? Gold : s == 'o' ? Orange.middle : s == 'r' ? Red.middle : s == 'b' ? Colour{90, 160, 255} : s == 'n' ? Colour{90, 210, 100} : Colour{150, 160, 180}); });
}
const Sign &signOf(Kind k) { return signs[int(k)]; }
void placeSign(int x, int y, Kind what) { drawSign(x, y, signOf(what)); }
std::vector<std::pair<int, bool>> locked() {
    std::vector<std::pair<int, bool>> all;
    eachLock([&](int cell, int what) { all.push_back({cell, what == DoorLocked}); });
    return all;
}

void ownMarks(const mapbook::At &at, int turned) { mapbook::drawMarks(at, 8, turned, setting("trail") == 2, setting("ownpaths") == 1, setting("ownmarks") == 1); }

// The hero stands in the middle of the round map. Its ring is a compass.
enum Compass { Square, NorthUp, Turns };
constexpr int Across = 148, Middle = Across / 2, Inside = 61, Outside = 72;       // the ring, in dots
float quarters;                                                // where he looks: 0 north, 1 east; in between while he turns
Compass compass() { return Compass(std::clamp(setting("compass"), 0, 2)); }
void shade(int x, int y, Colour c, int cover) { dot(x, y, c); to->dots[std::size_t((y * to->wide + x) * 4 + 3)] = u8(cover); }
struct Turn {
    float c, s;
    explicit Turn(float q) : c(std::cos(q * 1.5707963f)), s(std::sin(q * 1.5707963f)) { if (q == std::floor(q)) { c = std::round(c); s = std::round(s); } }
};
std::string floorName() {
    std::string name;
    for (const char c : state::now().floor.name) { if (u8(c) < 0x20) break; name += c; }
    return name;
}
// While he turns the ring and the map in it are drawn anew for every picture, so what is always the same is worked out once.
std::uint32_t dyed(Colour c, int cover = 255) {                // as dot() and shade() leave it
    std::uint32_t v = std::uint32_t(cover) << 24;
    for (int i = 0; i < 3; i++) v |= std::uint32_t(u8(float(c[std::size_t(i)]) * light)) << (8 * i);
    return v;
}
void put(std::size_t place, std::uint32_t v) { std::memcpy(&to->dots[place * 4], &v, 4); }
void ring(const Turn &t) {
    constexpr Colour Stone{128, 114, 112}, Lit{212, 200, 192}, Dim{70, 60, 62}, Groove{96, 84, 84};
    enum { InBlack, InLit, InDim, InGroove, InStone };
    struct Part { u16 place; u8 ink; };
    static const std::vector<Part> parts_ = [] {
        std::vector<Part> all;
        for (int y = 0; y < Across; y++)
            for (int x = 0; x < Across; x++) {
                const float dx = float(x - Middle) + .5f, dy = float(y - Middle) + .5f, far = std::sqrt(dx * dx + dy * dy);
                if (far < Inside || far >= Outside) continue;
                const bool toLight = dx + dy < 0;              // the light comes from the upper left, as on the game's own panel
                const float in = far - Inside, out = Outside - far;
                all.push_back({u16(y * Across + x), u8(out < 1 || in < 1 ? InBlack : out < 2 ? toLight ? InLit : InDim : in < 2 ? toLight ? InDim : InLit : (out < 3 || in < 3) ? InGroove : InStone)});
            }
        return all;
    }();
    const std::uint32_t inks[] = {dyed(Black), dyed(Lit), dyed(Dim), dyed(Groove), dyed(Stone)};
    for (const Part &p : parts_) put(p.place, inks[p.ink]);    // the picture is as wide as the ring
    const float on = float(Inside + Outside) / 2;
    for (int i = 0; i < 8; i++) {                              // a small stud between the letters
        if (i % 2 == 0) continue;
        const Turn at_(float(i) / 2);
        const float mx = at_.s * on, my = -at_.c * on;
        const int x = Middle + int(std::floor(mx * t.c + my * t.s)), y = Middle + int(std::floor(-mx * t.s + my * t.c));
        box(x - 1, y - 1, 4, 4, Black);
        box(x, y, 2, 2, Gold);
    }
    for (int i = 0; i < 4; i++) {
        const Turn at_{float(i)};
        const float mx = at_.s * on, my = -at_.c * on;
        const int x = Middle + int(std::lround(mx * t.c + my * t.s)), y = Middle + int(std::lround(-mx * t.s + my * t.c));
        text(x - 4, y - 5, std::string(1, "NESW"[i]), i == 0 ? Gold : White);
    }
}
void roundMap() {
    const Turn t(compass() == Turns ? quarters : 0);
    const float heroX = float(view().x * 2 + 4), heroY = float(view().y * 2 + 4);          // in dots of the map, eight to a square
    std::uint32_t inks[16];
    for (int i = 0; i < 16; i++) inks[i] = dyed(ofGame(i));
    struct Cell { std::uint32_t edge, heart; } cells[1025];
    const std::uint32_t nothing = dyed(Black, 120);            // the dungeon shows a little
    cells[1024] = {nothing, nothing};
    for (unsigned i = 0; i < 1024; i++) {
        const int what = seenAt(i);
        cells[i] = what == Unseen ? cells[1024] : what < 8 ? Cell{inks[what], inks[what]} : Cell{inks[what == 8 ? 8 : what & 7], inks[what == 8 ? 2 : 0]};
    }
    static const auto half = [] {                              // how far the map reaches to both sides in each line
        std::array<int, Inside * 2> a{};
        for (int y = 0; y < Inside * 2; y++) for (int x = 0; x < Inside; x++) if (const float dx = float(x) + .5f, dy = float(y - Inside) + .5f; dx * dx + dy * dy < float(Inside * Inside)) a[std::size_t(y)] = x + 1;
        return a;
    }();
    float alongX[Inside * 2], alongY[Inside * 2];
    for (int x = 0; x < Inside * 2; x++) { const float dx = float(x - Inside) + .5f; alongX[x] = heroX + dx * t.c; alongY[x] = heroY + dx * t.s; }
    auto down = [](float v) { const int n = int(v); return n - (v < float(n)); };      // floor
    for (int y = 0; y < Inside * 2; y++) {
        const float dy = float(y - Inside) + .5f, backX = dy * t.s, backY = dy * t.c;
        for (int x = Inside - half[std::size_t(y)]; x < Inside + half[std::size_t(y)]; x++) {
            const int mx = down(alongX[x] - backX), my = down(alongY[x] + backY);
            const Cell &c = cells[(mx | my) & ~255 ? 1024 : (mx >> 3) * 32 + (my >> 3)];
            put(std::size_t((Middle - Inside + y) * Across + Middle - Inside + x), ((mx & 7) - 2) >> 2 || ((my & 7) - 2) >> 2 ? c.edge : c.heart);
        }
    }
    const std::vector<Found> found = finds();
    for (const Found &f : found) {
        const float mx = float((f.cell >> 5) * 8 + 4) - heroX, my = float((f.cell & 31) * 8 + 4) - heroY, sx = mx * t.c + my * t.s, sy = -mx * t.s + my * t.c;
        if (sx * sx + sy * sy < float((Inside - 5) * (Inside - 5))) findSign(Middle + int(std::lround(sx)) - 4, Middle + int(std::lround(sy)) - 4, f.what);
    }
    ownMarks([&](float x, float y, int &px, int &py) {
        const float mx = x * 8 - heroX, my = y * 8 - heroY, sx = mx * t.c + my * t.s, sy = -mx * t.s + my * t.c;
        px = Middle + int(std::lround(sx));
        py = Middle + int(std::lround(sy));
        return sx * sx + sy * sy < float((Inside - 3) * (Inside - 3));
    }, compass() == Turns ? int(std::lround(quarters)) : 0);
    eachLock([&](int cell, int what) {
        const float mx = float((cell >> 5) * 8 + 4) - heroX, my = float((cell & 31) * 8 + 4) - heroY;
        const float sx = mx * t.c + my * t.s, sy = -mx * t.s + my * t.c;
        if (sx * sx + sy * sy < float((Inside - 5) * (Inside - 5))) lockSign(Middle + int(std::lround(sx)) - 4, Middle + int(std::lround(sy)) - 4, what == DoorLocked);
    });
    eachPlace([&](const Place &p) {
        const float mx = p.x * 8 + 4 - heroX, my = p.y * 8 + 4 - heroY, sx = mx * t.c + my * t.s, sy = -mx * t.s + my * t.c;
        if (sx * sx + sy * sy < float((Inside - 6) * (Inside - 6))) placeSign(Middle + int(std::lround(sx)), Middle + int(std::lround(sy)), p.what);
    });
    ring(t);
    if (compass() == NorthUp) {                                // a point on the ring's inner edge shows where he looks
        const Turn q(quarters);
        for (int y = Middle - Inside; y < Middle + Inside; y++)
            for (int x = Middle - Inside; x < Middle + Inside; x++) {
                const float dx = float(x - Middle) + .5f, dy = float(y - Middle) + .5f, ahead = dx * q.s - dy * q.c - float(Inside - 9), across = std::fabs(dx * q.c + dy * q.s);
                if (ahead >= 0 && ahead < 10 && across < (10 - ahead) * .62f) dot(x, y, ahead < 1 || across > (10 - ahead) * .62f - 1.3f ? Black : Gold);
            }
    }
    std::string name = floorName(), where;
    name.erase(0, name.find_first_not_of(' '));
    name.erase(name.find_last_not_of(' ') + 1);
    if (const unsigned n = heroCell(); n < 1024) {
        char s[16];
        std::snprintf(s, sizeof s, "X%02u Y%02u %c", n >> 5, n & 31, "NESW"[view().facing & 3]);
        where = s;
    }
    auto centred = [](int y, const std::string &a, const std::string &c) {
        const int x = Middle - int(a.size() + c.size()) * 4;
        text(x, y, a, Gold);
        text(x + int(a.size()) * 8, y, c, White);
    };
    const bool one = name.size() + 1 + where.size() <= 18;
    if (one) centred(Across + 2, name.empty() || where.empty() ? name : name + " ", where);
    else { centred(Across + 2, name, ""); centred(Across + 14, "", where); }
    int line = one ? Across + 14 : Across + 26;
    if (const Kind near = nearest(); near != Kind::None) { centred(line, "", signs[int(near)].name); line += 12; }
    else if (const char *const name_ = nameHere(found)) { centred(line, "", name_); line += 12; }
    if (setting("ownmarks") != 1) return;
    std::string written = mapbook::noteAt(heroCell());
    for (int i = 0; i < 2 && !written.empty(); i++, line += 12) {          // two lines, broken between words
        std::size_t n = written.size();
        if (n > 18) { n = written.rfind(' ', 18); if (n == std::string::npos || !n) n = 18; }
        centred(line, written.substr(0, n), "");
        written.erase(0, written[n] == ' ' ? n + 1 : n);
    }
}

void squareMap() {
    const unsigned first = w(at::MapCorner) & 0x3FF;
    for (int i = 0; i < Squares; i++)
        for (int k = 0; k < Squares; k++) {
            const int what = state::now().floor.seen[(first + unsigned(i * 32 + k)) & 0x3FF] & 0x7F, x = 3 + i * 8, y = 2 + k * 8;
            if (what == Unseen) continue;                      // nothing is there: the dungeon shows
            if (what >= 0x10) box(x, y, 8, 8, ofGame(0));     // the hero: arrow()
            else if (what >= 8) {
                box(x, y, 8, 8, ofGame(what == 8 ? 8 : what & 7));
                box(x + 2, y + 2, 4, 4, ofGame(what == 8 ? 2 : 0));
            } else box(x, y, 8, 8, ofGame(what));
        }
    for (const Found &f : finds()) {
        const unsigned x = (unsigned(f.cell >> 5) - (first >> 5)) & 31, y = (unsigned(f.cell & 31) - (first & 31)) & 31;
        if (x < Squares && y < Squares) findSign(3 + int(x) * 8, 2 + int(y) * 8, f.what);
    }
    ownMarks([&](float x, float y, int &px, int &py) {
        const float across = std::fmod(x - float(first >> 5) + 32, 32.f), down = std::fmod(y - float(first & 31) + 32, 32.f);
        px = 3 + int(across * 8);
        py = 2 + int(down * 8);
        return across < Squares && down < Squares;
    }, 0);
    eachLock([&](int cell, int what) {
        const unsigned x = (unsigned(cell >> 5) - (first >> 5)) & 31, y = (unsigned(cell & 31) - (first & 31)) & 31;
        if (x < Squares && y < Squares) lockSign(3 + int(x) * 8, 2 + int(y) * 8, what == DoorLocked);
    });
    eachPlace([&](const Place &p) {
        const float x = float(int(std::floor(p.x) - float(first >> 5)) & 31) + p.x - std::floor(p.x), y = float(int(std::floor(p.y) - float(first & 31)) & 31) + p.y - std::floor(p.y);
        if (x < Squares && y < Squares) placeSign(7 + int(x * 8), 6 + int(y * 8), p.what);
    });
    textTo(139, 141, floorName(), Gold);
}
void map() { compass() == Square ? squareMap() : roundMap(); }

// The hero on the map: it blinks, so it is a picture of its own.
unsigned heroSquare() {                                        // counted from the map's corner, or none
    const unsigned first = w(at::MapCorner) & 0x3FF, at_ = w(at::MapRedraw);
    const unsigned x = (at_ >> 5) - (first >> 5), y = (at_ & 31) - (first & 31);
    return at_ < 1024 && x < Squares && y < Squares ? x * 32 + y : 1024;
}
void heroSign(int x, int y, int facing) { for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (b(unsigned(at::MapFont + (facing & 3) * 8 + r)) >> (7 - c) & 1) dot(x + c, y + r, ofGame(15)); }
void arrow() {
    const Compass c_ = compass();
    const unsigned s = c_ == Square ? heroSquare() : heroCell();
    if (s >= 1024) return;
    const int facing = c_ == Turns ? 0 : b(at::MapFacing) & 3;
    to->x = parts[1].x + (c_ == Square ? 3 + int(s >> 5) * 8 : Middle - 4);
    to->y = parts[1].y + (c_ == Square ? 2 + int(s & 31) * 8 : Middle - 4);
    if (c_ != Square) box(0, 0, 8, 8, Black);
    heroSign(0, 0, facing);
}

// A picture of 32 x 32. What is white around it is not part of it; white inside is.
void thing(int number, int x, int y) {
    const u8 *const shapes = mem + w(at::ShapeSegment) * 16 + 0x400C + ((unsigned(number) + 0x120) << 5 & 0xFFFF), *const tiles = mem + w(at::TileSegment) * 16;
    if (shapes + 12 > mem + 0xA0000) return;
    u8 dots[34][34];
    std::memset(dots, 15, sizeof dots);
    for (int t = 0; t < 4; t++) {
        static constexpr int Place[] = {0, 8, 2, 10};
        const u8 *const from = tiles + (shapes[Place[t]] | shapes[Place[t] + 1] << 8) * 128;
        if (from + 128 > mem + 0xA0000) return;
        for (int r = 0; r < 16; r++)
            for (int c = 0; c < 16; c++) {
                int n = 0;
                for (int p = 0; p < 4; p++) n |= (from[p * 32 + r * 2 + c / 8] >> (7 - c % 8) & 1) << p;
                dots[1 + t / 2 * 16 + r][1 + t % 2 * 16 + c] = u8(n);
            }
    }
    constexpr u8 Outside = 16;
    std::vector<int> next = {0};
    dots[0][0] = Outside;
    while (!next.empty()) {
        const int c = next.back(), cx = c % 34, cy = c / 34;
        next.pop_back();
        for (const auto &[dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const int nx = cx + dx, ny = cy + dy;
            if (nx < 0 || ny < 0 || nx > 33 || ny > 33 || dots[ny][nx] != 15) continue;
            dots[ny][nx] = Outside;
            next.push_back(ny * 34 + nx);
        }
    }
    auto all = [&](auto draw) { for (int r = 0; r < 34; r++) for (int c = 0; c < 34; c++) if (dots[r][c] != Outside) draw(x + c - 1, y + r - 1, dots[r][c]); };
    all([](int px, int py, int) { box(px - 2, py - 2, 5, 5, Black); });            // a light line around it: much of it is dark blue
    all([](int px, int py, int) { box(px - 1, py, 3, 1, Rim); box(px, py - 1, 1, 3, Rim); });
    all([](int px, int py, int n) { dot(px, py, ofGame(n == 15 ? 7 : n)); });          // the paper below shows through
}
void things() {
    for (int i = 0; i < Slots; i++) {
        const unsigned slot = unsigned(at::LeftHand + i * 4);
        if (w(slot) == 0xFFFF) continue;
        const unsigned kind = unsigned(at::Items + (b(slot) & 0x7F) * 16);
        const int uses = b(slot + 1), most = b(kind + 2), x = i * SlotWide, grade = b(slot + 2) & 15;
        thing(b(kind + 1), x + 4, 4);
        if (b(kind + 3) > 8 && grade) text(x + 2, 1, "+" + std::to_string(grade), White);
        if (uses != 0x7F && most < 0xFE) textTo(x + 39, 31, std::to_string(uses), uses < most && (uses <= 3 || uses * 5 <= most) ? Warning : White);
    }
}
// What the game has written into its panel: every dot that is not of the ground there, with a dark edge.
template <class Is> void copy(int fromX, int fromY, int wide, int high, int x, int y, Is isText) {
    const u8 *const all = windows().data();
    for (const bool edge : {true, false})
        for (int k = 0; k < high; k++)
            for (int i = 0; i < wide; i++) {
                const u8 *const d = all + ((fromY + k) * Width + fromX + i) * 4;
                if (!isText(d)) continue;
                if (edge) box(x + i - 1, y + k - 1, 3, 3, Black);
                else if (x + i >= 0 && x + i < to->wide && y + k < to->high) std::copy(d, d + 4, &to->dots[std::size_t(((y + k) * to->wide + x + i) * 4)]);
            }
}
void target() {                                                // who was hit last, and its life
    if (!state::now().panel.targetFrames || state::now().panel.target == 0xFFFF) return;
    const Colour white = ofGame(7);
    copy(NameX, NameY, NameWide, 16, 8, 2, [&](const u8 *d) { for (int i = 0; i < 3; i++) if (std::abs(d[i] - int(float(white[std::size_t(i)]) * light)) > 2) return false; return true; });
    box(7, 20, NameWide + 2, 7, Black);
    copy(NameX, LifeY, NameWide, LifeHigh, 8, 21, [](const u8 *) { return true; });
}
void messages() { copy(TalkX, TalkY, TalkWide, TalkHigh, 8, 2, [](const u8 *d) { return d[0] || d[1] || d[2]; }); }
}
using namespace hudparts;

std::uint32_t gameMark() { const auto &m = state::now().story.unknown64; return m[0] | m[1] << 8 | m[2] << 16 | std::uint32_t(m[3]) << 24; }
int heroKey() { return rules::team::whose(*place(memory::HeroProgram)) | (gameMark() ? int(gameMark() * 2654435761u >> 14) << 4 : 0); }

// Of a randomized game: the prices and kinds of things are in the game's own table.
static int stocked(int shop, u8 *goods, int count) {
    randomize::Choice c;
    if (!randomize::read(gameMark(), c) || !c.shops) return count;
    randomize::Worth items[256]{};
    constexpr int Size = 16, Kind = 3, Price = 8, Known = 0x80;
    for (int i = 0; i < Known; i++) { const u8 *const t = place(memory::Items) + i * Size; items[i] = {t[Kind], std::uint32_t(t[Price] | t[Price + 1] << 8 | t[Price + 2] << 16)}; }
    return randomize::stock(reinterpret_cast<randomize::Good *>(goods), count, state::now().hero.map, shop, c, items);
}

void startLocks(const std::string &file) {
    locksFile = file;
    locks.clear();
    if (std::FILE *const f = std::fopen(file.c_str(), "r")) {
        int hero, map, cell;
        unsigned since;
        for (std::size_t n = 0; n < MostLocks * 4 && std::fscanf(f, "%d %d %d %u", &hero, &map, &cell, &since) == 4; n++)
            if (hero >= 0 && hero < MostHeroKeys && map >= 0 && map < 256 && cell >= 0 && cell < 1024) remember({hero, map, cell, since});
        std::fclose(f);
    }
    layers::locked = foundLocked;
    layers::looked = lookedAt;
    layers::covered = hiddenPanel;
    layers::stocked = stocked;
}
void hudTurn(float q) { quarters = q - 4 * std::floor(q / 4); }
const HudPart &hud(int part) { return parts[std::clamp(part, 0, HudParts - 1)]; }
bool lookAtWholeMap() {
    static std::vector<u8> seen;
    static constexpr std::uint16_t Curtain = 100;             // letters over the view while the screen opens and closes
    if (!layers::wholeMap || b3m_screen().textAt(Curtain)) return false;
    light = *std::max_element(colours() + 21, colours() + 24);
    lookForPlaces();
    int x, y;
    gamePointer(x, y);
    const Place *under = nullptr;
    for (const Place &p : places) if (std::fabs(p.x * 8 + 4 - float(x - parts[6].x)) < 7 && std::fabs(p.y * 8 + 4 - float(y - parts[6].y)) < 7) under = &p;
    const std::vector<Found> found = finds();
    const Found *here = nullptr;
    if (!under) for (const Found &f : found) if (f.cell == ((x - parts[6].x) >> 3) * 32 + ((y - parts[6].y) >> 3) && x >= parts[6].x && y >= parts[6].y && y < parts[6].y + 256) here = &f;
    std::vector<u8> now(1, under ? u8(under - places.data() + 1) : u8(0));
    now.insert(now.end(), reinterpret_cast<const u8 *>(&light), reinterpret_cast<const u8 *>(&light + 1));
    eachPlace([&](const Place &p) { now.insert(now.end(), {u8(p.what), u8(p.x * 4), u8(p.y * 4)}); });
    eachLock([&](int cell, int what) { now.insert(now.end(), {u8(cell >> 8), u8(cell), u8(what)}); });
    now.push_back(0xFF);
    for (const Found &f : found) now.insert(now.end(), {u8(f.cell >> 8), u8(f.cell), u8(f.what)});
    now.push_back(here ? u8(here - found.data() + 1) : u8(0));
    now.insert(now.end(), {u8(setting("trail")), u8(setting("ownpaths")), u8(setting("ownmarks"))});
    now.insert(now.end(), reinterpret_cast<const u8 *>(&mapbook::version), reinterpret_cast<const u8 *>(&mapbook::version + 1));
    if (now == seen) return true;
    seen.swap(now);
    to = &parts[6];
    to->dots.assign(std::size_t(to->wide * to->high * 4), 0);
    for (const Found &f : found) findSign((f.cell >> 5) * 8, (f.cell & 31) * 8, f.what);
    ownMarks([](float x, float y, int &px, int &py) { px = int(x * 8); py = int(y * 8); return true; }, 0);
    eachLock([&](int cell, int what) { lockSign((cell >> 5) * 8, (cell & 31) * 8, what == DoorLocked); });
    eachPlace([&](const Place &p) { placeSign(int(p.x * 8) + 4, int(p.y * 8) + 4, p.what); });
    if (under || here) {
        const std::string name = under ? signs[int(under->what)].name : nameOf(here->what);
        const float atX = under ? under->x : float(here->cell >> 5), atY = under ? under->y : float(here->cell & 31);
        const int wide = int(name.size()) * 8, left_ = std::clamp(int(atX * 8) + 4 - wide / 2, 2, 254 - wide), top = int(atY * 8) - 14;
        text(left_, top < 1 ? top + 26 : top, name, White);
    }
    to->version++;
    return true;
}
void lookAtHud() {
    static std::vector<u8> seen[HudParts], now;
    static unsigned windowsSeen = ~0u;
    light = *std::max_element(colours() + 21, colours() + 24);  // 7 is white; 15 blinks
    lookForPlaces();
    const bool written = windowsSeen != windowsVersion;
    windowsSeen = windowsVersion;
    const u8 kind = u8(compass());
    if (kind == Square) { parts[1].x = 490; parts[1].y = 8; parts[1].wide = 142; parts[1].high = 152; }
    else { parts[1].x = 486; parts[1].y = 6; parts[1].wide = Across; parts[1].high = Across + 62; }
    for (int i = 0; i < 6; i++) {
        now.clear();                                           // all that it is made of
        auto take = [&](unsigned from, unsigned bytes) { for (unsigned k = 0; k < bytes; k++) now.push_back(b(from + k)); };
        auto inks = [&](int first, int last) { const auto *const d = reinterpret_cast<const u8 *>(colours()); now.insert(now.end(), d + first * 12, d + (last + 1) * 12); };
        auto window = [&](int x, int y, int wide, int high) { for (int k = 0; k < high; k++) { const u8 *const d = windows().data() + ((y + k) * Width + x) * 4; now.insert(now.end(), d, d + wide * 4); } };
        switch (i) {
        case 0: inks(7, 7); take(at::Life, 8); take(at::Strength, at::Level + 2 - at::Strength); take(at::Owed, 2); now.push_back(b(at::PowerTime) != 0); break;
        case 1: inks(0, 14); take(at::MapCorner, 2); now.insert(now.end(), std::begin(state::now().floor.seen), std::end(state::now().floor.seen)); for (const char c : state::now().floor.name) now.push_back(u8(c)); eachLock([&](int cell, int what) { now.insert(now.end(), {u8(cell >> 8), u8(cell), u8(what)}); });
            now.push_back(0xFF);
            for (const Found &f : finds()) now.insert(now.end(), {u8(f.cell >> 8), u8(f.cell), u8(f.what)});
            now.push_back(kind);
            eachPlace([&](const Place &p) { now.insert(now.end(), {u8(p.what), u8(p.x * 4), u8(p.y * 4)}); });
            now.insert(now.end(), {u8(nearest()), u8(setting("trail")), u8(setting("ownpaths")), u8(setting("ownmarks"))});
            now.insert(now.end(), reinterpret_cast<const u8 *>(&mapbook::version), reinterpret_cast<const u8 *>(&mapbook::version + 1));
            if (kind) {
                now.insert(now.end(), {u8(view().x), u8(view().y), u8(view().facing)});
                take(at::MapRedraw, 3);
                now.insert(now.end(), reinterpret_cast<const u8 *>(&quarters), reinterpret_cast<const u8 *>(&quarters + 1));
            }
            break;
        case 2: inks(0, 14); take(at::LeftHand, Slots * 4); take(at::ShapeSegment, 2); take(at::TileSegment, 2); break;
        case 3: {
            const bool there = state::now().panel.targetFrames && state::now().panel.target != 0xFFFF;
            if (there && !written && !seen[i].empty() && seen[i][0]) continue;
            now.push_back(there);
            if (there) window(NameX, NameY, NameWide, LifeY + LifeHigh - NameY);
            break;
        }
        case 4: if (!written) continue; window(TalkX, TalkY, TalkWide, TalkHigh); break;
        case 5: inks(15, 15); take(at::MapCorner, 2); take(at::MapRedraw, 2); take(at::MapFacing, 1); now.push_back(kind); break;
        }
        if (now == seen[i]) continue;
        seen[i].swap(now);
        to = &parts[i];
        to->dots.assign(std::size_t(to->wide * to->high * 4), 0);
        constexpr void (*Draw[])() = {strengths, map, things, target, messages, arrow};
        Draw[i]();
        to->version++;
    }
}
}
