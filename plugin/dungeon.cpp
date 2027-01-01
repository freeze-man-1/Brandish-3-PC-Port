// dungeon.cpp: makes the plan of a floor. Rooms are laid out first, mazes fill what is left, doors join everything, most dead ends are
// taken back. Then shortcuts are cut where the way around is long; those that lead back towards the start are barred doors, which a lever
// on their far side opens. Then come stairs, chests, a locked place with its wire, things and monsters. At the end the floor is walked through like a
// puzzle: if anything cannot be reached, the next try begins.
#include "dungeon.h"
#include "randomize.h"
#include "../repo/rules/ownfloor.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <numeric>
#include <tuple>
#include <utility>
#include <vector>

namespace engine::dungeon {
namespace {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using namespace randomize;

// of a floor in its file, see Floor in ../repo/machine/state.h
constexpr int Side = 32, Creatures = 29, CreatureSize = 46, Things = 0x872, OnGround = 32, AllThings = 48, ThingSize = 6, Notes = 0xB80, NotesSize = 128, Ground = 0x1002, Events = 0x1402, EventCount = 64,
    Name = 0x1502, NameSize = 16, Music = 0x1517;
constexpr u8 NoThing = 0x80, NoCreature = 0x80, Comes = 0x02;
constexpr int FirstOwnProgram = 20;                            // below are those that belong to a map's program
enum Field { Flags = 0, Home = 8, Target = 10, Facing = 12, Program = 13, Life = 16, LifeMost = 18, Strength = 24, Defence = 26, Level = 34, HomeAgain = 36, Leaves = 42, Number = 44 };
// Barred is only for the plan, in the floor it is a locked door.
// heights of squares; the two lowest bits of the byte say which way a thing looks
enum Height : u8 { Free = 0, StairsDown = 4, ChestLocked = 0x20, ChestShut = 0x21, DoorLocked = 0x24, DoorShut = 0x25, Barred = 0x26, Lever = 0x38, WallEnd = 0x3A, WallStraight, WallCorner, WallBranch, WallCross, Pillar, Solid = 0xFF };
constexpr u8 Wire = 0x6D, LifePotion = 0x58;
constexpr int Dx[] = {0, 1, 0, -1}, Dy[] = {-1, 0, 1, 0};      // north, east, south, west

struct Dice {                                                  // SplitMix64
    u64 state;
    int below(int n) {
        u64 z = state += 0x9E3779B97F4A7C15;
        z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9;
        z = (z ^ z >> 27) * 0x94D049BB133111EB;
        return int((z ^ z >> 31) % u64(n));
    }
    bool oneIn(int n) { return !below(n); }
    template <class T> void mix(std::vector<T> &v) { for (int i = int(v.size()) - 1; i > 0; i--) std::swap(v[std::size_t(i)], v[std::size_t(below(i + 1))]); }
};
struct Square {
    int x = 0, y = 0;
    Square to(int d, int n = 1) const { return {x + Dx[d] * n, y + Dy[d] * n}; }
    bool operator==(const Square &) const = default;
};
struct Room { int x, y, wide, high; bool has(Square s) const { return s.x >= x && s.y >= y && s.x < x + wide && s.y < y + high; } };

struct Plan {
    std::array<u8, Side * Side> height;
    std::array<u8, Side * Side> way{};
    u8 at(Square s) const { return s.x < 0 || s.y < 0 || s.x >= Side || s.y >= Side ? u8(Solid) : height[std::size_t(s.x * Side + s.y)]; }
    void set(Square s, u8 what, int looks = 0) { height[std::size_t(s.x * Side + s.y)] = what; way[std::size_t(s.x * Side + s.y)] = u8(looks); }
    bool open(Square s) const { const u8 h = at(s); return h == Free || h == DoorShut || h == DoorLocked || h == Barred; }
    int ways(Square s) const { int n = 0; for (int d = 0; d < 4; d++) n += open(s.to(d)); return n; }
};
// How many steps from there to each square, -1: no way.
std::vector<int> steps(const Plan &p, Square from, bool locked, bool barred = false) {
    std::vector<int> far(Side * Side, -1);
    std::array<Square, Side * Side> row;
    std::size_t end = 0;
    row[end++] = from;
    far[std::size_t(from.x * Side + from.y)] = 0;
    for (std::size_t i = 0; i < end; i++) {
        const int next = far[std::size_t(row[i].x * Side + row[i].y)] + 1;
        for (int d = 0; d < 4; d++) {
            const Square s = row[i].to(d);
            const u8 h = p.at(s);
            if (!(h == Free || h == DoorShut || (h == DoorLocked && locked) || (h == Barred && barred)) || far[std::size_t(s.x * Side + s.y)] >= 0) continue;
            far[std::size_t(s.x * Side + s.y)] = next;
            row[end++] = s;
        }
    }
    return far;
}
int of(const std::vector<int> &far, Square s) { return s.x < 0 || s.y < 0 || s.x >= Side || s.y >= Side ? -1 : far[std::size_t(s.x * Side + s.y)]; }

// Rooms and ways. Everything that can be walked on lies on odd squares, walls between them on even ones.
struct Maze {
    Plan plan;
    std::vector<Room> rooms;
    std::vector<int> part = std::vector<int>(Side * Side, -1);  // which room or maze a square belongs to
    int parts = 0;

