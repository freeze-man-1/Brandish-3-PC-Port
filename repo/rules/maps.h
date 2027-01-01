// Events of the map programs that are known in C++, see maps.cpp.
#pragma once
#include "rules.h"
#include <span>

namespace rules {
enum class MapEvent : u8 {
    Look,                                     // the search for the hero's square in the list, not an event itself
    Leave, Stairs, StairsNotLeaping,
    Drop, DropNotLeaping, DropAhead, DropAheadNotLeaping, DropByList,
    Warp, WarpLeft, WarpRight, WarpCalm, WarpByList, TurnBack, TurnBackNotLeaping, Wind, WindAlways,
    PlateDoor, PlateTwoDoors, PlateDoorPlateDoor, PlateOpens, PlateOnly, PlateHole, PlateBolt, PlateTwoBolts, PlateTwoFires, HiddenSwitch, Wake,
    Crack, CrackWhenLanding, Noise,
    Puzzle,                                   // a function of its own, see puzzles.h
    Floor, FloorBelow, FloorAbove,            // what special floors do: with 15 there is a way down or up on some maps
};
// What a square answers when the hero lays his hand (or an item) on it, or looks at it.
enum class MapTouch : u8 {
    Unknown,                                  // something of this map alone, not in C++ yet
    Padlock,                                  // keys do not fit here
    PadlockList,                              // the same for a whole list of squares in the map's data
    NeedsOther,                               // nor here, said in other words
    Lock,                                     // one key opens it
    Lever, LeverSoundFirst, LeverSilent, LeverOpens,          // a lever on the wall ahead moves a door
    LeverOnce, LeverOpensOnce, LeverOpensOnceLoud,
    Sign,
    Own,                                      // a function of its own; at: where its list of numbers begins, and how many
    LeverTable,                               // a list of levers; at: how many, where they face, what they do
};
struct TouchedSquare { u16 square; u8 who; MapTouch what; u16 at[3]; const struct Puzzle *puzzle = nullptr; };      // who: 1 the hand, 2 an item, 0 a look; bit 7: the number is a single byte,
                                                                             // bit 6: all other squares, bit 5: a list,
                                                                             // bit 3: whatever square, but with the item of this number; bit 2: where the data says, a creature's place
struct TouchList { bool looks; u16 entry; std::span<const TouchedSquare> squares; };
struct Puzzle;
struct MapRoutine {
    u16 entry, stop;                          // stop: for Look, where the event found is started
    MapEvent what;
    u16 at[5];                                // where in the program its numbers stand; for a Puzzle: where its list of them begins, and how many
    const Puzzle *puzzle = nullptr;
};
std::span<const MapRoutine> mapRoutinesOf(u8 map, u32 sum);       // sum: over the whole program, see routines.in
std::span<const TouchList> touchListsOf(u8 map);          // of a program that mapRoutinesOf knows
u16 squareOf(const u8 *code, const TouchedSquare &);
const TouchedSquare *touched(const Game &, const TouchList &, u16 place, const Slot *item);         // nullptr: nothing special there
const MapRoutine *leverOf(const Game &, const TouchedSquare &, u16 place, u8 &direction);   // of a LeverTable
bool touch(Game &, const TouchedSquare &, u16 place, Slot *, u8 left = 0);                                 // true: it answers
int eventHere(const Game &, u16 count);
bool mapFloor(const Game &, const MapRoutine &, u8 height, Trap &);
const char *nameOf(const Puzzle &);
std::span<const u16> numbersAt(u16 first, u16 count);
std::span<const u16> numbersOf(const MapRoutine &);        // where a Puzzle's numbers stand
// What goes on in the original's registers around a routine of a map's program.
struct MapCall {
    u16 index;                                // which square of the list
    Place here;
    u8 dead = 0;                              // number of a creature that has died
    u16 next = 0;                             // the original's list of creatures goes on from here
    bool over = false;                        // nothing more in this step, although the program would go on
    u8 kind = 0;                              // AH: which master is asked about
    bool yes = false;                         // carry
    Trap way{};                               // of a special floor
    u16 found = 0, place = 0;                 // where in the list of squares, and the place looked for, for the jump to its event
};
void mapEvent(Game &, const MapRoutine &, MapCall &);
bool mapCreatureWritten(u8 map, u8 number);
bool mapCreature(Game &, Creature &, u8 map, u8 number, u16 leftover = 0);          // programs 11 to 16; false: not in C++ yet
void climbStairs(Game &, u8 map, u8 facing, u16 place);
}
