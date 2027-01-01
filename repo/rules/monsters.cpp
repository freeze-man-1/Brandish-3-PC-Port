// What the monsters do. Each file of monsters has its own short programs, but most of them are the same walker with
// another temper: how readily it strikes, how long it takes and what comes with the blow.
// A program is named by its file and its place in it; what files 42 to 45 and 21 and 23 share is written once.
#include "temper.h"

namespace rules {
namespace {
// ---- file 10, the first dungeon

// A statue that turns to the hero.
void watcher(Game &g, Creature &m) {
    if (gone(g, m)) return;
    if (!(--m.wait & 0x80)) return;
    m.facing = directionToHero(g, m);
    m.wait = m.pace;
    m.state &= ~(Frozen | Guarding | Posing);
}

// Something that breaks in three frames and leaves rubble.
void breakable(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (m.life) return;
    m.flags |= Object;
    const u16 square = word(m.place) >> 2;
    setGround(g, (square >> 8) * 32 + (square & 0xFF), 0x68);
    if (++m.picture >= 3) vanish(m);
}

// Harmless and never dies: a step, a long pause, another step.
void rambler(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!ready(m, Frozen | Guarding)) return;
    m.picture = 0;
    if (!phaseOf(m)) { stroll(g, m, false); return; }
    walkOn(g, m);
    if (!phaseOf(m)) m.wait = 15;
}

// Strikes in the middle of its blow; some hop back then.
void hopper(Game &g, Creature &m, bool hops) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        if (phase == 1) { m.picture ^= 1; m.state |= Posing; return; }
        if (phase == 2) {
            Creature *prey = preyAhead(g, m);
            if (!prey) return;
            hit(g, m, *prey);
            m.state |= Posing;
            m.picture ^= 1;
            return;
        }
        m.picture ^= 1;
        m.state &= ~Posing;
        m.action &= 0xC0;
        if (hops) stepBack(g, m);
        return;
    }
    m.picture = 0;
    if (doing(m) == Pushing ? phaseOf(m) : m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, !hops); return; }
    m.wait = 0;
    if (randomWord(g) > 0x4000) return;
    begin(m, Striking);
    m.picture = 0;
}

// Never quite at rest: between its steps it sways in four pictures.
void swayer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    auto sway = [&] {
        const u8 phase = (m.action + 1) & 3;
        begin(m, phase ? Striking : Resting, phase);
        m.picture = 4 + phase;
    };
    if (doing(m) == Striking) return sway();
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 3;
        m.state &= ~Posing;
        if (phase) { m.action = (m.action & 0xF8) | phase; m.picture = 9; return; }
        m.action &= 0xC0;
        m.picture = 0;
        return;
    }
    m.picture = 0;
    if (phaseOf(m)) {
        const u8 before = m.action;
        step(g, m, 0);
        m.picture = (before + 1) & 3;
        return;
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (randomWord(g) > 0x6000) return sway();
        begin(m, Pushing, 2);
        m.state |= Posing;
        m.picture = 8;
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        return;
    }
    if (around & Behind) { turnAtRandom(g, m); return sway(); }
    if (around) return turnAtCorner(g, m, around);
    if (randomWord(g) > 0xA000) return sway();
    m.mode &= ~HasTurned;
    if (wander(g, m) != Walk::Moved) return sway();
    m.picture = 1;
}

// Flies through its prey and hurts it by touching.
struct Flier {
    bool restless = false;                    // moves in every frame
    bool asksForHero = false;                   // asks whether the hero falls, whoever the prey is
    bool fourPictures = false, glides = false, byBytes = false;
    bool sparesFallen = true;                 // not whoever falls or dies
    bool turnsForBehind = true;               // prey behind makes it turn, not only look for a way
    bool pauses = false;                      // hovers on the spot now and then
    bool icy = false;                         // its touch freezes the hero, and it leaves him alone while he is frozen
};
void flier(Game &g, Creature &m, const Flier &f) {
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    m.picture = f.icy || f.fourPictures ? (m.picture + 1) & 3 : m.picture ^ 1;
    m.wait = f.restless ? 0 : m.pace;
    m.state &= ~Frozen;
    if (f.pauses && doing(m)) {
        m.wait = 0;
        if (doing(m) == Striking) {
            const u8 phase = (m.action + 1) & 7;
            m.action = phase ? (m.action & 0xF8) | phase : m.action & 0xC0;
            return;
        }
    }
    auto roam = [&] {
        if (f.pauses && lowRandom(g) <= 8) return begin(m, Striking);
        flyAround(g, m, f.byBytes);
    };
    Creature *prey = preyAt(g, m.place);
    if (prey && f.sparesFallen && (g.dying || doing(f.asksForHero ? g.hero : *prey) == Falling)) prey = nullptr;
    if (prey) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (f.icy && prey == &g.hero && !(g.hero.traits & HalvesIce)) { g.hero.state |= Frozen; g.hero.wait += 5; }
        if (m.action & 7) return f.glides ? glide(g, m, 0) : step(g, m, 0);
        flyOn(g, m);
        if (!(m.action & 7)) roam();
        return;
    }
    if (m.action & 7) return f.glides ? glide(g, m, 0) : step(g, m, 0);
    if (f.icy && g.hero.state & Frozen) return flyAround(g, m, f.byBytes);
    const u8 around = preyAround(g, m);
    if (around & Ahead) return flyOn(g, m);
    if (around & Behind && f.turnsForBehind) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return; }
    if (around && !(around & Behind)) return flySideways(g, m, around, f.byBytes);
    roam();
}

// Lunges a square ahead: the blow goes through a guard and throws the hero back.
void lunger(Game &g, Creature &m) {
    const Fighter f{.eager = 0x4000, .wait = 1, .alwaysPosing = true, .wieldable = true};
    if (doing(m) != Striking) return fighter(g, m, f);
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (((m.action + 1) & 3) != 3) return fighterBlow(g, m, f);
    m.action |= 3;
    m.picture = 3;
    m.state |= Posing;
    m.wait = 1;
    Creature &image = newEffect(g, m);
    image.program = image.wait = Afterimage;
    image.picture = 6;
    image.action = 0;
    advance(g, image, 0);
    advance(g, image, 0);
    Creature *prey = preyAhead(g, m);
    if (!prey) return;
    prey->state &= ~Guarding;
    hit(g, m, *prey);
    if (prey == &g.hero) knockHero(g, m.facing);
}

// Slow in everything, and it backs away after a blow. The venomous ones strike in every phase.
struct Creeper { bool venomous; bool retreats; bool drains = false; };
void creeper(Game &g, Creature &m, const Creeper &c) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (c.drains && doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        if (phase == 0) {
            m.action &= 0xC0;
            if (c.venomous ? lowRandom(g) <= 0x40 : c.retreats) stepBack(g, m);
            return;
        }
        m.picture = c.venomous ? 2 : c.drains ? phase & 1 : phase;
        if (c.drains ? phase == 2 : phase != 3 && !c.venomous) return;
        m.state |= Posing;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        const u16 before = prey->life;
        hit(g, m, *prey);
        if (c.venomous && prey->life != before) poison(g, *prey, 20);
        if (c.drains && prey == &g.hero && prey->life && prey->life != before) prey->magic = prey->magic > 20 ? prey->magic - 20 : 0;
        return;
    }
    m.picture = 0;
    if (doing(m) == Pushing ? phaseOf(m) : m.action & 7) return walkOn(g, m);
    m.action &= 0xC0;
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        m.wait = 0;
        if (lowRandom(g) <= 0x40) begin(m, Striking, c.venomous ? 2 : 1);
        return;
    }
    if (turnToPrey(g, m, around)) return;
    if (lowRandom(g) <= 0x80) stroll(g, m, false);
}

// A dead one lies there for a while and rises again, unless he was struck down for good. True: it lies.
struct Rising { u8 fallen, lying, nearly, time, again; int rising = -1; };     // pictures and times
bool rises(Game &g, Creature &m, const Rising &r) {
    g.looker = g.address(&m);
    if (m.life) return false;
    if (!(m.flags & Object)) {
        if (m.condition & Struck) { perish(g, m); return true; }
        m.flags |= Passive | Object;
        m.mode |= 0x20;
        m.state = 0;
        m.picture = r.fallen;
        m.wait = r.time;
        if (doing(m)) m.action &= 0xC0;
        return true;
    }
    switch (--m.wait) {
    case 0: m.picture = 0; m.life = m.lifeMax; m.flags &= ~Object; return true;
    case 1: m.picture = r.nearly; return true;
    case 2: break;
    default: m.picture = r.lying; return true;
    }
    // There must be room to stand up.
    const GroundItem *under = nullptr;
    for (int i = 31; i >= 0 && !under; i--) if (!(g.groundItems[i].slot.item & 0x80) && same(g.groundItems[i].place, m.target)) under = &g.groundItems[i];
    if (creatureOver(g, m) || (under && under->slot.item == 0x5B) || heightAt(g, m.target) >= g.walkLimit) { m.wait = r.again; m.picture = r.lying; return true; }
    m.mode &= ~0x20;
    m.flags &= ~Passive;
    if (r.rising >= 0) m.picture = r.rising;
    return true;
}

// ---- file 11

