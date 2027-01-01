// The rarer monsters: the masters that guard the ends of the towers, their missiles and helpers.
// Most masters are the same fighter with another choice of blows. What they decide by luck is a number from 0 to FF.
#include "temper.h"

namespace rules {
namespace {
enum : u8 { Special = 3, Leaping = 4, Casting = 5 };              // more things a creature does (bits 3-5 of its action)
constexpr u8 SecondSpell = 0x40;                                  // condition: which of its two spells it is about to cast
constexpr u8 HeroLeaps = 3;
constexpr u8 Below = 0x20;                                        // mode: under the ground, or out of the way

Creature &casterOf(Game &g, const Creature &c) { return g.creatureAt(c.caster); }
u8 highRandom(Game &g) { return randomWord(g) >> 8; }

// ---- what they have in common

void rest(Creature &m, u8 picture, u8 frames) {
    m.action &= 0xC0;
    m.picture = picture;
    m.wait = m.pace + frames;
    m.state &= ~Posing;
}
void prepare(Creature &m, u8 what, u8 phase, u8 picture, u8 wait) {
    begin(m, what, phase);
    m.picture = picture;
    m.wait = wait;
}
void guard(Creature &m) { m.picture = GuardPose; m.wait = 1; m.state |= Guarding; }

// A master who falls stays as a picture, and the map learns of it.
bool fallen(Game &g, Creature &m, u8 picture) {
    g.looker = g.address(&m);
    if (m.life || m.state & (WasHit | HitHard)) return false;
    g.events[3] = 1;
    m.picture = picture;
    return true;
}
bool inHands(Creature &m) {
    if (!inHerosHands(m)) return false;
    if (!stillInHands(m)) m.picture = 0;
    return true;
}
// One more quarter of a step, if it is on the way. The feet: two pictures.
bool underWay(Game &g, Creature &m) {
    const u8 phase = phaseOf(m);
    if (!phase) return false;
    step(g, m, 0);
    m.picture |= (phase + 1) & 1;
    return true;
}

// Turning takes time, about turn even twice.
enum class Turn { None, Quarter, About };
Turn turnTo(Creature &m, u8 direction) {
    const u8 before = m.facing;
    m.facing = direction;
    if (before == direction) return Turn::None;
    if (before != (direction ^ 2)) return Turn::Quarter;
    m.facing = (direction - 1) & 3;
    return Turn::About;
}
bool shutOrTaken(Game &g, const Creature &m, u8 direction) { return creatureAhead(g, m, direction) || shutAhead(g, m, direction); }

// Straight to the hero, if that way is free. False: it is not.
bool toHero(Game &g, Creature &m, bool forgets = false, u8 keptPicture = 0xFF) {
    const u8 direction = directionToHero(g, m);
    if (shutOrTaken(g, m, direction)) return false;
    if (forgets) m.mode &= ~HasTurned;
    const bool turned = m.facing != direction;
    m.facing = direction;
    if (turned) return true;
    step(g, m, 0);
    m.mode &= ~HasTurned;
    m.picture = (m.picture & keptPicture) | 1;
    return true;
}
// Wanders; some go on at once when they have turned at a corner.
void rove(Game &g, Creature &m, bool goesOn, bool remembers = false) {
    switch (wander(g, m)) {
    case Walk::Turned: return;
    case Walk::TurnedAtCorner:
        if (!goesOn) return;
        step(g, m, 0);
        if (!remembers) m.mode &= ~HasTurned;
        break;
    case Walk::Moved: break;
    }
    m.picture |= 1;
}

void blow(Game &g, Creature &m, Creature &prey, u16 power) { blowSound(g, strike(g, m, prey, power)); }
u16 quarterMore(const Creature &m) { const u16 p = m.power(); return p + (p >> 2); }
u16 halfMore(const Creature &m) { const u16 p = m.power(); return p + (p >> 1); }
void strikeAhead(Game &g, Creature &m) { if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey); }
// Breaks through a guard and throws the hero back.
void throwBackAhead(Game &g, Creature &m, u16 power) {
    Creature *prey = preyAhead(g, m);
    if (!prey) return;
    prey->state &= ~Guarding;
    blow(g, m, *prey, power);
    if (prey == &g.hero && prey->life) knockHero(g, m.facing);
}

// Their missiles start from the template, on the square of the one who sends them.
Creature &bolt(Game &g, const Creature &m, u8 facing, u8 kind, u8 program, u16 power) {
    Creature &e = newEffect(g, g.boltTemplate);
    e.kind = kind;
    e.picture = 0;
    e.program = program;
    e.facing = facing;
    e.place = e.target = m.place;
    e.setPower(power);
    return e;
}
void send(Game &g, Creature &e) { advance(g, e, 0); advance(g, e, 0); }

// ---- files 10 and 20: out of the ground

// It moves unseen below the hero and comes up as soon as it is under him.
struct Mole {
    u8 hiddenUpTo;                            // pictures in which nothing can touch it
    u8 splashPicture;
    bool restless;                            // lies in wait even when it has found nobody
};
void seekBelow(Game &g, Creature &m) {
    m.mode &= ~HasTurned;
    u8 exits = 0;
    for (int i = 0; i < 4; i++) exits = exits << 1 | !shutAhead(g, m, u8(m.facing - 2 + i));
    if (!exits) { m.facing = directionToHero(g, m); return; }
    exits &= Left | Ahead | Right;
    if (!exits) return turnBy(g, m, (g.frame & 2) - 1);
    m.mode |= HasTurned;
    if (exits == Ahead || (exits != Right && exits != Left && exits & Ahead && randomWord(g) < 0x7FFD)) return flyOn(g, m);
    exits &= Left | Right;
    turnBy(g, m, exits == Right || (exits != Left && lowRandom(g) > 0x7F) ? 1 : -1);
}
void comeUp(Game &g, Creature &m, const Mole &k) {
    m.wait = 0;
    const u8 phase = (m.action + 1) & 3;
    if (!phase) {
        begin(m, Special);
        m.picture = 2;
        m.flags &= ~(Passive | Object);
        if (Creature *prey = preyAt(g, m.place)) hit(g, m, *prey);
        return;
    }
    begin(m, Pushing, phase);
    if (k.restless) m.picture = 1;
    Creature &e = newEffect(g, g.boltTemplate);
    const Place step = g.steps[g.hero.facing & 3];
    e.place = m.place;
    for (int i = phase == 1 ? 5 : phase == 2 ? 3 : 1; i--;) e.place = e.place + step;
    e.kind = m.kind;
    e.picture = k.splashPicture;
    e.program = e.wait = Afterimage;
}
void burrower(Game &g, Creature &m) {
    const Mole k{.hiddenUpTo = 0, .splashPicture = 1, .restless = false};
    if (gone(g, m)) return;
    if (m.picture <= k.hiddenUpTo) m.flags |= Passive | Object;
    if (!ready(m, Frozen | Guarding)) return;
    auto pause = [&] { begin(m, Leaping, 1); m.picture = 3; };
    switch (doing(m)) {
    case Resting:
        m.picture = 0;
        if (phaseOf(m)) return step(g, m, 0);
        if (preyAt(g, m.place)) return comeUp(g, m, k);
        return seekBelow(g, m);
    case Striking: {
        m.wait = 0;
        const u8 phase = nextPhase(m);
        if (!phase) { rest(m, 2, 0); return begin(m, Special); }
        m.picture = phase + 2;
        if (phase != 2) return;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    case Pushing: return comeUp(g, m, k);
    case Leaping:
        if (const u8 phase = phaseOf(m)) {
            const u8 next = (phase + 1) & 3;
            m.action = (m.action & 0xF8) | next;
            m.picture = next + 2;
            return;
        }
        begin(m, Special);
    }
    m.picture = 2;
    if (const u8 phase = phaseOf(m)) { step(g, m, 0); m.picture = ((phase + 1) & 3) + 2; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) return randomWord(g) <= 0xA000 ? prepare(m, Striking, 1, 3, 0) : pause();
    if (turnToPrey(g, m, around)) return;
    m.mode &= ~HasTurned;
    if (randomWord(g) < 0x8000) return pause();
    const Walk went = wander(g, m);
    m.picture = 3;
    if (went == Walk::TurnedAtCorner) step(g, m, 0);
}
void tunneller(Game &g, Creature &m) {
    const Mole k{.hiddenUpTo = 1, .splashPicture = 4, .restless = true};
    if (gone(g, m)) return;
    if (m.picture <= k.hiddenUpTo) m.flags |= Passive | Object;
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m) == Resting) {
        m.picture = 0;
        if (phaseOf(m)) return step(g, m, 0);
        if (preyAt(g, m.place) || (preyAround(g, m) && !creatureOver(g, m))) return comeUp(g, m, k);
        return seekBelow(g, m);
    }
    m.flags &= ~(Passive | Object);
    if (doing(m) == Pushing) return comeUp(g, m, k);
    if (doing(m) == Striking) {
        m.wait = 0;
        if (!nextPhase(m)) { rest(m, 2, 2); return begin(m, Special); }
        m.picture = 3;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    m.picture = 2;
    if (underWay(g, m)) return;
    const u8 around = preyAround(g, m);
    if (around & Ahead) { if (randomWord(g) <= 0xA000) prepare(m, Striking, 2, 2, 0); return; }
    if (turnToPrey(g, m, around)) return;
    m.mode &= ~HasTurned;
    if (toHero(g, m)) return;
    const Walk went = wander(g, m);
    m.picture = 3;
    if (went == Walk::TurnedAtCorner) step(g, m, 0);
}

// Flies until it is wounded; then it lands, if the ground is good, and fights on foot.
void fluttererOnFoot(Game &g, Creature &m) {
    constexpr u8 OverPrey = 0x40;
    m.mode &= ~OverPrey;
    m.picture = 2;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); if (!(before & 1)) m.picture++; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) { if (randomWord(g) <= 0x8000) { begin(m, Pushing, 1); m.wait = 0; } return; }
    if (around & Behind) return turnBy(g, m, randomBelow(g, 2) * 2 - 1);
    if (around) return turnAtCorner(g, m, around);
    if (randomWord(g) < 0x2000) { m.wait = 4; return; }
    stroll(g, m, false);
}
void lander(Game &g, Creature &m) {
    constexpr u8 OverPrey = 0x40;
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    m.picture ^= 1;
    m.wait = m.pace;
    m.state &= ~Frozen;
    if (doing(m) == Striking) return fluttererOnFoot(g, m);
    if (doing(m)) m.wait = 0;
    if (doing(m) == Pushing) {
        if (!nextPhase(m)) { rest(m, 2, 2); m.action = Striking << 3; return; }
        m.picture = 3;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    m.mode |= OverPrey;
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return glide(g, m, 0);
        flyOn(g, m);
        if (!(m.action & 7)) flyAround(g, m);
        return;
    }
    if (m.action & 7) return glide(g, m, 0);
    if (m.life != m.lifeMax) {
        const u16 square = word(m.place) >> 2;
        Trap ignored;
        if (!g.out->mapTrap(m, g.ground[(square >> 8) * 32 + (square & 0xFF)] >> 2, square, ignored)) {
            begin(m, Striking);
            return fluttererOnFoot(g, m);
        }
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) return flyOn(g, m);
    if (around && !(around & Behind)) return flySideways(g, m, around);
    flyAround(g, m);
}

