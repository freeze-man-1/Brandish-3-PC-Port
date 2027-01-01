// Creatures that belong to one map or a few: programs 11 to 16. Rolling boulders, what flies out of walls, and small things.
#include "mapcreatures.h"

namespace rules {
namespace {
bool itsTurn(Creature &m) {
    if (!(--m.wait & 0x80)) return false;
    m.wait = m.pace;
    return true;
}

// ---- boulders

struct Boulder {
    enum { Breaks, TurnsRound, TurnsAside } atWall = Breaks;
    u8 stopsAt;                               // the program of the thing that stops it, 0: nothing does
    bool sparesOthers = true;                 // boulders do not crush each other
    u16 weight = 999;
    void (*passes)(Game &, const Creature &) = nullptr;       // what it sets off on its way
    u8 fills = 0;                             // the height of a hole in which it stays
};
constexpr u8 StandsStill = 2, Holds = 3;      // heights: a plate that is up, and one that is down

// A plate under a rolling boulder: it goes down, once.
bool pressPlate(Game &g, u16 square, u8 priority = 4) {
    if (heightOf(g, cellOfSquare(square)) != StandsStill) return false;
    setGround(g, cellOfSquare(square), Holds << 2);
    if (priority) playSound(g, 0x18, priority);
    return true;
}
// Another boulder starts to roll.
void setOff(Game &g, u16 square, int which) { if (pressPlate(g, square)) g.creatures[which].program = 11; }
// The how-manieth of these squares of the map is it? -1: none.
int whichSquare(const Game &g, const Creature &m, int first, int count) {
    for (int i = 0; i < count; i++) if (g.eventSquares[first + i] == word(m.place)) return i;
    return -1;
}
void passes14(Game &g, const Creature &m) {
    static constexpr u8 Next[] = {2, 1, 4, 5, 6, 3};
    if (const int i = whichSquare(g, m, 1, 6); i >= 0) setOff(g, word(m.place) >> 2, Next[i]);
}
void passes15(Game &g, const Creature &m) {   // the squares after the first two lead nowhere in the original
    const int i = whichSquare(g, m, 15, 2);
    if (i == 0) setOff(g, word(m.place) >> 2, 2);
    if (i != 1 || !pressPlate(g, word(m.place) >> 2, 0)) return;
    for (u16 square : {0x60E, 0x80E, 0x810}) setGround(g, cellOfSquare(square), 0x34);
    playSound(g, 0x1A, 5);
}
void passes32(Game &g, const Creature &m) {
    const u16 square = word(m.place) >> 2;
    switch (whichSquare(g, m, 0, 11)) {
    case 7: setOff(g, square, 1); break;
    case 8: setOff(g, square, 2); break;
    case 9:
        if (pressPlate(g, square, 6) && heightOf(g, cellOfSquare(0x403)) == ClosedDoor) moveDoor(g, 0x403, 2);
        break;
    case 10: if (pressPlate(g, square)) g.creatures[3].program = g.creatures[4].program = 12; break;
    }
}
void passes38(Game &g, const Creature &m) {
    if (const int i = whichSquare(g, m, 19, 6); i >= 0) setOff(g, word(m.place) >> 2, 6 + i);
}
void passes59(Game &g, const Creature &m) {
    static constexpr u8 Next[] = {0, 1, 2, 4, 9, 6, 5, 8, 7};
    const int i = whichSquare(g, m, 0, 9);
    if (i <= 0) return;
    const u16 square = word(m.place) >> 2;
    setOff(g, square, Next[i]);
    if (i == 2) setOff(g, square >> 2, 3);    // the original divides once too often and asks another square
}
void fillHole(Game &g, Creature &m) {
    vanish(m);
    setGround(g, cellOfSquare(word(m.place) >> 2), 0x4C);
    playSound(g, 14, 5);
}
void boulder(Game &g, Creature &m, const Boulder &b) {
    enum : u8 { Struck_ = 0x08, Trembling = 0x10, AtWall = 0x20 };       // bits of its action
    constexpr u8 Rolling = 11, OtherKind = 12, Rubble = 18, ThinWall = 0x36;
    g.looker = g.address(&m);
    m.state &= ~Frozen;
    if (m.action & Struck_) {                 // the ground trembles for two steps
        g.quakeTime = 2;
        m.action = (m.action & ~Struck_) | Trembling;
        if (m.action & AtWall) return;
    } else if (m.action & Trembling) {
        g.quakeTime = 0;
        m.action &= ~Trembling;
        if (m.action & AtWall) {
            if (b.atWall == Boulder::Breaks) { m.program = Rubble; return; }
            u8 direction = m.facing ^ 2;
            if (b.atWall == Boulder::TurnsAside) {
                const u8 left = (m.facing - 1) & 3;
                if (!shutAhead(g, m, left)) direction = left;
                else if (!shutAhead(g, m, left ^ 2)) direction = left ^ 2;
            }
            m.facing = direction & 3;
            m.pace = 3;
            return;
        }
    }
    auto crush = [&](Creature &v) {
        if (v.program == b.stopsAt && b.stopsAt) return;
        if (v.program == Rolling && b.sparesOthers) return;
        if (v.program == OtherKind && b.atWall != Boulder::Breaks) return;
        harm(g, v, b.weight);
    };
    auto strikeWall = [&] {
        g.quakeTime = 1;
        m.action |= Struck_ | AtWall;
        playSound(g, 0x1C, 4);
    };
    if (Creature *v = creatureOver(g, m)) crush(*v);
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;                          // faster with every step
    if (m.pace) m.pace--;
    m.picture = (m.picture + 1) & 3;
    if (b.passes) b.passes(g, m);
    if (m.action & 7) advance(g, m, 0);
    else {
        if (b.fills && heightAt(g, m.place) == b.fills) return fillHole(g, m);
        Place p;
        if (!squareAhead(g, m, m.facing, p)) return strikeWall();
        const u8 height = heightAt(g, p);
        if (height == ThinWall) {             // it goes through
            setGround(g, cellOf(p), 0x44);
            playSound(g, 0x1C, 4);
            g.quakeTime = 1;
            m.action |= Struck_;
        } else if (height >= g.walkLimit) return strikeWall();
        const Creature *next = creatureAhead(g, m, m.facing);
        const bool stopped = next && b.stopsAt && next->program == b.stopsAt;
        if (stopped && b.atWall != Boulder::Breaks) return strikeWall();
        if (!stopped) {
            playSound(g, 0x19, 3);
            advance(g, m, 0);
        }
    }
    if (Creature *v = creatureOver(g, m)) {
        if (b.stopsAt && b.atWall != Boulder::Breaks && v->program == b.stopsAt) return strikeWall();
        crush(*v);
    }
    const Place here = m.place;               // and who is a quarter of a square further
    m.place = here + g.steps[m.facing & 3];
    Creature *v = creatureOver(g, m);
    m.place = here;
    if (v) crush(*v);
}

// ---- out of the wall

enum class Dart { Plain, Poisoned, Silent };
void dart(Game &g, Creature &c, Dart kind, u8 poisonedFor = 0) {
    if (kind == Dart::Silent) c.picture ^= c.kind == 0x10 ? 4 : 1;
    Creature *v = flight(g, c, {.flickers = false, .mirrored = false, .anybody = true});
    if (!v) return;
    if (v->traits & Untouchable) return vanish(c);
    const u16 before = v->life;
    const Hit h = strike(g, c, *v, c.power());
    if (kind != Dart::Silent) blowSound(g, h);
    if (v != &g.hero) showGauge(g, *v);
    else if (kind == Dart::Poisoned && v->life != before) poison(g, *v, poisonedFor);
    vanish(c);
}

// ---- small things

void blinks(Creature &m) { if (itsTurn(m)) m.picture ^= 1; }
void flame(Game &g, Creature &m) {            // flickers twice as fast in every other frame
    if (gone(g, m)) return;
    if (m.wait & 1) m.picture ^= 1;
    blinks(m);
}
void rises(Game &g, Creature &m) {            // stirs until its picture is 2, then it is out of the way
    g.looker = g.address(&m);
    if (!itsTurn(m)) return;
    m.state &= ~Guarding;
    if (m.picture == 2) { m.state &= ~Posing; m.mode |= 0x20; }
    else { m.state |= Posing; m.picture ^= 1; }
}
void onlooker(Game &g, Creature &m) {
    if (gone(g, m) || !itsTurn(m)) return;
    m.picture ^= 1;
    m.facing = directionToHero(g, m);
    m.state &= ~(Frozen | Guarding | Posing);
}
void becomes(Game &g, Creature &m) {          // four pictures, then another creature: `magic` says which
    g.looker = g.address(&m);
    if (++m.picture != 4) return;
    m.kind = m.magic >> 8;
    m.program = u8(m.magic);
    m.picture = 0;
}
void rumble(Game &g) { if (g.quakeTime) { playSound(g, 14, 5); g.quakeTime--; } }
void burst(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (itsTurn(m) && ++m.picture >= 4) vanish(m);
}
void driftsAway(Game &g, Creature &m) {
    if (!itsTurn(m)) return;
    if (!--m.life) return vanish(m);
    glide(g, m, 0);
    m.picture = (m.picture + 1) & 3;
}
void slantingDrift(Game &g, Creature &m) {    // looks north for a wall, but flies north-east or south-west
    g.looker = g.address(&m);
    if (!itsTurn(m)) return;
    m.picture ^= 1;
    if (!phaseOf(m) && shutToFliers(g, m, 0)) return vanish(m);
    m.place = m.place + g.steps[g.events[5] ? 6 : 4];
}
void fireOnGround(Game &g, Creature &c) {     // burns from the front, whoever stands in it
    if (Creature *v = creatureOver(g, c)) {
        const u8 facing = c.facing;
        c.facing = v->facing;
        castAt(g, c, *v, c.power());
        c.facing = facing;
    }
    c.picture ^= 1;
    if (!--c.wait) vanish(c);
}
void barrel(Game &g, Creature &m) {           // leaves what was in it
    g.looker = g.address(&m);
    if (m.life) return;
    const u16 square = word(m.place) >> 2;
    setGround(g, (square >> 8) * 32 + (square & 0xFF), 0xA4);
    const bool full = m.flags & 1;
    vanish(m);
    if (!full) return;
    GroundItem &i = groundPlace(g);
    const u8 uses = m.leaves >> 8;
    i.slot = {u8(m.leaves), uses, 0, uses};
    i.place = m.target;
}
void bat(Game &g, Creature &m) {
    constexpr u8 Harmless = 12;
    if (gone(g, m) || !itsTurn(m)) return;
    m.state &= ~Frozen;
    if (Creature *prey = m.program == Harmless ? nullptr : preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return step(g, m, 0);
        flyOn(g, m);
    }
    else if (m.action & 7) return step(g, m, 0);
    if (!(m.action & 7)) flyAround(g, m);
}
// Meant to keep away from the hero; but like the champions it is told of no open side and only wanders.
void shyOne(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); if (!(before & 1)) m.picture++; return; }
    if (distanceToHero(g, m.place) >= 8) { m.facing = directionToHero(g, m); return; }
    switch (wander(g, m)) {
    case Walk::Turned: return;
    case Walk::TurnedAtCorner: step(g, m, 0); m.mode &= ~HasTurned; break;
    case Walk::Moved: break;
    }
    m.picture |= 1;
}