// Runs at the hero as soon as it sees him along a row or column.
void charger(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        if (phase != 1) { endBlow(m, 2); m.picture = 1; return; }
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        m.state |= Posing;
        m.picture = 3;
        return;
    }
    if (doing(m) == Pushing) {
        if (phaseOf(m)) { step(g, m, 0); m.picture ^= 2; return; }
        m.picture = 0;
        m.action &= 0xC0;
        if (Creature *prey = preyAhead(g, m)) {
            hit(g, m, *prey);
            begin(m, Striking, 1);
            m.state |= Posing;
            m.picture = 3;
            return;
        }
    } else {
        m.picture = 0;
        if (phaseOf(m)) {
            step(g, m, 0);
            m.picture = phaseOf(m) == 3 ? 1 : phaseOf(m);
            return;
        }
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        m.wait = 0;
        if (randomWord(g) > 0x4000) return;
        begin(m, Striking);
        m.picture = m.wait = 1;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    if (randomWord(g) < 0x5000) return;
    if (m.place.x != g.hero.place.x && m.place.y != g.hero.place.y) { stroll(g, m, false); return; }
    const u8 direction = directionToHero(g, m);
    if (direction != m.facing) {
        m.mode &= ~HasTurned;
        m.facing ^= 2;
        if (m.facing == direction) turnAtRandom(g, m);
        else m.facing = direction;
        return;
    }
    if (heroInLine(g, m)) {
        m.mode &= ~HasTurned;
        if (!shutAhead(g, m, m.facing)) {
            step(g, m, 0);
            if (m.action & 1) { m.picture = 3; begin(m, Pushing, 1); return; }
        }
    }
    stroll(g, m, true);
}

void sendFire(Game &g, const Creature &m, Creature &fire, bool passive = false) {
    fire.action = 0;
    fire.program = 3;
    fire.facing = m.facing;
    fire.place = fire.target = m.place;
    fire.setPower(mind(m));
    if (!passive) fire.flags &= ~Passive;     // else it goes through other spells
    playSound(g, 11, 4);
    advance(g, fire, 0);
    advance(g, fire, 0);
}

// About turn takes two frames.
void turnTowards(Creature &m, u8 direction) {
    if (m.facing != direction) m.facing = (m.facing ^ 2) == direction ? (direction + 1) & 3 : direction;
}

// Fights close by, and throws fire along rows and columns.
void fireThrower(Game &g, Creature &m) {
    const Fighter f{.eager = 0x6000, .firstPhase = 2, .firstWait = 1, .wait = 1, .alwaysPosing = true, .goesOn = true, .firstPicture = 2};
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) return fighterBlow(g, m, f);
    if (doing(m)) m.wait = 0;
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 3;
        if (phase == 0) return endBlow(m, 2);
        m.action = (m.action & 0xF8) | phase;
        m.picture = 2;
        if (phase != 2) return;
        m.picture = 4;
        m.wait = 1;
        Creature &fire = newEffect(g, g.boltTemplate);
        fire.picture = 0;
        return sendFire(g, m, fire);
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m, Gait::Odd);
    const u8 around = preyAround(g, m);
    u8 direction;
    if (!around && seesHero(g, m, 0, 16, direction)) {
        direction = directionToHero(g, m);
        turnTowards(m, direction);
        if (randomWord(g) <= 0x6000) begin(m, Pushing);
        return;
    }
    fighterRests(g, m, f);
}

// The same with a longer run up, two quarters of a square in a frame.
void rammer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        if (phase != 1) return endBlow(m, 2);
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        m.state |= Posing;
        m.picture = 3;
        return;
    }
    if (doing(m) == Pushing) {
        if (phaseOf(m)) { step(g, m, 0); step(g, m, 0); m.picture ^= 1; return; }
        m.picture = 0;
        m.action &= 0xC0;
        if (Creature *prey = preyAhead(g, m)) { hit(g, m, *prey); begin(m, Striking); m.picture = 2; return; }
    } else {
        m.picture = 0;
        if (phaseOf(m)) return walkOn(g, m);
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        m.wait = 0;
        if (randomWord(g) > 0x4000) return;
        begin(m, Striking);
        m.picture = 2;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    const bool inRow = m.place.x == g.hero.place.x || m.place.y == g.hero.place.y;
    if (distanceToHero(g, m.place) > 16 || !inRow || !heroCanBeSeen(g)) { stroll(g, m, true); return; }
    const u8 direction = directionToHero(g, m);
    if (direction != m.facing) {
        m.facing ^= 2;
        if (m.facing == direction) turnAtRandom(g, m);
        else m.facing = direction;
        return;
    }
    if (heroInLine(g, m)) {
        m.mode &= ~HasTurned;
        if (!shutAhead(g, m, m.facing)) {
            step(g, m, 0);
            if (phaseOf(m)) {
                step(g, m, 0);
                m.wait = 0;
                m.picture = 1;
                m.action = (m.action & 0xC7) | Pushing << 3;
                return;
            }
        }
    }
    stroll(g, m, true);
}

// An eye that is open only while it aims and shoots; closed, nothing touches it.
void eye(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 7;
        if (phase != 5) {
            m.action = (m.action & 0xF8) | phase;
            m.picture = phase + 1;
            m.facing = directionToHero(g, m);
            return;
        }
        Creature &e = missile(g, m, 6, 26);
        e.target = m.place;
        e.setPower(m.power());
        launch(g, e, 11, 4);
        m.picture = 4;
        begin(m, Pushing);
        m.wait = 10;
        return;
    }
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 3;
        if (phase) { m.action = (m.action & 0xF8) | phase; m.picture--; return; }
        m.picture = 0;
        m.traits |= Untouchable;
        m.action &= 0xC0;
        m.wait = 5;
        return;
    }
    const bool inRow = m.place.x == g.hero.place.x || m.place.y == g.hero.place.y;
    if (distanceToHero(g, m.place) > 16 || !inRow || !heroInLine(g, m)) return;
    begin(m, Striking);
    m.picture = 1;
    m.traits &= ~Untouchable;
}

// Rises again like the warrior of file 41, and strikes three times in four.
void bones(Game &g, Creature &m) {
    if (rises(g, m, {.fallen = 6, .lying = 7, .nearly = 6, .time = 50, .again = 25})) return;
    m.condition &= ~Struck;
    if (!ready(m, Frozen)) return;
    if (inHerosHands(m)) { if (!stillInHands(m)) m.picture = 0; return; }
    if (doing(m) == Striking) return fighterBlow(g, m, {.eager = 0, .rest = 1});
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) < 0x40) return;
        begin(m, Striking, 1);
        m.wait = 0;
    } else if (around && !(around & Behind)) turnAtCorner(g, m, around);
    else stroll(g, m, false);
}

// ---- file 12

// Sets fire around itself, then strikes in all four directions.
void burningDancer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { m.action &= 0xC0; m.picture = 0; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 4 + phase;
        if (phase == 1) { playSound(g, 12, 4); return burst(g, m, mind(m)); }
        if (phase == 3)
            for (int i = 0; i < 4; i++) {
                if (Creature *prey = preyAhead(g, m)) strike(g, m, *prey, m.power());
                m.facing = (m.facing + 1) & 3;
            }
        return;
    }
    m.picture = 0;
    if (m.action & 7) { step(g, m, 0); m.picture = phaseOf(m); return; }
    if (!preyAround(g, m)) { stroll(g, m, true); return; }
    m.wait = 0;
    if (randomWord(g) > 0x4000) return;
    begin(m, Striking);
    m.picture = 4;
}

// A knight that throws fire, near or far.
void fireKnight(Game &g, Creature &m) {
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    auto aim = [&] { begin(m, Striking, 1); m.wait = 0; };
    auto faced = [&] {
        const u16 r = randomWord(g);
        if (r < 0x2000) { stroll(g, m, true); return; }
        if (r < 0x3000) return aim();
        raiseShield(m);
    };
    if (inHerosHands(m)) { if (!stillInHands(m)) faced(); return; }
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { m.action &= 0xC0; m.picture = 0; m.wait = m.pace + 1; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (phase != 3) return;
        m.wait = 1;
        return sendFire(g, m, missile(g, m, 8, 3));
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around & Ahead) return faced();
    if (around && !(around & Behind)) return turnAtCorner(g, m, around);
    u8 direction;
    if (!around && seesHero(g, m, 0, 16, direction)) { turnTowards(m, directionToHero(g, m)); return aim(); }
    stroll(g, m, true);
}

// Clings to its prey: what it leaves there belongs to the map's own programs. Then it passes on through him.
void clinger(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m, Gait::Odd);
    const u8 around = preyAround(g, m);
    if (around && !(around & (Ahead | Behind))) return turnAtCorner(g, m, around);
    Creature *prey = around & Ahead ? preyAhead(g, m) : nullptr;
    if (!prey) { stroll(g, m, true); return; }
    Creature &e = newEffect(g, g.boltTemplate);
    e.caster = g.address(prey);
    e.place = e.target = prey->place;
    e.kind = m.kind;
    e.setPower(m.power());
    e.picture = 4;
    e.life = e.wait = 10;
    e.program = 12;
    m.picture = 3;
    playSound(g, 0x29, 10);
    m.mode &= ~HasTurned;
    if (shutAhead(g, m, m.facing)) turnAtRandom(g, m);
    else advance(g, m, 0);
}

// Goes straight for the hero wherever he is.
void hunter(Game &g, Creature &m) {
    if (gone(g, m)) return;
    if (m.picture == 5) { playSound(g, 5, 8); m.picture = 4; }
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) return fighterBlow(g, m, {.eager = 0, .rest = 1});
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (randomWord(g) > 0x3800) { m.picture = 4; m.state |= Guarding; return; }
        begin(m, Striking, 1);
        m.wait = 0;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    m.mode &= ~HasTurned;
    const u8 direction = directionToHero(g, m);
    if (creatureAhead(g, m, direction) || shutAhead(g, m, direction)) { stroll(g, m, false); return; }
    const bool turned = m.facing != direction;
    m.facing = direction;
    if (turned) return;
    step(g, m, 0);
    m.picture = 1;
}

