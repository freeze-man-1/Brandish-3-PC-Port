// The original's drawing routines that have a C++ version: where they are, how they are recognised, and how their
// registers map to arguments and results.
#pragma once
#include "painter.h"
#include <array>
#include <span>

namespace draw {
enum Register : unsigned { AX = 1, BX = 2, CX = 4, DX = 8, SI = 16, DI = 32, BP = 64, DS = 128, ES = 256 };

struct Routine {
    const char *name;
    u16 entry;
    std::uint32_t begins;                      // sum of the first 8 bytes there (../machine/begins.h)
    void (*run)(Painter &, Registers &);       // changes the registers that carry results
    unsigned left = 0;                         // registers the original leaves in disorder and nobody looks at
    u16 stop = 0;                              // not 0: a piece out of a longer routine, up to here; or how it ends (way::)
    bool anySegments = false;                  // may be called with DS and ES somewhere else
    enum Kind : u8 { AtOnce, Waits, Player, Poll, Look } kind = AtOnce;        // Waits: lets time pass; Player: stays until the player does something;
                                               // Poll: one look at what the game waits for, `next` = its own entry if it has to look again
                                               // Look: a Poll that lets time pass when there is something to do
    bool letters = false;                      // the English of b3text.c steps in between its letters: not native together with it
};
std::span<const Routine> drawingRoutines();
}