// ---- fire and ice of one map, which also changes what it hits at the end of its way

constexpr u8 LastsLonger = 0x18;              // fire of a smaller kind than this flies on through whom it has hit
constexpr u8 Hatch = 0x2C, Grate = 0x1B, Torch = 0x2A, Statue = 0x34;                // heights

constexpr Shot Burning{.carriesOn = true, .thaws = true, .anybody = true};
void burnt(Game &g, Creature &c, const Creature &v) {
    if (&v != &g.hero) showGauge(g, v);
    if (c.kind >= LastsLonger) vanish(c);
}
// `atWall`: true if it goes on nevertheless. `first` happens before the harm is done.
void fireBolt(Game &g, Creature &c, bool (*atWall)(Game &, Creature &, u16 square), void (*first)(Game &) = nullptr) {
    const Flown f = fly(g, c, Burning);
    if (f.course == Course::Wall && atWall(g, c, squareAt(f.at))) return;
    if (f.course != Course::Free) return vanish(c);
    if (f.mirror) return burnt(g, c, *f.mirror);
    if (!f.victim) return;
    if (first && f.victim == &g.hero) first(g);
    if (f.victim->traits & HalvesFire && f.victim != &g.hero) return vanish(c);
    castAt(g, c, *f.victim, c.power());
    burnt(g, c, *f.victim);
}
bool shutsHatch(Game &g, u16 square, u8 note) {
    if (isAt(g, square, Hatch)) return false;
    g.events[note] = 0;
    put(g, square, Hatch << 2, 0x2C, 4);
    return false;
}
bool melts10(Game &g, Creature &, u16 square) { return (square == 0x191D || square == 0x1D09) && shutsHatch(g, square, square == 0x191D ? 3 : 4); }
bool opens10(Game &g, Creature &, u16 square) {
    auto grate = [&](u16 there) { if (!isAt(g, there, Grate)) put(g, there, Grate << 2, 0x2C, 4); };
    switch (square) {
    case 0x0C02: return shutsHatch(g, square, 3);
    case 0x141D: return shutsHatch(g, square, 4);
    case 0x1C1D: if (isAt(g, 0x171C, ClosedDoor)) { moveDoor(g, 0x171C, 2); playSound(g, 0x2C, 4); } break;
    case 0x1D09: grate(0x1A0A); break;
    case 0x150A: grate(0x1905); break;
    }
    return false;
}
bool lights11(Game &g, Creature &, u16 square) {
    if (!isAt(g, square, Torch)) return false;
    put(g, square, 0xAC);
    const u16 there = square == 0x1115 ? 0x1015 : square == 0x1511 ? 0x1512 : 0;
    if (there && !isAt(g, there, Brittle)) put(g, there, Brittle << 2, 0x2C, 4);
    return false;
}
bool lights29(Game &g, Creature &c, u16) {
    const u16 square = squareAt(c.target);
    auto closesHole = [&](u16 there) { if (isAt(g, there, Brittle)) { put(g, there, 0x54); put(g, square, 0xE4, 0x11, 8); } };
    switch (square) {
    case 0x1106: if (isAt(g, square, LeverUp)) { put(g, square, 0xE4, 0x14, 8); moveDoor(g, 0x0B09, 2); } break;
    case 0x0504: closesHole(0x0809); break;
    case 0x060E: closesHole(0x0A09); break;
    case 0x0B0B: closesHole(0x0A07); break;
    }
    return false;
}
bool breaks41(Game &g, Creature &, u16 square) {
    if (isAt(g, square, Statue)) { put(g, square, 0xD4); g.out->flash(1); }
    return false;
}
bool breaks42(Game &g, Creature &, u16 square) {              // four statues with a door each, and two groups of four that open something together
    constexpr u8 Broken = Statue + 1;
    if (!isAt(g, square, Statue)) return false;
    put(g, square, Broken << 2);
    auto opens = [&](u16 door) { if (!isAt(g, door, OpenDoor)) moveDoor(g, door, 2); };
    auto allBroken = [&](std::initializer_list<u16> l) { for (u16 s : l) if (!isAt(g, s, Broken)) return false; return true; };
    switch (square) {
    case 0x1908: opens(0x170A); break;
    case 0x190C: opens(0x170E); break;
    case 0x1B08: opens(0x1D0A); break;
    case 0x1B0C: opens(0x1D0E); break;
    case 0x0408: case 0x040C: case 0x0608: case 0x060C: if (allBroken({0x0408, 0x040C, 0x0608, 0x060C})) opens(0x050E); break;
    case 0x1913: case 0x1917: case 0x1B13: case 0x1B17: if (allBroken({0x1913, 0x1917, 0x1B13, 0x1B17})) put(g, 0x1A19, 0x24); break;
    }
    return false;
}
bool bounces35(Game &g, Creature &c, u16 square) {
    if (g.floorTile != 0x10 || !(isAt(g, square, Statue) || isAt(g, square, Statue + 1))) return false;
    c.facing ^= 2;
    c.action ^= 0x80;
    advance(g, c, 0);
    advance(g, c, 0);
    playSound(g, 7, 9);
    c.traits &= ~TeachesHero;
    return true;
}
void wakes35(Game &g) {                       // the hero is hit for the first time: ways open
    if (g.events[3]) return;
    playSound(g, 12, 5);
    for (const u16 *square = reinterpret_cast<const u16 *>(g.memory + 0x2152); *square != 0xFFFF; square++) put(g, *square, 0);
    g.events[3] = 1;
}
void sparingFire(Game &g, Creature &c, bool flickers = true) {                // not for the four who throw it
    Shot s = Burning;
    s.flickers = flickers;
    const Flown f = fly(g, c, s);
    if (f.course != Course::Free) return vanish(c);
    const Creature *v = f.mirror ? f.mirror : f.victim;
    if (!v) return;
    if (f.victim) {
        if (v > g.creatures && v <= g.creatures + 4) return vanish(c);
        castAt(g, c, *f.victim, c.power());
    }
    if (v != &g.hero) showGauge(g, *v);
    vanish(c);
}
void splittingFire(Game &g, Creature &c) {    // near the hero it becomes three
    if (c.picture > 1) {
        c.picture = 3;
        c.program = 16;
        playSound(g, 11, 4);
        for (u8 turn : {-1, 1}) { Creature &e = newEffect(g, c); e.facing = (c.facing + turn) & 3; }
        return;
    }
    c.picture ^= 1;
    if (!phaseOf(c)) {
        const Place p = c.facing == g.hero.facing ? c.place : c.target;
        if (p.x < 0x80 && p.y < 0x80 && heightAt(g, p) < g.flyLimit && distanceToHero(g, p) <= 8) { c.picture = 2; return; }
    }
    sparingFire(g, c, false);
}
void iceBolt(Game &g, Creature &c, void (*atWall)(Game &, Place)) {
    const Flown f = fly(g, c, {.anybody = true});
    if (f.course == Course::Wall) atWall(g, f.at);
    if (f.course != Course::Free) return vanish(c);
    const Creature *seen = f.mirror;
    if (Creature *v = f.victim; v && !(v->traits & HalvesIce)) {
        if (!(v->state & Frozen) && c.traits & TeachesHero) seen = v;
        chill(g, c, *v, 100);
    }
    if (seen && seen != &g.hero) showGauge(g, *seen);
    if (f.mirror || f.victim) vanish(c);
}
void opens43(Game &g, Place at) {
    if (heightAt(g, at) != LeverUp || word(at) != 0x041C) return;
    put(g, squareAt(at), 0xE4, 0x14, 5);
    moveDoor(g, 0x0C03, 2);
}
void turns44(Game &g, Place at) {             // four levers, up or down
    const u8 height = heightAt(g, at);
    if (height != LeverUp && height != LeverUp + 1) return;
    static constexpr u16 Levers[] = {0x1C60, 0x3060, 0x4460, 0x5860};
    for (int i = 0; i < 4; i++) if (word(at) == Levers[i]) { g.events[7] ^= 1 << i; put(g, squareAt(at), (height ^ 1) << 2, 0x14, 5); }
}

