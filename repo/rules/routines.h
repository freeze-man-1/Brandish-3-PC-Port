// The original's routines that have a C++ version: where they are, how they are recognised,
// and how their registers map to the arguments and results of the C++ functions.
#pragma once
#include "bind.h"
#include <array>
#include <span>

namespace live {
using rules::u8; using rules::u16;

struct Registers {
    u16 ax, bx, cx, dx, si, di, bp;
    bool carry, zero;
    u16 entry = 0;                            // where the routine begins; events of the maps read their numbers from there
    bool returns = false;                     // only for routines with a `stop`: go back to the caller instead
    u8 al() const { return u8(ax); }
    u8 ah() const { return u8(ax >> 8); }
    void al(u8 v) { ax = u16((ax & 0xFF00) | v); }
    void ah(u8 v) { ax = u16((ax & 0x00FF) | v << 8); }
};

// What callers use afterwards. Everything else the original leaves behind is chance.
enum Result : unsigned { AX = 1, BX = 2, CX = 4, DX = 8, SI = 16, DI = 32, BP = 64, Carry = 128, AL = 256, Zero = 512,
    AllRegisters = 127, Kept = SI | DI | BP };

struct Routine {
    const char *name;
    u16 entry;
    std::uint32_t begins;                     // sum of the first 8 bytes there (../machine/begins.h)
    unsigned results;
    void (*run)(rules::Game &, Registers &);
    u16 stop = 0;                             // not 0: only the part from entry to here is replaced, in the middle of a longer routine
    bool (*applies)(const rules::Game &, const Registers &) = nullptr;   // null: always
    bool chooses = false;                     // it finds an event of the map: DI tells which, and that is where it goes on
};

std::span<const Routine> mainRoutines();                  // in MAIN, always at the same places

// The hero programs (PLY00 to PLY10) hold their own versions of some routines, each at other places.
constexpr u16 HeroCode = 0xD700, HeroCodeSize = 0x2800;
int heroProgramIn(const u8 *code);                        // code: the segment; 0 to 10, or -1 if there is none (or only a part of one)
bool sameHeroProgram(const u8 *code, int program);        // the quick question: is it still this one?
std::span<const Routine> heroRoutines(const u8 *code, int program);

// The files of monster programs (NNMONS). File 0 has the shops instead.
constexpr u16 MonsterCode = 0xC700, MonsterCodeSize = 0x1000;
constexpr int ShopFile = 0, HealerFile = 2;
int monsterFileIn(const u8 *code, u8 number);             // number: what the game says it has loaded; -1 if it is not (yet) there or not known here
std::span<const Routine> monsterRoutines(const u8 *code, int file);

// The programs of the maps (MAPnn.SPG): those of their events that are of a kind known in C++.
constexpr u16 MapCode = 0xB700, MapCodeSize = 0x1000;
constexpr u16 LoopHead = 0x13DA;                          // where MAIN begins each frame
bool monsterKnown(const rules::Game &, const rules::Creature &);            // is its program in C++? For 20 and above
u16 throughJumps(const u8 *code, u16 at);                 // where the jumps there lead to
constexpr const char *SignRoutine = "look at a square";
std::span<const Routine> mapRoutines(const u8 *code, u8 number);     // none if it is not (yet) there
}