    int &partOf(Square s) { return part[std::size_t(s.x * Side + s.y)]; }
    void dig(Square s, int which) { plan.set(s, Free); partOf(s) = which; }
    static bool inside(Square s) { return s.x > 0 && s.y > 0 && s.x < Side - 2 && s.y < Side - 2; }

    explicit Maze(Dice &dice) {
        constexpr int Tries = 90, MostRooms = 9, DeadEndsLeft = 7, WindingOneIn = 3;
        plan.height.fill(Solid);
        for (int i = 0; i < Tries && int(rooms.size()) < MostRooms; i++) {
            Room r{0, 0, 3 + 2 * dice.below(3), 3 + 2 * dice.below(3)};
            r.x = 1 + 2 * dice.below((Side - 2 - r.wide) / 2);
            r.y = 1 + 2 * dice.below((Side - 2 - r.high) / 2);
            if (std::any_of(rooms.begin(), rooms.end(), [&](const Room &o) { return r.x <= o.x + o.wide && o.x <= r.x + r.wide && r.y <= o.y + o.high && o.y <= r.y + r.high; })) continue;
            rooms.push_back(r);
            for (int x = 0; x < r.wide; x++) for (int y = 0; y < r.high; y++) dig({r.x + x, r.y + y}, parts);
            parts++;
        }
        for (int x = 1; x < Side - 2; x += 2) for (int y = 1; y < Side - 2; y += 2) {
            if (plan.at({x, y}) != Solid) continue;
            std::vector<Square> trail{{x, y}};
            dig(trail[0], parts);
            for (int last = -1; !trail.empty();) {
                std::vector<int> may;
                for (int d = 0; d < 4; d++) if (const Square s = trail.back().to(d, 2); inside(s) && plan.at(s) == Solid) may.push_back(d);
                if (may.empty()) { trail.pop_back(); last = -1; continue; }
                const bool straight = std::find(may.begin(), may.end(), last) != may.end() && !dice.oneIn(WindingOneIn);
                last = straight ? last : may[std::size_t(dice.below(int(may.size())))];
                dig(trail.back().to(last), parts);
                dig(trail.back().to(last, 2), parts);
                trail.push_back(trail.back().to(last, 2));
            }
            parts++;
        }
        join(dice);
        for (;;) {                                             // the ends of the ways go back step by step, until few are left
            std::vector<Square> ends;
            for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) if (const Square s{x, y}; plan.open(s) && plan.ways(s) <= 1) ends.push_back(s);
            if (int(ends.size()) <= DeadEndsLeft) break;
            dice.mix(ends);
            ends.resize(ends.size() - DeadEndsLeft);
            for (const Square s : ends) { plan.set(s, Solid); partOf(s) = -1; }
        }
    }
    void join(Dice &dice) {
        struct Gap { Square at; int one, other; bool across; };
        std::vector<Gap> gaps;
        for (int x = 1; x < Side - 2; x++) for (int y = 1; y < Side - 2; y++) {
            const Square s{x, y};
            if (plan.at(s) != Solid || (x & 1) == (y & 1)) continue;
            const bool across = !(x & 1);                      // he goes through it from west to east
            const int a = partOf(s.to(across ? 3 : 0)), b = partOf(s.to(across ? 1 : 2));
            if (a >= 0 && b >= 0 && a != b) gaps.push_back({s, a, b, across});
        }
        dice.mix(gaps);
        std::vector<int> group(static_cast<std::size_t>(parts));
        std::iota(group.begin(), group.end(), 0);
        const auto root = [&](int i) { while (group[std::size_t(i)] != i) i = group[std::size_t(i)]; return i; };
        for (const Gap &g : gaps) {
            const int a = root(g.one), b = root(g.other);
            if (a == b) continue;
            group[std::size_t(a)] = b;
            cut(g.at, g.across, g.one < int(rooms.size()) || g.other < int(rooms.size()), dice);
        }
    }
    void cut(Square s, bool across, bool room, Dice &dice) { plan.set(s, room && !dice.oneIn(4) ? u8(DoorShut) : u8(Free), across); }      // doors belong to rooms
    bool inRoom(Square s) const { return std::any_of(rooms.begin(), rooms.end(), [&](const Room &r) { return r.has(s); }); }