// Trembles for a while, then strikes without warning and throws the hero back.
void trembler(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing | Guarding)) return;
    auto tremble = [&] {
        const u8 phase = (m.action + 1) & 7;
        m.action &= 0xC0;
        if (!phase) return false;
        m.action |= Striking << 3 | phase;
        m.picture ^= 1;
        return true;
    };
    if (doing(m) == Striking) { if (tremble()) return; }
    else {
        m.picture = 0;
        if (m.action & 7) return walkOn(g, m);
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        Creature *prey = preyAhead(g, m);
        if (!prey) { stroll(g, m, true); return; }
        m.picture = 2;
        m.state |= Posing;
        hit(g, m, *prey);
        if (prey == &g.hero) knockHero(g, m.facing);
        tremble();
        return;
    }
    if (turnToPrey(g, m, around)) return;
    if (randomWord(g) < 0x4000) tremble();
    else stroll(g, m, true);
}

// ---- files 21 and 23

// Shoots along rows and columns; prey close by only makes it walk away. Some vanish and appear again behind themselves.
struct Archer {
    u8 nearest = 5, farthest = 16, picture = 6, program = 22;
    enum { Fixed, Strength, Mind } power = Fixed;
    bool turnsSlowly = false, vanishes = false;
    u8 sound = 11;
};
void archer(Game &g, Creature &m, const Archer &a) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (inHerosHands(m)) { if (!stillInHands(m) && a.turnsSlowly) m.picture = 0; return; }
    if (doing(m)) m.wait = 0;
    auto draw = [&] { begin(m, Striking, 1); m.wait = 0; };
    const u8 phase = (m.action + 1) & 3;
    if (doing(m) == Striking) {
        if (phase == 0) { m.action &= 0xC0; m.picture = 0; m.wait = m.pace; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (phase != 3) return;
        m.wait = 6;
        Creature &arrow = missile(g, m, a.picture, a.program);
        arrow.target = m.place;
        arrow.setPower(a.power == Archer::Fixed ? 15 : a.power == Archer::Strength ? m.power() : mind(m));
        arrow.flags &= ~Passive;
        return launch(g, arrow, a.sound, 5);
    }
    if (a.vanishes && doing(m) == Pushing) {
        if (phase) m.action = (m.action & 0xF8) | phase;
        else { m.flags &= ~(Passive | Object); m.action &= 0xC0; }
        m.picture = phase & 1 ? 0 : 8;
        if (phase == 3) m.place = m.target;
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    u8 direction;
    if (a.vanishes && around) {
        Place back;
        if (around & Ahead) {
            if (!shutAhead(g, m, m.facing ^ 2)) {
                squareAhead(g, m, m.facing ^ 2, back);
                m.target = back;
                begin(m, Pushing);
                m.picture = 8;
                m.wait = 0;
                m.flags |= Passive | Object;
                return playSound(g, 0x2C, 4);
            }
        } else { turnToPrey(g, m, around); return; }
    }
    if ((!around || a.vanishes) && seesHero(g, m, a.nearest, a.farthest, direction)) {
        const u8 before = m.facing;
        m.facing = direction;
        if (before == direction || !a.turnsSlowly) return draw();
        if (before == (direction ^ 2)) m.facing = (direction - 1) & 3;
        return;
    }
    if (stroll(g, m, false)) return;
    if (g.dying || directionToHero(g, m) != m.facing || cliffAhead(g, m, m.facing)) return;
    if (distanceToHero(g, m.place) <= 16) draw();
}

// Flies on until a wall or its prey stops it; monsters let it pass, or most of these.
struct Missile {
    bool magic = false;                       // else it wounds
    u8 immune = 0;                            // traits that turn it away
    bool rings = false;                       // heard when it is turned away
    enum { Still, Flickers, Swirls } picture = Flickers;
    u8 poison = 0;
    bool halvedByFire = false, curses = false, anybody = false;
};
void curse(Game &g, Creature &v) {
    switch (randomWord(g) & 3) {
    case 1: return poison(g, v, 10);
    case 2: return blind(g, v, 20);
    case 3: return silence(g, v, 20);
    }
}
void monstersMissile(Game &g, Creature &c, const Missile &k) {
    if (k.picture == Missile::Flickers) c.picture ^= 1;
    if (k.picture == Missile::Swirls) c.picture = ((c.picture + 1) & 3) | 8;
    const bool along = c.facing == g.hero.facing;
    if (!along || phaseOf(c) == 0) {
        const Place p = along ? c.place : c.target;
        if (p.x >= 0x80 || p.y >= 0x80 || heightAt(g, p) >= g.flyLimit) return vanish(c);
        Place next;
        if (!phaseOf(c) && !along && (!squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit)) return vanish(c);
    }
    auto preyHere = [&]() -> Creature * {
        Creature *v = creatureOver(g, c);
        return k.anybody || v == &g.hero || v == g.companions || v == g.companions + 1 ? v : nullptr;
    };
    advance(g, c, 0);
    Creature *prey = preyHere();
    if (!prey) advance(g, c, 0), prey = preyHere();
    if (!prey) return;
    if (prey->traits & k.immune) { if (k.rings) playSound(g, 6, 4); return vanish(c); }
    const u16 before = prey->life, power = k.halvedByFire && prey->traits & HalvesFire ? c.power() >> 1 : c.power();
    if (k.anybody) {
        strike(g, c, *prey, power);
        if (prey != &g.hero) showGauge(g, *prey);
        return vanish(c);
    }
    if (k.magic) { castAt(g, c, *prey, power); blowSound(g, Hit::Light); }
    else blowSound(g, strike(g, c, *prey, power));
    if (k.poison) poison(g, *prey, k.poison);
    if (k.curses && prey == &g.hero && prey->life != before) curse(g, *prey);
    vanish(c);
}

// Falls slowly: one more picture before it is gone.
void slowGiant(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!m.life && !(m.state & (WasHit | HitHard)) && m.picture != 4) { m.picture = 4; return; }
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (phase == 0) return endBlow(m, 0);
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (phase != 3) return;
        m.state |= Posing;
        if (Creature *prey = preyAhead(g, m)) { hit(g, m, *prey); m.wait = 1; }
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, false); return; }
    if (lowRandom(g) > 0x40) return;
    begin(m, Striking, 1);
    m.wait = 2;
}

// A blade that spins on the spot until the hero comes into its row or column, then it rushes over him to the next wall.
void spinningBlade(Game &g, Creature &m) {
    if (gone(g, m)) return;
    m.state &= ~Frozen;
    // cuts whoever is there; true if it is between two squares
    auto cut = [&](Creature *prey) {
        if (doing(g.hero) != Falling && !g.dying) { strike(g, m, *prey, m.power()); playSound(g, 4, 5); }
        return (m.action & 7) != 0;
    };
    auto stop = [&] { m.wait = 20; m.action &= 0xC0; };
    auto goOnOver = [&] {
        flyOn(g, m);
        if (m.action & 1) glide(g, m, 0);
        if (!phaseOf(m)) stop();
    };
    auto fly = [&] {                          // half a square
        for (int i = 0; i < 2; i++) {
            glide(g, m, 0);
            Creature *prey = preyAt(g, m.place);
            if (prey && !cut(prey)) return goOnOver();
        }
    };
    auto rush = [&] { m.action = (m.action & 0xC7) | Striking << 3; fly(); };
    if (doing(m) == Striking) {
        Creature *prey = preyAt(g, m.place);
        if (prey && !cut(prey)) return goOnOver();
        if (phaseOf(m)) return fly();
        if (!shutToFliers(g, m, m.facing)) return rush();
        return stop();
    }
    m.facing = (m.facing + 1) & 3;
    if (g.dying) return;
    if (Creature *prey = preyAt(g, m.place)) cut(prey);
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    if (distanceToHero(g, m.place) > 16 || (m.place.x != g.hero.place.x && m.place.y != g.hero.place.y)) return;
    m.facing = directionToHero(g, m);
    if (heroInLine(g, m) && !g.hiddenTime && doing(g.hero) != Falling) rush();
}

// Goes on striking at a hero who is already dying.
void mauler(Game &g, Creature &m) {
    const Fighter f{.eager = 0x6000, .firstPhase = 2, .firstWait = 1, .rest = 1, .wait = 1, .fixedPicture = 1, .alwaysPosing = true, .everyPhaseHits = true, .goesOn = true};
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) return fighterBlow(g, m, f);
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m, Gait::Odd);
    if (!g.dying) return fighterRests(g, m, f);
    const u8 dying = g.dying;
    g.dying = 0;
    const u8 around = preyAround(g, m);
    g.dying = dying;
    if (!(around & Ahead)) { stroll(g, m, true); return; }
    if (randomWord(g) > f.eager) return;
    begin(m, Striking, f.firstPhase);
    m.wait = f.firstWait;
}

