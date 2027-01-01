// The programs of the maps. Each of the 59 maps has one: it says what happens on its special squares. Most of these events
// are of a few kinds that all maps share, and those are here. Where an event stands and what it leads to stays in the
// program itself, the way a list would: maps_index.inc only knows at which places the numbers are to be read.
#include "puzzles.h"

namespace rules {
namespace {
// A plate that can be used only once.
bool stepOnSwitch(Game &g, u16 cell) {
    if (heightOf(g, cell) != Free1) return false;
    setGround(g, cell, Pressed << 2);
    return true;
}
// Something that flies out of the wall; the map itself moves it from then on.
void fromTheWall(Game &g, u16 place_, u8 facing, u16 power) {
    Creature &e = newEffect(g, g.boltTemplate);
    e.place = e.target = place(place_);
    e.facing = facing;
    e.program = 11;
    e.picture = 0;
    e.setPower(power);
    if (power == 20) e.kind = 0x34;
    advance(g, e, 0);
    advance(g, e, 0);
    power == 20 ? playSound(g, 0x17, 6) : playSound(g, 11, 2);
}
}

// Up or down the stairs: four pictures, then the next map.
void climbStairs(Game &g, u8 map, u8 facing, u16 place) {
    Creature &h = g.hero;
    g.stairsFacing = facing;
    g.stairsMap = map;
    g.stairsPlace = place;
    for (u8 picture : {0x26, 0x27, 0x3F, 0x3F}) {
        g.worldPause = 6;
        if (picture != 0x27) playSound(g, 0x2B, 4);
        h.picture = picture;
        g.out->drawFrame();
        g.out->waitFrame();
    }
    h.picture = 0x3F;
    g.heroStep = HeroClimbs;
    h.action = ((h.action + ((facing - h.facing) << 6)) & 0xC0) | Stepping << 3;
    h.facing = facing;
    g.heroMoved = 0;
    g.out->changeMap(map | facing << 8, place);
}

// Is the hero on one of the squares of the map's list? The number of the first one, or -1.
int eventHere(const Game &g, u16 count) {
    const Creature &h = g.hero;
    if (h.place.x & 3 || h.place.y & 3) return -1;
    for (int i = 0; i < count; i++) if (g.eventSquares[i] == word(h.place)) return i;
    return -1;
}

// What a special floor does to somebody who steps on it (heights 10 to 15): most let him fall to the map below.
bool mapFloor(const Game &g, const MapRoutine &m, u8 height, Trap &t) {
    auto number = [&](int i) { return u16(g.code[m.at[i]] | g.code[m.at[i] + 1] << 8); };
    constexpr u8 Deep = 14, Stairwell = 15;
    if (height < 10 || height > 15) return false;
    if (height == Stairwell && m.what == MapEvent::FloorBelow) t = {0, u16(g.code[m.at[2]] | g.hero.facing << 8), word(g.hero.place)};
    else if (height == Stairwell && m.what == MapEvent::FloorAbove) t = {0, u16(g.code[m.at[3]] | g.code[m.at[4]] << 8), number(2)};
    else t = {0, Down, number(height == Deep ? 1 : 0)};
    return true;
}

#include "maps_index.inc"
const char *nameOf(const Puzzle &p) { return p.name; }
std::span<const u16> numbersAt(u16 first, u16 count) { return {Numbers + first, count}; }
std::span<const u16> numbersOf(const MapRoutine &m) { return numbersAt(m.at[0], m.at[1]); }

void mapEvent(Game &g, const MapRoutine &m, MapCall &call) {
    const u16 index = call.index;
    const Place here = call.here;
    if (m.what == MapEvent::Puzzle) {
        Event e(g, Numbers + m.at[0], index, here);
        e.dead = call.dead;
        e.next = call.next;
        e.asked = call.dead;
        e.kind = call.kind;
        if (m.puzzle->event) m.puzzle->event(e);
        else call.yes = m.puzzle->lever(e);
        call = {index, here, e.asked, e.next, e.over, e.kind, call.yes, e.way, e.found, e.spot};
        return;
    }
    auto number = [&](int i) { return u16(g.code[m.at[i]] | g.code[m.at[i] + 1] << 8); };
    auto small = [&](int i) { return g.code[m.at[i]]; };
    auto fromList = [&](u16 at) { return u16(g.code[at] | g.code[u16(at + 1)] << 8); };
    const u16 cell = u16(cellOf(here));
    Creature &h = g.hero;
    const bool leaping = g.heroStep == HeroLeaps;

    switch (m.what) {
    // to other maps
    case MapEvent::Leave: return g.out->changeMap(small(1) | small(2) << 8, number(0));
    case MapEvent::StairsNotLeaping: if (leaping) return; [[fallthrough]];
    case MapEvent::Stairs: if (g.heroMoved) climbStairs(g, small(1), small(2), number(0)); return;

    // to other places of the same map
    case MapEvent::DropNotLeaping: if (leaping) return; [[fallthrough]];
    case MapEvent::Drop: return drop(g, small(1), number(0));
    case MapEvent::DropAheadNotLeaping: if (leaping) return; [[fallthrough]];
    case MapEvent::DropAhead: return drop(g, h.facing, number(0));
    case MapEvent::DropByList: return drop(g, h.facing, fromList(number(0) + index * 2 - small(1)));
    case MapEvent::Warp: return warp(g, 0, place(number(0)));
    case MapEvent::WarpLeft: return warp(g, 3, place(number(0)));
    case MapEvent::WarpRight: return warp(g, 1, place(number(0)));
    case MapEvent::WarpCalm: if (g.heroMoved) { calmHero(g); warp(g, 0, place(number(0))); } return;
    case MapEvent::WarpByList:
        if (!g.heroMoved) return;
        calmHero(g);
        return warp(g, g.code[u16(number(1) + index)], place(fromList(number(0) + index * 2)));
    case MapEvent::TurnBackNotLeaping: if (leaping) return; [[fallthrough]];
    case MapEvent::TurnBack: return warp(g, 2, h.place);
    case MapEvent::Wind: if (walkedOn(g)) { if (g.windOptions & 4) knockHero(g, small(0)); else blowAway(g, small(0)); } return;
    case MapEvent::WindAlways: if (!leaping) blowAway(g, small(0)); return;

    // plates
    case MapEvent::PlateDoor: if (stepOnPlate(g, cell)) useDoor(g, number(0)); return;
    case MapEvent::PlateTwoDoors:             // the plate moves three times and ends on the other side
        if (!stepOnPlate(g, cell)) return;
        stepOnPlate(g, cell);
        // while the first door is on the move the original takes its square for that of the plate
        stepOnPlate(g, useDoor(g, number(0)) ? cell : cellOfSquare(number(0) >> 2));
        useDoor(g, number(1));
        return;
    case MapEvent::PlateDoorPlateDoor:
        if (!stepOnPlate(g, cell)) return;
        useDoor(g, number(0));
        stepOnPlate(g, cell);
        stepOnPlate(g, cell);
        useDoor(g, number(1));
        return;
    case MapEvent::PlateOpens:
        if (!stepOnPlate(g, cell)) return;
        playSound(g, 0x18, 6);
        if (heightOf(g, cellOfSquare(number(0))) == ClosedDoor) moveDoor(g, number(0), Opens);
        return;
    case MapEvent::PlateOnly: if (stepOnPlate(g, cell)) playSound(g, 0x18, 3); return;
    case MapEvent::PlateHole:
        if (!walkedOn(g) || !stepOnSwitch(g, cell)) return;
        playSound(g, 0x11, 4);
        return setGround(g, cellOfSquare(number(0)), 0x90);
    case MapEvent::PlateBolt: if (stepOnPlate(g, cell)) fromTheWall(g, number(0), small(1), 20); return;
    case MapEvent::PlateTwoBolts:
        if (!stepOnPlate(g, cell)) return;
        fromTheWall(g, number(0), small(1), 20);
        return fromTheWall(g, number(2), small(3), 20);
    case MapEvent::PlateTwoFires:
        if (!stepOnPlate(g, cell)) return;
        playSound(g, 0x18, 3);
        fromTheWall(g, number(0), small(1), 210);
        return fromTheWall(g, number(2), small(3), 210);
    case MapEvent::HiddenSwitch:
        if (!walkedOn(g) || !stepOnSwitch(g, cell)) return;
        setGround(g, cellOfSquare(number(0)), small(1));
        return playSound(g, number(2) >> 8, u8(number(2)));
    case MapEvent::Wake:                      // something that has stood still begins to roll
        if (leaping || !stepOnSwitch(g, cell)) return;
        playSound(g, 0x18, 4);
        g.creatureAt(number(0)).program = 11;
        return;

    // the ground
    case MapEvent::Crack: case MapEvent::CrackWhenLanding: {
        constexpr u8 LandingPicture = 0x17;
        if (m.what == MapEvent::Crack ? !walkedOn(g) : !g.heroMoved || h.picture != LandingPicture) return;
        const u16 at = cellOf(place(g.eventSquares[index + 1]));      // the next one in the list
        if (heightOf(g, at) != Brittle) return;
        setGround(g, at, Cracked << 2);
        return playSound(g, 0x29, 4);
    }
    case MapEvent::Noise: if (walkedOn(g)) playSound(g, number(0) >> 8, u8(number(0))); return;
    case MapEvent::Puzzle: case MapEvent::Look: case MapEvent::Floor: case MapEvent::FloorAbove: case MapEvent::FloorBelow: return;
    }
}

// ---- touching and looking

u16 squareOf(const u8 *code, const TouchedSquare &t) {
    return t.who & 0x80 ? u16(int8_t(code[t.square])) : u16(code[t.square] | code[t.square + 1] << 8);
}
const TouchedSquare *touched(const Game &g, const TouchList &l, u16 place, const Slot *item) {
    const u16 square = place >> 2 | place << 14;
    const u8 who = l.looks ? 0 : item ? 2 : 1;
    auto wordAt = [&](u16 at) { return u16(g.code[at] | g.code[at + 1] << 8); };
    for (const TouchedSquare &t : l.squares) {
        if ((t.who & 3) != who) continue;
        if (t.who & 0x40) return &t;
        if (t.who & 8) { if (item->item == g.code[t.square]) return &t; continue; }
        if (t.who & 4) { if (*reinterpret_cast<const u16 *>(g.at(wordAt(t.square))) == place) return &t; continue; }
        if (t.who & 0x20) {
            const u16 *const list = reinterpret_cast<const u16 *>(g.at(wordAt(t.square)));
            for (int i = wordAt(t.at[0]); i--;) if (list[i] == square) return &t;
        } else if (squareOf(g.code, t) == square) return &t;
    }
    return nullptr;
}

const MapRoutine *leverOf(const Game &g, const TouchedSquare &t, u16 place, u8 &direction) {
    auto wordAt = [&](u16 at) { return u16(g.code[at] | g.code[at + 1] << 8); };
    const u16 *const list = reinterpret_cast<const u16 *>(g.at(wordAt(t.square)));
    const u16 square = place >> 2 | place << 14;
    int i = 0;
    while (list[i] != square) i++;
    direction = *g.at(u16(wordAt(t.at[1]) + i));
    const u16 entry = wordAt(wordAt(t.at[2]) + 2 * i);
    for (const MapRoutine &m : Levers) if (m.entry == entry && m.stop == g.mapNumber) return &m;
    return nullptr;
}

bool touch(Game &g, const TouchedSquare &t, u16 place, Slot *item, u8 left) {
    constexpr u8 Key = 0x12;
    constexpr u16 DoesNotFit = 0x74A6, NotThisOne = 0x74CE, WrongKey = 0x747C, Unlocked = 0x72A8;
    auto number = [&](int i) { return u16(g.code[t.at[i]] | g.code[t.at[i] + 1] << 8); };
    auto facingIt = [&] { return g.hero.facing == g.code[t.at[0]]; };
    auto isKey = [&] { return g.items[item->item].category == Key; };
    auto say = [&](u16 text) { g.out->message(text); return true; };
    const u16 cell = cellOfSquare(place >> 2 | place << 14);

    switch (t.what) {
    case MapTouch::Padlock: case MapTouch::PadlockList: return isKey() && say(DoesNotFit);
    case MapTouch::NeedsOther: return isKey() && say(NotThisOne);
    case MapTouch::Lock:
        if (heightOf(g, cell) != ClosedDoor) return false;
        if (item->item != g.code[t.at[0]]) return isKey() && say(WrongKey);
        setGround(g, cell, 0x94);
        wearItem(g, *item);
        g.out->message(Unlocked);
        playSound(g, 0x14, 3);
        return true;
    case MapTouch::Lever: case MapTouch::LeverSoundFirst: case MapTouch::LeverSilent: case MapTouch::LeverOpens: {
        if (!facingIt()) return false;
        const u16 door = number(1);
        const u8 height = heightOf(g, cellOfSquare(door));
        if (height != ClosedDoor && (height != OpenDoor || t.what == MapTouch::LeverOpens)) return false;
        moveDoor(g, door, height == ClosedDoor ? Opens : Closes);
        setGround(g, cell, (g.ground[cell] & 0xFC) ^ 4);
        if (t.what != MapTouch::LeverSilent) playSound(g, number(2) >> 8, u8(number(2)));
        return true;
    }
    case MapTouch::LeverOnce: case MapTouch::LeverOpensOnce: case MapTouch::LeverOpensOnceLoud:
        if (!facingIt() || heightOf(g, cell) != LeverUp) return false;
        setGround(g, cell, 0xE4);
        if (t.what == MapTouch::LeverOnce) setGround(g, cellOfSquare(number(1)), 0x94);
        else moveDoor(g, number(1), Opens);
        if (t.what != MapTouch::LeverOpensOnce) playSound(g, number(2) >> 8, u8(number(2)));
        return true;
    case MapTouch::Sign:
        if (!facingIt()) return false;
        g.out->sign(g.code[t.at[2]], number(1));
        return true;
    case MapTouch::Own: case MapTouch::LeverTable: {
        const Puzzle *puzzle = t.puzzle;
        u16 first = t.at[0];
        if (t.what == MapTouch::LeverTable) {
            u8 direction;
            const MapRoutine *const lever = leverOf(g, t, place, direction);
            if (!lever || g.hero.facing != direction) return false;
            puzzle = lever->puzzle;
            first = lever->at[0];
        }
        Event e(g, Numbers + first, cell);
        e.spot = place;
        e.item = item;
        e.asked = left;
        return puzzle->lever(e);
    }
    case MapTouch::Unknown: break;
    }
    return false;
}

#include "maps_touch.inc"

std::span<const MapRoutine> mapRoutinesOf(u8 map, u32 sum) {
    for (const auto &p : Programs) if (p.map == map && p.sum == sum) return {Events + p.first, p.count};
    return {};
}

std::span<const TouchList> touchListsOf(u8 map) {
    static TouchList lists[2];
    int n = 0;
    for (const auto &l : TouchLists) if (l.map == map) lists[n++] = {l.looks, l.entry, {Squares + l.first, l.count}};
    return {lists, std::size_t(n)};
}
}
