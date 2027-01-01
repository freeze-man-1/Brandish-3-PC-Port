// What the resident part of the game (BIOS.SYS) and the start of each program offer: memory as the programs see it.
#pragma once
#include "../machine/memory.h"
#include <cstdint>

namespace resident {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

struct Address { u16 segment, offset; };

// Real mode memory. Offsets wrap within their segment as they do on the machine.
class Memory {
public:
    explicit Memory(u8 *start) : m_(start) {}
    static u32 linear(u16 segment, u16 offset) { return u32(segment) * 16 + offset; }
    u8 &byte(u16 segment, u16 offset) const { return m_[linear(segment, offset)]; }
    u16 word(u16 segment, u16 offset) const { return u16(byte(segment, offset) | byte(segment, u16(offset + 1)) << 8); }
    void word(u16 segment, u16 offset, u16 v) const { byte(segment, offset) = u8(v); byte(segment, u16(offset + 1)) = u8(v >> 8); }
    u8 *at(u16 segment, u16 offset) const { return m_ + linear(segment, offset); }
    u8 *start() const { return m_; }
private:
    u8 *m_;
};

using memory::ServiceSegment, memory::DataSegment;
constexpr u16 ProgramSegment = memory::CodeSegment;
namespace at = ::memory;                       // where everything is in the data segment
}
