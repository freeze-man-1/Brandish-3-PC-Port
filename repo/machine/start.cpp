// Switching on: what the machine's ROM leaves behind, and the game's BR3.EXE put into its place.
#include "machine.h"
#include "state.h"
#include "../draw/scratch.h"
#include <cstdio>
#include <algorithm>

namespace pc98 {
// Everything the game does is C++. This would be a place of the original that nobody has written: say which, and stop.
void Cpu::nobody() {
    static char what[80];
    std::snprintf(what, sizeof what, "no C++ for %04X:%04X (%02X %02X %02X %02X)", s[CS], ip, rd8(base[CS] + ip), rd8(base[CS] + u16(ip + 1)), rd8(base[CS] + u16(ip + 2)), rd8(base[CS] + u16(ip + 3)));
    stopped = what;
}

namespace {
constexpr u16 kPsp = 0x0B89, kEnvironment = 0x0B84;                       // where the game's own DOS had them; saved games know these places
}  // namespace

bool Machine::start(const Files &game) {
    st = State(); std::memset(mem_, 0, MemorySize); screen.reset(); draw::scratch() = {}; state::now() = {};
    cpu = Cpu(); cpu.mem = mem_; due_ = 0; heardTo_ = 0; heard.clear();
    // what the ROM leaves behind
    mem_[0x500] = 3; mem_[0x501] = 0x24; mem_[0x45B] = 0x80; mem_[0x480] = 0x83; mem_[0x488] = 0x60; mem_[0x55C] = 3;   // 640 KB, port 5F, two drives
    const bool ok = exec(game); if (!ok) cpu.stopped = "BR3.EXE is missing or damaged"; cpu.wake = begins; return ok;
}

// EXE file at the place where the game's own DOS puts it: PSP at 0B89
bool Machine::exec(const Files &game) {
    std::vector<u8> b; if (!game.read("BR3.EXE", b) || b.size() < 0x20 || b[0] != 'M' || b[1] != 'Z') return false;
    auto w = [&](size_t at) { return at + 1 < b.size() ? u16(b[at] | b[at + 1] << 8) : u16(0); };
    const u32 head = w(8) * 16u, load = kPsp + 0x10; u32 end = w(4) * 512u - (w(2) ? 512 - w(2) : 0); end = std::min<u32>(end, u32(b.size())); if (head > end) return false;
    std::memcpy(mem_ + load * 16, &b[head], end - head);
    for (int i = 0; i < w(6); i++) { const u32 at = (load + w(w(0x18) + 4 * i + 2)) * 16 + w(w(0x18) + 4 * i); if (at < kRamEnd - 1) { const u16 v = u16(cpu.rd16(at) + load); cpu.wr16(at, v); } }
    u8 *p = mem_ + kPsp * 16; p[0] = 0xCD; p[1] = 0x20; p[2] = 0; p[3] = 0x9F; p[0x2C] = u8(kEnvironment & 0xFF); p[0x2D] = kEnvironment >> 8; p[0x80] = 0; p[0x81] = 13;
    static const char env[] = "COMSPEC=\\BR3.EXE\0PATH=A:\0"; u8 *q = mem_ + kEnvironment * 16; std::memcpy(q, env, sizeof env); q[sizeof env] = 1; q[sizeof env + 1] = 0; std::memcpy(q + sizeof env + 2, "A:\\BR3.EXE", 11);
    st.psp = kPsp; st.dtaSeg = kPsp; st.dtaOff = 0x80;
    cpu.seg(Cpu::DS, kPsp); cpu.seg(Cpu::ES, kPsp); cpu.seg(Cpu::SS, u16(load + w(0x0E))); cpu.r[Cpu::SP] = w(0x10); cpu.seg(Cpu::CS, u16(load + w(0x16))); cpu.ip = Files::foreignStart(b, head) ? 0 : w(0x14);
    cpu.irqOn = true; return true;
}
}  // namespace pc98