    // How long is the way from one side of this square to the other without it? -1: there is none.
    int around(Square s, bool across) {
        const u8 was = plan.at(s);
        plan.set(s, Solid, plan.way[std::size_t(s.x * Side + s.y)]);
        const int n = of(steps(plan, s.to(across ? 3 : 0), true, true), s.to(across ? 1 : 2));
        plan.set(s, was, plan.way[std::size_t(s.x * Side + s.y)]);
        return n;
    }
    static constexpr int LeastWayAround = 18;                  // for a barred door
    static int apartOf(const std::vector<int> &far, Square door) { const bool across = !(door.x & 1); return std::abs(of(far, door.to(across ? 3 : 0)) - of(far, door.to(across ? 1 : 2))); }
    struct Shortcut { Square door, lever; int looks; };
    std::vector<Shortcut> shortcuts;
    // Cuts through walls where the way around is longest, until none is long any more. The first ones, from far away back towards the start, are barred.
    void shorten(Dice &dice, Square begin, const Room *closed) {
        constexpr int LongWay = 26, LongWayBack = 30, MostBarred = 2, MostCuts = 7;
        constexpr std::size_t MostSpoils = 12;
        std::vector<Square> spoils;                            // cuts that would make a barred door needless
        for (int n = 0, barred = 0; n < MostCuts && spoils.size() < MostSpoils;) {
            const bool back = barred < MostBarred;
            const std::vector<int> far = steps(plan, begin, true, true);
            Square best;
            int most = 0;
            bool bestAcross = false;
            for (int x = 1; x < Side - 2; x++) for (int y = 1; y < Side - 2; y++) {
                const Square s{x, y};
                if (plan.at(s) != Solid || (x & 1) == (y & 1) || std::find(spoils.begin(), spoils.end(), s) != spoils.end()) continue;
                const bool across = !(x & 1);
                const Square a = s.to(across ? 3 : 0), b = s.to(across ? 1 : 2);
                if (!plan.open(a) || !plan.open(b) || (closed && (closed->has(a) || closed->has(b)))) continue;
                bool beside = false;                           // no two doors next to each other
                for (int i = -1; i < 2; i++) for (int k = -1; k < 2; k++) { const u8 h = plan.at({x + i, y + k}); beside |= h == DoorShut || h == DoorLocked || h == Barred; }
                if (beside) continue;
                const int apart = std::abs(of(far, a) - of(far, b));
                if (back && apart < LongWayBack) continue;
                const int long_ = back ? apart : of(steps(plan, a, true, true), b);
                if (long_ > most) { most = long_; best = s; bestAcross = across; }
            }
            if (back && !most) { barred = MostBarred; continue; }
            if (most < LongWay) break;
            if (back) { plan.set(best, Barred, bestAcross); shortcuts.push_back({best, {}, 0}); barred++; }
            else {
                cut(best, bestAcross, inRoom(best.to(bestAcross ? 3 : 0)) || inRoom(best.to(bestAcross ? 1 : 2)), dice);
                n++;
                const std::vector<int> now = steps(plan, begin, true);
                if (std::any_of(shortcuts.begin(), shortcuts.end(), [&](const Shortcut &c) { return apartOf(now, c.door) < LeastWayAround; })) { plan.set(best, Solid); spoils.push_back(best); }
            }
        }
    }
    // Short dead ends stay, for chests; longer ones are cut back, and those too many are filled.
    void endings(Dice &dice, int keep) {
        constexpr int Longest = 7;
        std::vector<Square> ends;
        for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) if (const Square s{x, y}; plan.open(s) && !inRoom(s) && plan.ways(s) <= 1) ends.push_back(s);
        dice.mix(ends);
        for (const Square end : ends) {
            std::vector<Square> way;
            for (Square s = end; plan.open(s) && !inRoom(s) && plan.ways(s) <= 1;) {
                way.push_back(s);
                int d = 0;
                while (d < 4 && !plan.open(s.to(d))) d++;
                const u8 was = plan.at(s);
                plan.set(s, Solid);
                if (was == Barred) std::erase_if(shortcuts, [&](const Shortcut &c) { return c.door == s; });
                if (d == 4) break;
                s = s.to(d);
            }
            if (!keep) continue;
            bool door = false;                                 // what is left must be a plain piece of way
            std::size_t n = std::min(way.size(), std::size_t(Longest));
            for (std::size_t i = way.size() - n; i < way.size(); i++) door |= i + 1 < way.size() && !(way[i].x & 1) && !(way[i].y & 1);
            while (n && !((way[way.size() - n].x & 1) && (way[way.size() - n].y & 1))) n--;
            if (n < 2 || door) continue;
            for (std::size_t i = way.size() - n; i < way.size(); i++) plan.set(way[i], Free);
            keep--;
        }
    }
    // The levers, each in a wall on the far side of its door and not many steps from it.
    void levers(Dice &dice, Square begin) {
        constexpr int Near = 5;
        for (std::size_t i = 0; i < shortcuts.size();) {
            Shortcut &c = shortcuts[i];
            const bool across = !(c.door.x & 1);
            const std::vector<int> far = steps(plan, begin, true);
            Square a = c.door.to(across ? 3 : 0), b = c.door.to(across ? 1 : 2);
            if (of(far, a) > of(far, b)) std::swap(a, b);
            const std::vector<int> beside = steps(plan, b, true);
            std::vector<std::pair<Square, int>> may;
            for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) for (int d = 0; d < 4; d++) {
                const Square s{x, y}, front = s.to(d);
                if (plan.at(s) != Solid || plan.at(front) != Free || of(beside, front) < 0 || of(beside, front) > Near || plan.ways(front) < 2) continue;
                if (plan.at(s.to((d + 1) & 3)) != Solid || plan.at(s.to((d + 3) & 3)) != Solid) continue;
                may.push_back({s, d});
            }
            if (may.empty() || of(far, a) < 0 || of(far, b) - of(far, a) < LeastWayAround) { plan.set(c.door, Solid); shortcuts.erase(shortcuts.begin() + std::ptrdiff_t(i)); continue; }
            std::tie(c.lever, c.looks) = may[std::size_t(dice.below(int(may.size())))];
            plan.set(c.lever, Lever, c.looks);
            i++;
        }
    }
    // Nobody needs a door, or a hole in a wall, that he can walk around in a few steps.
    void fillPointless(int least) {
        for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) {
            const Square s{x, y};
            if ((x & 1) == (y & 1) || inRoom(s) || !plan.open(s) || plan.at(s) == Barred) continue;
            const bool across = !(x & 1);
            if (!plan.open(s.to(across ? 3 : 0)) || !plan.open(s.to(across ? 1 : 2))) continue;
            if (const int n = around(s, across); n >= 0 && n < least) plan.set(s, Solid);
        }
    }
};

