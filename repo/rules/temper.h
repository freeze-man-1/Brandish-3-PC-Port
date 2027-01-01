// What the programs of monsters have in common: phases of an action, blows, missiles, walking and flying about.
#pragma once
#include "places.h"

namespace rules {
inline u8 phaseOf(const Creature &c) { return c.action & 3; }
inline u8 heightAt(const Game &g, Place p) { return g.ground[cellOf(p)] >> 2; }
inline void vanish(Creature &c) { c.flags |= Free; }
inline u8 lowRandom(Game &g) { return u8(randomWord(g)); }

enum : u8 { Right = 1, Ahead = 2, Left = 4, Behind = 8 };         // around it, as preyAround tells
constexpr u8 HasTurned = 1, HalvesBlast = 0x20;
constexpr u8 GuardPose = 6, ParryPose = 7;
constexpr u8 Afterimage = 1;                                      // program of a picture that fades

// Dead ones leave; the others wait for their next move.
inline bool dead(Game &g, Creature &m) {
    if (m.life || m.state & (WasHit | HitHard)) return false;
    die(g, m);
    return true;
}
inline bool gone(Game &g, Creature &m) { g.looker = g.address(&m); return dead(g, m); }
inline bool ready(Creature &m, u8 ended) {
    if (!(--m.wait & 0x80)) return false;
    m.wait = m.pace;
    m.state &= ~ended;
    return true;
}
inline void begin(Creature &m, u8 what, u8 phase = 0) { m.action = (m.action & 0xC0) | what << 3 | phase; }

inline void blowSound(Game &g, Hit h) { h == Hit::Heavy ? playSound(g, 4, 6) : playSound(g, 3, 5); }
inline Hit hit(Game &g, Creature &m, Creature &prey) {
    const Hit h = strike(g, m, prey, m.power());
    blowSound(g, h);
    return h;
}

inline Creature &missile(Game &g, const Creature &m, u8 picture, u8 program) {
    Creature &e = newEffect(g, g.boltTemplate);
    e.kind = m.kind;
    e.picture = picture;
    e.program = program;
    e.facing = m.facing;
    e.place = m.place;
    return e;
}
inline void launch(Game &g, Creature &e, u8 sound, u8 priority) {
    advance(g, e, 0);
    advance(g, e, 0);
    playSound(g, sound, priority);
}
// The trace of a weapon, some quarters of a square ahead.
inline void trace(Game &g, const Creature &m, u8 picture, int quarters, u8 wait) {
    Creature &e = missile(g, m, picture, Afterimage);
    e.wait = wait;
    while (quarters--) e.place = e.place + g.steps[m.facing & 3];
}

inline u16 mind(const Creature &m) { return m.intellect | m.intellectPart << 8; }

// Fire on a square and on the four around it, for `caster`; the squares count from where `m` stands.
inline void burstAt(Game &g, const Creature &m, u16 caster, Place centre, u16 power) {
    Creature &t = g.novaTemplate;
    t.caster = caster;
    t.setPower(power);
    t.picture = t.wait = 4;
    t.program = 5;
    t.place = t.target = centre;
    t.facing = m.facing;
    t.traits &= ~(TeachesHero | IsMagic);
    newEffect(g, t);
    t.picture = 6;
    for (int i = 0; i < 4; i++) {
        const u8 direction = (m.facing + i) & 3;
        t.facing = direction ^ 2;
        Place p;
        if (!squareAhead(g, m, direction, p)) continue;
        t.place = t.target = p;
        newEffect(g, t);
    }
}
inline void burst(Game &g, Creature &m, u16 power) { burstAt(g, m, g.address(&m), m.place, power); }

// ---- going about

enum class Gait { Even, Odd };                // in which quarters of a step the other foot is ahead
inline void walkOn(Game &g, Creature &m, Gait gait = Gait::Even) {
    const u8 before = m.action;
    step(g, m, 0);
    m.picture = (before & 1) == (gait == Gait::Odd);
}
// Some go on at once when they have turned at a corner, others stop there for a moment.
// True if it went.
inline bool stroll(Game &g, Creature &m, bool goesOn, bool remembers = false) {
    if (!remembers) m.mode &= ~HasTurned;     // so most choose anew after every step
    switch (wander(g, m)) {
    case Walk::Turned: return false;
    case Walk::TurnedAtCorner: if (!goesOn) return false; step(g, m, 0); break;
    case Walk::Moved: break;
    }
    m.picture |= 1;
    return true;
}
// Prey beside it or behind it, but not ahead: it turns. False: there is none at all.
inline bool turnToPrey(Game &g, Creature &m, u8 around) {
    if (!around) return false;
    if (around & Behind) turnAtRandom(g, m);
    else turnAtCorner(g, m, around);
    return true;
}
inline bool roomBehind(Game &g, Creature &m) {
    const u8 back = m.facing - 2;
    return !creatureAhead(g, m, back) && !shutAhead(g, m, back);
}
inline void stepBack(Game &g, Creature &m) {
    if (!roomBehind(g, m)) return;
    step(g, m, 2);
    m.action |= Pushing << 3;
    m.wait = 0;
}

// Does it see the hero along a row or column? The direction to him.
inline bool heroCanBeSeen(const Game &g) { return !g.dying && !g.hiddenTime && doing(g.hero) != Falling; }
inline bool seesHero(Game &g, const Creature &m, u8 nearest, u8 farthest, u8 &direction) {
    const u8 distance = distanceToHero(g, m.place);
    if (distance < nearest || distance > farthest || g.dying) return false;
    const u8 down = g.hero.place.y - m.place.y, across = g.hero.place.x - m.place.x;
    if (down && across) return false;
    direction = across == 0 ? (down & 0x80 ? 0 : 2) : across & 0x80 ? 3 : 1;
    return heroInLine(g, m) && heroCanBeSeen(g);
}

// Held or thrown by the hero (seven phases), then as before. `after` is what it does when it is free again.
inline bool inHerosHands(Creature &m) {
    const u8 now = doing(m);
    if (now != Held && now != Thrown) return false;
    m.wait = 0;
    const u8 phase = (m.action + 1) & 7;
    m.action = (m.action & 0xF8) | phase;
    switch (phase) {
    case 1: m.state |= Posing; m.wait = now == Thrown ? 1 : 9; return true;
    case 2:
        m.state &= ~Posing;
        if (now == Thrown) { m.wait = 2; m.picture = 4; }
        return true;
    case 3: if (now == Thrown) { m.picture = 5; return true; }
    }
    m.action &= 0xC0;
    return true;
}
inline bool stillInHands(const Creature &m) { return m.action & 0x38; }

// ---- the common fighter

struct Fighter {
    int eager;                                // strikes at prey ahead if a random word is not above this,
    bool lowByte = false;                     // or only its lower half
    bool always = false;                      // no luck needed
    bool noRest = false;                      // no pause after the blow
    u8 firstPhase = 1, firstWait = 0;         // of the blow, which lands in its third phase
    u8 rest = 2;                              // frames more than usual after a blow
    u8 wait = 0;                              // frames for each phase of the blow
    u8 landingWait = 0;                       // the same for the phase in which it lands
    u8 fixedPicture = 0;                      // one picture for the whole blow
    bool alwaysPosing = false, everyPhaseHits = false;
    bool goesOn = false;                      // does not stop at corners
    bool guards = false;                      // raises its shield when it does not strike
    bool shieldAfterHold = true;
    bool wieldable = false;                   // the hero may seize and throw it
    bool breaksGuard = false, throwsHero = false;
    int tracePicture = -1, traceDistance = 0; u8 traceWait = 2;
    u8 walkMask = 7;
    int firstPicture = -1;                    // while it lifts its arm
    Gait gait = Gait::Even;
    bool remembersTurn = false;
    bool seeksHero = false;                   // goes straight to him if it can, instead of wandering
};
inline void raiseShield(Creature &m) { m.picture = GuardPose; m.state |= Guarding; }
inline void parrySound(Game &g, Creature &m) { if (m.picture == ParryPose) { playSound(g, 5, 8); m.picture = GuardPose; } }

inline void endBlow(Creature &m, u8 rest) {
    m.action &= 0xC0;
    m.picture = 0;
    m.wait = m.pace + rest;
    m.state &= ~Posing;
}

inline void fighterBlow(Game &g, Creature &m, const Fighter &f) {
    const u8 phase = (m.action + 1) & 3;
    m.wait = 0;
    if (phase == 0) { endBlow(m, f.rest); if (f.noRest) m.wait = 0; return; }
    m.action = (m.action & 0xF8) | phase;
    m.picture = f.fixedPicture ? f.fixedPicture : phase;
    m.wait = f.wait;
    if (f.alwaysPosing) m.state |= Posing;
    if (phase != 3 && !f.everyPhaseHits) return;
    m.state |= Posing;
    if (f.landingWait) m.wait = f.landingWait;
    if (f.tracePicture >= 0) trace(g, m, f.tracePicture, f.traceDistance, f.traceWait);
    Creature *prey = preyAhead(g, m);
    if (!prey) return;
    if (f.breaksGuard) prey->state &= ~Guarding;
    hit(g, m, *prey);
    if (f.throwsHero && prey == &g.hero) knockHero(g, m.facing);
}

// One step to the hero, or only the turn. False: something is in the way.
inline bool stepToHero(Game &g, Creature &m) {
    const u8 direction = directionToHero(g, m);
    if (creatureAhead(g, m, direction) || shutAhead(g, m, direction)) return false;
    const bool turned = m.facing != direction;
    m.facing = direction;
    if (turned) return true;
    step(g, m, 0);
    m.picture |= 1;
    return true;
}
inline void fighterRests(Game &g, Creature &m, const Fighter &f) {
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) {
        if (turnToPrey(g, m, around)) return;
        if (f.seeksHero) { m.mode &= ~HasTurned; if (stepToHero(g, m)) return; }
        stroll(g, m, f.goesOn, f.remembersTurn);
        return;
    }
    if (!f.always && (f.lowByte ? lowRandom(g) : randomWord(g)) > f.eager) { if (f.guards) raiseShield(m); return; }
    begin(m, Striking, f.firstPhase);
    m.wait = f.firstWait;
    if (f.firstPicture >= 0) m.picture = f.firstPicture;
}