// Runs at the hero from up to five squares away; the last of its two bites is the harder one.
void hound(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) { m.wait = 0; m.mode &= ~HasTurned; }
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (!phase) return endBlow(m, 2);
        if (phase == 2) { m.picture = 2; m.wait = 1; return; }
        m.picture = phase == 1 ? 3 : 4;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        blow(g, m, *prey, phase == 1 ? m.power() : quarterMore(m));
        m.state |= Posing;
        return;
    }
    m.picture = 0;
    if (doing(m) == Pushing) {
        if (underWay(g, m)) return;
        m.action &= 0xC0;
    } else if (phaseOf(m)) { step(g, m, 0); m.picture = m.action & 1; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) { m.wait = 0; if (randomWord(g) <= 0x4000) prepare(m, Striking, 0, 2, 1); return; }
    if (turnToPrey(g, m, around)) return;
    auto roam = [&] { m.mode &= ~HasTurned; rove(g, m, true); };
    const bool inRow = m.place.x == g.hero.place.x || m.place.y == g.hero.place.y;
    if (distanceToHero(g, m.place) > 20 || !inRow || !heroCanBeSeen(g)) return roam();
    const u8 direction = directionToHero(g, m);
    if (direction != m.facing) {
        m.facing ^= 2;
        if (m.facing == direction) turnAtRandom(g, m);
        else m.facing = direction;
        return;
    }
    if (!heroInLine(g, m)) return roam();
    m.mode &= ~HasTurned;
    if (shutAhead(g, m, m.facing)) return roam();
    step(g, m, 0);
    if (!phaseOf(m)) return roam();
    m.wait = 0;
    m.picture = 1;
    m.action = (m.action & 0xC7) | Pushing << 3;
}

// ---- helpers of others

// One of the four the summoner of file 22 calls. It lives as long as he stands there, eight moves at most.
void calledOne(Game &g, Creature &m) {
    if (gone(g, m)) return;
    if (casterOf(g, m).flags & Object) return vanish(m);
    if (!ready(m, Frozen | Guarding)) return;
    const u8 age = ++m.intellect;
    if (age == 8) return vanish(m);
    m.picture = age & 1;
    if (age > 1) { m.picture ^= 1; if (age < 6) m.picture += 2; }
    if (m.picture != 2) return;
    Creature *prey = preyAt(g, m.target);
    if (!prey) return;
    prey->state &= ~Guarding;
    hit(g, m, *prey);
    blind(g, *prey, 20);
}
// Goes wherever its master goes.
void follower(Game &g, Creature &c) {
    const Creature &m = casterOf(g, c);
    c.place = m.place;
    c.target = m.target;
    c.facing = m.facing;
    c.picture = m.picture > 1 ? 0x2C : 0;
}
void ember(Game &g, Creature &c) {
    if (--c.wait & 0x80) return vanish(c);
    if (c.wait > 1) return;
    Creature *prey = preyAt(g, c.place);
    if (!prey) return;
    prey->state &= ~Guarding;
    castAt(g, c, *prey, c.power());
}

// Flies after the hero in eight directions.
u8 eightWaysToHero(const Game &g, Place p) {
    constexpr u8 NorthEast = 4, SouthEast = 5, SouthWest = 6, NorthWest = 7, Here = 0xFF;
    if (!distanceToHero(g, p)) return Here;
    const i16 down = int8_t(g.hero.place.y - p.y), across = int8_t(g.hero.place.x - p.x);
    if (!across) return down < 0 ? 0 : 2;
    if (!down) return across < 0 ? 3 : 1;
    return across > 0 ? (down < 0 ? NorthEast : SouthEast) : down < 0 ? NorthWest : SouthWest;
}
void homingFlame(Game &g, Creature &c) {
    if (c.picture <= 1) { c.picture++; return; }
    c.picture ^= 1;
    bool hovers = false;
    if (doing(c)) {
        const u8 phase = (c.action + 1) & 7;
        c.action &= 0xC0;
        if (phase) { c.action |= Striking << 3 | phase; hovers = true; }
    }
    auto burn = [&](Creature &v) {
        if (!v.life) return;
        v.state &= ~Guarding;
        castAt(g, c, v, c.power());
        blowSound(g, Hit::Light);
    };
    auto touch = [&] { Creature *v = creatureOver(g, c); if (v && isPrey(g, v)) burn(*v); };
    if (hovers) return touch();
    const bool along = c.facing == g.hero.facing;
    if (!along || !phaseOf(c)) {
        const Place p = along ? c.place : c.target;
        if (p.x >= 0x80 || p.y >= 0x80 || heightAt(g, p) >= g.flyLimit) return vanish(c);
        if (!phaseOf(c)) {
            c.target = p;
            if (--c.wait == 0) return vanish(c);
            if (lowRandom(g) <= 0x60) { c.action |= Striking << 3; return touch(); }
            const u8 way = eightWaysToHero(g, c.place);
            if (way == 0xFF) return burn(g.hero);
            c.facing = way;
            if (heightAt(g, p) >= g.flyLimit || heightAt(g, c.place + square(g.steps[way])) >= g.flyLimit) return vanish(c);
        }
    }
    const Place p = c.place + g.steps[c.facing & 7];
    if (p.x >= 0x80 || p.y >= 0x80) return vanish(c);
    c.place = p;
    c.action = (c.action & 0xF8) | ((c.action + 1) & 3);
    touch();
}
void glimmer(Creature &c) {
    if (c.wait == 1) return vanish(c);
    c.picture = (--c.wait & 1) + 9;
}

// Two brothers with one life: what one of them suffers his caster suffers too. They begin as a light that walks about.
void brother(Game &g, Creature &m) {
    constexpr u8 AsLight = 0x23, Elder = 31, Younger = 32;
    g.looker = g.address(&m);
    if (m.kind == AsLight) {
        if (!(--m.wait & 0x80)) return;
        m.wait = 1;
        if (!m.picture) {                     // looks for a way out, once
            u8 direction = m.facing;
            m.facing = 0;
            const Place before = m.place;
            for (int i = 0; i < 4; i++, direction = (direction + 1) & 3) {
                if (shutAhead(g, m, direction)) continue;
                step(g, m, direction);
                m.picture = 1;
                if (same(before, m.place)) continue;
                m.facing = direction;
                return;
            }
            return;
        }
        if (m.picture == 1 && phaseOf(m)) return step(g, m, 0);
        m.picture++;
        m.wait = 0;
        if (m.picture < 6) return;
        m.picture = m.action = 0;
        m.facing = directionToHero(g, m);
        m.kind = m.program == Younger ? 0x31 : 0x29;
        return;
    }
    if (m.drop != m.life) {
        Creature &other = casterOf(g, m);
        harm(g, other, m.drop - m.life);
        m.drop = m.life;
        if (!m.life && m.program == Elder) {
            other.action &= 0xC0;
            other.wait = 2;
            vanish(m);
            return vanish(g.creatures[26]);
        }
    }
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    auto cover = [&] { if (m.program == Elder) raiseShield(m); };
    if (inHerosHands(m)) { if (!stillInHands(m)) cover(); return; }
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (!phase) return endBlow(m, 1);
        m.picture = phase;
        if (phase != 3) return;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    const u8 around = preyAround(g, m);
    if (around & Ahead) return randomWord(g) <= 0x4000 ? prepare(m, Striking, 1, 0, 0) : cover();
    if (!turnToPrey(g, m, around)) stroll(g, m, false);
}

// A step, a pause, a step. Nobody can wound it for good.
void stroller(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!ready(m, Frozen)) return;
    m.picture = 0;
    if (underWay(g, m)) { if (!phaseOf(m)) m.wait = 15; return; }
    if (wander(g, m) != Walk::Moved) return;
    m.picture = 1;
    m.mode &= ~HasTurned;
}

// ---- missiles of the masters

// Bursts on its victim, in a cross of fire.
void fireball(Game &g, Creature &c) {
    Creature *v = flight(g, c, {});
    if (!v) return;
    if (v->traits & HalvesBlast) return vanish(c);
    v->state &= ~Guarding;
    castAt(g, c, *v, c.power());
    playSound(g, 12, 5);
    burstAt(g, c, c.caster, v->target, c.power());
    vanish(c);
}
// Burns on for a while where it has hit, or where its strength ends.
void fireBomb(Game &g, Creature &c) {
    const Flown r = fly(g, c, {.fuse = &c.wait});
    if (r.course == Course::Lost) return vanish(c);
    if (r.course == Course::Free && !r.victim) return;
    if (r.victim) { r.victim->state &= ~Guarding; castAt(g, c, *r.victim, c.power()); }
    c.kind = g.boltTemplate.kind;
    c.action = Striking << 3;
    c.picture = 20;
    c.program = 17;
    playSound(g, 0x37, 5);
}
// Its victim is poisoned or silenced as well, if it was wounded.
struct Curse { bool flickers; bool silences; };
void cursedBolt(Game &g, Creature &c, const Curse &k) {
    Creature *v = flight(g, c, {.flickers = k.flickers});
    if (!v) return;
    const u16 before = v->life;
    castAt(g, c, *v, c.power());
    playSound(g, 0x22, 5);
    vanish(c);
    if (v->life == before) return;
    if (!k.silences) poison(g, *v, 10);
    else if (v == &g.hero) silence(g, *v, 10);
}
// Blinds the hero or takes 10 magic from him.
void darkBolt(Game &g, Creature &c) {
    Creature *v = flight(g, c, {.mirrored = false, .ignoresOthers = true});
    if (!v) return;
    const u16 before = v->life;
    castAt(g, c, *v, c.power());
    blowSound(g, Hit::Light);
    vanish(c);
    if (v != &g.hero || v->life == before) return;
    if (randomWord(g) & 1) return blind(g, *v, 5);
    v->magic = v->magic > 10 ? v->magic - 10 : 0;
}
// Goes through everybody in its way.
void piercingBlade(Game &g, Creature &c) {
    Creature *v = flight(g, c, {.flickers = false, .carriesOn = true, .sparesOthers = true});
    if (!v) return;
    strike(g, c, *v, c.power());
    playSound(g, 0x22, 5);
}
// Takes the shield, but only from companions: for the hero himself the original leaves too early.
void shieldBreaker(Game &g, Creature &c) {
    Creature *v = flight(g, c, {.mirrored = false, .carriesOn = true});
    if (!v) return;
    castAt(g, c, *v, c.power());
    playSound(g, 12, 5);
    if (v == &g.hero) return;
    v->state &= ~Shielded;
    g.guardTime = 0;
}
void meltingBolt(Game &g, Creature &c) {
    Creature *v = flight(g, c, {.carriesOn = true, .thaws = true});
    if (!v) return;
    castAt(g, c, *v, v->traits & HalvesFire ? c.power() >> 1 : c.power());
    vanish(c);
}
void chillingBolt(Game &g, Creature &c) {
    Creature *v = flight(g, c, {});
    if (!v) return;
    chill(g, c, *v, 10);
    vanish(c);
}
void iceOrVenom(Game &g, Creature &c) {
    constexpr u8 Venom = 31;
    const bool venom = c.program == Venom;
    Creature *v = flight(g, c, {.anybody = venom});
    if (!v) return;
    const u16 before = v->life;
    castAt(g, c, *v, !venom && v->traits & HalvesIce ? c.power() >> 1 : c.power());
    vanish(c);
    if (v->life == before) return;
    if (!venom) return chill(g, c, *v, 100);
    thaw(*v);
    poison(g, *v, 10);
}
// Fire that comes back from mirrors, or a blade that does not.
void fireOrBlade(Game &g, Creature &c) {
    const bool blade = c.program == 33;
    Creature *v = flight(g, c, {.mirrored = !blade, .carriesOn = true, .thaws = true, .byPlace = true});
    if (!v) return;
    if (c.program == 32) castAt(g, c, *v, v->traits & HalvesFire ? c.power() >> 1 : c.power());
    else if (!(v->traits & Untouchable)) strike(g, c, *v, c.power());
    vanish(c);
}
void silentCloud(Game &g, Creature &c) {
    if (Creature *v = creatureOver(g, c)) {
        if (!(c.wait & 1)) v->state |= WasHit;
        if (v == &g.hero) silence(g, *v, 10);
        else showGauge(g, *v);
    }
    c.picture ^= 1;
    if (!--c.wait) vanish(c);
}
// Two spirits that go for the hero and vanish with their first touch; one blinds, the other silences.
void spirit(Game &g, Creature &m) {
    constexpr u8 Silencer = 32, Longest = 20;
    if (!--m.wait) return vanish(m);
    m.picture ^= 1;
    if (Creature *prey = preyAt(g, m.place)) {
        const u16 before = prey->life;
        hit(g, m, *prey);
        vanish(m);
        if (prey != &g.hero || !prey->life || prey->life == before) return;
        const bool silences = m.program == Silencer;
        if (silences) silence(g, *prey, 10); else blind(g, *prey, 5);
        u8 &time = silences ? g.silenceTime : g.blindTime;
        if (time > Longest) time = Longest;
        return;
    }
    if (doing(m)) m.wait = 0;
    if (phaseOf(m)) return step(g, m, 0);
    const u8 direction = directionToHero(g, m);
    const Creature *ahead = creatureAhead(g, m, direction);
    if ((ahead && !isPrey(g, ahead)) || shutAhead(g, m, direction)) return;
    m.facing = direction;
    glide(g, m, 0);
}