// Sends bolts along rows and columns and burns whoever comes near.
void sorcerer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    const u8 phase = (m.action + 1) & 3;
    if (doing(m) == Striking) {
        m.picture = 2;
        if (!phase) { m.action &= 0xC0; m.picture = 0; m.wait = m.pace * 2 + 1; return; }
        m.action = (m.action & 0xF8) | phase;
        if (phase != 1) { m.picture |= phase & 1; return; }
        m.picture = 3;
        Creature &bolt = missile(g, m, 4, 25);
        bolt.target = m.place;
        bolt.setPower(mind(m));
        bolt.flags &= ~Passive;
        return launch(g, bolt, 0x29, 5);
    }
    if (doing(m) == Pushing) {
        if (!phase) { m.action &= 0xC0; m.picture = 0; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture ^= 1;
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    if (preyAround(g, m)) {
        if (lowRandom(g) < 0x40) return;
        begin(m, Pushing, 1);
        m.wait = 0;
        m.picture = 2;
        burst(g, m, mind(m) + 10);
        return playSound(g, 12, 6);
    }
    u8 direction;
    if (!seesHero(g, m, 5, 16, direction)) { stroll(g, m, false); return; }
    m.facing = direction;
    begin(m, Striking);
    m.wait = 0;
}

// Looks round and round; as soon as it faces the hero in its row it comes a step nearer.
void sentry(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    auto shiver = [&] {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xC0) | 3 << 3;
        if (!phase) return false;
        m.action |= phase;
        m.picture = phase & 1;
        return true;
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { begin(m, 3, 2); m.picture = 0; m.state &= ~Posing; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 2;
        m.state |= Posing;
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        return;
    }
    case Pushing:
        m.picture = 0;
        if (m.action & 7) return walkOn(g, m);
        break;
    case 3: if (shiver()) return;
    }
    m.action &= 0xC0;
    m.picture = 0;
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) < 0x40) { shiver(); return; }
        begin(m, Striking, 2);
        m.picture = 0;
        return;
    }
    u8 direction;
    if (!around && seesHero(g, m, 0, 16, direction) && direction == m.facing) {
        begin(m, Pushing);
        step(g, m, 0);
        m.picture = 1;
        return;
    }
    m.facing = (m.facing + 1) & 3;
}

// ---- file 22, and what it shares with 42 to 45

// Holds the hero until he has freed himself with a number of clicks. False: he is held already.
bool catchHero(Game &g, Creature &net, u8 clicks) {
    Creature &h = g.hero;
    if (g.struggles) { vanish(net); return false; }
    if (h.action & 7) {
        h.place = net.place = net.target = h.target;
        h.action &= 0xC0;
        h.state &= ~Posing;
        g.heroStep = 0;
        explore(g);
    }
    g.struggles = clicks;
    g.snare = g.address(&net);
    net.wait = 0;
    return true;
}
bool blocked(const Game &g, Place p) { return p.x >= 0x80 || p.y >= 0x80 || heightAt(g, p) >= g.flyLimit; }

void flyingNet(Game &g, Creature &c, u8 clicks, u8 picture) {
    g.looker = g.address(&c);
    c.picture ^= 1;
    const bool arriving = !(c.action & 7);
    if (arriving && blocked(g, c.place)) return vanish(c);
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v) return;
    if (v != &g.hero) { if (arriving) vanish(c); return; }
    if (!catchHero(g, c, clicks)) return;
    c.picture = picture;
    c.program = Afterimage;
}

// A net of sparks: it burns the hero as long as it holds him.
void burningNet(Game &g, Creature &c) {
    g.looker = g.address(&c);
    if (c.picture >= 4) {
        Creature &spark = newEffect(g, c);
        c.wait = (c.wait + 1) & 1;
        spark.picture = 6 + c.wait;
        spark.program = spark.wait = Afterimage;
        if (!c.wait) return;
        if (Creature *prey = preyAt(g, c.place)) hit(g, c, *prey);
        return;
    }
    if (!(c.action & 7)) {
        if (preyAhead(g, c)) c.picture = 3;
        if (blocked(g, c.place)) return vanish(c);
    }
    advance(g, c, 0);
    if (creatureOver(g, c) == &g.hero && catchHero(g, c, 3)) c.picture = 4;
}

// Throws nets from afar and strikes from near. Once the hero is caught it comes closer.
struct NetThrower { u8 sight, netPicture, netProgram; bool netsAhead; };
void netThrower(Game &g, Creature &m, const NetThrower &t) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    auto end = [&] { endBlow(m, 0); m.wait = 3; };
    if (doing(m) == Striking) {
        m.action++;
        if (!phaseOf(m)) return end();
        m.picture = 3;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        hit(g, m, *prey);
        m.wait = 1;
        m.state |= Posing;
        return;
    }
    if (doing(m) == Pushing) {
        m.action++;
        if (phaseOf(m) == 2) return end();
        m.picture++;
        m.wait = 1;
        return launch(g, missile(g, m, t.netPicture, t.netProgram), 15, 5);
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    auto cast = [&] { begin(m, Pushing); m.picture = 2; m.wait = 1; };
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (t.netsAhead && preyAhead(g, m) == &g.hero && !g.struggles) return cast();
        begin(m, Striking, 2);
        m.picture = 2;
        m.wait = 1;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (seesHero(g, m, 0, t.sight, direction)) {
        m.facing = direction;
        if (!g.struggles) return cast();
    }
    stroll(g, m, true);
}

// The same with burning nets, and it dances on the spot.
void sparkCaster(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    auto end = [&] { endBlow(m, 0); m.wait = 3; };
    if (doing(m) == Striking) {
        m.action++;
        if (!phaseOf(m)) return end();
        m.picture = 1;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        hit(g, m, *prey);
        m.wait = 1;
        m.state |= Posing;
        return;
    }
    if (doing(m) == Pushing) {
        m.action++;
        if (phaseOf(m) == 2) return end();
        m.picture++;
        m.wait = 1;
        Creature &net = missile(g, m, 2, 26);
        net.setPower(m.intellect | m.intellectPart << 8);
        return launch(g, net, 15, 5);
    }
    bool dancing = doing(m) == 3;
    if (!dancing) {
        m.picture = 0;
        if (m.action & 7) { step(g, m, 0); m.picture = 1; return; }
    }
    for (;; dancing = true) {
        if (dancing) {
            const u8 phase = (m.action + 1) & 3;
            begin(m, phase ? 3 : Resting, phase);
            if (phase) { m.picture = phase & 1; return; }
        }
        const u8 around = preyAround(g, m);
        if (around & Ahead) { begin(m, Striking, 2); m.picture = 0; m.wait = 1; return; }
        if (turnToPrey(g, m, around)) return;
        const bool near = distanceToHero(g, m.place) <= 12;
        if (near && g.dying) continue;
        const bool inRow = m.place.x == g.hero.place.x || m.place.y == g.hero.place.y;
        if (near && inRow) {
            u8 direction;
            if (seesHero(g, m, 0, 12, direction)) {
                m.facing = direction;
                if (!g.struggles) { begin(m, Pushing); m.picture = 2; m.wait = 1; return; }
            }
            { if (stroll(g, m, true)) m.picture = 1; return; }
        }
        if (lowRandom(g) < 0x40) { if (stroll(g, m, true)) m.picture = 1; return; }
    }
}

// ---- file 41

// Rooted to the ground; turns to its prey and strikes at once. Prey on its left makes it turn right and the other way
// round, so it needs several tries.
void rooted(Game &g, Creature &m) {
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        const u16 square = word(m.place) >> 2;
        setGround(g, (square >> 8) * 32 + (square & 0xFF), 0x20);
    }
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) != Striking) {
        m.picture = 0;
        const u8 around = preyAround(g, m);
        if (!around) return;
        m.facing = (m.facing + (around & Ahead ? 0 : around & Left ? 1 : around & Behind ? 2 : 3)) & 3;
        m.picture = m.wait = 1;
        m.action = Striking << 3 | 2;
        return;
    }
    const u8 phase = (m.action + 1) & 3;
    if (!phase) { m.action &= 0xC0; m.picture = 0; m.wait = 7; return; }
    m.action = (m.action & 0xF8) | phase;
    m.picture = 2;
    m.wait = 1;
    Creature &e = missile(g, m, 3, Afterimage);
    e.action = 0;
    e.wait = 2;
    e.place = e.target = m.place + square(g.steps[m.facing & 3]);
    if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
}

// Two brothers: the one with the big weapon throws the hero back; the other rises again unless he is struck down for good.
void warrior(Game &g, Creature &m) {
    const bool returns = m.program == 28;
    Fighter f{.eager = 0, .wait = 1, .landingWait = 2, .walkMask = 3};
    if (returns) { if (rises(g, m, {.fallen = 5, .lying = 4, .nearly = 0, .time = 40, .again = 20, .rising = 5})) return; }
    else if (dead(g, m)) return;
    else f.tracePicture = 4, f.traceDistance = 2;
    if (returns) parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) {
        const bool lands = ((m.action + 1) & 3) == 3;
        Creature &h = g.hero;
        const u16 before = h.life;
        const bool heroAhead = lands && preyAhead(g, m) == &h;
        fighterBlow(g, m, f);
        if (!returns && heroAhead && h.life && h.life != before) knockHero(g, m.facing);
        return;
    }
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, false); return; }
    if (lowRandom(g) <= 0x60) { begin(m, Striking, 1); m.wait = 0; return; }
    if (m.program != 27) raiseShield(m);
}

// ---- file 42

// Now slow, now quick.
void moodyLancer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    const Fighter f{.eager = 0, .wait = 1, .tracePicture = 4, .traceDistance = 3};
    if (doing(m) == Striking) return fighterBlow(g, m, f);
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) <= 0x60) { begin(m, Striking, 1); m.wait = 0; }
        return;
    }
    if (turnToPrey(g, m, around)) return;
    m.pace = lowRandom(g) > 0x40 ? 2 : 0;
    stroll(g, m, false);
}
}

// ---- files 22 and 30 to 42: the rest