// A wall looks as the walls around it ask: an end, straight, a corner, a branch or a crossing. Doors and stairs belong to the wall.
u8 wallAt(const Plan &p, Square s) {
    const auto wall = [&](int d) { const u8 h = p.at(s.to(d)); return h == Solid || h == DoorShut || h == DoorLocked || h == Barred || h == Lever || h == StairsDown; };
    const bool n = wall(0), e = wall(1), o = wall(2), w = wall(3);
    const auto looks = [](u8 height, int way) { return u8(height << 2 | way); };
    switch (n + e + o + w) {
    case 0: return looks(Pillar, 0);
    case 1: return looks(WallEnd, w ? 0 : n ? 1 : e ? 2 : 3);
    case 2: return n && o ? looks(WallStraight, 1) : e && w ? looks(WallStraight, 0) : looks(WallCorner, n ? e ? 0 : 3 : e ? 1 : 2);
    case 3: return looks(WallBranch, !o ? 0 : !w ? 1 : !n ? 2 : 3);
    default: return looks(WallCross, 0);
    }
}

struct Loot { u8 thing[4]; Kind kind; };
std::vector<Loot> lootOf(const u8 *floors, int from, int to) {
    std::vector<Loot> all;
    for (int map = from; map <= to; map++) for (int i = 0; i < AllThings; i++) {
        const u8 *const t = floors + (map - 1) * FloorSize + Things + i * ThingSize;
        if (t[0] & NoThing) continue;
        if (const Kind k = kindOf(t[0]); k != Fixed || t[0] == Wire) all.push_back({{t[0], t[1], t[2], t[3]}, k});
    }
    return all;
}
void lay(u8 *at, const u8 *thing, Square s) { std::memcpy(at, thing, 4); at[4] = u8(s.y * 4); at[5] = u8(s.x * 4); }
void place(u8 *at, Square s) { at[0] = u8(s.y * 4); at[1] = u8(s.x * 4); }