inline void fighter(Game &g, Creature &m, const Fighter &f) {
    if (gone(g, m)) return;
    if (f.guards) parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (f.wieldable && inHerosHands(m)) {
        if (stillInHands(m)) return;
        if (f.guards && f.shieldAfterHold) raiseShield(m);
        else m.picture = 0;
        return;
    }
    if (doing(m) == Striking) return fighterBlow(g, m, f);
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & f.walkMask) return walkOn(g, m, f.gait);
    fighterRests(g, m, f);
}

// ---- in the air

inline u8 aroundOpen(Game &g, const Creature &m) {
    u8 exits = 0;
    for (int i = 0; i < 4; i++) exits = exits << 1 | !shutToFliers(g, m, u8(m.facing - 2 + i));
    return exits;
}
inline bool chance(Game &g, u8 percent) { return randomBelow(g, 100) < percent; }

inline void flyOn(Game &g, Creature &m) { m.mode &= ~HasTurned; glide(g, m, 0); }
inline void turnSideways(Game &g, Creature &m, u8 exits, bool byBytes = false) {
    exits &= Left | Right;
    turnBy(g, m, exits == Right ? 1 : exits == Left ? -1 : (byBytes ? lowRandom(g) < 0x80 : chance(g, 50)) ? 1 : -1);
}
inline void flySideways(Game &g, Creature &m, u8 exits, bool byBytes = false) { turnSideways(g, m, exits, byBytes); flyOn(g, m); }
inline void flyAnywhere(Game &g, Creature &m, bool byBytes = false) {
    const u8 forward = aroundOpen(g, m) & (Left | Ahead | Right);
    if (!forward) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return; }
    m.mode |= HasTurned;
    if (forward == Ahead) return flyOn(g, m);
    if (byBytes && forward & Ahead) {         // here the original loses the open sides and takes them from the random word
        const u16 r = randomWord(g);
        return u8(r) < 0xC0 ? flyOn(g, m) : flySideways(g, m, r >> 8, true);
    }
    if (forward & Ahead && chance(g, 70)) return flyOn(g, m);
    flySideways(g, m, forward, byBytes);
}
inline void flyAround(Game &g, Creature &m, bool byBytes = false) {
    if (m.mode & HasTurned) return flyOn(g, m);
    flyAnywhere(g, m, byBytes);
}
// The same with another coin, and it goes on at once when it has turned at a corner. False: it only turned.
inline bool flutter(Game &g, Creature &m) {
    if (!(m.mode & HasTurned)) {
        const u8 forward = aroundOpen(g, m) & (Left | Ahead | Right);
        if (!forward) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return false; }
        m.mode |= HasTurned;
        if (forward != Ahead && !(forward & Ahead && chance(g, 70))) {
            const u8 sides = forward & (Left | Right);
            turnBy(g, m, sides == Right ? 1 : sides == Left ? -1 : lowRandom(g) < 0x7F ? 1 : -1);
        }
    }
    flyOn(g, m);
    return true;
}