// ---- file 32

// Two mouths in the walls: when the hero has stood in their row for some time, one of their two missiles comes.
bool sendsReady(Game &g, Creature &m, Creature *&sent) {
    sent = &casterOf(g, m);
    if (sent->flags & Free) return true;
    return false;                             // meant to try the other one, but the original looks at the same again
}
void spearMouth(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (m.state & Frozen) {                   // ice closes it for a long time
        m.state &= ~Frozen;
        m.traits |= HalvesIce;
        m.wait = 120;
        m.picture = 4;
        return;
    }
    if (!(--m.wait & 0x80)) return;
    m.wait = 0;
    m.picture = (m.picture + 1) & 3;
    m.traits &= ~HalvesIce;
    u8 direction;
    if (!seesHero(g, m, 0, 12, direction) || g.hero.flags & Passive || m.facing != direction) { m.pace = 0; return; }
    if (++m.pace < 3) return;
    m.pace = 0;
    Creature *s;
    if (!sendsReady(g, m, s)) return;
    s->flags &= ~Free;
    s->facing = m.facing;
    s->place = s->target = m.place;
    s->action = s->picture = 0;
}
void eggMouth(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!(--m.wait & 0x80)) return;
    m.wait = 0;
    m.picture = (g.waterPhase + 1) & 3;
    u8 direction;
    if (!seesHero(g, m, 0, 20, direction)) { m.pace = 0; return; }
    m.mode &= ~HasTurned;
    m.facing = direction;
    if (++m.pace < 4) return;
    m.pace = 0;
    Creature *s;
    if (!sendsReady(g, m, s)) return;
    s->flags = (s->flags & ~Free) | Passive | Object;
    s->facing = m.facing;
    s->place = s->target = m.place;
    s->action = Striking << 3;
    s->picture = 2;
    s->life = s->lifeMax;
}
// The spear: throws the hero down and flies on.
void spear(Game &g, Creature &m) {
    g.looker = g.address(&m);
    m.state &= ~Frozen;
    m.picture = 0;
    if (underWay(g, m)) return;
    Creature *prey = preyAround(g, m) & Ahead ? preyAhead(g, m) : nullptr;
    if (prey && !(prey->flags & Passive)) {
        prey->state &= ~Guarding;
        strike(g, m, *prey, m.power());
        playSound(g, 4, 5);
        if (prey == &g.hero && prey->life) {
            if (g.heroStep) return;
            throwHero(g);
            prey->wait = 9;
        }
    }
    if (shutAhead(g, m, m.facing)) { vanish(m); return playSound(g, 0x1C, 4); }
    advance(g, m, 0);
    m.picture = 1;
    playSound(g, 0x19, 3);
}
// What comes out of the egg: a flier that sees far.
void hatchling(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    auto turn = [&] { turnBy(g, m, randomBelow(g, 2) * 2 - 1); };
    auto ahead = [&] { return shutToFliers(g, m, m.facing) ? flyAnywhere(g, m) : flyOn(g, m); };
    auto roam = [&] {
        if (m.mode & HasTurned) return flyOn(g, m);
        u8 direction;
        if (!seesHero(g, m, 0, 40, direction)) return flyAnywhere(g, m);
        if (same(m.place, g.hero.place)) direction = 1;
        switch (turnTo(m, direction)) {
        case Turn::None: return ahead();
        case Turn::About: return flyOn(g, m);
        case Turn::Quarter: return;
        }
    };
    if (doing(m) == Striking) {
        if (++m.picture < 6) return;
        m.picture = m.action = 0;
        m.flags &= ~(Passive | Object);
        glide(g, m, 0);
        if (!(m.action & 7)) roam();
        return;
    }
    m.picture ^= 1;
    Creature *prey = preyAt(g, m.place);
    if (prey && !g.dying && doing(g.hero) != Falling) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return glide(g, m, 0);
        m.mode &= ~HasTurned;
        if (shutToFliers(g, m, m.facing)) return flyAnywhere(g, m);
        glide(g, m, 0);
        if (!(m.action & 7)) roam();
        return;
    }
    if (m.action & 7) return glide(g, m, 0);
    const u8 around = preyAround(g, m);
    if (around & Ahead) return ahead();
    if (around & Behind) return turn();
    if (around) return flySideways(g, m, around);
    roam();
}

// ---- files 40 to 45

// A great moth: its touch blinds, and it sends a row of dust, six squares long.
void moth(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    auto roam = [&] { if (flutter(g, m)) m.picture = 1; };
    auto seek = [&] {
        m.picture = 0;
        u8 direction;
        if (!seesHero(g, m, 0, 12, direction)) return roam();
        if (turnTo(m, direction) != Turn::None) return;
        if (lowRandom(g) < 0x80) return roam();
        prepare(m, Striking, 0, 2, 0);
    };
    auto choose = [&] {
        if (g.hero.condition & Blind) return roam();
        const u8 around = preyAround(g, m);
        if (around & Ahead) { flyOn(g, m); m.picture = m.action & 1; return; }
        if (!turnToPrey(g, m, around)) seek();
    };
    if (doing(m) == Striking) {
        m.picture = (nextPhase(m) & 1) + 2;
        m.target = m.place;
        for (int i = 0; i < 6 && !cliffAhead(g, m, m.facing); i++) {
            squareAhead(g, m, m.facing, m.place);
            Creature &e = bolt(g, m, m.facing, m.kind, 25, mind(m));
            e.action = 0;
            e.picture = e.wait = 4;
        }
        m.place = m.target;
        playSound(g, 0x26, 5);
        return begin(m, Special);
    }
    if (doing(m) == Pushing || doing(m) == Special) {
        m.wait = m.pace;
        const u8 before = m.action, phase = nextPhase(m);
        if (phase) { m.picture = (phase & 1) | (before & 8) >> 2; return; }
        m.action &= 0xC0;
        m.picture = 0;
        return choose();
    }
    m.picture &= ~1;
    Creature *prey = preyAt(g, m.place);
    if (prey && doing(g.hero) != Falling && !g.dying) {
        const u16 before = prey->life;
        hit(g, m, *prey);
        if (prey->life != before) blind(g, *prey, 5);
        if (!(m.action & 7)) {
            flyOn(g, m);
            if (!(m.action & 7)) return seek();
            m.picture |= m.action & 1;
            return;
        }
    }
    if (m.action & 7) { glide(g, m, 0); m.picture |= m.action & 1; return; }
    choose();
}

// Dives into the ground beside the hero and comes up under him.
void pouncer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) != Striking) {
        m.picture = 0;
        if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 3; return; }
        if (preyAround(g, m) && !g.heroStep) {
            m.facing = directionToHero(g, m);
            if (!shutAhead(g, m, m.facing)) {
                prepare(m, Striking, 0, 4, 1);
                m.target = m.place + square(g.steps[m.facing & 3]);
                return;
            }
        }
        return rove(g, m, true);
    }
    const u8 phase = nextPhase(m);
    if (phase == 1 || phase == 2) {
        const Place half = g.steps[m.facing & 3], seen = g.steps[g.hero.facing & 3];
        m.mode |= Below;
        m.flags |= Passive | Object;
        m.picture = 7;
        m.wait = 0;
        m.place = m.place + half + half;
        Creature &e = newEffect(g, g.boltTemplate);
        e.picture = 4 + phase;
        e.kind = m.kind;
        e.program = e.wait = Afterimage;
        e.place = m.place + seen + seen;
        return;
    }
    m.picture = 4;
    m.wait = 1;
    m.action &= 0xC0;
    m.mode &= ~Below;
    m.flags &= ~(Passive | Object);
    Creature *prey = preyAt(g, m.place);
    if (!prey) return;
    prey->state &= ~Guarding;
    strike(g, m, *prey, m.power());
    playSound(g, 14, 5);
    if (prey != &g.hero || !prey->life) return;
    throwHero(g);
    prey->wait = 9;
    m.wait = 2;
}

// Children of the sorceress of files 40 and 43: they fade with every move. The first kind keeps to its blows.
void phantomChild(Game &g, Creature &m) {
    constexpr u8 Brawler = 32;
    g.looker = g.address(&m);
    if (!(--m.wait & 0x80)) return;
    m.wait = 0;
    if (--m.life & 0x8000) return vanish(m);
    m.state &= ~Frozen;
    if (doing(m) == Striking) {
        if (m.action & 7) {
            m.action = (m.action & 0xF8) | ((m.action + 1) & 7);
            m.state &= ~Posing;
            m.picture = phaseOf(m);
            return;
        }
        m.action = 0;
    } else {
        m.picture = 0;
        if (phaseOf(m)) { glide(g, m, 0); m.picture = phaseOf(m); return; }
    }
    if (preyAround(g, m)) {
        m.facing = directionToHero(g, m);
        if (Creature *prey = preyAhead(g, m)) {
            m.action = Striking << 3 | 1;
            m.state |= Posing;
            m.picture = 4;
            hit(g, m, *prey);
            return;
        }
    }
    u8 direction;
    if (m.program != Brawler && seesHero(g, m, 0, 16, direction)) {
        Creature &e = bolt(g, m, direction, 0x1A, 3, mind(m));
        e.action = 0;
        send(g, e);
        m.action = Striking << 3 | 1;
        m.picture = 3;
        return playSound(g, 11, 5);
    }
    m.mode &= ~HasTurned;
    switch (hover(g, m)) {
    case Walk::Turned: return;
    case Walk::TurnedAtCorner: glide(g, m, 0); break;
    case Walk::Moved: break;
    }
    m.picture++;
}

