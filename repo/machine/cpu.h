// What is left of the PC-98's processor: its registers, by which some pieces of the game still hand each other values and which
// belong to a saved game.
#pragma once
#include <cstdint>
#include <cstring>

namespace pc98 {

using u8 = std::uint8_t; using s8 = std::int8_t; using u16 = std::uint16_t; using s16 = std::int16_t;
using u32 = std::uint32_t; using s32 = std::int32_t; using s64 = std::int64_t;

struct Cpu {
    enum Reg { AX, CX, DX, BX, SP, BP, SI, DI };
    enum Seg { ES, CS, SS, DS };
    u16 r[8]{}; u16 s[4]{}; u16 ip = 0;
    u16 rest = 2;                                           // the flags but the one that holds the jobs off
    bool irqOn = false;                                     // the jobs may come (Machine::beside)
    bool waits = false;                                     // the game has nothing to do until something else happens; see b3_wait
    u32 base[4]{};                                          // s[] * 16
    const char *stopped = nullptr;                          // why the game has ended
    int (*wake)(void *) = nullptr;                          // who waits and goes on when something has happened; see b3_wake
    u8 *mem = nullptr;

    void seg(int n, u16 v) { s[n] = v; base[n] = u32(v) << 4; }
    u16 flags() const { return u16(rest | (irqOn ? 0x200 : 0)); }
    void flags(u16 f) { irqOn = f & 0x200; rest = u16((f & 0x7DD5) | 2); }
    u8 rd8(u32 a); u16 rd16(u32 a); void wr8(u32 a, u8 v); void wr16(u32 a, u16 v);
    u16 pop() { u16 v = rd16(base[SS] + r[SP]); r[SP] += 2; return v; }
    void nobody();                                          // stops: no C++ for the place CS:IP
};

inline constexpr u32 kRamEnd = 0xA0000;
// Nothing is there behind the game's 640 KB.
inline u8 Cpu::rd8(u32 a) { return a < kRamEnd ? mem[a] : 0; }
inline u16 Cpu::rd16(u32 a) { return u16(rd8(a) | rd8(a + 1) << 8); }
inline void Cpu::wr8(u32 a, u8 v) { if (a < kRamEnd) mem[a] = v; }
inline void Cpu::wr16(u32 a, u16 v) { wr8(a, u8(v)); wr8(a + 1, u8(v >> 8)); }
}  // namespace pc98