// ---- more about actions

// The next phase of its action; 0 when that is over, and then the action still stands.
inline u8 nextPhase(Creature &m, u8 mask = 3) {
    const u8 phase = (m.action + 1) & mask;
    if (phase) m.action = (m.action & 0xF8) | phase;
    return phase;
}

// ---- missiles

inline bool isPrey(const Game &g, const Creature *v) { return v == &g.hero || v == g.companions || v == g.companions + 1; }

enum class Course { Free, Wall, Lost, BurntOut };
// May it fly on? Where the hero looks the same way it is judged by another square. `fuse` counts the squares.
inline Course course(Game &g, Creature &c, Place &at, u8 *fuse = nullptr) {
    const bool along = c.facing == g.hero.facing;
    at = c.target;
    if (along) { if (phaseOf(c)) return Course::Free; at = c.place; }
    if (at.x >= 0x80 || at.y >= 0x80) return Course::Lost;
    if (heightAt(g, at) >= g.flyLimit) return Course::Wall;
    if (phaseOf(c)) return Course::Free;
    if (fuse && !--*fuse) return Course::BurntOut;
    if (along) return Course::Free;
    if (!squareAhead(g, c, c.facing, at)) return Course::Lost;
    return heightAt(g, at) >= g.flyLimit ? Course::Wall : Course::Free;
}
inline void thaw(Creature &v) { if (v.state & Frozen) { v.state &= ~Frozen; v.wait = 0; } }

