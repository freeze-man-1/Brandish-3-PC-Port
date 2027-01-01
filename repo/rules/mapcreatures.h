// Shared by the creatures of single maps (mapcreatures.cpp, mapfighters.cpp).
#pragma once
#include "maps.h"
#include "puzzles.h"
#include "temper.h"

namespace rules {
inline u16 squareAt(Place p) { return word(p) >> 2; }
inline bool isAt(const Game &g, u16 square, u8 height) { return heightOf(g, cellOfSquare(square)) == height; }
inline void put(Game &g, u16 square, u8 tile) { setGround(g, cellOfSquare(square), tile); }
inline void put(Game &g, u16 square, u8 tile, u8 sound, u8 priority) { put(g, square, tile); playSound(g, sound, priority); }
inline Creature &senderOf(Game &g, const Creature &c) { return g.creatureAt(c.caster); }
inline Place ahead(const Game &g, Place p, u8 direction, u8 quarters) {
    const Place d = g.steps[direction];
    return {u8(p.y + d.y * quarters), u8(p.x + d.x * quarters)};
}
inline bool offMap(Place p) { return p.x >= 0x80 || p.y >= 0x80; }

// The one of eight directions that leads there; FF: it is there.
inline u8 eightWays(Place from, Place to) {
    const u8 down = to.y - from.y, across = to.x - from.x;
    if (!down && !across) return 0xFF;
    static constexpr u8 Ways[3][3] = {{7, 0, 4}, {3, 0xFF, 1}, {6, 2, 5}};
    auto side = [](u8 v) { return v == 0 ? 1 : v & 0x80 ? 0 : 2; };
    return Ways[side(down)][side(across)];
}
// Seen by a creature that goes straight: near, in the same row or column, nothing between. Where both are on one square he is east.
inline bool seesHeroNear(Game &g, const Creature &m, u8 farthest, u8 &direction, bool patrol = true) {
    if (distanceToHero(g, m.place) > farthest) return false;
    const u8 down = g.hero.place.y - m.place.y, across = g.hero.place.x - m.place.x;
    if (down && across) return false;
    if (!patrol && !down && !across) direction = 2; else direction = !down ? (across & 0x80 ? 3 : 1) : down & 0x80 ? 0 : 2;
    return heroInLine(g, m) && !g.hiddenTime && !g.dying && (!patrol || doing(g.hero) != Falling);
}

bool mapFighter(Game &, Creature &, int name, u16 leftover);          // mapfighters.cpp; name: map * 100 + program
bool mapGuardian(Game &, Creature &, int name);                     // mapguardians.cpp
bool mapKing(Game &, Creature &, int name);                         // mapkings.cpp
}