namespace {
// Calls four helpers out of the places 5 to 16 of the list, if they are free: one to each side.
void summoner(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 7;
        if (!phase) { m.action &= 0xC0; m.picture = 0; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase & 3;
        m.wait = 1;
        return;
    }
    m.picture = 0;
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 3; return; }
    if (!preyAround(g, m) && lowRandom(g) >= 0x20) { stroll(g, m, false); return; }
    begin(m, Striking);
    m.wait = 0;
    for (int side = 0; side < 4; side++, m.facing = (m.facing + 1) & 3) {
        if (wallAhead(g, m, m.facing)) continue;
        Creature *h = g.creatures + 5;
        while (h < g.creatures + 17 && !(h->flags & Free)) h++;
        if (h == g.creatures + 17) continue;
        h->flags &= ~Free;
        h->facing = m.facing;
        h->action = h->picture = h->intellect = 0;
        h->place = h->target = m.place;
        h->wait = 2;
        h->caster = g.address(&m);
        for (int i = 0; i < 3; i++) glide(g, *h, 0);
    }
}

// Flies, hurts by touching and spits when it sees the hero.
void spitter(Game &g, Creature &m, u8 eager) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    const u8 phase = (m.action + 1) & 3;
    auto flap = [&] { glide(g, m, 0); m.picture |= m.action & 1; };
    auto roam = [&] {
        u8 direction;
        if (seesHero(g, m, 0, 12, direction)) {
            m.facing = direction;
            if (lowRandom(g) <= eager) { begin(m, Striking, 1); m.wait = 0; m.picture = 1; return; }
        }
        if (flutter(g, m)) m.picture = 1;
    };
    auto look = [&] {
        const u8 around = preyAround(g, m);
        if (around & Ahead) { flyOn(g, m); m.picture = m.action & 1; }
        else if (!turnToPrey(g, m, around)) roam();
    };
    if (doing(m) == Striking) {
        if (!phase) { begin(m, Pushing); m.picture = 0; m.wait = m.pace; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (phase != 3) return;
        Creature &e = missile(g, m, 4, 21);
        e.target = m.place;
        e.setPower(mind(m));
        e.action = 0;
        e.flags &= ~Passive;
        return launch(g, e, 0x2B, 5);
    }
    if (doing(m) == Pushing) {
        m.wait = m.pace;
        if (phase) { m.action = (m.action & 0xF8) | phase; m.picture = phase & 1; return; }
        m.action &= 0xC0;
        m.picture = 0;
        return look();
    }
    m.picture = 0;
    Creature *prey = preyAt(g, m.place);
    if (prey && doing(g.hero) != Falling && !g.dying) {
        hit(g, m, *prey);
        if (m.action & 7) return flap();
        flyOn(g, m);
        if (m.action & 7) m.picture = m.action & 1;
        else roam();
        return;
    }
    if (m.action & 7) return flap();
    look();
}

// Rises again; sends a row of flames up to six squares long.
void flameSkeleton(Game &g, Creature &m) {
    if (rises(g, m, {.fallen = 2, .lying = 3, .nearly = 0, .time = 40, .again = 20, .rising = 2})) return;
    if (!ready(m, Frozen | Guarding) || inHerosHands(m)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { begin(m, Pushing, 1); m.picture = 9; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 5 + phase;
        if (phase != 3) return;
        m.target = m.place;
        for (int i = 0; i < 6 && !cliffAhead(g, m, m.facing); i++) {
            squareAhead(g, m, m.facing, m.place);
            Creature &e = missile(g, m, 10, 23);
            e.setPower(mind(m));
            e.target = m.place;
            e.wait = 8;
            e.action = 0;
        }
        m.place = m.target;
        return playSound(g, 0x26, 5);
    }
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 7;
        if (!phase) { m.action &= 0xC0; m.picture = 0; m.wait = m.pace + 2; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 8 + (phase & 1);
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    u8 direction;
    if (!preyAround(g, m) && seesHero(g, m, 5, 12, direction)) {
        m.facing = direction;
        begin(m, Striking, 1);
        m.picture = 6;
        m.wait = 0;
        return;
    }
    if (wander(g, m) != Walk::Moved) return;
    m.mode &= ~HasTurned;
    m.picture = 1;
}

// Waits for the hero, leaps at him from afar and throws him back; no guard helps. A hero in mid-leap escapes it.
void leaper(Game &g, Creature &m) {
    constexpr u8 HeroLeaps = 3;
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 7;
        if (phase) { m.action = (m.action & 0xF8) | phase; m.picture = phase & 1; }
        else { m.action &= 0xC0; m.picture = 0; }
        return;
    }
    if (doing(m) == Striking) {
        m.picture = 2;
        if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture |= before & 1 ? 0 : 1; return; }
    } else m.picture = (m.picture + 1) & 1;
    m.action &= 0xC0;
    const u8 around = preyAround(g, m);
    if (!around) {
        u8 direction;
        if (!seesHero(g, m, 0, 16, direction)) return;
        m.facing = direction;
        m.mode &= ~HasTurned;
        begin(m, Striking);
        step(g, m, 0);
        m.picture = 3;
        return;
    }
    if (!(around & Ahead)) { if (around & Behind) m.facing ^= 2; else turnAtCorner(g, m, around); }
    m.picture = 3;
    Creature *prey = preyAhead(g, m);
    if (!prey || (prey == &g.hero && g.heroStep == HeroLeaps)) return;
    prey->state &= ~Guarding;
    hit(g, m, *prey);
    begin(m, Pushing);
    if (prey == &g.hero) knockHero(g, m.facing);
}

// Spikes in the floor: they come up when somebody steps on them, and only a leap saves from them.
void spikes(Game &g, Creature &m) {
    constexpr u8 HeroLeaps = 3;
    g.looker = g.address(&m);
    const u8 phase = m.action & 7;
    if (phase == 1) {
        m.picture = 1;
        Creature *v = creatureOver(g, m);
        if (v && g.heroStep != HeroLeaps) {
            harm(g, *v, m.power());
            if (v == &g.hero) playSound(g, 0x16, 6);
        }
    } else if (phase == 2) {
        m.picture = 2;
        Creature &shadow = newEffect(g, m);
        shadow.place = m.place + square(g.steps[g.hero.facing & 3]);
        shadow.program = shadow.wait = Afterimage;
        shadow.picture = 4;
    } else if (phase == 3) m.picture = 1;
    else {
        m.action &= 0xC0;
        m.picture = 0;
        if (!creatureOver(g, m)) return;
    }
    m.action = (m.action & 0xF8) | ((m.action + 1) & 7);
}

// Shoots in all four directions at once.
void starCaster(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.wait = 0;
        if (!phase) { m.action &= 0xC0; m.picture = 0; m.wait = 4; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 3;
        for (u8 direction = 0; direction < 4; direction++) {
            Creature &e = missile(g, m, 4, 23);
            e.facing = direction;
            e.setPower(mind(m));
            launch(g, e, 15, 5);
        }
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around && !(around & Ahead)) { turnToPrey(g, m, around); return; }
    if (!around) {
        u8 direction;
        if (!seesHero(g, m, 0, 16, direction)) { stroll(g, m, true); return; }
        m.facing = direction;
    }
    begin(m, Striking, 2);
    m.picture = 2;
    m.wait = 0;
}

// Flies about; in the hero's row it spreads its wings and dives at him in every frame.
void diver(Game &g, Creature &m) {
    constexpr u8 Diving = 2;
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (m.picture >= Diving) {
        m.wait = 0;
        if (++m.picture >= 6) m.picture = 4;
    } else m.picture ^= 1;
    auto roam = [&] {
        if (m.mode & HasTurned) return flyOn(g, m);
        if (distanceToHero(g, m.place) <= 40) {
            u8 direction;
            if (m.place.x == g.hero.place.x || m.place.y == g.hero.place.y) {
                if (seesHero(g, m, 0, 40, direction)) {
                    m.facing = directionToHero(g, m);
                    m.picture = Diving;
                    m.wait = 0;
                    return flyOn(g, m);
                }
            } else if (m.picture >= Diving && lowRandom(g) >= 0x40) m.picture = 0;
        }
        flyAround(g, m);
    };
    Creature *prey = preyAt(g, m.place);
    if (prey && !g.dying && doing(g.hero) != Falling) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return step(g, m, 0);
        flyOn(g, m);
        if (!(m.action & 7)) roam();
        return;
    }
    if (m.action & 7) return step(g, m, 0);
    const u8 around = preyAround(g, m);
    if (around & Ahead) return flyOn(g, m);
    if (around & Behind) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return; }
    if (around) return flySideways(g, m, around);
    roam();
}

// Runs right through its prey.
void trampler(Game &g, Creature &m) {
    constexpr u8 OverPrey = 0x40, Arrived = 4;
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) != Striking) {
        m.picture = 0;
        if (m.action & 7) return walkOn(g, m);
        m.action &= 0xC0;
        const u8 around = preyAround(g, m);
        if (around & Ahead) { begin(m, Striking); m.picture = 4; m.wait = 1; return; }
        if (!turnToPrey(g, m, around)) stroll(g, m, false, true);
        return;
    }
    m.mode |= OverPrey;
    Creature *prey = preyAt(g, m.place);
    if (prey && !g.dying && doing(g.hero) != Falling) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (!phaseOf(m)) {
            m.action &= 0xF8;
            m.mode &= ~HasTurned;
            step(g, m, 0);
            if (m.action & 7) return;
            m.picture = 2;
            stroll(g, m, true, true);
            return;
        }
    } else if (m.action & Arrived) {
        if (!(preyAround(g, m) & Ahead)) {
            m.picture = 0;
            m.action &= 0xC0;
            m.mode &= ~(HasTurned | OverPrey);
            return;
        }
        begin(m, Striking);
    }
    glide(g, m, 0);
    const u8 phase = phaseOf(m);
    if (!phase) m.action |= Arrived;
    m.picture = 2 + (phase & 1);
}

