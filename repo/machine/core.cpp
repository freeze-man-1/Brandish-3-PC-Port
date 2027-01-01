// The machine and what b3game.h offers of it, and who goes on where.
#include "machine.h"
#include "memory.h"
#include "who.h"
using namespace pc98;

extern "C" uint8_t mem[Machine::MemorySize];
uint8_t mem[Machine::MemorySize];
Machine &b3m_machine() { static Machine m(mem); return m; }
Screen &b3m_screen() { return b3m_machine().screen; }

namespace {
constexpr uint16_t Program = memory::CodeSegment;
Machine &machine() { return b3m_machine(); }
// Asks everybody who may know the place, one after the other.
bool ask(uint16_t segment, uint16_t at, Take take, void *to) {
    static constexpr Finder all[] = {cheatsAt, rulesAt, drawingAt, filmsAt, startupAt, programsAt};
    if (segment != Program) return false;
    for (const Finder f : all) if (f(at, take, to)) return true;
    return false;
}
// It has gone on. false: it was not for it.
bool applied(int answer) {
    Cpu &c = machine().cpu;
    if (answer == B3_NOTMINE) return false;
    if (answer == B3_RET) c.ip = c.pop();
    return true;
}
}
bool Machine::goOn() {
    if (const b3_fn fn = cpu.wake) { cpu.wake = nullptr; if (applied(fn(nullptr))) return true; }
    return ask(cpu.s[Cpu::CS], cpu.ip, [](Who w, void *) { return applied(w.fn(w.user)); }, nullptr);
}

extern "C" {
void b3m_stop(const char *why) { machine().cpu.stopped = why; }

int b3_known(uint16_t segment, uint16_t at) { return ask(segment, at, [](Who, void *) { return true; }, nullptr); }
b3_fn b3_who(uint16_t segment, uint16_t at, void **user) {
    Who found{};
    ask(segment, at, [](Who w, void *to) { *static_cast<Who *>(to) = w; return true; }, &found);
    *user = found.user;
    return found.fn;
}

uint16_t b3_get(int r) {
    const Cpu &c = machine().cpu; if (r < 8) return c.r[r];
    return r < B3_IP ? c.s[r - B3_ES] : r == B3_IP ? c.ip : c.flags();
}
void b3_set(int r, uint16_t v) { Cpu &c = machine().cpu; if (r < 8) c.r[r] = v; else if (r < B3_IP) c.seg(r - B3_ES, v); else if (r == B3_IP) c.ip = v; else c.flags(v); }
uint8_t b3_rb(uint16_t s, uint16_t o) { return machine().cpu.rd8(u32(s) * 16 + o); }
uint16_t b3_rw(uint16_t s, uint16_t o) { return u16(b3_rb(s, o) | b3_rb(s, u16(o + 1)) << 8); }
void b3_wb(uint16_t s, uint16_t o, uint8_t v) { machine().cpu.wr8(u32(s) * 16 + o, v); }
void b3_ww(uint16_t s, uint16_t o, uint16_t v) { b3_wb(s, o, u8(v)); b3_wb(s, u16(o + 1), u8(v >> 8)); }
uint8_t *b3_ram(uint16_t s, uint16_t o) { const u32 a = u32(s) * 16 + o; return a < kRamEnd ? mem + a : nullptr; }
const uint8_t *b3_kanji(uint16_t j) { return machine().screen.character(j); }
uint8_t b3_dots(int plane, uint16_t at) { return machine().screen.read(Screen::Plane(plane), at); }
void b3_put_dots(int plane, uint16_t at, uint8_t dots) { machine().screen.write(Screen::Plane(plane), at, dots); }
void b3_draw_page(int page) { machine().screen.drawPage(u8(page)); }
void b3_text_cell(uint16_t cell, uint16_t character) { machine().screen.text(cell, character); }
void b3_wait() { machine().cpu.waits = true; }

void b3_wake(b3_fn fn) { machine().cpu.wake = fn; }
}
