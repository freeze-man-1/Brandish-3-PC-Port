// A drawing function in the running game, and what it does when it has to wait.
//
// Every function runs on the stack of a Thread: its own, or that of whoever called it. It calls other functions directly.
// Only when time has to pass, or something else has to come in between, the whole thread pauses and says what for (Pause).
#pragma once
#include "../rules/fiber.h"
#include "b3game.h"
#include "routines_draw.h"

namespace draw {
using memory::CodeSegment, memory::DataSegment;

// The registers belong to a saved game, and where the game goes from one place to the next they hold what the next one finds.
// Functions that call each other hand them over as arguments.
Registers machineRegisters();
void setMachineRegisters(const Registers &);   // all but the stack pointer
void goOn(u16 at);                             // the game goes on there, or ends the routine in that way (way::)
u8 *machineMemory();

struct Pause {
    enum What : u8 {
        Nothing,
        Sleep,                                 // until the picture, the music or an effect has had its turn: only they can change it
        Elsewhere,                             // the game goes on at `at`, until the stack is back at `back` (or at `other`)
        Over                                   // the game goes on at `at`, and nobody waits for its end
    } what = Nothing;
    u16 sp = 0, at = 0, back = 0;
    bool entered = false;                      // Elsewhere: a routine (not a place behind one)
    u16 other = 0;
    // Sleep: not 0 if nothing is in the middle of anything. The machine stands at this place, from which the same begins
    // again, so the game can be saved meanwhile.
    u16 rest = 0;
};
struct Thread {
    Thread(u16 trap, b3_fn wake) : trap(trap), wake(wake) {}
    const u16 trap;                            // the address that stands for it: whatever returns there wakes it up
    const b3_fn wake;                          // who goes on at that address
    Pause pause;
    static inline Thread *current = nullptr;
    bool rests() const { return pause.rest && pause.what == Pause::Sleep; }
};
// Runs or continues what is on the stack of a thread. false: it has paused.
bool resume(live::Fiber &, Thread &);
// The machine is to do what the paused thread waits for; to be answered with B3_JUMPED.
void carryOut(Thread &);
// Something has come back to the thread: is it what it has waited for?
bool arrived(Thread &);

// Another function is to run now, on the stack of the thread that asks, be it one that draws or one of the rules. r.sp: where
// the return address belongs; the results are in r. false: nobody has written it as one that can run like this.
bool callDirectly(u16 entry, Registers &r);
// The same for a drawing function with a `stop` that does nothing for whoever asks.
bool drawPiece(u16 entry, Registers &r);
// Runs a drawing function that looks for something, again and again, and rests in between. r.sp: the stack pointer.
void look(const Routine &, Registers &r);
// Lets the game do something else, described by the pause; r: what it finds in the registers, and then what it has left there.
void elsewhere(const Pause &, Registers &r);

// The rest of the game, as far as a drawing function needs it.
class Job : public Host {
public:
    Job();
    void run(const Routine &, Registers &);    // registers: arguments, in the end results
    // Where the game goes on instead of behind the function; valid after `Left` was thrown.
    struct Left { u16 at, sp; bool with; Registers registers; };
    Painter painter;

    void wait(Wait) override;
    void call(u16, Registers &) override;
    [[noreturn]] void leave(u16, u16, const Registers *) override;
private:
    u16 sp_ = 0;
};
void pauseFor(Pause::What, u16 sp);
void service(Registers &, u16 sp);             // the resident service that BX asks for; the results are in the registers
}
