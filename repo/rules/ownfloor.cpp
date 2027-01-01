#include "ownfloor.h"
#include "maps.h"
#include "puzzles.h"
#include <cstring>

namespace rules::ownfloor {
namespace {
constexpr u16 Begin = 0xB700, Nothing = 0xB740, No = 0xB748;       // returns; returns with the answer no
constexpr int Entries = 14;
enum Entry { Enters, Takes, Looks, Frame, FirstCreature, Traps = 10, Dies, Blocks, Asked };
constexpr u8 Jump = 0xE9, Return = 0xC3, ClearCarry = 0xF8;
constexpr u8 Name[] = {Return, 'O', 'W', 'N', 'F', 'L', 'R', '1'};
}

void program(u8 *code, unsigned size) {
    std::memset(code, Return, size);
    for (int i = 0; i < Entries; i++) {
        const bool answers = i == Takes || i == Looks || i == Traps || i == Blocks || i == Asked;
        const u16 to = i == Frame ? FrameEntry : i == Takes ? TakesEntry : answers ? No : Nothing, way = u16(to - (Begin + 3 * i + 3));
        code[3 * i] = Jump;
        code[3 * i + 1] = u8(way);
        code[3 * i + 2] = u8(way >> 8);
    }
    code[No - Begin] = ClearCarry;
    std::memcpy(code + (FrameEntry - Begin), Name, sizeof Name);
}
bool isProgram(const u8 *code) { return !std::memcmp(code + (FrameEntry - Begin), Name, sizeof Name); }

void step(Game &g) {
    if (!walkedOn(g) || word(g.hero.place) != g.eventSquares[Exit]) return;
    const u16 next = g.eventSquares[NextMap];
    if (next == 0xFFFF) {                     // a dungeon of one floor, as the first ones were
        if (tell) tell(News::Again, 1);
        return climbStairs(g, g.mapNumber, u8(g.eventSquares[Facing] & 3), g.eventSquares[Entrance]);
    }
    const int depth = g.eventSquares[NextDepth];
    if (tell) tell(depth == 1 ? News::Done : News::Down, depth);
    climbStairs(g, u8(next), u8(next >> 8 & 3), g.eventSquares[NextPlace]);
}

bool takes(Game &g, u16 place, Slot *item) {
    for (int i = 0; i < MostShortcuts; i++) {
        const u16 lever = g.eventSquares[FirstShortcut + 2 * i], door = g.eventSquares[FirstShortcut + 2 * i + 1];
        if (lever == 0xFFFF || door == 0xFFFF) continue;
        const u16 square = u16(door >> 2 & 0x3F3F);
        const bool closed = heightOf(g, cellOfSquare(square)) == ClosedDoor;
        if (place == door && closed) {                          // no wire helps here, and none is used up
            if (item && g.items[item->item].category != 0x12) return false;
            if (tell) tell(News::Barred, 0);
            return true;
        }
        if (place != lever || item) continue;
        const u16 cell = cellOfSquare(u16(lever >> 2 & 0x3F3F));
        if (heightOf(g, cell) != LeverUp || ((g.ground[cell] & 3) ^ 2) != g.hero.facing) return false;
        setGround(g, cell, (g.ground[cell] & 0xFC) ^ 4);
        playSound(g, 0x14, 3);
        if (closed) moveDoor(g, square, Opens);
        if (tell) tell(News::ShortcutOpens, 0);
        return true;
    }
    return false;
}
}
