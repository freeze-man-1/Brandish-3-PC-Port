// Who stands where, and how everything on the map moves.
#include "places.h"

namespace rules {
constexpr u8 NotSeen = 7;                     // marks in the hero's map
constexpr u8 SeenFloor = 0x80, SeenLowWall = 0x81, SeenWall = 0x88;

// ---- looking

namespace {
bool ahead(const Game &g, const Creature &c, u8 direction, Place &out) {
    out = c.place + square(g.steps[direction]);
    return out.x < 0x80 && out.y < 0x80;
}

// A hero falling through the floor is in nobody's way.
Creature *inTheWay(Game &g, Creature *c) { return c == &g.hero && doing(g.hero) == Falling ? nullptr : c; }

Creature *occupant(Game &g, const Creature &except, Place p, u8 ignored) {
    for (Creature *o = g.creatures; o < g.creatures + 32; o++)
        if (o != &except && !(o->flags & ignored) && (same(o->target, p) || same(o->place, p))) return inTheWay(g, o);
    return nullptr;
}

bool barrier(Game &g, Place p, u8 limit) {
    u8 height = g.ground[cellOf(p)] >> 2;
    return g.out->mapBlocks(height, p) || height >= limit;
}
}

Creature *creatureAhead(Game &g, const Creature &c, u8 direction) {
    Place p;
    if (!squareAhead(g, c, direction, p)) return nullptr;
    for (Creature *o = g.creatures; o < g.creatures + 32; o++)
        if (o != &c && !(o->flags & (Free | Passive)) && same(o->target, p)) return o;
    return nullptr;
}

// Anything alive comes before a chest on the same square; of several chests the last counts.
Creature *thingAhead(Game &g, const Creature &c, u8 direction) {
    Place p;
    Creature *chest = nullptr;
    if (!squareAhead(g, c, direction, p)) return nullptr;
    for (Creature *o = g.creatures; o < g.creatures + 48; o++)
        if (o != &c && !(o->flags & Free) && !(o->mode & 2) && same(o->target, p)) {
            if (!(o->flags & Object)) return o;
            chest = o;
        }
    return chest;
}

GroundItem *itemAhead(Game &g, const Creature &c, u8 direction) {
    Place p;
    if (squareAhead(g, c, direction, p))
        for (GroundItem *i = g.groundItems + 31; i >= g.groundItems; i--)
            if (!(i->slot.item & 0x80) && same(i->place, p)) return i;
    return nullptr;
}

Creature *creatureOver(Game &g, const Creature &c) { return occupant(g, c, c.place, Free | Passive); }
Creature *creatureAt(Game &g, const Creature &except, Place p) { return occupant(g, except, p, Free | Object); }

bool effectAt(const Game &g, const Creature &except, Place p) {
    for (const Creature *e = g.effects; e < g.effects + 16; e++)
        if (e != &except && !(e->flags & (Free | Passive)) && same(e->target, p)) return true;
    return false;
}

bool wallAhead(Game &g, const Creature &c, u8 direction) {
    Place p;
    return !squareAhead(g, c, direction, p) || effectAt(g, c, p) || barrier(g, p, g.walkLimit);
}

bool cliffAhead(Game &g, const Creature &c, u8 direction) {
    Place p;
    return !squareAhead(g, c, direction, p) || barrier(g, p, g.flyLimit);
}

bool shutAhead(Game &g, const Creature &c, u8 direction) {
    if (wallAhead(g, c, direction)) return true;
    Place p;
    squareAhead(g, c, direction, p);
    u8 height = g.ground[cellOf(p)] >> 2;
    if (height == 1 || height == 2 || (height >= 4 && height <= 6)) return true;
    Trap ignored;
    if (g.out->mapTrap(c, height, word(p), ignored)) return true;
    return !(c.mode & 0x10) && (height == 7 || height == 8);
}

// Notes everything about the square in front.
void lookAhead(Game &g, Creature &c) {
    Place p;
    g.looker = g.address(&c);
    if (!squareAhead(g, c, c.facing, p)) {
        g.aheadTile = u8(g.borderTile << 2) | g.borderTile << 8;
        g.aheadCell = g.targetPlace = g.target = g.aheadItem = 0;
        return;
    }
    const u8 tile = g.ground[cellOf(p)];
    g.aheadTile = tile | tile >> 2 << 8;
    g.aheadCell = cellOf(p);
    g.targetPlace = word(p);
    g.aheadSquare = p.y >> 2 | p.x >> 2 << 8;
    auto addressOf = [&](const auto *o) { return u16(o ? g.address(o) : 0); };
    Creature *victim = creatureAhead(g, c, c.facing);
    if (victim && (victim->flags & Object || victim->life == 0)) victim = nullptr;
    g.target = addressOf(victim);
    g.aheadThing = addressOf(thingAhead(g, c, c.facing));
    g.aheadItem = addressOf(itemAhead(g, c, c.facing));
}

bool onScreen(const Game &g, Place p) {
    const Place shift = g.viewShift[g.hero.facing];
    auto inside = [](u8 at, u8 first) {
        if (at & 0x80) at = 0x7F;
        int d = at - int8_t(first);
        return d >= 0 && int8_t(d) < 0x18;
    };
    return inside(p.x + shift.x, g.view.x) && inside(p.y + shift.y, g.view.y);
}

// ---- moving

namespace {
u8 phaseOf(const Creature &c) { return c.action & 3; }

// Sets out in a direction, or goes on. Returns the direction of the move.
u8 beginMove(Creature &c, u8 direction) {
    c.action = u8(direction << 6 | (c.action & 0x3C)) + 1;
    return direction & 3;
}
u8 continueMove(Creature &c) {
    c.action = (c.action & 0xFC) | ((phaseOf(c) + 1) & 3);
    return c.action >> 6;
}

void walkingHero(Game &g) {
    g.heroMoved = 1;
    g.heroStill = 0;
    g.hero.picture = (g.hero.picture + 1) & 3;
}

void moved(Game &g, Creature &c) {
    if (&c != &g.hero) return;
    walkingHero(g);
    if (phaseOf(c) == 0) finishStep(g, c);
}
}

void advance(Game &g, Creature &c, u8 turn) {
    if (phaseOf(c)) c.place = c.place + g.steps[continueMove(c)];
    else {
        u8 direction = beginMove(c, c.facing + turn);
        c.target = c.place + square(g.steps[direction]);
        c.place = c.place + g.steps[direction];
    }
    if (phaseOf(c) == 0) c.target = c.place;
    moved(g, c);
}

void step(Game &g, Creature &c, u8 turn) {
    if (phaseOf(c)) c.place = c.place + g.steps[continueMove(c)];
    else {
        u8 direction = c.facing + turn;
        if (creatureAhead(g, c, direction) || wallAhead(g, c, direction)) return;
        direction = beginMove(c, direction);
        c.target = c.place + square(g.steps[direction]);
        c.place = c.place + g.steps[direction];
    }
    moved(g, c);
}

void glide(Game &g, Creature &c, u8 turn) {
    if (phaseOf(c)) c.place = c.place + g.steps[continueMove(c)];
    else {
        u8 direction = c.facing + turn;
        if (cliffAhead(g, c, direction)) return;
        direction = beginMove(c, direction);
        c.target = c.place + square(g.steps[direction]);
        c.place = c.place + g.steps[direction];
    }
    moved(g, c);
}

// The square in between must be low enough and hold nobody but creatures that can be jumped over.
void leap(Game &g, Creature &c, u8 turn) {
    if (phaseOf(c)) {
        Place d = g.steps[continueMove(c)];
        c.place = c.place + d + d;
    } else {
        const Place from = c.target = c.place;
        u8 direction = c.facing + turn;
        const Place one = square(g.steps[direction & 3]);
        if (cliffAhead(g, c, direction)) return;
        c.place = from + one;
        const Creature *under = creatureOver(g, c);
        if ((under && under->flags & Tall) || creatureAhead(g, c, direction) || wallAhead(g, c, direction)) { c.place = from; return; }
        c.target = c.place + one;
        Place d = g.steps[beginMove(c, direction)];
        c.place = from + d + d;
    }
    if (&c != &g.hero) return;
    walkingHero(g);
    if (phaseOf(c) == 2) explore(g);
    else if (phaseOf(c) == 0) finishStep(g, c);
}

void turnBy(Game &g, Creature &c, u8 turn) {
    c.facing = (c.facing + turn) & 3;
    if (&c == &g.hero) g.out->drawMap();
}

// The eight squares around the hero enter his map.
void explore(Game &g) {
    if (g.quietMove) return;
    for (int i = 0; i < 8; i++) {
        Place p;
        if (!ahead(g, g.hero, (g.hero.facing + i) & 7, p)) continue;
        u8 height = g.ground[cellOf(p)] >> 2, &mark = g.seen[cellOf(p)];
        if ((mark & 0x7F) == NotSeen) mark = height < g.walkLimit ? SeenFloor : height < g.flyLimit ? SeenLowWall : SeenWall;
        else mark |= 0x80;
    }
    g.out->drawMap();
}

bool stepOnTrap(Game &g, const Creature &c, Place p) {
    u8 height = g.ground[cellOf(p)] >> 2;
    if (height >= 0x0A && height <= 0x0C) {   // a pit cover gives way
        g.plate.stage = 1;
        g.plate.square = word(c.place) >> 2;
        playSound(g, 0x1A, 6);
        g.trap = {10, 0xFFFF, 10};
    }
    Trap t;
    if (!g.out->mapTrap(c, height, word(p), t)) return false;
    g.trap = {u16(t.map == 0xFFFF ? t.place : 1), t.map, t.place};
    return true;
}

// Whatever the hero was doing is over.
void calmHero(Game &g) {
    Creature &h = g.hero;
    h.action &= 0xC0;
    h.picture = 0;
    h.state &= ~(Posing | Guarding);
    h.flags &= ~Passive;
    h.traits &= ~Untouchable;
    g.heroStep = g.aiming = 0;
}

void finishStep(Game &g, Creature &c) {
    if (&c == &g.hero) explore(g);
    if (!stepOnTrap(g, c, c.target)) return;
    calmHero(g);
    c.action = (c.action & 0xC0) | Falling << 3 | 1;
    c.wait = 0;
    c.picture = FallingPicture;
    if (!g.quietMove) g.trapState = 0x89;
}

// Pushes a creature half a square on its way to the next one.
void knock(Game &g, Creature &v, u8 direction) {
    v.place = v.target;
    v.action &= 0xC0;
    v.picture = 0;
    v.state &= ~(Posing | Guarding);
    if (creatureAhead(g, v, direction) || shutAhead(g, v, direction)) return;
    u8 turn = (direction - v.facing) & 3;
    step(g, v, turn);
    step(g, v, turn);
    v.condition |= 8;
}

// ---- jumping

// Two squares if possible, else one, else on the spot. Out of a fall, one square at the most.
void jump(Game &g, u8 keys) {
    if (keys & 4) return;
    Creature &h = g.hero;
    auto airborne = [&](u8 kind) {
        h.picture = 0x14;
        h.action = (h.action & 0xC7) | Stepping << 3;
        g.heroStep = kind;
        return phaseOf(h) != 0;
    };
    const bool falling = doing(h) == Falling;
    int squares = 0;
    if (falling) { h.action &= 0xF8; step(g, h, 0); squares = airborne(2); }
    else {
        leap(g, h, 0);
        if (airborne(3)) squares = 2;
        else { step(g, h, 0); squares = airborne(1); }
    }
    if (squares) g.stepsTaken += squares;
    else h.action |= 5;
}
}