// ---- what others send out; it only minds the hero and his companions

constexpr Shot ForPrey{.mirrored = false, .ignoresOthers = true};
void silencer(Game &g, Creature &c) {
    if (c.picture <= 3) {                     // it gathers first, and sometimes it is only a common bolt
        if (++c.picture < 3) return;
        c.picture = 4;
        if (lowRandom(g) <= 0x40) { c.kind = g.boltTemplate.kind; c.picture = 2; c.program = 4; }
        return;
    }
    Creature *v = flight(g, c, ForPrey);
    if (!v) return;
    castAt(g, c, *v, c.power() * 3);
    blowSound(g, Hit::Light);
    if (v == &g.hero) silence(g, *v, 20);
    vanish(c);
}
void slowCloud(Game &g, Creature &c) {        // a quarter of a square in each frame, and it goes on through them
    c.picture = (c.picture + 1) & 3;
    Place at;
    if (course(g, c, at) != Course::Free) return vanish(c);
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v || !isPrey(g, v) || (v == &g.hero && g.heroStep == HeroLeaps)) return;
    v->state &= ~Guarding;
    castAt(g, c, *v, c.power());
    blowSound(g, Hit::Light);
}
void twoBolts(Game &g, Creature &c) {
    constexpr u8 Poisoned = 12;
    Shot s = ForPrey;
    if (c.program == Poisoned) { s.flickers = false; c.picture = (c.picture + 1) & 3; }
    Creature *v = flight(g, c, s);
    if (!v) return;
    if (v->traits & Untouchable) return vanish(c);
    if (c.program == Poisoned) {
        const u16 before = v->life;
        blowSound(g, strike(g, c, *v, c.power()));
        if (v->life != before) poison(g, *v, 10);
    } else {
        v->state &= ~Guarding;
        castAt(g, c, *v, c.power());
        blowSound(g, Hit::Light);
    }
    vanish(c);
}
void throwingBolt(Game &g, Creature &c) {
    Creature *v = flight(g, c, ForPrey);
    if (!v) return;
    const u16 before = v->life;
    castAt(g, c, *v, c.power());
    blowSound(g, Hit::Light);
    if (v == &g.hero && v->life && v->life != before) knockHero(g, c.facing);
    vanish(c);
}
void freezingBolt(Game &g, Creature &c) {     // flies on through them
    Creature *v = flight(g, c, ForPrey);
    if (!v) return;
    v->state &= ~Guarding;
    castAt(g, c, *v, c.power());
    blowSound(g, Hit::Light);
    if (v != &g.hero || !v->life || v->traits & HalvesIce) return;
    v->state |= Frozen;
    v->wait = v->wait > 0xFF - 10 ? 0xFF : v->wait + 10;
}
void snare(Game &g, Creature &c) {
    g.looker = g.address(&c);
    const bool arriving = !(c.action & 7);
    if (arriving && (c.place.x >= 0x80 || c.place.y >= 0x80 || heightAt(g, c.place) >= g.flyLimit)) return vanish(c);
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v) return;
    if (v != &g.hero) { if (arriving) vanish(c); return; }
    if (g.struggles) return vanish(c);
    if (v->action & 7) { calmHero(g); v->place = v->target; explore(g); }
    g.struggles = 6;
    g.snare = g.address(&c);
    c.picture = 6;
    c.program = Afterimage;
    c.wait = 0;
}
// A blade that swings before the hero: seven pictures, the last four frames can hurt.
void blade(Game &g, Creature &c) {
    if (--c.wait & 0x80) return vanish(c);
    static constexpr struct { u8 picture, quarters; } Swing[] = {{5, 0}, {4, 0}, {3, 0}, {2, 0}, {1, 4}, {0, 8}, {1, 12}};
    if (c.wait >= 1 && c.wait <= 7) {
        const auto &s = Swing[c.wait - 1];
        const Place d = g.steps[g.hero.facing & 3];
        c.place = c.target + Place{u8(d.y * s.quarters), u8(d.x * s.quarters)};
        c.picture = s.picture;
    }
    if (c.wait > 3) return;
    Creature *prey = preyAt(g, c.place);
    if (!prey) return;
    prey->state &= ~Guarding;
    castAt(g, c, *prey, c.power());
}

