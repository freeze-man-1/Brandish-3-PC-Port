// Where the game comes to a place that a drawing function stands for, that function runs. If it has to let time pass, it gets a
// thread of its own; the machine stands at Trap meanwhile, or does what was asked for. See job.h.
#include "drawlive.h"
#include "b3game.h"
#include "who.h"
#include "b3text.h"
#include "job.h"
#include "places.h"
#include <memory>
#include <optional>
#include <vector>

namespace draw {
namespace {
constexpr u16 Trap = 0xFFF2;                   // nothing is ever loaded there

bool english;
void (*first)();

int onTrap(void *);
struct Running {
    live::Fiber fiber;
    Thread thread{Trap, onTrap};
    const Routine *routine = nullptr;
    Registers registers;                       // arguments, in the end results
    u16 sp = 0;
    std::optional<Job::Left> left;
    static void body(void *self) {
        Running &r = *static_cast<Running *>(self);
        try { look(*r.routine, r.registers); } catch (const Job::Left &l) { r.left = l; }
    }
};
std::vector<std::unique_ptr<Running>> pool;
std::size_t depth;
Running &push() {
    if (pool.size() == depth) pool.push_back(std::make_unique<Running>());
    return *pool[depth++];
}
Running *innermost() { return depth ? pool[depth - 1].get() : nullptr; }

class English : public Translation {
public:
    bool print(bool narrow, u16 text, u16 &place, u16 &arguments) override { return b3_text_print(narrow, DataSegment, text, &place, &arguments); }
    bool letter(Running what, u16 &text, u8 &c, u16 place) override { return b3_text_letter(what, CodeSegment, DataSegment, &text, &c, place); }
    bool drawn(Running what, u16 place, u8 c) override { return b3_text_narrow(what, DataSegment, place, c); }
    bool breaksLines(Running what) override { return b3_text_fed(what); }
} words;

// The function has ended. Where does the game go on?
int ended(const Routine &routine, const Registers &r) {
    setMachineRegisters(r);
    const u16 next = r.next ? r.next : routine.stop;
    if (!next) return B3_RET;
    goOn(next);
    return B3_JUMPED;
}
int proceed(Running &r) {
    if (!resume(r.fiber, r.thread)) {
        carryOut(r.thread);
        if (r.thread.pause.what == Pause::Over) depth--;
        return B3_JUMPED;
    }
    depth--;
    if (!r.left) {
        b3_set(B3_SP, r.sp);
        return ended(*r.routine, r.registers);
    }
    if (r.left->with) setMachineRegisters(r.left->registers);
    b3_set(B3_SP, r.left->sp);
    goOn(r.left->at);
    return B3_JUMPED;
}
int onTrap(void *) {
    if (first) first();
    Running *r = innermost();
    return r && b3_get(B3_CS) == CodeSegment && arrived(r->thread) ? proceed(*r) : int(B3_NOTMINE);
}

// ---- entries

// The game may drop its stack (death, a new game, a loaded state): what waited then is over.
void forgetDead() { while (depth && b3_get(B3_SP) >= innermost()->sp) depth--; }

int enter(void *user) {
    if (first) first();
    const Routine &routine = drawingRoutines()[reinterpret_cast<std::size_t>(user)];
    if (b3_get(B3_CS) != CodeSegment || b3_get(B3_SS) != DataSegment) return B3_NOTMINE;
    Registers registers = machineRegisters();
    if (!routine.anySegments && (registers.ds != DataSegment || registers.es != DataSegment)) return B3_NOTMINE;
    forgetDead();
    if (routine.letters && english) return B3_NOTMINE;
    if (routine.kind == Routine::AtOnce) {
        static Job job;
        job.run(routine, registers);
        return ended(routine, registers);
    }
    Running &r = push();
    r.routine = &routine;
    r.registers = registers;
    r.sp = registers.sp;
    r.left.reset();
    r.thread.pause = {};
    r.fiber.start(Running::body, &r);
    return proceed(r);
}
}
}
using namespace draw;

bool drawingAt(u16 at, Take take, void *to) {
    static const Beginnings beginnings = [] { Beginnings b; b.of(drawingRoutines()); return b; }();
    if (at == Trap) return take({onTrap, nullptr}, to);
    return beginnings.each(at, machineMemory() + CodeSegment * 16 + at, [&](std::size_t i) { return take({enter, reinterpret_cast<void *>(i)}, to); });
}
void b3_draw_first(void (*fn)(void)) { first = fn; }
void b3_draw_arrived(void) { if (first) first(); }
void b3_draw_english(int on) { english = on; }
int b3_draw_busy(void) { return depth > (depth && innermost()->thread.rests() ? 1 : 0); }
void b3_draw_loaded(void) { depth = 0; }

Translation *b3_draw_translation() { return english ? &words : nullptr; }
const Routine *b3_draw_routine(u16 entry) {
    void *user;
    if (b3_who(CodeSegment, entry, &user) != enter) return nullptr;
    const Routine &routine = drawingRoutines()[reinterpret_cast<std::size_t>(user)];
    return routine.letters && english ? nullptr : &routine;
}