bool make(const u8 *floors, int depth, u8 *floor, Dice &dice, Start &start) {
    const Slot &slot = Slots[depth];
    constexpr int ChestsInDeadEnds = 4, LeastAround = 16, ChestsInRooms = 3, MostMonsters = 15, Quiet = 8, MostOnGround = 5, PillarOneIn = 5;
    Maze maze(dice);
    Plan &p = maze.plan;
    if (maze.rooms.size() < 5) return false;
    std::vector<int> order(maze.rooms.size());
    std::iota(order.begin(), order.end(), 0);
    dice.mix(order);
    const Room &first = maze.rooms[std::size_t(order[0])];
    const Square begin{first.x + first.wide / 2, first.y + first.high / 2};
    // a room with one door only is a treasure room: locked, and a wire for it lies somewhere else
    const auto doorsOf = [&](const Room &r) {
        std::vector<Square> all;
        for (int x = r.x - 1; x <= r.x + r.wide; x++) for (int y = r.y - 1; y <= r.y + r.high; y++) if (const Square s{x, y}; !r.has(s) && p.open(s)) all.push_back(s);
        return all;
    };
    const Room *treasure = nullptr;
    for (const int i : order) if (const Room &r = maze.rooms[std::size_t(i)]; &r != &first && doorsOf(r).size() == 1 && (!treasure || r.wide * r.high < treasure->wide * treasure->high)) treasure = &r;
    maze.shorten(dice, begin, treasure);
    maze.fillPointless(LeastAround);
    maze.endings(dice, ChestsInDeadEnds);
    maze.levers(dice, begin);
    std::vector<int> far = steps(p, begin, true);

    // the way out: in a wall of the room that is furthest away
    const auto middle = [](const Room &r) { return Square{r.x + r.wide / 2, r.y + r.high / 2}; };
    const Room *last = &first;
    for (const Room &r : maze.rooms) if (&r != treasure && of(far, middle(r)) > of(far, middle(*last))) last = &r;
    std::vector<std::pair<Square, int>> gates;                 // and which way they open
    for (int x = 0; x < Side; x++) for (int y = 0; y < Side; y++) for (int d = 0; d < 4; d++) {
        const Square s{x, y};
        if (p.at(s) != Solid || !last->has(s.to(d)) || p.at(s.to((d + 1) & 3)) != Solid || p.at(s.to((d + 3) & 3)) != Solid || p.at(s.to((d + 2) & 3)) != Solid) continue;
        gates.push_back({s, d});
    }
    if (last == &first || gates.empty()) return false;
    const auto [gate, gateWay] = gates[std::size_t(dice.below(int(gates.size())))];

    if (treasure) {
        if (doorsOf(*treasure).size() != 1) return false;
        const Square door = doorsOf(*treasure)[0];
        p.set(door, DoorLocked, !(door.x & 1));
    }
    p.set(gate, StairsDown, gateWay);
    // pillars stand in the larger rooms, on even squares, so that there is a way around each
    for (const Room &r : maze.rooms) if (r.wide >= 5 && r.high >= 5 && dice.oneIn(2))
        for (int x = r.x + 1; x < r.x + r.wide - 1; x += 2) for (int y = r.y + 1; y < r.y + r.high - 1; y += 2) if (!dice.oneIn(PillarOneIn)) p.set({x, y}, Solid);

    // chests: in dead ends, and in corners of rooms
    std::vector<std::pair<Square, int>> chests;
    const auto putChest = [&](Square s, int looks, u8 kind) { p.set(s, kind, looks); chests.push_back({s, looks}); };
    std::vector<Square> ends;
    for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) if (const Square s{x, y}; p.at(s) == Free && !(s == begin) && p.ways(s) == 1) ends.push_back(s);
    dice.mix(ends);
    for (const Square s : ends) {
        if (int(chests.size()) == ChestsInDeadEnds) break;
        int looks = 0;
        while (!p.open(s.to(looks))) looks++;
        if (p.at(s.to(looks)) == Free) putChest(s, looks, chests.empty() && !treasure ? ChestLocked : ChestShut);
    }
    const auto cornerChest = [&](const Room &r) {
        std::vector<std::pair<Square, int>> may;
        for (const Square s : {Square{r.x, r.y}, {r.x + r.wide - 1, r.y}, {r.x, r.y + r.high - 1}, {r.x + r.wide - 1, r.y + r.high - 1}}) {
            bool door = p.at(s) != Free;
            for (int d = 0; d < 4; d++) door |= !r.has(s.to(d)) && p.at(s.to(d)) != Solid;       // not in front of a door
            for (int d = 0; d < 4 && !door; d++) if (r.has(s.to(d)) && p.at(s.to(d)) == Free) may.push_back({s, d});
        }
        if (may.empty()) return;
        const auto [s, looks] = may[std::size_t(dice.below(int(may.size())))];
        putChest(s, looks, ChestShut);
    };
    if (treasure) { cornerChest(*treasure); cornerChest(*treasure); }
    int inRooms = 0;
    for (const bool oneDoor : {true, false})                   // behind a single door there is always something
        for (const int i : order) if (const Room &r = maze.rooms[std::size_t(i)]; &r != &first && &r != treasure && &r != last && (doorsOf(r).size() == 1) == oneDoor && (oneDoor || inRooms < ChestsInRooms)) { cornerChest(r); inRooms++; }
    if (chests.size() > std::size_t(AllThings - OnGround)) return false;
    if (!treasure && (chests.empty() || p.at(chests[0].first) != ChestLocked)) return false;

    far = steps(p, begin, false);                              // from here on only what he reaches without the wire
    std::vector<Square> plain;
    for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) if (const Square s{x, y}; p.at(s) == Free && of(far, s) > 1 && !(s == gate.to(gateWay))) plain.push_back(s);
    dice.mix(plain);
    if (plain.size() < 60) return false;
    const auto take = [&](int least) {                         // a free square, so many steps away at least
        for (auto it = plain.begin(); it != plain.end(); ++it) if (of(far, *it) >= least) { const Square s = *it; plain.erase(it); return s; }
        return begin;
    };

    // ---- into the floor's file. Its pictures, music, rules for monsters and the texts behind it stay.
    std::memcpy(floor, floors + (slot.map - 1) * FloorSize, FloorSize);
    floor[Music] = slot.music;
    const std::vector<Loot> loot = lootOf(floors, slot.from, slot.to), early = lootOf(floors, Slots[0].from, Slots[0].to);
    const auto anyOf = [&](const std::vector<Loot> &all, auto fits) -> const u8 * {
        std::vector<const Loot *> may;
        for (const Loot &l : all) if (fits(l)) may.push_back(&l);
        return may.empty() ? nullptr : may[std::size_t(dice.below(int(may.size())))]->thing;
    };
    const auto any = [&](auto fits) { return anyOf(loot, fits); };
    for (int i = 0; i < AllThings; i++) { u8 *const t = floor + Things + i * ThingSize; std::memset(t, 0, ThingSize); t[0] = NoThing; }
    int lying = OnGround - 1;                                  // the newest is the last
    const auto onGround = [&](const u8 *thing, Square s) { if (thing && !(s == begin)) lay(floor + Things + lying-- * ThingSize, thing, s); };
    // two weapons to begin with on the first floor, and on each something to drink, near the entrance
    std::vector<Square> near;
    for (int x = first.x; x < first.x + first.wide; x++) for (int y = first.y; y < first.y + first.high; y++) if (const Square s{x, y}; p.at(s) == Free && !(s == begin)) near.push_back(s);
    dice.mix(near);
    if (near.size() < 3) return false;
    constexpr u8 Sword = 0x00, Claws = 0x0B;
    if (!depth) {
        onGround(any([](const Loot &l) { return l.thing[0] == Sword; }), near[0]);
        onGround(any([](const Loot &l) { return l.thing[0] == Claws; }), near[1]);
    }
    onGround(anyOf(early, [](const Loot &l) { return l.thing[0] == LifePotion; }), near[2]);
    const u8 *const wire = anyOf(early, [](const Loot &l) { return l.thing[0] == Wire; });
    if (!wire) return false;
    onGround(wire, take(12));
    for (int i = 0; i < MostOnGround; i++) onGround(any([](const Loot &l) { return l.kind == Potion; }), take(4));
    for (std::size_t i = 0; i < chests.size(); i++) {
        const Square s = chests[i].first;
        const bool good = (treasure && treasure->has(s)) || p.at(s) == ChestLocked;
        const u8 *const t = any([&](const Loot &l) { return good ? l.kind == Weapon || l.kind == Armour || l.kind == Shield || l.kind == Rare : l.kind != Fixed; });
        if (t) lay(floor + Things + (OnGround + int(i)) * ThingSize, t, s);
    }

    // monsters: those of the floor whose place it takes, each at a new one
    std::vector<const u8 *> who;
    const u8 *const before = floors + (slot.map - 1) * FloorSize;
    for (int i = 0; i < Creatures; i++) if (const u8 *m = before + i * CreatureSize; m[Flags] == Comes && m[Program] >= FirstOwnProgram && !m[Leaves] && !m[Leaves + 1]) who.push_back(m);
    if (who.empty()) return false;
    // its strongest monster gets the strength of this depth, the others in proportion
    const auto most = [&](int field) { int n = 1; for (const u8 *m : who) n = std::max(n, int(m[field])); return n; };
    const int life = most(Life), strength = most(Strength), defence = most(Defence), level = most(Level);
    const auto tame = [](u8 *m, int field, int had, int may, int least) { if (had > may) m[field] = u8(std::max(least, m[field] * may / had)); };
    for (int i = 0; i < Creatures; i++) {
        u8 *const m = floor + i * CreatureSize;
        const u8 number[2] = {m[Number], m[Number + 1]};       // each place among the creatures has its own
        if (i < MostMonsters) {
            const Square s = take(Quiet);
            std::memcpy(m, who[std::size_t(dice.below(int(who.size())))], CreatureSize);
            tame(m, Life, life, slot.life, 1);
            tame(m, LifeMost, life, slot.life, 1);
            tame(m, Strength, strength, slot.strength, 1);
            tame(m, Defence, defence, slot.defence, 0);
            tame(m, Level, level, slot.level, 1);
            place(m + Home, s);
            place(m + Target, s);
            place(m + HomeAgain, s);
            m[Facing] = u8(dice.below(4));
        } else { std::memset(m, 0, CreatureSize); m[Flags] = NoCreature; std::memset(m + Home, 0xFF, 4); std::memset(m + HomeAgain, 0xFF, 2); }
        m[Number] = number[0];
        m[Number + 1] = number[1];
    }

    for (int x = 0; x < Side; x++) for (int y = 0; y < Side; y++) {
        const Square s{x, y};
        floor[Ground + x * Side + y] = p.at(s) == Solid ? wallAt(p, s) : u8((p.at(s) == Barred ? u8(DoorLocked) : p.at(s)) << 2 | p.way[std::size_t(x * Side + y)]);
    }
    std::memset(floor + Notes, 0, NotesSize);
    std::memset(floor + Events, 0xFF, EventCount * 2);
    int looks = 0;
    for (int d = 1, most = 0; d < 4; d++) {                    // he looks to where there is most room
        int free = 0;
        while (p.at(begin.to(d, free + 1)) == Free) free++;
        if (free > most) { most = free; looks = d; }
    }
    place(floor + Events + 2 * rules::ownfloor::Exit, gate);
    place(floor + Events + 2 * rules::ownfloor::Entrance, begin);
    floor[Events + 2 * rules::ownfloor::Facing] = u8(looks);
    floor[Events + 2 * rules::ownfloor::Facing + 1] = 0;
    for (std::size_t i = 0; i < maze.shortcuts.size() && i < rules::ownfloor::MostShortcuts; i++) {
        place(floor + Events + 2 * (rules::ownfloor::FirstShortcut + 2 * i), maze.shortcuts[i].lever);
        place(floor + Events + 2 * (rules::ownfloor::FirstShortcut + 2 * i + 1), maze.shortcuts[i].door);
    }
    static constexpr char Title[NameSize + 1] = "   DUNGEON  1\0\0\0";
    std::memcpy(floor + Name, Title, NameSize);
    floor[Name + 12] = u8('1' + depth);
    start = {slot.map, u8(begin.x), u8(begin.y), u8(looks)};
    return true;
}
}