// ---- creatures

// Lies as a thing until somebody wakes it (action 2), then a common fighter.
void riser(Game &g, Creature &m) {
    constexpr u8 Rising = 2;
    constexpr Fighter Blow{.eager = 0x3000, .wait = 1};
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    m.wait = m.pace;
    if (inHerosHands(m)) {
        if (!stillInHands(m)) m.picture = 0;
        else if (!m.wait) m.wait = m.pace;
        return;
    }
    if (doing(m) == Striking) return fighterBlow(g, m, Blow);
    if (doing(m) == Rising) {
        if (const u8 phase = nextPhase(m, 7)) {
            m.picture ^= 1;
            if (phase == 7) { m.picture = 6; m.wait = 1; }
            return;
        }
        m.action = m.picture = 0;
        m.flags &= ~Object;
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    fighterRests(g, m, Blow);
}
// Sends out one of them after the other, unless somebody stands on it or a certain thing lies there.
void grave(Game &g, Creature &m) {
    constexpr u8 Bones = 0x5B, First = 3, Count = 14;
    if (gone(g, m)) return;
    if (!(m.wait & 1)) m.picture ^= 1;
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    if (creatureOver(g, m)) return;
    for (int i = 32; i--;) {
        const GroundItem &item = g.groundItems[i];
        if (item.slot.item & 0x80 || !same(item.place, m.target)) continue;
        if (item.slot.item == Bones) return;
        break;
    }
    for (Creature *c = g.creatures + First; c < g.creatures + First + Count; c++) {
        if (!(c->flags & Free)) continue;
        c->life = c->lifeMax;
        c->place = c->target = m.place;
        c->facing = directionToHero(g, m);
        c->program = 12;
        c->action = 2 << 3;
        c->picture = 8;
        c->flags = (c->flags & ~Free) | Object;
        return;
    }
}
void slowFlier(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!m.life) {
        if (!(m.state & (WasHit | HitHard)) && ++m.picture == 3) dead(g, m);
        return;
    }
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    m.state &= ~Frozen;
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return step(g, m, 0);
        m.mode &= ~HasTurned;
        if (!shutAhead(g, m, m.facing)) { glide(g, m, 0); if (m.action & 7) return; }
        return flyAround(g, m);
    }
    if (m.action & 7) return step(g, m, 0);
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        m.mode &= ~HasTurned;
        return shutAhead(g, m, m.facing) ? flyAround(g, m) : flyOn(g, m);
    }
    if (around && !(around & Behind)) return flySideways(g, m, around);
    flyAround(g, m);
}
void biter(Game &g, Creature &m) {            // flies; the first eight of them throw the hero back
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    if (m.pace) m.picture ^= 1;
    m.wait = 0;
    m.state &= ~Frozen;
    auto meet = [&] {
        if (&m >= g.creatures + 9) {
            m.mode &= ~HasTurned;
            if (!shutAhead(g, m, m.facing)) flyOn(g, m);
            return;
        }
        Creature *prey = preyAhead(g, m);
        if (!prey) return flyOn(g, m);
        strike(g, m, *prey, m.power());
        playSound(g, 4, 5);
        m.wait = 8;
        if (prey == &g.hero) knockHero(g, m.facing);
    };
    auto aside = [&](u8 exits) {
        turnSideways(g, m, exits);
        if (preyAround(g, m) & Ahead) meet(); else flyOn(g, m);
    };
    auto roam = [&] {
        if (m.mode & HasTurned) return flyOn(g, m);
        const u8 forward = aroundOpen(g, m) & (Left | Ahead | Right);
        if (!forward) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return; }
        m.mode |= HasTurned;
        if (forward == Ahead) return flyOn(g, m);
        if (forward != Left && forward != Right && forward & Ahead && chance(g, 70)) return flyOn(g, m);
        aside(forward);
    };
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return step(g, m, 0);
        if (!shutAhead(g, m, m.facing)) { flyOn(g, m); if (m.action & 7) return; }
        return roam();
    }
    if (m.action & 7) return step(g, m, 0);
    const u8 around = preyAround(g, m);
    if (around & Ahead) return meet();
    if (!around || around & Behind) return roam();
    aside(around);
}

