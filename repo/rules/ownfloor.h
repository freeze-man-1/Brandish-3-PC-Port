// A floor that is none of the game's 59: made by the front end, without one of the game's own map programs. What such a program would
// do is here. The mark in the saved game says that the floors are of this kind.
#pragma once
#include "rules.h"

namespace rules::ownfloor {
constexpr u32 Kind = 2;                       // bits 28-31 of the mark; 1 is a randomized game
inline bool marked(const u8 *mark) { return mark[3] >> 4 == Kind; }
enum Square { Exit, Entrance, Squares };      // in the floor's list of squares; they are places, four steps to a square
constexpr int Facing = 2;                     // behind them: how he stands at the entrance
constexpr int FirstShortcut = 3, MostShortcuts = 3;     // then two squares for each, the lever and the barred door that it opens for good; FFFF: none
constexpr int NextMap = FirstShortcut + 2 * MostShortcuts, NextPlace = NextMap + 1, NextDepth = NextMap + 2;     // where the stairs lead: map and, in the high byte, how he
                                              // stands there; the square; which floor of the dungeon that is, 1 after the last. FFFF: to this floor's own entrance
constexpr u16 FrameEntry = 0xB750;            // where its turn in each step of the game begins
constexpr u16 TakesEntry = 0xB760;            // what it says to a hand or an item on the square ahead
void program(u8 *code, unsigned size);        // in place of a map's program: its table of entries, which lead to nothing, and the step
bool isProgram(const u8 *code);
void step(Game &);
bool takes(Game &, u16 place, Slot *item);    // true: it has answered
enum class News { Again, Down, Done, ShortcutOpens, Barred };
inline void (*tell)(News, int depth) = nullptr;         // for the player; depth: of the floor he comes to
}