// ---- the masters

// Turns on the spot and strikes everybody around with half more strength.
void whirl(Game &g, Creature &m) {
    for (int i = 0; i < 4; i++) {
        m.facing = (m.facing + 1) & 3;
        Creature *prey = preyAt(g, m.place + square(g.steps[m.facing]));
        if (!prey) continue;
        prey->state &= ~Guarding;
        strike(g, m, *prey, halfMore(m));
        playSound(g, 4, 5);
        if (prey == &g.hero && prey->life) knockHero(g, m.facing);
    }
}
// Two swordsmen with a frenzy that begins once they have lost half their life (`magic` counts it down).
bool loseTemper(Game &g, Creature &m, u8 picture) {
    if (fallen(g, m, picture)) return true;
    if (m.life && m.life != m.caster) {       // here `caster` is the life it had when it looked last
        m.caster = m.life;
        if (m.life < m.lifeMax >> 1) m.magic = 1;
    }
    return false;
}
void frenzy(Game &g, Creature &m) {
    if (preyAround(g, m)) { m.mode &= ~HasTurned; return whirl(g, m); }
    const u8 direction = directionToHero(g, m);
    if (!shutOrTaken(g, m, direction)) m.facing = direction;
    else if (wander(g, m) != Walk::TurnedAtCorner) return;
    step(g, m, 0);
    m.mode &= ~HasTurned;
}

void duellist(Game &g, Creature &m) {         // file 26
    auto aimHigh = [&] { m.action |= Special << 3 | 2; m.picture = 8; };
    if (loseTemper(g, m, 11)) return;
    if (m.picture == ParryPose) {             // pays back at once
        playSound(g, 5, 8);
        m.wait = 0;
        m.action &= 0xC0;
        return aimHigh();
    }
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto triumph = [&] {
        m.picture = m.pace == 3 ? 19 : 18;
        if (m.pace != 3) { m.pace = 3; m.wait = 10; }
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    case Pushing:
        m.picture ^= 1;
        if (phaseOf(m)) return step(g, m, 0);
        if (g.dying) return triumph();
        if (!--m.magic) return prepare(m, Leaping, 6, 12, 0);
        return frenzy(g, m);
    case Special: {
        if (!nextPhase(m)) return rest(m, 6, 2);
        m.picture = 9;
        m.state |= Posing;
        Creature &e = newEffect(g, g.boltTemplate);
        e.kind = m.kind;
        e.picture = 10;
        e.facing = m.facing;
        e.place = e.target = m.place;
        e.program = e.wait = Afterimage;
        for (int i = 0; i < 3; i++) advance(g, e, 0);
        return strikeAhead(g, m);
    }
    case Leaping: {                           // working himself up, or calming down
        const u8 phase = (m.action + 1) & 3;
        if (phase) { m.action = (m.action & 0xFC) | phase; m.picture = 13; return; }
        const bool begins = !(m.action & 4);
        m.magic = begins ? 10 : 0;
        m.picture = begins ? 14 : 0;
        return begin(m, begins ? Pushing : Resting);
    }
    case Casting: {
        if (!nextPhase(m)) return rest(m, 0, 3);
        m.picture = 17;
        Creature &e = bolt(g, m, m.facing, 0x2C, 21, mind(m));
        e.action = 0;
        send(g, e);
        return playSound(g, 11, 5);
    }
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (g.dying) return triumph();
    if (m.magic) return prepare(m, Leaping, 2, 12, 0);
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        const u8 luck = lowRandom(g);
        if (luck > 0x40) return guard(m);
        if (luck < 0x10) return aimHigh();
        m.action |= Striking << 3 | 2;
        m.picture = 2;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 0, 16, direction)) {
        m.wait = 0;
        if (turnTo(m, direction) == Turn::None) prepare(m, Casting, 2, 16, 0);
        return;
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, false);
}

void flameDancer(Game &g, Creature &m) {      // file 25, the second
    if (loseTemper(g, m, 13)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto triumph = [&] { m.picture = (g.tick >> 1 & 1) + 14; };
    auto spin = [&](u8 phase) { prepare(m, Leaping, phase, 12, 0); m.facing = (m.facing + 1) & 3; };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    case Pushing:
        m.picture ^= 1;
        if (phaseOf(m)) return step(g, m, 0);
        if (g.dying) return triumph();
        if (!--m.magic) return spin(4);
        return frenzy(g, m);
    case Leaping: {
        const u8 phase = (m.action + 1) & 3;
        if (phase) { m.action = (m.action & 0xFC) | phase; m.facing = (m.facing + 1) & 3; return; }
        const bool begins = !(m.action & 4);
        m.magic = m.picture = begins ? 10 : 0;
        return begin(m, begins ? Pushing : Resting);
    }
    case Casting:                             // four at once
        if (!nextPhase(m)) return rest(m, 0, 3);
        m.picture = 8;
        for (u8 direction = 0; direction < 4; direction++) {
            Creature &e = bolt(g, m, direction, 0x28, 26, mind(m));
            e.action = 0;
            send(g, e);
        }
        return playSound(g, 11, 5);
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (g.dying) return triumph();
    if (m.magic) return spin(1);
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        if (lowRandom(g) > 0x40) return guard(m);
        m.action |= Striking << 3 | 2;
        m.picture = 2;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    const u8 luck = lowRandom(g);
    if (luck < 0x10) return prepare(m, Casting, 2, 0, 0);
    if (luck <= 0x20 && m.life <= m.lifeMax >> 2) {      // a flash of light when things go badly
        m.action &= 0xC0;
        m.picture = 9;
        m.wait = 16;
        playSound(g, 0x33, 10);
        return blind(g, g.hero, 10);
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, false);
}

void quickBlade(Game &g, Creature &m) {       // file 26
    auto lunge = [&] { prepare(m, Striking, 1, 10, 1); };
    if (fallen(g, m, 4)) return;
    if (m.picture == ParryPose) {
        parrySound(g, m);
        if (Creature *prey = preyAhead(g, m)) {              // its parry throws the other off his guard
            prey->wait += 3;
            prey->state &= ~Guarding;
            return lunge();
        }
    }
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking || doing(m) == Pushing) {
        const bool lunges = doing(m) == Striking;
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 2);
        m.picture = phase + (lunges ? 9 : 6);
        m.state |= Posing;
        Creature *prey = phase == 2 ? preyAhead(g, m) : nullptr;
        if (!prey) return;
        strike(g, m, *prey, lunges ? halfMore(m) : m.power());
        return lunges ? playSound(g, 0x2F, 5) : playSound(g, 4, 5);
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (g.dying) { m.picture = 10; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        const u8 luck = highRandom(g);
        if (luck > 0x80) return raiseShield(m);
        if (luck < 0x60) return prepare(m, Pushing, 1, 6, 1);
        return lunge();
    }
    if (turnToPrey(g, m, around)) return;
    if (lowRandom(g) <= 0x40 && toHero(g, m)) return;
    m.mode &= ~HasTurned;
    rove(g, m, false);
}

// Somebody on or stepping to this square; a hero who falls hides whoever comes after him.
Creature *standingAt(Game &g, const Creature &except, Place p) {
    for (Creature *c = g.creatures; c < g.creatures + 32; c++) {
        if (c == &except || c->flags & (Free | Passive) || !(same(c->target, p) || same(c->place, p))) continue;
        return c == &g.hero && doing(*c) == Falling ? nullptr : c;
    }
    return nullptr;
}
// A stroke over two squares, whoever is there. The shape is drawn from `like`.
void longStroke(Game &g, Creature &m, u8 sound) {
    const Place ahead = square(g.steps[m.facing & 3]);
    Place p = m.place;
    for (int i = 0; i < 2; i++) {
        p = p + ahead;
        if (Creature *v = standingAt(g, m, p)) { strike(g, m, *v, m.power()); playSound(g, sound, 5); }
    }
}

void armsMaster(Game &g, Creature &m) {       // file 26: one blow or three, a reach of two squares, a leap back, a missile
    if (fallen(g, m, 22)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto threeBlows = [&] { m.action = (m.action & 0xC0) | Pushing << 3; m.picture = 18; };
    auto leapBack = [&] {
        m.action &= 0xC0;
        if (shutOrTaken(g, m, m.facing ^ 2)) return threeBlows();
        prepare(m, Leaping, 4, 18, 1);
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.state |= Posing;
        m.picture = phase + 14;
        return phase == 2 ? strikeAhead(g, m) : void();
    }
    case Pushing: {
        const u8 phase = (m.action + 1) & 7;
        m.action = (m.action & 0xF8) | phase;
        m.state |= Posing;
        switch (phase) {
        case 1: m.picture = 13; return strikeAhead(g, m);
        case 2: m.picture = 14; return;
        case 3: m.picture = 15; return throwBackAhead(g, m, halfMore(m));
        case 4: m.picture = 17; return;
        default: return rest(m, 6, 2);
        }
    }
    case Special: {
        const u8 phase = nextPhase(m);
        if (!phase) { rest(m, 0, 0); m.wait = 0; return; }
        if (phase == 2) { m.picture = 12; m.state &= ~Posing; return; }
        m.picture = 11;
        m.wait = 1;
        m.state |= Posing;
        Creature &e = newEffect(g, g.boltTemplate);
        e.kind = m.kind;
        e.picture = 25;
        e.program = Afterimage;
        e.wait = 2;
        e.facing = m.facing;
        e.place = e.target = m.place + square(g.steps[m.facing & 3]);
        advance(g, e, 0);
        playSound(g, 0x21, 4);
        return longStroke(g, m, 0x21);
    }
    case Leaping:
        if (m.action & 4) {
            m.action &= 0xF8;
            step(g, m, 2);
            m.picture = 19;
            m.mode &= ~HasTurned;
        } else if (const u8 phase = phaseOf(m)) {
            step(g, m, 0);
            m.picture = ((phase + 1) & 3) + 18;
        } else {
            m.action &= 0xC0;
            m.picture = 18;
        }
        return;
    case Casting:
        send(g, bolt(g, m, m.facing, 0x30, 24, mind(m)));
        playSound(g, 0x17, 5);
        m.action &= 0xC0;
        m.picture = 9;
        m.wait = m.pace + 3;
        return;
    }
    m.picture = 2;
    if (underWay(g, m)) return;
    if (g.dying) { m.picture = 23; m.facing = (m.facing + 1) & 3; return; }
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        const u8 luck = lowRandom(g);
        if (luck > 0x80) return guard(m);
        if (luck > 0x40 ? m.life < m.lifeMax >> 2 : luck <= 0x20) return leapBack();
        if (luck <= 0x40) return threeBlows();
        m.action |= Striking << 3 | 1;
        m.picture = 14;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 0, 16, direction)) {
        m.wait = 0;
        if (turnTo(m, direction) != Turn::None) return;
        if (distanceToHero(g, m.place) == 8 && highRandom(g) >= 0x80) return prepare(m, Special, 2, 10, 0);
        return prepare(m, Casting, 2, 8, 1);
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, true);
}