// ---- things that happen in a map

void ember(Game &g, Creature &c) {
    if (--c.wait & 0x80) return vanish(c);
    if (c.wait > 1) return;
    Creature *prey = preyAt(g, c.place);
    if (!prey) return;
    prey->state &= ~Guarding;
    strike(g, c, *prey, c.power());
}
void blast(Game &g, Creature &c) {            // breaks the walls that may break
    if (++c.picture != 3) return;
    c.program = c.wait = Afterimage;
    playSound(g, 14, 4);
    const u16 square = squareAt(c.place);
    const u8 *list = g.memory + 0x223F;
    for (int i = 0; i < 30; i++) if ((list[2 * i] | list[2 * i + 1] << 8) == square) { put(g, square, 0x34, 0x1A, 5); break; }
    Creature *prey = preyAt(g, c.place);
    if (!prey) return;
    const u8 guard = prey->state & Guarding;
    prey->state &= ~Guarding;
    strike(g, c, *prey, c.power());
    prey->state |= guard;
}
void pushedRock(Game &g, Creature &m) {       // one square for each push; it fills the hole, and the hero stumbles after it
    constexpr u8 Hole = 13, Sinks = 8;
    if (!m.action) return;
    if (!(m.action & Sinks)) {
        const u8 phase = (m.action + 1) & 3;
        m.picture = phase;
        playSound(g, 0x19, 5);
        step(g, m, 0);
        if (phase) return;
        m.action = 0;
        if (heightAt(g, m.place) != Hole) return;
    }
    fillHole(g, m);
    g.hero.state &= ~Posing;
    g.hero.action = (g.hero.action & 0xC0) | 3;
    refreshEquipment(g);
}
void trembles(Game &g) { if (g.quakeTime) { g.quakeTime--; playSound(g, 14, 5); } }
void heavyDoor(Game &g, Creature &m) {        // three squares wide; the pictures of what comes out are a list in the map's program
    constexpr u16 Pictures = 0xC251;
    constexpr u8 Open = 0x13, Lit = 0x30, Bursts = 5, End = 0xFF;
    trembles(g);
    if (const u8 height = heightOf(g, cellOfSquare(0x1817)); height != Open)
        for (u16 square : {0x1817, 0x1818, 0x1819}) put(g, square, height == Lit ? 0x4C : 0xC0);
    Creature &who = g.creatures[1];
    who.picture = g.code[u16(Pictures + m.wait++)];
    if (who.picture == End) { who.picture = 0; return vanish(m); }
    if (who.picture != Bursts) return;
    Creature &e = newEffect(g, who);
    e.place = e.place + square(g.steps[e.facing & 3]);
    e.picture = 6;
    e.program = e.wait = Afterimage;
}
void shadowOf(Game &g, Creature &c) {         // one step behind, whenever the fifth creature has moved
    const u16 there = word(g.creatures[5].place);
    if (c.drop == there) return;
    c.drop = there;
    const Creature &m = senderOf(g, c);
    c.place = m.place;
    c.target = m.target;
    c.facing = m.facing;
    c.picture = 0;
}
void poisonCloud(Game &g, Creature &c) {
    if (++c.picture == 16) return vanish(c);
    Creature *prey = preyAt(g, c.place);
    if (!prey) return;
    prey->state &= ~Guarding;
    blowSound(g, strike(g, c, *prey, c.power()));
    poison(g, *prey, 10);
}
void spike(Game &g, Creature &c) {
    c.picture |= 1;
    if (--c.wait & 0x80) vanish(c);
    if (Creature *v = creatureOver(g, c); v && isPrey(g, v)) blowSound(g, strike(g, c, *v, c.power()));
}
void crumbling(Game &g, Creature &m) {        // runs under the floor and breaks it, square by square
    constexpr u8 Gap = 0x0F, Pillar = 0x16;
    g.looker = g.address(&m);
    if (g.heroStep != HeroLeaps && !(g.hero.action & 0x1F)) finishStep(g, g.hero);
    if (!(--m.wait & 0x80)) return;
    m.wait = doing(m) ? 0 : m.pace;
    m.state &= ~Frozen;
    if (phaseOf(m)) return advance(g, m, 0);
    const u16 square = squareAt(m.place);
    const u8 height = heightOf(g, cellOfSquare(square));
    if (square == 0x1113 || height == Pillar) return vanish(m);
    if (height != Gap) {
        g.plate.stage = 1;
        g.plate.square = square;
        playSound(g, 0x1A, 6);
    }
    advance(g, m, 0);
}
void fallingFloor(Game &g, Creature &m) {
    static constexpr struct { u8 when; u16 square; } Falls[] = {{0x0A, 0xB1A}, {0x0C, 0x91A}, {0x0E, 0xA1A}, {0x2C, 0xB18}, {0x2E, 0xA17}, {0x30, 0x918}, {0x32, 0xA19}, {0x34, 0xA18}};
    m.wait++;
    for (const auto &f : Falls) if (f.when == m.wait) put(g, f.square, 0x34, 0x1A, 6);
    if (!g.quakeTime) return;
    trembles(g);
    if (m.picture) m.facing ^= 1;
}
void turret(Game &g, Creature &m) {           // comes up, shoots once and goes down again
    constexpr u8 GoesDown = 8;
    g.looker = g.address(&m);
    if (m.action & 7) return step(g, m, 0);
    const bool last = --m.wait & 0x80;
    if (m.action & GoesDown) {
        m.picture = 0;
        if (last) vanish(m);
        else if (m.wait < 2) m.picture = m.wait ? 6 : 7;
    } else if (last) {
        m.action |= GoesDown;
        m.picture = 3;
        m.wait = 15;
    } else if (!m.wait) {
        m.picture = 2;
        Creature &e = newEffect(g, g.boltTemplate);
        e.kind = m.magic >> 8;                // the spell it knows stands where others have their magic
        e.program = u8(m.magic);
        e.picture = 0;
        e.facing = m.facing;
        e.place = e.target = m.place;
        e.setPower(mind(m));
        launch(g, e, 13, 5);
    }
}
void double_(Game &g, Creature &c) {          // of a turret: goes with it, and then on its own
    const Creature &m = senderOf(g, c);
    if (m.flags & Free || (m.program != 15 && m.program != 16)) {
        c.program = 15;
        c.wait = 20;
        c.action = 8;
        c.picture = (c.picture + 1) & 3;
        return;
    }
    c.place = m.place;
    c.target = m.target;
    c.facing = m.facing;
    c.picture = (m.picture + 1) & 3;
}
}