// The fire knight's colder cousin: it takes its time and keeps its shield up.
void fireGuard(Game &g, Creature &m) {
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { m.action &= 0xC0; m.state &= ~Posing; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 2 + phase;
        if (phase != 2) return;
        m.wait = 4;
        Creature &fire = newEffect(g, g.boltTemplate);
        fire.picture = 0;
        return sendFire(g, m, fire, true);
    }
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around && !(around & Ahead)) { turnToPrey(g, m, around); return; }
    if (!around) {
        u8 direction;
        if (!seesHero(g, m, 0, 8, direction)) { stroll(g, m, false, true); return; }
        const u8 before = m.facing;
        m.mode &= ~HasTurned;
        m.facing = before == (direction ^ 2) ? (direction - 1) & 3 : direction;
        if (before != direction) return;
    }
    if (lowRandom(g) > 0x40) return raiseShield(m);
    begin(m, Striking);
    m.picture = 2;
    m.wait = 0;
}

// Looks like a thing on the ground and bites the hand that reaches for it.
void ambusher(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    u8 &patience = m.intellect;
    const bool near = distanceToHero(g, m.place) <= 4;
    auto bite = [&] {
        begin(m, Striking);
        m.wait = m.picture = 1;
        m.state |= Posing;
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
    };
    if (doing(m) == Resting) {
        m.flags |= Object;
        patience = 2;
        if (!near || g.heroStep || g.hiddenTime || g.button != 2) return;
        m.facing = directionToHero(g, m);
        return bite();
    }
    if (doing(m) == Striking) {
        m.picture = m.wait = 0;
        begin(m, Pushing);
        patience = 6;
        m.state &= ~Posing;
        m.flags &= ~Object;
        return;
    }
    if (!near || g.dying || g.heroStep || g.hiddenTime) {
        m.flags |= Object;
        m.state &= ~Posing;
        m.picture = 0;
        patience = 2;
        return;
    }
    if (doing(g.hero) == Falling) return;
    m.facing = directionToHero(g, m);
    if (--patience & 0x80) return bite();
    m.picture ^= 1;
}

// Restless: rushes through its prey, or spins, or shoots.
void whirlwind(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    auto spin = [&] { begin(m, Pushing); };
    auto stepAnd = [&] { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 3; };
    switch (doing(m)) {
    case Striking: {
        m.wait = 0;
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { spin(); m.picture = 0; m.wait = m.pace; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 3 + phase;
        if (phase != 2) return;
        Creature &e = missile(g, m, 8, 23);
        e.target = m.place;
        e.action = 0;
        e.setPower(mind(m));
        e.flags &= ~Passive;
        return launch(g, e, 11, 5);
    }
    case Pushing:
        m.picture = (m.picture + 1) & 3;
        if (m.picture == 3) m.action &= 0xC0;
        return;
    case 3:
        m.picture = 0;
        if (m.action & 7) return stepAnd();
        return spin();
    }
    m.picture = 0;
    if (m.action & 7) return stepAnd();
    if (Creature *prey = preyAt(g, m.place)) {
        prey->state &= ~Guarding;
        strike(g, m, *prey, m.power());
        playSound(g, 4, 5);
        return spin();
    }
    if (preyAround(g, m)) {
        m.facing = directionToHero(g, m);
        if (lowRandom(g) < 0x80) {
            m.facing = directionToHero(g, m);
            if (shutAhead(g, m, m.facing)) return;
            begin(m, 3);
            advance(g, m, 0);
            m.mode &= ~HasTurned;
            m.picture = 1;
            return;
        }
    }
    u8 direction;
    if (seesHero(g, m, 0, 16, direction)) {
        if (distanceToHero(g, m.place) < 4) return spin();
        m.facing = direction;
        begin(m, Striking);
        m.wait = 0;
        m.picture = 1;
        return;
    }
    if (lowRandom(g) >= 0x80) return spin();
    switch (wander(g, m)) {
    case Walk::Turned: return;
    case Walk::TurnedAtCorner: step(g, m, 0); m.mode &= ~HasTurned; break;
    case Walk::Moved: break;
    }
    m.picture = 1;
}

// ---- more of files 11 to 46

// Lies like a stone until the hero is in its row, then rolls at him to the next wall.
void roller(Game &g, Creature &m) {
    constexpr u8 Rolling = 0x40, OutOfTheWay = 0x20;      // mode
    if (gone(g, m)) return;
    m.picture = 0;
    if (!ready(m, Frozen)) return;
    if (doing(m) == Resting) {
        const bool inRow = m.place.x == g.hero.place.x || m.place.y == g.hero.place.y;
        if (distanceToHero(g, m.place) > 12 || !inRow || !heroInLine(g, m)) return;
        m.facing = directionToHero(g, m);
        m.flags &= ~(Passive | Object);
        m.mode = (m.mode | Rolling) & ~OutOfTheWay;
        begin(m, Striking);
        m.wait = 0;
        m.picture = 1;
        return;
    }
    m.picture = 2;
    auto stop = [&] {
        m.picture = 1;
        m.wait = 20;
        m.flags |= Passive | Object;
        m.mode = (m.mode & ~Rolling) | OutOfTheWay;
        m.action &= 0xC0;
    };
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (!(m.action & 7)) {
            flyOn(g, m);
            if (!(m.action & 7)) stop();
            return;
        }
    }
    const Place before = m.place;
    glide(g, m, 0);
    m.picture |= m.action & 1;
    if (same(before, m.place)) stop();
}

// Fights and throws; it thinks twice before either.
void soldier(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    const u8 phase = (m.action + 1) & 3;
    if (doing(m) == Striking || doing(m) == Pushing) {
        const bool throwing = doing(m) == Pushing;
        if (!phase) {
            m.action &= 0xC0;
            m.picture = 0;
            m.wait = m.pace + 1;
            if (!throwing) m.state &= ~Posing;
            return;
        }
        m.action = (m.action & 0xF8) | phase;
        m.picture = 2;
        if (!throwing) {
            if (Creature *prey = preyAhead(g, m)) { m.state |= Posing; hit(g, m, *prey); }
            return;
        }
        m.wait = 1;
        Creature &e = missile(g, m, 4, 22);
        e.wait = 3;
        e.target = m.place;
        e.setPower(m.power());
        e.action = 0;
        e.flags &= ~Passive;
        playSound(g, 11, 4);
        advance(g, e, 0);
        advance(g, e, 0);
        return;
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    auto start = [&](u8 what) { begin(m, what, 2); m.wait = 0; m.picture = 1; };
    auto decide = [&] {
        const u8 r = lowRandom(g);
        if (r < 0x40) return;
        if (r < 0x60) stroll(g, m, true);
        else start(Striking);
    };
    const u8 around = preyAround(g, m);
    if (around & Ahead) return decide();
    if (around && !(around & Behind)) return turnAtCorner(g, m, around);
    u8 direction;
    if (around || !seesHero(g, m, 0, 16, direction)) { stroll(g, m, true); return; }
    direction = directionToHero(g, m);
    if (m.facing != direction) { turnTowards(m, direction); return decide(); }
    if (lowRandom(g) >= 0x40) start(Pushing);
}

// A flask that flies four squares or so and leaves a cloud: poison for whoever it hits, monsters too.
void poisonFlask(Game &g, Creature &c) {
    c.picture ^= 1;
    auto burst = [&] { c.picture = 3; c.program = c.wait = Afterimage; };
    if (!phaseOf(c)) {
        Place next;
        if (--c.wait == 0 || !squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit) return burst();
    }
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    advance(g, c, 0);
    if (!v && !(v = creatureOver(g, c))) return;
    while (phaseOf(c)) advance(g, c, 0);
    if (!(v->traits & Untouchable)) {
        castAt(g, c, *v, c.power());
        playSound(g, 3, 4);
        poison(g, *v, 5);
        if (v != &g.hero) showGauge(g, *v);
    }
    burst();
}

// Stays with its victim and burns it every second frame.
void clingingFire(Game &g, Creature &c) {
    c.picture ^= 1;
    if (--c.wait & 0x80) return vanish(c);
    if (g.dying) return;
    Creature &v = g.creatureAt(c.caster);
    if (v.flags & Free) return vanish(c);
    c.place = v.place;
    if (!(c.picture & 1)) return;
    playSound(g, 0x29, 4);
    if (!(v.traits & HalvesBlast)) castAt(g, c, v, c.power());
}

// Keeps two missiles and sends whichever is back.
void battery(Game &g, Creature &m) {
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    m.picture = (m.picture + 1) & 3;
    m.wait = m.pace;
    m.state &= ~Frozen;
    if (distanceToHero(g, m.place) >= 12) return;
    Creature *c = &g.creatureAt(m.caster);
    if (!(c->flags & Free) && !((++c)->flags & Free)) return;
    c->flags &= ~Free;
    c->facing = directionToHero(g, m);
    c->picture = c->action = c->state = 0;
    c->place = c->target = m.place;
    c->life = c->lifeMax;
    m.wait = 10;
}

// Rooted like the one of file 41, but it turns the right way and strikes twice.
void tentacle(Game &g, Creature &m) {
    static constexpr u8 pictures[] = {4, 5, 4, 3, 4, 5, 4};
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 7;
        if (!phase) { m.picture = 0; m.action = Pushing << 3; m.wait = 2; return; }
        m.action = (m.action & 0xF8) | phase;
        m.wait = 0;
        m.picture = pictures[phase - 1];
        if (m.picture != 5) return;
        Creature &e = missile(g, m, 6, Afterimage);
        e.wait = 1;
        e.place = e.target = m.place + square(g.steps[m.facing & 3]);
        e.flags |= 4;
        if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        return;
    }
    m.picture ^= 1;
    if (doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 3;
        m.action = phase ? (m.action & 0xF8) | phase : 0;
        return;
    }
    if (!preyAround(g, m)) return;
    m.facing = directionToHero(g, m);
    m.picture = 2;
    m.action = Striking << 3;
}