void shadowRunner(Game &g, Creature &m) {     // file 27: rushes at the hero and leaves its image behind
    if (fallen(g, m, 4)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    if (doing(m) == Pushing) {
        auto stop = [&] { m.action &= 0xC0; m.picture = 9; m.wait = m.pace + 1; m.flags &= ~Object; };
        auto trail = [&](u8 foot) {
            m.picture |= foot & 1;
            Creature &e = newEffect(g, m);
            e.picture = m.picture + 3;
            e.program = e.wait = Afterimage;
            const Place d = g.steps[m.facing & 3];
            e.place = m.place + d + d;
            e.target = m.target + square(d);
        };
        auto start = [&] {
            step(g, m, 0);
            if (!phaseOf(m)) return stop();
            m.picture = 10;
            trail(m.action);
        };
        if (m.action & 4) { m.action &= ~4; return start(); }
        if (const u8 phase = phaseOf(m)) { m.picture = 10; step(g, m, 0); return trail(phase + 1); }
        Creature *prey = preyAhead(g, m);
        if (!prey) return start();
        prey->state &= ~Guarding;
        strike(g, m, *prey, m.power());
        playSound(g, 4, 5);
        return stop();
    }
    m.picture = 0;
    if (underWay(g, m) || g.dying) return;
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        if (lowRandom(g) > 0x40) return guard(m);
        m.action |= Striking << 3 | 2;
        m.picture = 2;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 0, 16, direction)) {
        m.wait = 0;
        if (turnTo(m, direction) != Turn::None) return;
        prepare(m, Pushing, 4, 9, 1);
        m.flags |= Object;
        return;
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, false);
}

void bladeThrower(Game &g, Creature &m) {     // file 27
    if (fallen(g, m, 8)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        if (!nextPhase(m)) return rest(m, 6, 2);
        m.picture = 3;
        m.state |= Posing;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        strike(g, m, *prey, m.power());
        return playSound(g, 0x2F, 5);
    }
    if (doing(m) == Pushing) {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        if (phase == 2) { m.state &= ~Posing; m.picture = 2; m.wait = 1; return; }
        m.state |= Posing;
        return send(g, bolt(g, m, m.facing, 0x22, 22, mind(m)));
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (g.dying) { m.picture = (g.tick >> 1 & 1) + 13; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) return highRandom(g) > 0x60 ? raiseShield(m) : prepare(m, Striking, 2, 2, 1);
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (!seesHero(g, m, 0, 20, direction)) { m.pace = 1; return rove(g, m, false); }
    m.mode &= ~HasTurned;
    m.wait = 0;
    if (turnTo(m, direction) != Turn::None) return;
    if (lowRandom(g) <= 0x40) return prepare(m, Pushing, 0, 2, 1);
    m.pace = 0;                               // runs
    step(g, m, 0);
    m.mode &= ~HasTurned;
    if (phaseOf(m)) { m.picture = 1; return; }
    m.pace = 1;
    rove(g, m, true);
}

// Sees whoever hides.
struct SeesHidden {
    Game &g; const u8 before;
    explicit SeesHidden(Game &game) : g(game), before(game.hiddenTime) { g.hiddenTime = 0; }
    ~SeesHidden() { g.hiddenTime = before; }
};
Creature *anyPreyAhead(Game &g, const Creature &m) { SeesHidden s(g); return preyAhead(g, m); }
Creature *anyPreyAt(Game &g, Place p) { SeesHidden s(g); return preyAt(g, p); }

void spellbreaker(Game &g, Creature &m) {     // file 27: its blows take the magic shield away
    if (fallen(g, m, 5)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto breakShield = [&](u16 power) {
        Creature *prey = anyPreyAhead(g, m);
        if (!prey) return;
        blow(g, m, *prey, power);
        if (prey == &g.hero) { prey->state &= ~Shielded; g.guardTime = 0; }
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.state |= Posing;
        m.picture = phase;
        if (phase == 3) breakShield(m.power());
        return;
    }
    case Pushing: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.state |= Posing;
        m.picture++;
        if (phase == 2) breakShield(quarterMore(m));
        return;
    }
    case Special: {                           // leaps at him
        if (m.action & 4) {
            m.action &= 0xF8;
            step(g, m, 0);
            m.picture = 9;
            m.mode &= ~HasTurned;
            m.state |= Posing;
            return;
        }
        const u8 phase = phaseOf(m);
        if (!phase) return m.action &= 0xC0, m.picture = 11, m.wait = 1, void(m.state &= ~Posing);
        step(g, m, 0);
        if (phase == 1) step(g, m, 0);
        m.picture = 10;
        if (phase == 1) return;
        Creature *prey = anyPreyAhead(g, m);
        if (!prey) return;
        strike(g, m, *prey, halfMore(m));
        playSound(g, 4, 5);
        if (prey == &g.hero) {
            if (!prey->life) return;
            if (highRandom(g) < 0x40 || prey->state & Guarding) { knockHero(g, m.facing); return; }
        }
        m.state &= ~Posing;
        return begin(m, Pushing);
    }
    case Casting: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase + 15;
        if (phase != 3) return;
        send(g, bolt(g, m, m.facing, 0x2B, 24, mind(m)));
        return playSound(g, 0x17, 5);
    }
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (g.dying) { m.picture = 15; return; }
    u8 around;
    { SeesHidden s(g); around = preyAround(g, m); }
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        const u8 luck = lowRandom(g);
        if (luck > 0x80) return guard(m);
        const bool twice = luck > 0x20 && luck <= 0x40;
        m.action |= twice ? Pushing << 3 : Striking << 3 | 1;
        m.picture = twice ? 11 : 2;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 0, 16, direction)) {
        m.wait = 0;
        if (turnTo(m, direction) != Turn::None) return;
        if (distanceToHero(g, m.place) == 8) {
            m.action &= 0xC0;
            if (!shutOrTaken(g, m, m.facing)) return prepare(m, Special, 4, 8, 1);
        } else {
            if (m.life >= m.lifeMax >> 2 && highRandom(g) >= 0x40) {
                step(g, m, 0);
                if (phaseOf(m)) { m.picture |= 1; return; }
            }
            return prepare(m, Casting, 0, 15, 0);
        }
    }
    if (lowRandom(g) <= 0x40 && toHero(g, m, true)) return;
    m.mode &= ~HasTurned;
    rove(g, m, true, true);
}

void twiceBorn(Game &g, Creature &m) {        // file 25: he rises once more, and with another face (`magic` is the time until then)
    if (!m.life && !(m.state & (WasHit | HitHard)) && !m.magic) {
        g.looker = g.address(&m);
        m.magic = 20;
        m.life = m.pace = 1;
        m.picture = 14;
        m.place = m.target;
        m.action = Special << 3;
        m.wait = 0;
        m.state &= ~Posing;
        m.mode |= 4;
        m.flags |= Object;
        m.drop = 0x77;
        return;
    }
    if (fallen(g, m, 4)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto wanders = [&] { m.mode &= ~HasTurned; rove(g, m, true, true); };
    auto choose = [&] {
        if (g.dying) { m.picture = 16; return; }
        const u8 around = preyAround(g, m);
        if (around) m.mode &= ~HasTurned;
        if (around & Ahead) {
            m.action &= 0xC0;
            m.wait = 0;
            const u8 luck = lowRandom(g);
            if (luck <= 0x20) { m.action |= Striking << 3 | 2; m.picture = 2; return; }
            if (luck > 0x40 || shutOrTaken(g, m, m.facing ^ 2)) return guard(m);
            prepare(m, Leaping, 4, 8, 0);
            m.facing = (m.facing - 1) & 3;
            return;
        }
        if (turnToPrey(g, m, around)) return;
        u8 direction;
        if (seesHero(g, m, 0, 24, direction)) {
            m.wait = 0;
            if (turnTo(m, direction) != Turn::None) return;
            m.action &= 0xC0;
            if (lowRandom(g) >= 0x80) {
                if (distanceToHero(g, m.place) >= 12) m.condition &= ~SecondSpell; else m.condition |= SecondSpell;
                return prepare(m, Casting, 1, 0, 0);
            }
            if (shutOrTaken(g, m, m.facing)) return wanders();
            m.action |= Pushing << 3;
            step(g, m, 0);
            m.mode &= ~HasTurned;
            m.picture = 9;
            m.wait = 0;
            return;
        }
        if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, false);
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    case Pushing:
        m.picture = 8;
        if (underWay(g, m)) return;
        m.action &= 0xC0;
        return choose();
    case Special:                             // lies there and comes to
        m.picture ^= 1;
        m.wait = 3;
        if (--m.magic > 2) return;
        if (!preyAround(g, m)) { m.magic = 2; return; }
        m.facing = directionToHero(g, m);
        m.action = Striking << 3 | 2;
        m.picture = 2;
        m.mode &= ~4;
        m.flags &= ~Object;
        m.wait = m.magic = 1;
        return;
    case Leaping:                             // circles round the hero
        if (m.action & 4) {
            m.facing = (m.facing - 1) & 3;
            m.action &= 0xF8;
            step(g, m, 0);
            m.picture = 9;
            m.mode &= ~HasTurned;
            return;
        }
        if (const u8 phase = phaseOf(m)) { step(g, m, 0); m.picture = ((phase + 1) & 1) | 8; return; }
        m.action &= 0xC0;
        if (lowRandom(g) < 0x60 || shutOrTaken(g, m, m.facing)) return choose();
        m.action |= Leaping << 3;
        step(g, m, 0);
        m.picture = 9;
        return;
    case Casting: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 3);
        const bool second = m.condition & SecondSpell;
        m.picture = phase + (second ? 10 : 8);
        if (phase != 3) return;
        Creature &e = bolt(g, m, m.facing, second ? 0x2A : 0x2C, second ? 24 : 23, mind(m));
        e.action = 0;
        send(g, e);
        if (!second) return playSound(g, 0x29, 2);
        m.state |= Posing;
        playSound(g, 0x23, 4);
        e.caster = g.address(&m);
        e.wait = 4;
        m.wait = 2;
        return;
    }
    }
    m.picture = m.magic == 1 ? 0 : 8;
    if (!underWay(g, m)) choose();
}