bool mapCreatureWritten(u8 map, u8 number) {
    static constexpr u16 Written[] = {111, 112, 113, 211, 511, 611, 612, 613, 614, 711, 712, 713, 714, 811, 812, 911, 912, 913, 914, 1011, 1013, 1111, 1112, 1113, 1211, 1212, 1213, 1311, 1312, 1313, 1314, 1315, 1411, 1412, 1413, 1511, 1512, 1513, 1611, 1613, 1711, 1811, 1812, 1813, 1911, 2011,
        2111, 2112, 2113, 2211, 2212, 2411, 2511, 2911, 3011, 3012, 3013, 3111, 3211, 3212, 3311, 3411, 3412, 3413, 3414, 3511, 3611, 3612, 3613, 3711, 3712, 3713, 3714, 3811, 3812, 4111, 4112, 4212, 4311, 4312, 4412, 4611, 4612, 4613, 4614, 4615,
        4711, 4811, 4812, 4813, 4814, 4911, 4912, 4913, 5011, 5012, 5111, 5311, 5312, 5313, 5611, 5612, 5613, 5614, 5615, 5616,
        5711, 5712, 5713, 5714, 5715, 5716, 5811, 5812, 5813, 5814, 5815, 5816, 5911};
    for (u16 w : Written) if (w == map * 100 + number) return true;
    return false;
}