u32 mark(u32 seed) { return rules::ownfloor::Kind << 28 | seed; }
bool read(u32 m, u32 &seed) { seed = m & 0xFFFFF; return m >> 20 == rules::ownfloor::Kind << 8 && seed && seed <= MostSeed; }

// From the bytes of the finished floor alone, as the game will read them.
std::string checkStairs(const u8 *floors, const Start &start) {
    constexpr int All = int(std::size(Slots));
    const auto floorAt = [&](int depth) { return floors + (Slots[depth].map - 1) * FloorSize; };
    const auto entrance = [&](int depth) { return floorAt(depth) + Events + 2 * rules::ownfloor::Entrance; };
    if (start.map != Slots[0].map || entrance(0)[0] != start.y * 4 || entrance(0)[1] != start.x * 4) return "the hero begins elsewhere";
    for (int i = 0; i < All; i++) {
        const int to = (i + 1) % All;
        const u8 *const next = floorAt(i) + Events + 2 * rules::ownfloor::NextMap;
        if (next[0] != Slots[to].map || next[1] > 3 || std::memcmp(next + 2, entrance(to), 2) || next[4] != to + 1 || next[5]) return "stairs that lead to the wrong place";
    }
    return "";
}
std::string check(const u8 *floor, const Start &start) {
    Plan p;
    for (int i = 0; i < Side * Side; i++) { p.height[std::size_t(i)] = floor[Ground + i] >> 2; p.way[std::size_t(i)] = floor[Ground + i] & 3; }
    const auto squareAt = [](const u8 *at) { return Square{at[1] >> 2, at[0] >> 2}; };
    for (int i = 0; i < Side; i++) for (const Square s : {Square{i, 0}, {i, Side - 1}, {0, i}, {Side - 1, i}}) if (p.open(s)) return "open at the edge";
    for (int i = 0; i < rules::ownfloor::MostShortcuts; i++) {
        const u8 *const at = floor + Events + 2 * (rules::ownfloor::FirstShortcut + 2 * i);
        if (at[0] == 0xFF) continue;
        const Square lever = squareAt(at), door = squareAt(at + 2);
        if (p.at(lever) != Lever || p.at(door) != DoorLocked) return "a lever without its door";
        p.height[std::size_t(door.x * Side + door.y)] = Barred;
    }
    const Square begin{start.x, start.y}, out = squareAt(floor + Events + 2 * rules::ownfloor::Exit);
    if (p.at(begin) != Free) return "no room for the hero";
    const std::vector<int> far = steps(p, begin, false), all = steps(p, begin, true);          // none needs a shortcut
    if (p.at(out) != StairsDown || of(far, out.to(p.way[std::size_t(out.x * Side + out.y)])) < 0) return "no way out";
    for (int i = 0; i < rules::ownfloor::MostShortcuts; i++) if (const u8 *const at = floor + Events + 2 * (rules::ownfloor::FirstShortcut + 2 * i); at[0] != 0xFF) {
        const Square lever = squareAt(at);
        if (of(far, lever.to(p.way[std::size_t(lever.x * Side + lever.y)])) < 0) return "a lever cannot be reached";
    }
    for (int x = 1; x < Side - 1; x++) for (int y = 1; y < Side - 1; y++) if (const Square s{x, y}; p.at(s) == DoorShut) {
        const bool across = p.way[std::size_t(x * Side + y)];
        Plan without = p;
        without.set(s, Solid);
        constexpr int Pointless = 12;
        if (const int n = of(steps(without, s.to(across ? 3 : 0), true), s.to(across ? 1 : 2)); n >= 0 && n < Pointless) return "a pointless door";
    }
    bool wire = false, locked = false;
    for (int i = 0; i < AllThings; i++) {
        const u8 *const t = floor + Things + i * ThingSize;
        if (t[0] & NoThing) continue;
        const Square s = squareAt(t + 4);
        const bool chest = i >= OnGround;
        if (chest ? p.at(s) != ChestShut && p.at(s) != ChestLocked : p.at(s) != Free) return "a thing lies in the wrong place";
        if (of(all, chest ? s.to(p.way[std::size_t(s.x * Side + s.y)]) : s) < 0) return "a thing cannot be reached";
        wire |= !chest && t[0] == Wire && of(far, s) >= 0;
    }
    for (int i = 0; i < Side * Side; i++) {
        const u8 h = p.height[std::size_t(i)];
        locked |= h == DoorLocked || h == ChestLocked;
        if (h != Barred && p.open({i / Side, i % Side}) && all[std::size_t(i)] < 0) return "a part is shut off";
    }
    if (locked && !wire) return "no wire for what is locked";
    for (int i = 0; i < Creatures; i++) {
        const u8 *const m = floor + i * CreatureSize;
        if (m[Flags] & NoCreature) continue;
        const Square s = squareAt(m + Home);
        if (p.at(s) != Free || of(far, s) < 0) return "a monster stands in the wrong place";
        for (int o = 0; o < i; o++) if (!(floor[o * CreatureSize] & NoCreature) && squareAt(floor + o * CreatureSize + Home) == s) return "two monsters in one place";
    }
    return "";
}
bool build(u8 *floors, u32 seed, Start &start) {
    constexpr int Tries = 200, All = int(std::size(Slots));
    const std::vector<u8> story(floors, floors + Maps * FloorSize);               // things and monsters come from floors as they were
    std::vector<u8> made(static_cast<std::size_t>(All * FloorSize));
    std::array<Start, All> at{};
    for (int depth = 0; depth < All; depth++) {
        u8 *const floor = &made[std::size_t(depth * FloorSize)];
        bool good = false;
        for (int i = 0; i < Tries && !good; i++) {
            Dice dice{(seed + (u64(depth * Tries + i) << 32)) * u64(0xA24BAED4963EE407) + 1};
            good = make(story.data(), depth, floor, dice, at[std::size_t(depth)]) && check(floor, at[std::size_t(depth)]).empty();
        }
        if (!good) return false;
    }
    for (int depth = 0; depth < All; depth++) {
        u8 *const floor = &made[std::size_t(depth * FloorSize)], *const next = floor + Events + 2 * rules::ownfloor::NextMap;
        const int to = (depth + 1) % All;
        const Start &there = at[std::size_t(to)];
        next[0] = there.map;
        next[1] = there.facing;
        place(next + 2, {there.x, there.y});
        next[4] = u8(to + 1);
        next[5] = 0;
        std::memcpy(floors + (Slots[depth].map - 1) * FloorSize, floor, FloorSize);
    }
    start = at[0];
    return true;
}
}