void acrobat(Game &g, Creature &m) {          // files 41 and 44: leaps at the hero, or over him
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (inHerosHands(m)) {
        if (!stillInHands(m)) guard(m);
        else if ((m.action & 7) == 1) m.picture = doing(m) == Thrown ? 25 : 2;
        return;
    }
    if (doing(m)) m.wait = 0;
    switch (doing(m)) {
    case Striking: {
        const u8 phase = (m.action + 1) & 7;
        m.action = (m.action & 0xF8) | phase;
        m.state |= Posing;
        m.picture = phase + 8;
        if (phase == 2) return strikeAhead(g, m);
        if (phase == 4) { m.wait = 2; return throwBackAhead(g, m, quarterMore(m)); }
        if (phase == 5) rest(m, 0, 2);
        return;
    }
    case Pushing: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 2);
        m.picture = phase + 13;
        if (phase == 3) m.wait = 1;
        if (phase == 2) throwBackAhead(g, m, quarterMore(m));
        return;
    }
    case Special: case Leaping: {
        m.state |= Posing;
        const u8 phase = phaseOf(m);
        if (!phase) return rest(m, 0, 2);
        doing(m) == Special ? step(g, m, phase) : leap(g, m, phase);
        m.picture = phase + 17;
        if (phase != 3) return;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        prey->state &= ~Guarding;
        blow(g, m, *prey, quarterMore(m));
        if (prey != &g.hero || !prey->life) return;
        throwHero(g);
        prey->wait = 2;
        return;
    }
    case Casting:                             // away from him
        if (phaseOf(m)) { step(g, m, 0); m.picture++; return; }
        m.action &= 0xC0;
        m.wait = 1;
        return;
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        const u8 luck = lowRandom(g);
        if (luck > 0x40) return guard(m);
        if (luck > 0x30) { m.action |= Pushing << 3; m.state |= Posing; m.picture = 13; return; }
        if (luck >= 0x20) { m.action |= Striking << 3; m.picture = 8; return; }
        if (shutOrTaken(g, m, m.facing ^ 2)) return guard(m);
        m.action |= Casting << 3;
        step(g, m, 2);
        m.mode &= ~HasTurned;
        m.picture = 21;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 5, 12, direction)) {
        if (turnTo(m, direction) != Turn::None) return;
        // is there somebody two squares ahead, or three?
        m.target = m.place;
        const Place from = m.place;
        u8 way = Resting;
        if (!shutAhead(g, m, m.facing)) {
            squareAhead(g, m, m.facing, m.place);
            Place next;
            if (!shutAhead(g, m, m.facing)) {
                squareAhead(g, m, m.facing, next);
                if (creatureAhead(g, m, m.facing)) way = Special;
                else {
                    m.place = next;
                    if (!shutAhead(g, m, m.facing) && creatureAhead(g, m, m.facing)) way = Leaping;
                }
            }
        }
        m.place = from;
        if (way) {
            m.action |= way << 3;
            way == Special ? advance(g, m, 0) : leap(g, m, 0);
            m.picture = 17;
            return;
        }
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, true);
}

void battleMage(Game &g, Creature &m) {       // file 42
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto choose = [&] {
        const u8 around = preyAround(g, m);
        if (around) m.mode &= ~HasTurned;
        if (around & Ahead) {
            m.action &= 0xC0;
            m.wait = 0;
            const u8 luck = lowRandom(g);
            if (luck > 0x40) return guard(m);
            if (luck > 0x30) { m.action |= Special << 3; m.picture = 12; return; }
            if (luck <= 0x20) { m.action |= Striking << 3 | 2; m.picture = 2; return; }
            if (shutOrTaken(g, m, m.facing ^ 2)) return guard(m);
            m.action |= Leaping << 3;
            step(g, m, 2);
            step(g, m, 2);
            m.mode &= ~HasTurned;
            m.picture = 16;
            return;
        }
        if (turnToPrey(g, m, around)) return;
        u8 direction;
        if (seesHero(g, m, 0, 16, direction)) {
            if (turnTo(m, direction) != Turn::None) return;
            m.action &= 0xC0;
            if (!(g.hero.state & Frozen)) {   // ice first, or fire
                const u8 luck = lowRandom(g);
                if (luck > 0xE0) m.condition &= ~SecondSpell; else if (luck > 0x60) m.condition |= SecondSpell;
                if (luck > 0x60) return prepare(m, Casting, 1, 0, 0);
            }
            if (shutOrTaken(g, m, m.facing)) { m.mode &= ~HasTurned; return rove(g, m, true, true); }
            m.action |= Pushing << 3;
            step(g, m, 0);
            m.mode &= ~HasTurned;
            m.picture = 9;
            m.wait = 0;
            return;
        }
        if (lowRandom(g) <= 0x40 && toHero(g, m, false, 0)) return;
        m.mode &= ~HasTurned;
        if (wander(g, m) == Walk::Moved) m.picture = 1;
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 2);
        m.picture = phase;
        m.state |= Posing;
        return strikeAhead(g, m);
    }
    case Pushing:
        m.picture = 8;
        if (underWay(g, m)) return;
        m.action &= 0xC0;
        return choose();
    case Special: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 2);
        m.picture = phase + 12;
        if (phase == 2) m.wait = 1;
        if (phase != 3) return;
        m.state |= Posing;
        return throwBackAhead(g, m, halfMore(m));
    }
    case Leaping:                             // if somebody has stopped it, it turns off by its pace
        step(g, m, m.pace);
        m.picture = 16;
        if (phaseOf(m)) return;
        m.action &= 0xC0;
        m.picture = 17;
        m.wait = 2;
        return;
    case Casting: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 0, 0);
        m.picture = phase + 8;
        if (phase != 2) return;
        const bool second = m.condition & SecondSpell;
        Creature &e = bolt(g, m, m.facing, g.boltTemplate.kind, second ? 32 : 31, mind(m));
        e.action = 0;
        send(g, e);
        e.picture = second ? 2 : 0;
        return;
    }
    }
    m.picture = 0;
    if (!underWay(g, m)) choose();
}

void sorceress(Game &g, Creature &m) {        // files 40 and 43
    constexpr u8 LastTower = 0x33;
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding) || inHands(m)) return;
    if (doing(m)) m.wait = 0;
    auto fade = [&] {                         // vanishes and comes back somewhere in the hall
        const u8 phase = nextPhase(m);
        if (phase) { m.picture = phase + 17; return; }
        m.picture = 31;
        Place p = g.mapNumber == LastTower ? Place{21, 24} : Place{17, 11};
        p.x += randomBelow(g, 4);
        p.y += randomBelow(g, 4);
        m.place = m.target = square(p);
        m.action = Leaping << 3;
        m.wait = 1;
        playSound(g, 0x2C, 5);
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) return rest(m, 6, 2);
        m.picture = phase == 3 ? 10 : phase + 10;
        m.state &= ~Posing;
        if (phase != 2) return;
        m.state |= Posing;
        m.wait = 1;
        Creature &e = newEffect(g, m);
        e.picture = 13;
        e.program = Afterimage;
        e.wait = 2;
        e.action = 0;
        e.place = m.place + square(g.steps[m.facing & 3]);
        advance(g, e, 0);
        return longStroke(g, m, 0x20);
    }
    case Pushing: {
        m.state |= Posing;
        const u8 phase = nextPhase(m, 7);
        if (!phase) { rest(m, 6, 0); m.wait = 2; return; }
        m.picture = (phase & 1) + 8;
        return;
    }
    case Special: return fade();
    case Leaping: {                           // appears, and flames go out from there
        const u8 phase = (m.action - 1) & 3;
        if (phase) { m.action = (m.action & 0xF8) | phase; m.picture = phase + 17; return; }
        m.picture = 0;
        m.flags &= ~(Passive | Object);
        m.action &= 0xC0;
        for (u8 direction = 0; direction < 4; direction++) {
            Creature &e = bolt(g, m, direction, g.boltTemplate.kind, 3, (mind(m) >> 3) + mind(m));
            e.action = 0;
            send(g, e);
        }
        return;
    }
    }
    m.picture = 0;
    if (underWay(g, m)) return;
    if (m.caster != m.life) {                 // she has been hit since she looked last
        m.caster = m.life;
        m.wait = 0;
        m.magic = 0;
        begin(m, Special);
        m.flags |= Passive | Object;
        playSound(g, 0x2B, 5);
        return fade();
    }
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    auto stab = [&] { m.action |= Striking << 3; m.picture = 10; };
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        return lowRandom(g) <= 0x40 ? stab() : guard(m);
    }
    if (turnToPrey(g, m, around)) return;
    if (!g.dying) {
        if (m.life < m.lifeMax >> 1 && highRandom(g) >= 0x80) {       // bears children, two at a time
            Creature *child = &g.creatures[29];
            if (!(child->flags & Free)) child--;
            if (child->flags & Free && (child == &g.creatures[29] || !shutAhead(g, m, m.facing))) {
                *child = m;
                m.action = Pushing << 3 | 2;
                m.picture = 8;
                const u16 will = child->intellect | child->intellectPart << 8;
                child->intellect = u8(will - 10);
                child->intellectPart = u8((will - 10) >> 8);
                child->setPower(child->power() - 5);
                child->level = 10;
                child->program = 32;
                child->action = 0;
                child->picture = 2;
                child->life = 80;
                step(g, *child, 0);
                step(g, *child, 0);
                playSound(g, 15, 5);
                m.magic ^= 1;
                child->program = m.magic ? 33 : 32;
                child->kind = m.magic ? 0x32 : 0x2D;
                child->unknown2C = m.magic ? 0x8514 : 0x8504;
                return;
            }
        }
        u8 direction;
        if (seesHero(g, m, 0, 16, direction)) {
            if (turnTo(m, direction) != Turn::None) return;
            m.action &= 0xC0;
            m.wait = 0;
            if (distanceToHero(g, m.place) <= 8) return stab();
            m.target = m.place;
            for (int i = 0; i < 7 && !cliffAhead(g, m, m.facing); i++) {
                squareAhead(g, m, m.facing, m.place);
                Creature &e = bolt(g, m, m.facing, m.kind, 31, mind(m));
                e.action = 0;
                e.picture = i ? 16 : 14;
                e.wait = 6;
            }
            m.place = m.target;
            playSound(g, 12, 5);
            begin(m, Pushing, 2);
            m.state |= Posing;
            m.picture = 8;
            return;
        }
    }
    if (lowRandom(g) > 0x40 || !toHero(g, m)) rove(g, m, false);
}