bool mapCreature(Game &g, Creature &m, u8 map, u8 number, u16 leftover) {
    using B = Boulder;
    switch (map * 100 + number) {
    case 511: case 3111: boulder(g, m, {.stopsAt = 11}); break;
    case 3212: boulder(g, m, {.atWall = B::TurnsRound, .stopsAt = 12, .sparesOthers = false, .weight = 1000}); break;
    case 3811: boulder(g, m, {.atWall = B::TurnsRound, .stopsAt = 0}); break;
    case 4111: boulder(g, m, {.atWall = B::TurnsRound, .stopsAt = 12}); break;
    case 5012: boulder(g, m, {.atWall = B::TurnsAside, .stopsAt = 12}); break;
    case 1711: case 5111: dart(g, m, Dart::Plain); break;
    case 2011: dart(g, m, Dart::Poisoned, 10); break;
    case 2111: dart(g, m, Dart::Poisoned, 100); break;
    case 4711: dart(g, m, Dart::Silent); break;
    case 2411: case 3011: case 4614: blinks(m); break;
    case 1213: flame(g, m); break;
    case 1911: if (itsTurn(m)) m.facing = (m.facing + 1) & 3; break;
    case 112: rises(g, m); break;
    case 113: onlooker(g, m); break;
    case 5714: becomes(g, m); break;
    case 5815: rumble(g); break;
    case 1313: g.quakeTime++; break;
    case 1513: burst(g, m); break;
    case 2212: driftsAway(g, m); break;
    case 2211: slantingDrift(g, m); break;
    case 5312: fireOnGround(g, m); break;
    case 211: barrel(g, m); break;
    case 3012: case 3013: bat(g, m); break;
    case 4911: shyOne(g, m); break;
    case 1411: boulder(g, m, {.stopsAt = 11, .passes = passes14}); break;
    case 1511: boulder(g, m, {.stopsAt = 11, .passes = passes15}); break;
    case 3211: boulder(g, m, {.stopsAt = 11, .passes = passes32}); break;
    case 5911: boulder(g, m, {.stopsAt = 11, .passes = passes59}); break;
    case 3812: boulder(g, m, {.atWall = B::TurnsRound, .stopsAt = 12, .passes = passes38}); break;
    case 1413: boulder(g, m, {.atWall = B::TurnsRound, .stopsAt = 12, .sparesOthers = false, .weight = 1000, .fills = 13}); break;
    case 1412: pushedRock(g, m); break;
    case 1011: fireBolt(g, m, opens10); break;
    case 1013: fireBolt(g, m, melts10); break;
    case 1111: case 1113: fireBolt(g, m, lights11); break;
    case 2911: fireBolt(g, m, lights29); break;
    case 4112: fireBolt(g, m, breaks41); break;
    case 4212: fireBolt(g, m, breaks42); break;
    case 3511: fireBolt(g, m, bounces35, wakes35); break;
    case 1314: splittingFire(g, m); break;
    case 1315: sparingFire(g, m); break;
    case 4312: iceBolt(g, m, opens43); break;
    case 4412: iceBolt(g, m, turns44); break;
    case 3412: silencer(g, m); break;
    case 3413: slowCloud(g, m); break;
    case 4612: case 4613: twoBolts(g, m); break;
    case 4812: throwingBolt(g, m); break;
    case 4814: freezingBolt(g, m); break;
    case 4813: blade(g, m); break;
    case 4913: snare(g, m); break;
    case 111: fighter(g, m, {.eager = 0x4000, .wait = 1, .alwaysPosing = true, .wieldable = true, .seeksHero = true}); break;
    case 1212: riser(g, m); break;
    case 1211: grave(g, m); break;
    case 1613: return monsterProgram(g, m, 10, 2);
    case 911: biter(g, m); break;
    case 912: slowFlier(g, m); break;
    case 714: ember(g, m); break;
    case 811: g.quakeTime++; playSound(g, 14, 5); break;
    case 1312: blast(g, m); break;
    case 2113: heavyDoor(g, m); break;
    case 3612: shadowOf(g, m); break;
    case 3613: poisonCloud(g, m); break;
    case 3714: spike(g, m); break;
    case 4311: crumbling(g, m); break;
    case 4615: fallingFloor(g, m); break;
    case 5711: if (g.looker = g.address(&m); g.events[3] == 2) { playSound(g, 14, 5); g.quakeTime = (g.quakeTime + 1) & 7; } else m.picture ^= 1; break;
    case 5713: turret(g, m); break;
    case 5716: double_(g, m); break;
    default: return mapFighter(g, m, map * 100 + number, leftover) || mapGuardian(g, m, map * 100 + number) || mapKing(g, m, map * 100 + number);
    }
    return true;
}
}