// Throws the hero back first and sends fire after him.
void bouncer(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Posing)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        m.picture = 4 + phase;
        if (!phase) {
            m.wait = 2;
            if (lowRandom(g) <= 0x40) m.action &= 0xC0;
            return;
        }
        if (phase != 3) return;
        Creature &fire = missile(g, m, 0, 3);
        fire.kind += 8;
        return sendFire(g, m, fire, true);
    }
    m.picture = 0;
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 3; return; }
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, true); return; }
    Creature *prey = preyAhead(g, m);
    if (prey) hit(g, m, *prey);
    begin(m, Striking);
    m.picture = 4;
    m.wait = 1;
    // A hero who cannot be hit there, because he falls or hides, is thrown back all the same.
    const Place ahead = m.place + square(g.steps[m.facing & 3]);
    if (prey ? prey == &g.hero : same(ahead, g.hero.place) || same(ahead, g.hero.target)) knockHero(g, m.facing);
}

// An armour with something in it: when it falls, the thing flies out and later home again.
void hauntedArmour(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        if (m.condition & Struck) return perish(g, m);
        m.picture = 6;
        begin(m, Striking);
        m.place = m.target;
        m.program = 30;
        m.life = m.lifeMax;
        return;
    }
    if (m.picture == 5) { m.picture = 4; playSound(g, 5, 8); }
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        m.wait = 0;
        if (!phase) return endBlow(m, 1);
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (phase != 3) return;
        m.state |= Posing;
        m.wait = 1;
        Creature &image = newEffect(g, m);
        image.picture = 8;
        image.program = Afterimage;
        image.wait = 2;
        image.place = m.place + g.steps[m.facing & 3] + square(g.steps[m.facing & 3]);
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        prey->state &= ~Guarding;
        hit(g, m, *prey);
        if (prey == &g.hero) knockHero(g, m.facing);
        return;
    }
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, false); return; }
    if (lowRandom(g) > 0x40) { m.picture = 4; m.state |= Guarding; return; }
    begin(m, Striking, 1);
    m.picture = 2;
}
void hauntingThing(Game &g, Creature &m) {
    if (doing(m) != Resting) return flier(g, m, {.restless = true, .asksForHero = true, .glides = true, .byBytes = true});
    if (gone(g, m) || !(--m.wait & 0x80)) return;             // time to go home
    m.picture = m.wait = 0;
    m.state &= ~Frozen;
    m.place = m.target = m.home;
    m.action &= 0xC0;
    m.program = 29;
}

// Stalks along the walls, crouches and bites with poison.
void stalker(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    auto crouch = [&] {
        const u8 phase = (m.action + 1) & 3;
        m.picture = 0;
        m.action &= 0xC0;
        if (!phase) return false;
        begin(m, Pushing, phase);
        m.picture = phase & 1;
        return true;
    };
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (phase) {
            m.action = (m.action & 0xF8) | phase;
            m.picture = 3;
            m.state |= Posing;
            Creature *prey = preyAhead(g, m);
            if (!prey) return;
            const u16 before = prey->life;
            hit(g, m, *prey);
            if (prey == &g.hero && prey->life != before) poison(g, *prey, 10);
            return;
        }
        m.action &= 0xC0;
        m.state &= ~Posing;
        crouch();
        return;
    }
    if (doing(m) == Pushing) { if (crouch()) return; }
    else {
        m.picture = 2;
        if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture |= before & 1 ? 0 : 1; return; }
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) < 0x40) { crouch(); return; }
        begin(m, Striking, 2);
        m.wait = 0;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    if (distanceToHero(g, m.place) <= 18) {
        if (g.dying) { crouch(); return; }
        if (m.place.x == g.hero.place.x || m.place.y == g.hero.place.y) {
            u8 direction;
            if (!seesHero(g, m, 0, 18, direction)) { stroll(g, m, false); return; }
            m.facing = direction;
            m.mode &= ~HasTurned;
            step(g, m, 0);
            m.picture |= 1;
            return;
        }
    }
    if (lowRandom(g) <= 0x40) stroll(g, m, false);
    else crouch();
}

// Can be hurt only while it casts: fire, or a net.
void phantom(Game &g, Creature &m) {
    static constexpr u8 pictures[] = {3, 4, 5, 3, 2};
    if (gone(g, m) || !ready(m, Frozen)) return;
    m.flags |= Passive;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 7;
        m.wait = 0;
        m.flags &= ~Passive;
        if (!phase || phase > 5) { m.action &= 0xC0; m.picture = m.wait = 1; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = pictures[phase - 1];
        if (m.picture < 4) return;
        m.wait = 1;
        if (m.picture != 5) return;
        m.facing = directionToHero(g, m);
        Creature &e = newEffect(g, g.boltTemplate);
        e.facing = m.facing;
        e.place = m.place;
        e.setPower(mind(m));
        if (lowRandom(g) <= 0x60) { e.picture = 0; e.program = 3; }
        else { e.kind = m.kind; e.picture = 6; e.program = 32; }
        return launch(g, e, 15, 5);
    }
    m.picture = 0;
    if (m.action & 7) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around && !(around & Ahead)) { turnToPrey(g, m, around); return; }
    if (!around) {
        u8 direction;
        if (!seesHero(g, m, 0, 16, direction)) { stroll(g, m, true); return; }
        m.facing = direction;
    }
    begin(m, Striking);
    m.picture = 2;
    m.wait = 0;
}

// Its arm reaches two squares.
void longArm(Game &g, Creature &m) {
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    const Fighter f{.eager = 0, .always = true, .walkMask = 3, .firstPicture = 2};
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) { endBlow(m, 0); m.wait = 0; return; }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase + 1;
        m.state |= Posing;
        if (phase != 3) return;
        trace(g, m, 5, 4, 1);
        Creature *prey = preyAhead(g, m);
        if (!prey && !cliffAhead(g, m, m.facing)) {
            const Place from = m.place;
            squareAhead(g, m, m.facing, m.place);
            prey = preyAhead(g, m);
            m.place = from;
        }
        if (prey) hit(g, m, *prey);
        return;
    }
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    fighterRests(g, m, f);
}

// Sword near, bolt far.
void spellblade(Game &g, Creature &m) {
    if (gone(g, m)) return;
    parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (inHerosHands(m)) { if (!stillInHands(m)) raiseShield(m); return; }
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking || doing(m) == Pushing) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) return endBlow(m, 0);
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        m.state |= Posing;
        if (phase != 3) return;
        if (doing(m) == Striking) { if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey); return; }
        Creature &e = missile(g, m, 8, 25);
        e.target = m.place;
        e.setPower(mind(m));
        e.action = 0;
        e.flags &= ~Passive;
        return launch(g, e, 0x2B, 5);
    }
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) > 0x40) return raiseShield(m);
        begin(m, Striking, 1);
        m.wait = 0;
        return;
    }
    if (turnToPrey(g, m, around)) return;
    u8 direction;
    if (!seesHero(g, m, 0, 12, direction) || lowRandom(g) > 0x40) { stroll(g, m, false); return; }
    m.facing = direction;
    begin(m, Pushing, 1);
    m.wait = 0;
}

// Comes the shortest way and hits in every phase of its blow.
void pursuer(Game &g, Creature &m) {
    const Fighter f{.eager = 0x6000, .firstPhase = 2, .wait = 2, .fixedPicture = 2, .alwaysPosing = true, .everyPhaseHits = true, .walkMask = 3};
    if (doing(m) == Striking || (m.life == 0 && !(m.state & (WasHit | HitHard)))) return fighter(g, m, f);
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    m.picture = 0;
    if (phaseOf(m)) return walkOn(g, m);
    if (preyAround(g, m)) return fighterRests(g, m, f);
    const u8 direction = directionToHero(g, m);
    if (creatureAhead(g, m, direction) || shutAhead(g, m, direction)) {
        switch (wander(g, m)) {
        case Walk::Turned: return;
        case Walk::TurnedAtCorner: step(g, m, 0); m.mode &= ~HasTurned; break;
        case Walk::Moved: break;
        }
    } else {
        const bool turned = m.facing != direction;
        m.facing = direction;
        if (turned) return;
        step(g, m, 0);
        m.mode &= ~HasTurned;
    }
    m.picture = 1;
}

// The champions of the arena. While `drop` counts down they are meant to flee from the hero, but the original asks for
// a way out without saying which squares are open, so they only wander.
struct Champion { bool alwaysStrikes, sweeps, clanks; };
void champion(Game &g, Creature &m, const Champion &c) {
    if (c.sweeps && m.program == 20) g.looker = g.address(&m);     // the first one is not cleared away by himself
    else if (gone(g, m)) return;
    if (c.clanks) parrySound(g, m);
    if (!ready(m, Frozen | Guarding)) return;
    if (doing(m)) m.wait = 0;
    if (doing(m) == Striking) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) return endBlow(m, 2);
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        if (c.sweeps) { m.wait = 1; m.state |= Posing; }
        const bool lands = phase == 3;
        if (!lands && !c.sweeps) return;
        m.state |= Posing;
        if (lands && c.sweeps) {
            m.wait = 2;
            Creature &e = missile(g, m, 6, Afterimage);
            e.wait = 3;
            e.place = e.target = m.place + square(g.steps[m.facing & 3]);
        }
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        if (lands) prey->state &= ~Guarding;
        hit(g, m, *prey);
        if (lands && prey == &g.hero && prey->life) knockHero(g, m.facing);
        return;
    }
    m.picture = 0;
    if (c.sweeps && doing(m) == Pushing) return;
    if (phaseOf(m)) return walkOn(g, m);
    if (m.drop) { m.drop--; stroll(g, m, false); return; }
    fighterRests(g, m, {.eager = 0x60, .lowByte = true, .always = c.alwaysStrikes});
}

