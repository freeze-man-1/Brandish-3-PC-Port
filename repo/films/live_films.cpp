// The bridge: the C++ programs run on a stack of their own (../draw/job.h). When they wait, they pause, and the machine stands
// at an address where nothing is, until it is time to go on.
#include "live_films.h"
#include "../machine/begins.h"
#include "emulated.h"
#include "../draw/job.h"
#include "../rules/fiber.h"
#include "../system/filestore.h"
#include "../system/startup.h"
#include "../system/system_live.h"
#include "program.h"
#include "data.h"
#include "b3text.h"
#include "who.h"
#include <memory>

namespace films {
using resident::direct;
namespace {
constexpr u16 Trap = 0xFFF6, OwnStack = 0x07F0;

struct Kind { u16 frame; std::uint32_t frameBegins; Program *(*make)(Machine &); };
constexpr Kind kinds[] = {
    {0x10B2, 0x63BD36C8, makeMenu},
    {0x0896, 0xF2A35D3E, makeFilms},
};
constexpr int FrameBytes = 18;

int onTrap(void *);
struct Work {
    bool active = false, movie = false;                        // movie: not the menu
    u16 frame = 0, clock = 0, x = 0, y = 0;
    u8 buttons = 0, music = 0;
    std::unique_ptr<Program> program;
    Registers start;
    live::Fiber fiber;
    draw::Thread thread{Trap, onTrap};
    u8 next = 0;                                               // the program that comes after this one
} work;
bool translated, skipping, skipNow;

bool changed() {
    const Data d(b3_ram(0, 0));
    if (d.frame == work.frame && d.buttons == work.buttons && d.pointerX == work.x && d.pointerY == work.y && d.musicState == work.music && d.musicClock == work.clock) return false;
    work.frame = d.frame; work.buttons = d.buttons; work.x = d.pointerX; work.y = d.pointerY; work.music = d.musicState; work.clock = d.musicClock;
    return true;
}
void interruptsOn() { b3_set(B3_FLAGS, u16((b3_get(B3_FLAGS) | 0x0200) & ~0x0400)); }

class LiveMachine : public EmulatedMachine {
public:
    Registers service(Service s, Registers r) override {
        r.bx = u16(s);
        r.ds = r.ds ? r.ds : DataSegment;
        r.es = r.es ? r.es : DataSegment;
        interruptsOn();
        if (s != Service::Run) {
            draw::Registers d;
            d.ax = r.ax; d.bx = r.bx; d.cx = r.cx; d.dx = r.dx; d.si = r.si; d.di = r.di; d.bp = r.bp; d.ds = r.ds; d.es = r.es;
            draw::service(d, OwnStack);
            return {d.ax, d.bx, d.cx, d.dx, d.si, d.di, d.bp, d.ds, d.es, d.carryBefore, d.zero};
        }
        work.next = u8(r.ax);                                  // it takes the place of this one
        work.thread.pause = {draw::Pause::Over, OwnStack};
        for (;;) live::Fiber::pause();
    }
    void pictureOn() override {}                               // (it always is)
    bool printed(Text t, u16 text, u16 &at, u16 &argument) override { return translated && b3_text_film(int(t), CodeSegment, DataSegment, text, &at, &argument); }
    bool rolled(u16 &text, u16 at, u16 &width) override { return translated && b3_text_scroll(DataSegment, &text, at, &width); }
    bool subtitled(u16 text) override { return translated && b3_text_subtitle(DataSegment, text); }
    bool letter(u16 &text, u8 &c, u16 at) override { return translated && b3_text_letter(3, CodeSegment, DataSegment, &text, &c, at); }
    void findDrives() override { direct->drives(memory() + DataSegment * 16u); }
    void idle() override {
        changed();
        do draw::pauseFor(draw::Pause::Sleep, OwnStack); while (!changed());
        if (skipNow) skip();
    }
private:
    [[noreturn]] static void skip() { skipNow = false; throw Skip(); }
};
LiveMachine machine;

void body(void *) { work.program->run(work.start); }

// Lets the C++ go on; then the CPU is to do what it has asked for, or to wait.
int proceed() {
    b3_set(B3_SS, DataSegment);
    b3_set(B3_SP, OwnStack);
    b3_set(B3_DS, DataSegment);
    b3_set(B3_ES, DataSegment);
    b3_set(B3_CS, CodeSegment);
    interruptsOn();
    const bool ended = draw::resume(work.fiber, work.thread);
    work.active = work.thread.pause.what != draw::Pause::Over;
    if (!work.active) resident::runProgram(work.next);
    else if (!ended) draw::carryOut(work.thread);
    return B3_JUMPED;
}
int onTrap(void *) {
    return work.active && draw::arrived(work.thread) ? proceed() : int(B3_NOTMINE);
}
}
}

using namespace films;

bool filmsAt(u16 at, Take take, void *to) { return at == Trap && take({onTrap, nullptr}, to); }
int b3_films_begin(void) {
    work.active = false;
    const Kind *kind = nullptr;
    for (const Kind &k : kinds) if (pc98::begins(b3_ram(CodeSegment, k.frame), FrameBytes) == k.frameBegins) kind = &k;
    if (!kind) return 0;                                       // the game itself
    work.start = readRegisters();
    work.program.reset(kind->make(machine));
    if (!work.program) return 0;
    work.active = true;
    work.movie = kind->make == makeFilms;
    skipNow = machine.maySkip = false;
    work.thread.pause = {};
    work.fiber.start(body, nullptr);
    proceed();
    return 1;
}
int b3_films_frame(void) {
    if (!work.active || !work.program) return 0;
    work.program->frame();
    if (skipping && machine.maySkip && !skipNow && b3_rb(DataSegment, memory::Keys) & 1) skipNow = true;              // Esc
    return 1;
}
void b3_films_skip(int on) { skipping = on; }
void b3_films_translated(int on) { translated = on; }
int  b3_films_active(void) { return work.active; }
int  b3_films_movie(void) { return work.active && work.movie ? wordsBelow ? 2 : 1 : 0; }
void b3_films_loaded(void) { work.active = false; }
