#include "job.h"
#include "b3game.h"
#include "drawlive.h"
#include "../machine/machine.h"
#include "../rules/live.h"
#include "../system/system_live.h"

namespace draw {
u8 *machineMemory() { return b3_ram(0, 0); }
Registers machineRegisters() {
    Registers r;
    r.ax = b3_get(B3_AX); r.bx = b3_get(B3_BX); r.cx = b3_get(B3_CX); r.dx = b3_get(B3_DX); r.si = b3_get(B3_SI);
    r.di = b3_get(B3_DI); r.bp = b3_get(B3_BP); r.sp = b3_get(B3_SP); r.ds = b3_get(B3_DS); r.es = b3_get(B3_ES);
    r.carryBefore = b3_get(B3_FLAGS) & 1;
    r.zero = b3_get(B3_FLAGS) & 0x40;
    return r;
}
void setMachineRegisters(const Registers &r) {
    b3_set(B3_AX, r.ax); b3_set(B3_BX, r.bx); b3_set(B3_CX, r.cx); b3_set(B3_DX, r.dx);
    b3_set(B3_SI, r.si); b3_set(B3_DI, r.di); b3_set(B3_BP, r.bp);
    if (r.carry >= 0) b3_set(B3_FLAGS, u16((b3_get(B3_FLAGS) & ~1) | r.carry));
    if (r.ds != b3_get(B3_DS)) b3_set(B3_DS, r.ds);
    if (r.es != b3_get(B3_ES)) b3_set(B3_ES, r.es);
}
void goOn(u16 at) {
    constexpr u16 All = 16;                    // bytes: the registers on the stack
    bool carry = false;
    u16 sp = b3_get(B3_SP);
    if (!at || at > way::Last) {
        if (b3_known(CodeSegment, at) || !live::nothingAt(machineMemory() + CodeSegment * 16, at, carry)) { b3_set(B3_IP, at); return; }
        if (b3_rb(CodeSegment, at) != 0xC3) b3_set(B3_FLAGS, u16((b3_get(B3_FLAGS) & ~1) | carry));
    } else {
        if (at == way::BackTwice) sp = u16(sp + All + 2);
        int from = 0;
        for (const int r : {B3_DI, B3_SI, B3_BP, B3_SP, B3_BX, B3_DX, B3_CX, B3_AX}) { if (r != B3_SP) b3_set(r, b3_rw(DataSegment, u16(sp + from))); from += 2; }
        sp = u16(sp + All);
        if (at != way::Back) b3_set(B3_FLAGS, u16((b3_get(B3_FLAGS) & ~1) | (at == way::WithCarry)));
    }
    b3_set(B3_IP, b3_rw(DataSegment, sp));
    b3_set(B3_SP, u16(sp + 2));
}

// ---- threads

bool resume(live::Fiber &fiber, Thread &t) {
    Thread *const before = Thread::current;
    Thread::current = &t;
    const bool finished = fiber.resume();
    Thread::current = before;
    return finished;
}
void pauseFor(Pause::What what, u16 sp) {
    Thread::current->pause = {what, sp};
    live::Fiber::pause();
}
void service(Registers &r, u16 sp) { b3_system_service(r, sp); }
void carryOut(Thread &t) {
    const Pause &p = t.pause;
    b3_set(B3_SP, p.sp);
    if (p.what != Pause::Elsewhere && p.what != Pause::Over) {
        b3_set(B3_IP, p.rest ? p.rest : t.trap);
        if (p.what == Pause::Sleep) b3_wait();
        b3_wake(t.wake);
    } else if (p.entered) {
        b3_set(B3_IP, p.at);                   // through a table of jumps, if there: that is where the rules notice a new program
        if (p.at >= 0xD700) b3_draw_arrived();
    } else {
        goOn(p.at);
    }
}
bool arrived(Thread &t) {
    Pause &p = t.pause;
    const u16 sp = b3_get(B3_SP);
    if (p.what == Pause::Nothing || p.what == Pause::Over) return false;
    if (p.what == Pause::Elsewhere ? sp != p.back && !(p.other && sp == p.other) : sp != p.sp) return false;
    p.what = Pause::Nothing;
    return true;
}

// ---- functions

Job::Job() : painter(machineMemory(), CodeSegment, DataSegment, b3m_screen()) { painter.host = this; }
void Job::run(const Routine &routine, Registers &r) {
    sp_ = painter.stack = r.sp;
    painter.pushed = 0;
    painter.translation = b3_draw_translation();
    routine.run(painter, r);
}
void look(const Routine &routine, Registers &r) {
    const u16 sp = r.sp;
    for (;;) {
        r.next = 0;
        Job().run(routine, r);
        if (r.next != routine.entry) return;
        setMachineRegisters(r);
        Thread::current->pause = {.what = Pause::Sleep, .sp = sp, .rest = routine.entry};
        live::Fiber::pause();
        r = machineRegisters();
        r.sp = sp;
    }
}
void Job::wait(Wait) { pauseFor(Pause::Sleep, sp_); }

void elsewhere(const Pause &p, Registers &r) {
    if (r.carry < 0) r.carry = r.carryBefore;
    setMachineRegisters(r);
    Thread::current->pause = p;
    live::Fiber::pause();
    r = machineRegisters();
    r.carry = r.carryBefore;
}
void Job::call(u16 what, Registers &r) {
    r.sp = u16(sp_ - 2);
    if (what == Service) return service(r, u16(sp_ - 4));
    if (callDirectly(what, r)) return;
    b3_ww(DataSegment, u16(sp_ - 2), Thread::current->trap);
    elsewhere({Pause::Elsewhere, u16(sp_ - 2), what, sp_, true}, r);
}
void Job::leave(u16 where, u16 stack, const Registers *r) { throw Left{where, stack, r != nullptr, r ? *r : Registers()}; }

enum class Ended { Nobody, Back, Elsewhere };  // nobody has written it; it has returned; the game has gone on behind it and has returned

// Runs what begins at `entry`; the registers are arguments and results. Back with `next`: it does not return but goes on there.
static Ended runOne(u16 entry, Registers &r, u16 &next) {
    const u16 sp = r.sp;
    if (const Routine *const routine = b3_draw_routine(entry)) {
        if (!routine->anySegments && (r.ds != DataSegment || r.es != DataSegment)) return Ended::Nobody;
        r.carry = Registers::Nobody;
        r.next = 0;
        try {
            for (;;) {
                Job().run(*routine, r);
                if (r.next != entry) break;
                pauseFor(Pause::Sleep, sp);
                r.next = 0;
            }
        } catch (const Job::Left &left) {
            const bool carry = r.carryBefore;
            if (left.with) r = left.registers;
            r.carryBefore = r.carry < 0 ? carry : bool(r.carry);
            if (left.sp == sp) { next = left.at; return Ended::Back; }
            elsewhere({Pause::Elsewhere, left.sp, left.at, u16(sp + 2)}, r);
            return Ended::Elsewhere;
        }
        if (r.carry >= 0) r.carryBefore = r.carry;
        next = r.next ? r.next : routine->stop;
        return Ended::Back;
    }
    if (live::callRule(entry, sp, r, next)) return Ended::Back;
    return !b3_known(CodeSegment, entry) && live::nothingAt(machineMemory() + CodeSegment * 16, entry, r.carryBefore) ? Ended::Back : Ended::Nobody;
}
static bool runAll(u16 entry, Registers &r, bool piece) {
    if (!Thread::current) return false;
    const u16 sp = r.sp, back = u16(sp + 2);
    if (r.carry >= 0) r.carryBefore = r.carry;
    b3_ww(DataSegment, sp, Thread::current->trap);
    entry = b3_rules_place(entry);
    for (bool begun = false;; begun = true) {
        u16 next = 0;
        const Ended how = entry <= way::Last ? Ended::Nobody : runOne(entry, r, next);
        if (how == Ended::Nobody) {
            if (!begun) return false;
            elsewhere({Pause::Elsewhere, sp, entry, back}, r);
            return true;
        }
        if (how == Ended::Elsewhere) return true;
        if (next && !piece) {                  // one goes on in another
            entry = next <= way::Last ? next : b3_rules_place(next);
            r.sp = sp;
            r.carry = Registers::Nobody;
            continue;
        }
        r.sp = back;
        r.carry = r.carryBefore;
        return true;
    }
}
bool callDirectly(u16 entry, Registers &r) { return runAll(entry, r, false); }
bool drawPiece(u16 entry, Registers &r) { return runAll(entry, r, true); }
}