// File 45: he hides in a veil among three images of himself, and sometimes a parry leaves a double behind.
// True: he is behind the veil if it is up.
constexpr u8 VeilUp = Object;
bool illusionistMoves(Game &g, Creature &m) {
    constexpr u8 Double = 31, Dying = 0x20;
    const bool isDouble = m.program != 30;
    g.looker = g.address(&m);
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        if (!isDouble) { die(g, m); return false; }
        if (!(m.condition & Dying)) {
            m.flags |= Object | Passive;
            m.condition |= Dying;
            m.picture = 18;
            m.wait = 0;
            m.place = m.target;
            return false;
        }
        const u8 time = ++m.wait;
        if (time >= 1 && time <= 5) { m.picture ^= 1; return false; }
        if (time == 6) { m.picture = 20; return false; }
        if (time < 7 || time > 9) { m.condition &= ~Dying; die(g, m); return false; }
        if (time == 7) {                      // a double bursts when it dies
            playSound(g, 0x37, 10);
            for (int i = 0; i < 4; i++) {
                Creature &e = newEffect(g, g.boltTemplate);
                e.facing = (m.facing + i) & 3;
                e.place = e.target = m.target;
                e.setPower(m.power());
                e.picture = 22;
                e.program = 17;
                e.action = 16;
                e.wait = 4;
                send(g, e);
            }
            Creature *v = creatureOver(g, m);
            const bool frozen = v && v->state & Frozen;
            if (frozen) thaw(*v);
            if (v && !(frozen && v->traits & HalvesFire)) { v->state &= ~Guarding; strike(g, m, *v, m.power()); }
        }
        m.picture++;
        return false;
    }
    if (m.picture == ParryPose) {
        playSound(g, 6, 8);
        m.picture = GuardPose;
        if (!isDouble) {
            Creature *other = nullptr;
            if (lowRandom(g) >= 0x40)
                for (int i = 29; i >= 28 && !other; i--) if (g.creatures[i].flags & Free) other = &g.creatures[i];
            if (other) {
                g.events[0x20]++;
                *other = m;
                other->action = Special << 3;
                other->life = 2;
                other->level = 10;
                other->program = Double;
                m.wait = 6;
            } else prepare(m, Pushing, 0, 24, 1);
        }
    }
    if (!ready(m, Frozen | Guarding)) return true;
    if (inHands(m)) return false;
    if (doing(m)) m.wait = 0;
    auto cover = [&] { m.action &= 0xC0; raiseShield(m); return true; };
    auto wanders = [&] {
        m.mode &= ~HasTurned;
        switch (wander(g, m)) {
        case Walk::Turned: return true;
        case Walk::TurnedAtCorner: step(g, m, 0); break;
        case Walk::Moved: break;
        }
        m.picture = 1;
        return true;
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        if (!phase) { rest(m, 6, 0); m.wait = 3; return true; }
        m.picture = phase;
        m.state |= Posing;
        strikeAhead(g, m);
        return true;
    }
    case Pushing: {                           // his images part from him to both sides, or come back
        const u8 phase = (m.action + 1) & 7;
        m.action = (m.action & 0xF8) | phase;
        if (phase == 4) { begin(m, Resting); m.flags |= Passive | Object; m.picture = 28; m.magic = 6; return false; }
        if (!phase) { begin(m, Resting); m.flags &= ~(Passive | Object); m.picture = 24; return false; }
        const u8 apart = phase < 4 ? phase : 8 - phase;
        m.picture = 24 + apart;
        const u8 sides[] = {u8(m.facing + 1), u8(m.facing ^ 2)};
        for (u8 side : sides) {
            Creature &e = newEffect(g, m);
            e.program = e.wait = Afterimage;
            for (int i = apart; i--;) e.place = e.place + g.steps[4 + (side & 3)];
        }
        return false;
    }
    case Special: {                           // the way of the double: straight on, leaving images
        m.picture = 6;
        Creature &e = newEffect(g, m);
        e.program = Afterimage;
        e.wait = 4;
        e.flags |= Passive | Object;
        playSound(g, 0x17, 9);
        if (m.action & 7) {
            step(g, m, 0);
            if (m.action & 7) return true;
            m.action &= 0xC0;
            m.wait = 3;
            return false;
        }
        const u8 facing = m.facing;
        if (wander(g, m) != Walk::TurnedAtCorner) return false;
        step(g, m, 0);
        m.mode &= ~HasTurned;
        m.facing = facing;
        return false;
    }
    case Leaping:
        if (m.picture == 12) { step(g, m, 2); step(g, m, 2); m.picture++; return true; }
        step(g, m, m.pace);
        m.picture++;
        if (!phaseOf(m)) m.action &= 0xC0;
        return true;
    case Casting: {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { rest(m, 0, 0); m.wait = 4; return false; }
        m.action = (m.action & 0xFC) | phase;
        m.picture++;
        const bool second = m.condition & SecondSpell;
        Creature &e = newEffect(g, g.boltTemplate);
        e.facing = m.facing;
        e.place = e.target = m.place;
        send(g, e);
        e.setPower(second ? m.power() : mind(m));
        e.picture = second ? 10 : 0;
        e.program = second ? 33 : 32;
        return !second;
    }
    }
    m.picture &= 8;
    if (underWay(g, m)) return true;
    if (m.flags & VeilUp && m.magic) { m.magic--; return wanders(); }
    m.pace = m.wait = 1;
    m.picture = 0;
    const u8 around = preyAround(g, m);
    if (around) m.mode &= ~HasTurned;
    if (around & Ahead) {
        m.action &= 0xC0;
        m.wait = 0;
        if (m.flags & VeilUp) { m.action |= Pushing << 3 | 4; return true; }
        const u8 luck = lowRandom(g);
        if (luck <= 0x20) { m.action |= Striking << 3 | 2; m.picture = 2; return true; }
        if (luck > 0x40 || shutOrTaken(g, m, m.facing ^ 2)) return cover();
        prepare(m, Leaping, 0, 12, 0);
        m.mode &= ~HasTurned;
        return true;
    }
    if (turnToPrey(g, m, around)) return true;
    u8 direction;
    if (seesHero(g, m, 0, 20, direction)) {
        const bool turned = m.facing != direction;
        m.facing = direction;
        if (turned) return true;
        m.action &= 0xC0;
        if (m.flags & VeilUp) return wanders();
        const u8 luck = lowRandom(g);
        if (luck > 0x40) {
            if (luck > 0xE0) m.condition &= ~SecondSpell; else m.condition |= SecondSpell;
            prepare(m, Casting, 2, luck > 0xE0 ? 10 : 16, 0);
            return false;
        }
        if (shutOrTaken(g, m, m.facing)) return wanders();
        step(g, m, 0);
        m.mode &= ~HasTurned;
        m.picture = 9;
        m.wait = m.pace = 0;
        return true;
    }
    if (lowRandom(g) <= 0x40) {
        direction = directionToHero(g, m);
        if (!shutOrTaken(g, m, direction)) {
            const bool turned = m.facing != direction;
            m.facing = direction;
            if (!turned) { step(g, m, 0); m.picture = 1; }
            return true;
        }
    }
    if (wander(g, m) == Walk::Moved) m.picture = 1;
    return true;
}
void illusionist(Game &g, Creature &m) { if (illusionistMoves(g, m) && m.flags & VeilUp) m.picture = 28; }

// File 46: vanishes and appears elsewhere. A second record, a quarter of a square ahead, is drawn with it.
void shadeMoves(Game &g, Creature &m) {
    if (!ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    auto slip = [&](u8 direction) {
        if (creatureAhead(g, m, direction) || shutToFliers(g, m, direction)) return false;
        squareAhead(g, m, direction, m.target);
        m.flags |= Passive;
        return true;
    };
    auto whisper = [&] { if (onScreen(g, m.place)) playSound(g, 0x2C, 4); };
    auto swayAround = [&] { m.action = (m.action & 0xC0) | Special << 3; m.picture = 0; };
    auto cast = [&] { prepare(m, Striking, 2, 0, 0); };
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (!phase) { m.action &= 0xC0; m.picture = 0; m.state &= ~Posing; return; }
        m.picture = 3;
        Creature &e = bolt(g, m, m.facing, m.kind, 23, mind(m));
        e.picture = 8;
        playSound(g, 11, 4);
        return send(g, e);
    }
    if (doing(m) == Pushing) {
        const u8 phase = nextPhase(m);
        if (phase) { m.picture = phase == 2 ? 2 : 0; if (phase == 3) m.place = m.target; return; }
        m.picture = 2;
        m.flags &= ~Passive;
        m.action &= 0xC0;
        if (lowRandom(g) > 0x80 || !slip(m.action >> 6)) return;
        begin(m, Pushing);
        return whisper();
    }
    if (doing(m) == Special) {
        if (nextPhase(m)) { m.picture ^= 1; return; }
        m.action &= 0xC0;
        m.picture = 0;
    } else {
        m.picture = 0;
        if (underWay(g, m)) return;
    }
    bool slips = lowRandom(g) < 0x10;
    if (!slips) {
        const u8 around = preyAround(g, m);
        if (around & Ahead) {
            const u8 luck = lowRandom(g);
            if (luck < 0x20) return cast();
            if (luck < 0x60) return swayAround();
            slips = true;
        } else if (turnToPrey(g, m, around)) return;
    }
    if (slips)
        for (int i = 0; i < 4; i++) {
            const u8 direction = ((m.facing ^ 2) + i) & 3;
            if (!slip(direction)) continue;
            m.action = direction << 6 | Pushing << 3;
            m.picture = 2;
            m.wait = 0;
            return whisper();
        }
    u8 direction;
    if (seesHero(g, m, 0, 24, direction)) {
        m.mode &= ~HasTurned;
        if (turnTo(m, direction) == Turn::None) lowRandom(g) <= 0x80 ? cast() : swayAround();
        return;
    }
    if (hover(g, m) == Walk::Moved) m.picture = 1;
}
void shade(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!m.life) { vanish(casterOf(g, m)); if (dead(g, m)) return; }
    shadeMoves(g, m);
    Creature &image = casterOf(g, m);
    image.flags &= ~Free;
    image.place = m.place;
    image.target = m.target;
    image.facing = m.facing;
    image.picture = m.picture;
    image.action = 0;
    advance(g, image, 0);
}

// ---- file 47, the last enemy: a body of a head and twelve limbs, which lie in front of it in the list
// What it does hurts past every defence; only the magic shield halves it.

constexpr int Limbs = 12;
void hurt(Game &g, Creature &v, u16 damage) { harm(g, v, v.state & Shielded ? damage >> 1 : damage); }
bool ended(Creature &m) { return --m.wait & 0x80; }
void stirs(Game &g, Creature &m) { g.looker = g.address(&m); m.state &= ~Frozen; }
// Everybody in front of `m` in the list, down to the second monster, `most` of them.
template <class F> void eachLimb(Game &g, Creature &m, int most, F f) {
    for (Creature *c = &m - 1; most-- && c > g.creatures + 1; c--) if (!(c->flags & Free)) f(*c);
}
Place offsetAt(const Game &g, u16 address) { return {g.code[address], g.code[address + 1]}; }
bool throwsDown(Game &g, Creature &v, u8 time) {
    if (&v != &g.hero || !v.life) return false;
    throwHero(g);
    v.wait = time;
    return true;
}

void puff(Creature &c) { if (++c.picture == 4) vanish(c); }

// A seed that opens, throws out four sparks and turns into a mouth that swallows the hero: he falls to the next map.
void seed(Game &g, Creature &m) {
    if (doing(m) == Striking) {
        m.action = (m.action & 0xF8) | u8(m.action + 1);
        const u8 phase = phaseOf(m);
        if (phase == 1) m.picture = 9;
        if (phase == 2) m.picture = 10;
        if (phase != 3) return;
        m.kind = 0x34;
        m.program = 22;
        m.picture = 0;
        m.wait = 10;
        for (u8 direction = 0; direction < 4; direction++) {
            Creature &e = newEffect(g, m);
            e.facing = direction;
            e.action = 0;
            advance(g, e, 0);
        }
        m.kind = 0x3E;
        m.action = Pushing << 3;
        m.program = 21;
        m.wait = 20;
        return;
    }
    if (doing(m) != Pushing) {
        if (++m.picture <= 8) return;
        m.picture = 5;
        if (ended(m)) m.action = Striking << 3;
        return;
    }
    m.picture ^= 1;
    if (Creature *prey = preyAt(g, m.place)) {
        hurt(g, *prey, 20);
        if (prey == &g.hero && prey->life) {
            calmHero(g);
            g.stairsFacing = 0;
            g.stairsPlace = 0x3C58;
            g.heroStep = 4;
            prey->action = (prey->action & 0xC0) | Stepping << 3;
            prey->place = prey->target;
        }
        return vanish(m);
    }
    if (phaseOf(m)) return step(g, m, 0);
    if (ended(m)) return vanish(m);
    const u8 around = preyAround(g, m);
    if (!around) { wander(g, m); return; }
    m.mode &= ~HasTurned;
    if (around & Ahead) return glide(g, m, 0);
    turnToPrey(g, m, around);
}

