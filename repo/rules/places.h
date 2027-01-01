// Small helpers for places and moves shared by the rule files.
#pragma once
#include "rules.h"
namespace rules {
inline Place operator+(Place p, Place d) { return {u8(p.y + d.y), u8(p.x + d.x)}; }
inline Place square(Place d) { return {u8(d.y * 4), u8(d.x * 4)}; }
inline bool same(Place a, Place b) { return a.x == b.x && a.y == b.y; }
inline u16 word(Place p) { return u16(p.y | p.x << 8); }
inline Place place(u16 w) { return {u8(w), u8(w >> 8)}; }
inline unsigned cellOf(Place p) { return (p.x >> 2) * 32u + (p.y >> 2); }
inline bool settled(const Creature &c) { return same(c.place, c.target); }

// what a creature is doing: bits 3-5 of its action
enum : u8 { Resting = 0, Striking = 1, Pushing = 2, Stepping = 4, Falling = 5, Held = 6, Thrown = 7 };
inline u8 doing(const Creature &c) { return c.action >> 3 & 7; }
constexpr u8 FallingPicture = 0x18;
constexpr u8 Gentle = 0x04, Light = 0x80;     // condition: may be pushed, may be thrown
}