// Burns whoever stands in it, always from the front.
void lingeringFlame(Game &g, Creature &c) {
    if (Creature *v = creatureOver(g, c)) {
        if (!(c.wait & 1)) {
            const u8 facing = c.facing;
            c.facing = v->facing;
            castAt(g, c, *v, c.power());
            c.facing = facing;
        }
        if (v != &g.hero) showGauge(g, *v);
    }
    c.picture ^= 1;
    if (--c.wait == 0) vanish(c);
}

// Rises again and fights behind its shield.
void undyingGuard(Game &g, Creature &m) {
    if (rises(g, m, {.fallen = 5, .lying = 4, .nearly = 0, .time = 40, .again = 20, .rising = 5})) return;
    fighter(g, m, {.eager = 0x6000, .wait = 1, .landingWait = 2, .guards = true, .walkMask = 3});
}
}

// False: this one is not written yet.
bool monsterProgram(Game &g, Creature &m, u8 file, u8 number, u8 leftover) {
    if (file == 23 && number <= 3) file = 21;
    if (file >= 43 && file <= 45 && ((number >= 1 && number <= 5) || number == 8)) file = 42;
    const bool cooler = file == 33 && number == 0;
    if (cooler) file = 30;
    if ((file == 43 || file == 44) && number == 0) file = 42;
    if (file == 40 && (number == 2 || number == 3 || number == 7 || number == 8)) file = 41;
    if (file == 40 && number == 11) file = 43;
    if (file == 30 && number == 3) file = 43, number = 11;
    switch (file * 100 + number) {
    case 1000: watcher(g, m); break;
    case 1001: breakable(g, m); break;
    case 1002: rambler(g, m); break;
    case 1003: fighter(g, m, {.eager = 0x4000, .guards = true, .wieldable = true}); break;
    case 1004: hopper(g, m, true); break;
    case 1005: fighter(g, m, {.eager = 0x6000}); break;
    case 1008: swayer(g, m); break;
    case 1009: fighter(g, m, {.eager = 0x4000, .wait = 1, .alwaysPosing = true, .wieldable = true}); break;
    case 1010: flier(g, m, {.sparesFallen = false, .turnsForBehind = false}); break;
    case 1011: lunger(g, m); break;
    case 1012: case 1013: creeper(g, m, {.venomous = false, .retreats = m.program == 32}); break;
    case 1100: charger(g, m); break;
    case 1101: flier(g, m, {}); break;
    case 1102: rammer(g, m); break;
    case 1103: fighter(g, m, {.eager = 0x6000, .firstPhase = 2, .firstWait = 1, .wait = 1, .alwaysPosing = true, .goesOn = true, .firstPicture = 2, .gait = Gait::Odd}); break;
    case 1105: eye(g, m); break;
    case 1108: bones(g, m); break;
    case 1200: hopper(g, m, false); break;
    case 1203: burningDancer(g, m); break;
    case 1204: fireKnight(g, m); break;
    case 1205: clinger(g, m); break;
    case 1207: hunter(g, m); break;
    case 1208: trembler(g, m); break;
    case 1107: fighter(g, m, {.eager = 0x5000, .firstPhase = 2, .rest = 3, .wait = 1, .fixedPicture = 2, .alwaysPosing = true, .everyPhaseHits = true, .goesOn = true, .gait = Gait::Odd}); break;
    case 1109: fireThrower(g, m); break;
    case 2100: fighter(g, m, {.eager = 0x4000, .guards = true, .wieldable = true, .walkMask = 3}); break;
    case 2101: archer(g, m, {.sound = 0x17}); break;
    case 2102: monstersMissile(g, m, {.immune = Untouchable, .picture = Missile::Still}); break;
    case 2105: monstersMissile(g, m, {.magic = true, .immune = HalvesBlast}); break;
    case 2103: slowGiant(g, m); break;
    case 2104: sorcerer(g, m); break;
    case 2106: sentry(g, m); break;
    case 2107: spinningBlade(g, m); break;
    case 2108: mauler(g, m); break;
    case 2200: fighter(g, m, {.eager = 0x6000, .wait = 1, .wieldable = true, .breaksGuard = true, .throwsHero = true, .walkMask = 3}); break;
    case 2201: fighter(g, m, {.eager = 0x6000, .wait = 1, .landingWait = 2, .guards = true, .walkMask = 3}); break;
    case 2202: flier(g, m, {.icy = true}); break;
    case 2207: summoner(g, m); break;
    case 2203: netThrower(g, m, {.sight = 12, .netPicture = 4, .netProgram = 24, .netsAhead = false}); break;
    case 2204: flyingNet(g, m, 2, 6); break;
    case 2205: sparkCaster(g, m); break;
    case 2206: burningNet(g, m); break;
    case 3000: spitter(g, m, cooler ? 0x60 : 0x80); break;
    case 3002: flameSkeleton(g, m); break;
    case 3007: leaper(g, m); break;
    case 3008: spikes(g, m); break;
    case 3101: fighter(g, m, {.eager = 0x40, .lowByte = true, .wait = 1, .guards = true, .wieldable = true}); break;
    case 3102: starCaster(g, m); break;
    case 3104: fighter(g, m, {.eager = 0x8000, .firstPhase = 2, .firstWait = 2, .wait = 2, .alwaysPosing = true, .everyPhaseHits = true, .tracePicture = 4, .traceDistance = 3, .traceWait = 3, .walkMask = 3, .firstPicture = 2}); break;
    case 3200: diver(g, m); break;
    case 3202: creeper(g, m, {.venomous = false, .retreats = true}); break;
    case 3203: archer(g, m, {.program = 24, .power = Archer::Mind, .turnsSlowly = true}); break;
    case 3205: trampler(g, m); break;
    case 3206: fireGuard(g, m); break;
    case 3006: creeper(g, m, {.venomous = true, .retreats = true}); break;
    case 3201: fighter(g, m, {.eager = 0x4000, .wait = 1, .wieldable = true, .breaksGuard = true, .tracePicture = 6, .traceDistance = 3, .walkMask = 3, .remembersTurn = true}); break;
    case 4100: rooted(g, m); break;
    case 4101: ambusher(g, m); break;
    case 4102: whirlwind(g, m); break;
    case 4107: case 4108: warrior(g, m); break;
    case 4200: flier(g, m, {.pauses = true}); break;
    case 4201: netThrower(g, m, {.sight = 16, .netPicture = 6, .netProgram = 22, .netsAhead = true}); break;
    case 4202: flyingNet(g, m, 6, 4); break;
    case 4203: moodyLancer(g, m); break;
    case 4204: archer(g, m, {.nearest = 0, .farthest = 20, .program = 25, .power = Archer::Strength, .turnsSlowly = true, .vanishes = true}); break;
    case 4205: monstersMissile(g, m, {.magic = true, .immune = HalvesBlast}); break;
    case 4208: undyingGuard(g, m); break;
    case 1104: roller(g, m); break;
    case 1106: monstersMissile(g, m, {.anybody = true}); break;
    case 1201: soldier(g, m); break;
    case 1202: poisonFlask(g, m); break;
    case 1206: clingingFire(g, m); break;
    case 2000: battery(g, m); break;
    case 2001: flier(g, m, {.fourPictures = g.areaNumber != 0x16}); break;
    case 2002: tentacle(g, m); break;
    case 2005: bouncer(g, m); break;
    case 2109: hauntedArmour(g, m); break;
    case 2110: hauntingThing(g, m); break;
    case 2209: stalker(g, m); break;
    case 2210: fighter(g, m, {.eager = 0, .always = true, .noRest = true, .wait = 1, .walkMask = 3}); break;
    case 2211: phantom(g, m); break;
    case 2212: monstersMissile(g, m, {.picture = Missile::Still, .poison = 10}); break;
    case 2305: monstersMissile(g, m, {.magic = true, .curses = true}); break;
    case 2500: fighter(g, m, {.eager = 0x4000, .guards = true, .shieldAfterHold = false, .wieldable = true, .walkMask = 3}); break;
    case 3004: archer(g, m, {.picture = 4, .program = 25, .power = Archer::Strength, .turnsSlowly = true, .sound = 0x17}); break;
    case 3005: monstersMissile(g, m, {.immune = Untouchable, .picture = Missile::Still}); break;
    case 3100: pursuer(g, m); break;
    case 3103: monstersMissile(g, m, {.picture = Missile::Still}); break;
    case 3204: monstersMissile(g, m, {.magic = true, .halvedByFire = true}); break;
    case 3301: case 3305: monstersMissile(g, m, {.magic = true, .immune = HalvesBlast, .rings = true}); break;
    case 3302: creeper(g, m, {.venomous = false, .retreats = true, .drains = true}); break;
    case 3303: longArm(g, m); break;
    case 3304: spellblade(g, m); break;
    case 4103: monstersMissile(g, m, {}); break;
    case 4311: lingeringFlame(g, m); break;
    case 4500: flier(g, m, {.sparesFallen = false, .pauses = true}); break;
    case 4600: case 4604: champion(g, m, {.alwaysStrikes = false, .sweeps = true, .clanks = true}); break;
    case 4601: champion(g, m, {.alwaysStrikes = true, .sweeps = false, .clanks = false}); break;
    case 4603: monstersMissile(g, m, {.immune = Untouchable, .picture = Missile::Swirls}); break;
    default: return masterProgram(g, m, file, number, leftover);
    }
    return true;
}
}