struct Shot {
    bool flickers = true;
    bool mirrored = true;                     // comes back from whoever reflects
    bool carriesOn = false;                   // goes a quarter further before anything happens
    bool thaws = false;
    bool sparesOthers = false;                // flies on through monsters
    bool ignoresOthers = false;               // does not even notice them
    bool anybody = false;                     // hits them as well
    bool byPlace = false;                     // hits by the square it aims at
    u8 *fuse = nullptr;
};
struct Flown {
    Course course; Creature *victim;
    Creature *mirror = nullptr;               // who has sent it back
    Place at{};                               // the square that has stopped it
};
// Half a square further. A victim only if it has hit one it is meant for.
inline Flown fly(Game &g, Creature &c, const Shot &s) {
    if (s.flickers) c.picture ^= 1;
    Place at;
    const Course way = course(g, c, at, s.fuse);
    if (way != Course::Free) return {way, nullptr, nullptr, at};
    auto look = [&]() -> Creature * {
        if (s.byPlace) return preyAt(g, at);
        Creature *v = creatureOver(g, c);
        return s.ignoresOthers && v && !isPrey(g, v) ? nullptr : v;
    };
    advance(g, c, 0);
    Creature *v = look();
    const bool early = v;
    if (!early) { advance(g, c, 0); v = look(); }
    if (!v) return {way, nullptr};
    if (s.thaws) thaw(*v);
    if (early && s.carriesOn) advance(g, c, 0);
    if (s.mirrored && v->traits & Reflects) {
        c.facing ^= 2;
        c.action ^= early ? 0x82 : 0x80;
        if (early && !s.carriesOn) advance(g, c, 0);
        advance(g, c, 0);
        advance(g, c, 0);
        playSound(g, 7, 9);
        return {way, nullptr, v};
    }
    if (!s.anybody && !isPrey(g, v)) { if (!s.sparesOthers) vanish(c); return {way, nullptr}; }
    return {way, v};
}
// The same for those that simply end at a wall.
inline Creature *flight(Game &g, Creature &c, const Shot &s) {
    const Flown r = fly(g, c, s);
    if (r.course != Course::Free) vanish(c);
    return r.victim;
}

// Freezes for a time that grows with its strength, `longest` frames at most. Nobody is spared because he is frozen already.
inline void chill(Game &g, Creature &c, Creature &v, u8 longest) {
    u16 time = 28 + c.strength;
    if (v.traits & HalvesIce) time >>= 1;
    time = time > v.resist ? time - v.resist : 0;
    if (&v == &g.hero) {
        if (time > 27) g.owed.resist += time - 27;
        g.target = 0;
    }
    v.wait = time + 4 < longest ? time + 4 : longest;
    if (v.state & Frozen) return;
    v.state |= Frozen;
    playSound(g, 13, 6);
    if (!(c.traits & TeachesHero)) return;
    g.victimLevel = v.level;
    teachIntellect(g, v);
}
}