// Half steps through the air towards the hero. True if it has met prey; false also when it has vanished.
Creature *drifts(Game &g, Creature &m, u8 direction) {
    Place p;
    if (!squareAhead(g, m, direction, p) || heightAt(g, p) >= g.flyLimit) { vanish(m); return nullptr; }
    advance(g, m, 0);
    Creature *v = creatureOver(g, m);
    return v && isPrey(g, v) ? v : nullptr;
}
Creature *driftsOn(Game &g, Creature &m) {
    advance(g, m, 0);
    Creature *v = creatureOver(g, m);
    return v && isPrey(g, v) ? v : nullptr;
}
void scorch(Game &g, Creature &m, Creature &v, u16 damage) {
    const u16 before = v.life;
    hurt(g, v, damage);
    playSound(g, 3, 5);
    if (v.life != before) blind(g, v, 5);
    vanish(m);
}
void spark(Game &g, Creature &m) {
    g.looker = g.address(&m);
    m.picture ^= 1;
    Creature *v;
    if (m.action & 7) v = driftsOn(g, m);
    else {
        if (ended(m)) return vanish(m);
        m.facing = directionToHero(g, m);
        v = drifts(g, m, m.facing);
    }
    if (v) scorch(g, m, *v, 15);
}
// A great ball with a tail. The square it looks at before each step is chosen by a leftover of the register AL.
void comet(Game &g, Creature &m, u8 leftover) {
    g.looker = g.address(&m);
    m.picture = (m.picture + 1) & 3;
    Creature *v;
    if (m.action & 7) v = driftsOn(g, m);
    else {
        if (!(++m.wait & 1)) {
            Creature &tail = bolt(g, m, 0, 0x33, 27, m.power());
            tail.facing = g.boltTemplate.facing;
            tail.wait = 30;
            leftover = u8(m.power());
        }
        v = drifts(g, m, leftover);
    }
    if (v) scorch(g, m, *v, 40);
}
void wisp(Game &g, Creature &m) {
    g.looker = g.address(&m);
    Creature *v;
    if (const u8 phase = phaseOf(m)) { m.picture = phase + 2; v = driftsOn(g, m); }
    else {
        m.picture = (m.picture + 1) & 1;
        if (!m.picture) return;
        if (ended(m)) return vanish(m);
        const u8 luck = highRandom(g), direction = directionToHero(g, m);
        if (luck > 0x80) return;
        m.facing = luck > 0x40 ? direction : luck & 3;
        v = drifts(g, m, m.facing);
        if (!(m.flags & Free)) m.picture = 2;
    }
    if (!v) return;
    const u16 before = v->life;
    hurt(g, *v, 30);
    playSound(g, 3, 5);
    vanish(m);
    if (v != &g.hero || v->life == before || !v->life) return;
    if (!(v->state & Shielded)) return blind(g, *v, 10);
    v->state &= ~Shielded;
    g.guardTime = 0;
}

// The limbs turn around the head like the spokes of a wheel. Where each one stands is written in the program itself.
void wheel(Game &g, Creature &m) {
    constexpr u16 Targets = 0xC98D, Places = 0xC9ED, Pushes = 0xCA4D;
    stirs(g, m);
    if (!ended(m)) return;
    m.wait = m.pace;
    const u8 phase = (m.action + 1) & 3;
    m.action = (m.action & 0xF8) | phase;
    m.picture = g.events[6] = phase | 4;
    for (int i = 0; i < Limbs; i++) {
        const u16 row = (phase * Limbs + i) * 2;
        Creature &limb = *(&m - 1 - i);
        limb.place = m.place + offsetAt(g, Places + row);
        limb.target = m.place + offsetAt(g, Targets + row);
        Creature *prey = anyPreyAt(g, limb.target);
        if (!prey) continue;
        hurt(g, *prey, 40);
        playSound(g, 4, 5);
        if (prey == &g.hero && prey->life) knockHero(g, g.code[Pushes + row]);
    }
}
void coil(Game &g, Creature &m) {             // sends the limbs to their places around the head
    u16 at = 0xCFF3;
    eachLimb(g, m, Limbs, [&](Creature &c) { c.target = m.target + offsetAt(g, at); at += 2; });
}
void trample(Game &g, Creature &m) {
    Creature *prey = anyPreyAt(g, m.place);
    if (!prey || g.heroStep == HeroLeaps) return;
    hurt(g, *prey, 40);
    playSound(g, 4, 5);
    throwsDown(g, *prey, 10);
}
void curlUp(Game &g, Creature &m, bool again) {
    coil(g, m);
    eachLimb(g, m, Limbs + 1, [&](Creature &c) { c.program = 14; c.action = Pushing << 3; c.wait = 1; if (again) c.pace = 1; });
    m.program = 13;
    m.action = Pushing << 3;
    m.wait = 0;
}

void crawl(Game &g, Creature &m, u8 direction) {
    const Place d = g.steps[direction & 7];
    if (const u8 phase = phaseOf(m)) m.action = (m.action & 0xFC) | ((phase + 1) & 3);
    else {
        const Place p = m.place + square(d);
        if (heightAt(g, p) > g.walkLimit) return;
        m.target = p;
        m.action = (m.action & 0xF8) + 1;
    }
    m.place = m.place + d;
}
void snake(Game &g, Creature &m) {            // the body in a row, creeping
    stirs(g, m);
    if (!ended(m)) return;
    m.wait = 0;
    auto creep = [&](u8 phase) {
        crawl(g, m, m.facing);
        m.picture = phase | 4;
        trample(g, m);
    };
    const u8 next = (m.action + 1) & 3;
    if (doing(m) == Pushing) return creep(next);
    if (doing(m) != Striking) {               // it uncoils: every part follows a moment later
        for (int i = 14; i > 1; i--) {
            Creature &c = g.creatures[i];
            if (c.flags & Free) continue;
            c.program = 24;
            c.action = Pushing << 3;
            c.wait = 1;
            c.magic = 2;
        }
        m.program = 24;
        m.action = Striking << 3;
        m.wait = 0;
        m.magic = 2;
        return;
    }
    if (phaseOf(m)) return creep(next);
    m.magic--;
    if (m.magic & 0x8000) return curlUp(g, m, false);
    Creature *prey = m.magic ? nullptr : preyAhead(g, m);
    if (prey == &g.hero && prey->life) {      // breathes fire at him
        hurt(g, *prey, 30);
        playSound(g, 12, 5);
        Creature &e = newEffect(g, g.boltTemplate);
        e.place = e.target = prey->place;
        e.kind = 0x31;
        e.picture = 0;
        e.program = 20;
        throwHero(g);
        prey->wait = 10;
    }
    creep(1);
}
void slider(Game &g, Creature &m) {           // the body in a row, sliding from wall to wall
    stirs(g, m);
    if (!ended(m)) return;
    m.wait = 0;
    auto slide = [&](u8 phase) { glide(g, m, 0); m.picture = phase | 4; trample(g, m); };
    const u8 next = (m.action + 1) & 3;
    if (doing(m) == Pushing) return slide(next);
    if (doing(m) == Striking) {
        if (phaseOf(m)) return slide(next);
        return shutAhead(g, m, m.facing) ? curlUp(g, m, true) : slide(1);
    }
    if (!phaseOf(m)) {
        eachLimb(g, m, Limbs + 1, [&](Creature &c) { c.action = Pushing << 3; c.pace = c.wait = 0; c.target = place(c.drop); });
        m.action |= 1;
        m.wait = 0;
    }
    m.picture = g.events[6] = ((m.picture + 1) & 3) | 4;
    bool busy = false;                        // some limb is not yet at its place
    eachLimb(g, m, Limbs, [&](Creature &c) { busy |= doing(c) != Striking; });
    if (busy) return;
    eachLimb(g, m, Limbs + 1, [&](Creature &c) {
        c.facing = u8(c.magic);           // the direction they will slide in
        c.program = 25;
        c.action = Pushing << 3;
        c.wait = 1;
        c.flags &= ~(Passive | Object);
    });
    m.facing = u8(m.magic);
    m.action = Striking << 3;
    m.wait = 0;
}
}

bool masterProgram(Game &g, Creature &m, u8 file, u8 number, u8 leftover) {
    if (file == 44) file = 41;
    if (file == 40 && number >= 10) file = 43;
    if (file == 40 && (number == 4 || number == 5)) file = 41;
    switch (file * 100 + number) {
    case 1006: burrower(g, m); break;
    case 1007: lander(g, m); break;
    case 2003: tunneller(g, m); break;
    case 2004: hound(g, m); break;
    case 2208: calledOne(g, m); break;
    case 2304: follower(g, m); break;
    case 2306: ember(g, m); break;
    case 2307: homingFlame(g, m); break;
    case 2308: glimmer(m); break;
    case 2311: case 2312: brother(g, m); break;
    case 2501: stroller(g, m); break;
    case 2502: twiceBorn(g, m); break;
    case 2503: case 2504: m.program == 24 ? fireBomb(g, m) : fireball(g, m); break;
    case 2505: flameDancer(g, m); break;
    case 2506: cursedBolt(g, m, {.flickers = true, .silences = false}); break;
    case 2600: duellist(g, m); break;
    case 2601: cursedBolt(g, m, {.flickers = true, .silences = true}); break;
    case 2602: quickBlade(g, m); break;
    case 2603: armsMaster(g, m); break;
    case 2604: cursedBolt(g, m, {.flickers = false, .silences = false}); break;
    case 2700: shadowRunner(g, m); break;
    case 2701: bladeThrower(g, m); break;
    case 2702: piercingBlade(g, m); break;
    case 2703: spellbreaker(g, m); break;
    case 2704: shieldBreaker(g, m); break;
    case 3001: darkBolt(g, m); break;
    case 3207: spearMouth(g, m); break;
    case 3208: spear(g, m); break;
    case 3209: eggMouth(g, m); break;
    case 3210: hatchling(g, m); break;
    case 4104: moth(g, m); break;
    case 4105: silentCloud(g, m); break;
    case 4106: pouncer(g, m); break;
    case 4110: acrobat(g, m); break;
    case 4210: battleMage(g, m); break;
    case 4211: meltingBolt(g, m); break;
    case 4212: chillingBolt(g, m); break;
    case 4310: sorceress(g, m); break;
    case 4312: case 4313: phantomChild(g, m); break;
    case 4510: case 4511: illusionist(g, m); break;
    case 4512: case 4513: fireOrBlade(g, m); break;
    case 4602: shade(g, m); break;
    case 4610: case 4611: iceOrVenom(g, m); break;
    case 4612: case 4613: spirit(g, m); break;
    case 4700: puff(m); break;
    case 4701: seed(g, m); break;
    case 4702: spark(g, m); break;
    case 4703: wheel(g, m); break;
    case 4704: snake(g, m); break;
    case 4705: slider(g, m); break;
    case 4706: comet(g, m, leftover); break;
    case 4707: wisp(g, m); break;
    default: return false;
    }
    return true;
}
}
