// Whoever fights beside the hero: the familiars of the second hero's staffs, the weapon the third one throws,
// the double of the fourth, and the shot of the sixth form. Companions live on their life: it is one less with every move.
#include "temper.h"

namespace rules {
namespace {
bool isFoe(const Creature &c) { return !(c.flags & (Free | Object)); }
Creature *foeAt(Game &g, Place p) {
    for (Creature *c = g.creatures + 1; c < g.creatures + 30; c++) if (isFoe(*c) && same(c->place, p)) return c;
    return nullptr;
}
Creature *foeAhead(Game &g, const Creature &m) { return foeAt(g, m.place + square(g.steps[m.facing & 3])); }
// Turns to a foe beside it, the one ahead first, then right, behind, left. False: there is none.
bool turnToFoe(Game &g, Creature &m) {
    for (u8 turn = 0; turn < 4; turn++) {
        if (!foeAt(g, m.place + square(g.steps[(m.facing + turn) & 3]))) continue;
        m.facing = (m.facing + turn) & 3;
        return true;
    }
    return false;
}
// The first monster in its row or column that no wall hides.
Creature *foeInRow(Game &g, const Creature &m) {
    for (Creature *c = g.creatures + 1; c < g.creatures + 30; c++) {
        if (!isFoe(*c) || same(m.place, c->target)) continue;
        int way;
        if (m.place.x == c->target.x) way = m.place.y < c->target.y ? 1 : -1;
        else if (m.place.y == c->target.y) way = m.place.x < c->target.x ? 32 : -32;
        else continue;
        const u16 goal = cellOf(c->target);
        u16 cell = cellOf(m.place);
        do cell += way; while (cell != goal && g.ground[cell] < u8(g.flyLimit << 2));
        if (cell == goal) return c;
    }
    return nullptr;
}
u8 directionTo(const Creature &m, const Creature &to) {
    const i16 across = int8_t(m.place.x - to.place.x), down = int8_t(m.place.y - to.place.y);
    const u8 dx = across < 0 ? -across : across, dy = down < 0 ? -down : down;
    return dx >= dy ? (across < 0 ? 1 : 3) : down < 0 ? 2 : 0;
}

// Is it its turn? Its last move is the end of it.
bool lives(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (!(--m.wait & 0x80)) return false;
    m.wait = 0;
    if (--m.life & 0x8000) { vanish(m); m.life = 0; return false; }
    m.state &= ~(Frozen | Guarding);
    return true;
}
void showFeet(Creature &m, u8 phase) { m.picture = (phase & 3) == 3 ? 1 : phase & 3; }

using Move = void (*)(Game &, Creature &, u8);
// Goes on where it was on the way, or with its blow. True: it may choose what to do next.
bool free(Game &g, Creature &m, Move move) {
    if (doing(m) == Striking) {
        if (!(m.action & 7)) { m.action = 0; return true; }
        m.action = (m.action & 0xF8) | ((m.action + 1) & 7);
        m.state &= ~Posing;
        showFeet(m, m.action);
        return false;
    }
    m.picture = 0;
    if (!phaseOf(m)) return true;
    move(g, m, 0);
    showFeet(m, m.action);
    return false;
}
Creature *attack(Game &g, Creature &m, int picture = -1) {
    if (!turnToFoe(g, m)) return nullptr;
    Creature *foe = foeAhead(g, m);
    m.action = Striking << 3 | 1;
    if (picture >= 0) m.picture = picture;
    m.state |= Posing;
    hit(g, m, *foe);
    return foe;
}
// Does not stay far behind the hero. True: it has made a step.
bool follow(Game &g, Creature &m, u8 distance) {
    m.mode &= ~HasTurned;
    if (distanceToHero(g, m.place) <= distance) return false;
    const u8 direction = directionToHero(g, m);
    if (creatureAhead(g, m, direction) || shutAhead(g, m, direction)) return false;
    m.facing = direction;
    step(g, m, 0);
    m.picture = 1;
    return true;
}
void roam(Game &g, Creature &m, Walk (*wander)(Game &, Creature &), Move move) {
    switch (wander(g, m)) {
    case Walk::Turned: return;
    case Walk::TurnedAtCorner: move(g, m, 0); break;
    case Walk::Moved: break;
    }
    m.picture++;
}
// Burns whoever it flies over.
void singe(Game &g, Creature &m) {
    Creature *v = creatureOver(g, m);
    if (!v || v == &g.hero || v->flags & Object || v->traits & Untouchable) return;
    const u16 power = m.power() + (m.power() >> 1);
    v->state &= ~Guarding;
    blowSound(g, strike(g, m, *v, power));
}
bool shoot(Game &g, Creature &m, u8 program, u8 picture, u8 sound) {
    Creature *foe = foeInRow(g, m);
    if (!foe) return false;
    Creature &e = newEffect(g, g.beamTemplate);
    e.facing = directionTo(m, *foe);
    e.setPower(m.intellect);
    e.program = program;
    e.kind = 0x10;
    e.picture = picture;
    e.place = e.target = m.place;
    e.traits &= ~TeachesHero;
    advance(g, e, 0);
    advance(g, e, 0);
    m.action = Striking << 3 | 1;
    playSound(g, sound, 5);
    return true;
}

// ---- the familiars of the second hero

// Circles round the hero, two squares away.
void guardian(Game &g, Creature &m) {
    if (!lives(g, m) || !free(g, m, glide) || attack(g, m)) return;
    auto shut = [&](u8 direction) { return creatureAhead(g, m, direction) || shutToFliers(g, m, direction); };
    auto go = [&](u8 direction) {
        if (shut(direction)) return false;
        m.facing = direction;
        glide(g, m, 0);
        m.picture = 1;
        return true;
    };
    m.target = m.place;
    const u8 toHero = directionToHero(g, m), round = (toHero - 1) & 3;
    if (distanceToHero(g, m.place) == 8) {
        Place p;
        squareAhead(g, m, round, p);
        if (distanceToHero(g, p) == 4) {
            if (go(round) || go(toHero)) return;
            m.mode &= ~HasTurned;
            return roam(g, m, hover, glide);
        }
    }
    if (go(toHero) || go(round)) return;
    m.mode &= ~HasTurned;
    roam(g, m, hover, glide);
}
// Rises from the ground and stays near him.
void golem(Game &g, Creature &m) {
    constexpr u8 Rising = 2, Resting3 = 3, Kind = 0x14;
    if (!lives(g, m)) return;
    auto pause = [&] { begin(m, Resting3, 1); m.picture = 1; };
    if (doing(m) == Rising) {
        const u8 phase = (m.action + 1) & 3;
        if (!phase) {
            m.kind = Kind;
            m.flags &= ~Passive;
            return pause();
        }
        m.action = (m.action & 0xFC) | phase;
        Creature &e = newEffect(g, g.shadowTemplate);
        e.place = m.place;
        for (int i = phase == 1 ? 5 : phase == 2 ? 3 : 1; i--;) e.place = e.place + g.steps[g.hero.facing & 3];
        e.kind = Kind;
        e.picture = 2;
        e.program = e.wait = Afterimage;
        return;
    }
    if (doing(m) == Resting3) {
        m.picture = 0;
        const u8 phase = (m.action + 1) & 7;
        if (phase) { m.action = (m.action & 0xF8) | phase; return showFeet(m, phase); }
        m.action &= 0xC0;
    } else if (!free(g, m, step)) return;
    if (attack(g, m, 3)) return;
    if (randomWord(g) >> 8 < 0x40) return pause();
    if (!follow(g, m, 16)) roam(g, m, wander, step);
}
void salamander(Game &g, Creature &m) {
    if (!lives(g, m)) return;
    singe(g, m);
    if (!free(g, m, glide) || attack(g, m, 3)) return;
    if (shoot(g, m, 3, 6, 11)) { m.picture = 3; return; }
    if (!follow(g, m, 32)) roam(g, m, hover, glide);
}
void sylph(Game &g, Creature &m) {
    if (!lives(g, m)) return;
    singe(g, m);
    if (!free(g, m, glide)) return;
    if (Creature *foe = attack(g, m)) {
        if (foe->life && foe->condition & Gentle) knock(g, *foe, m.facing);
        return;
    }
    if (shoot(g, m, 9, 3, 15)) return;
    if (!follow(g, m, 64)) roam(g, m, hover, glide);
}

// ---- the others

// The double of the fourth hero.
void doubleOfHero(Game &g, Creature &m) {
    if (!lives(g, m)) return;
    if (doing(m) == Pushing) {                // it steps out of him
        if (phaseOf(m)) {
            Creature &e = newEffect(g, m);
            e.program = e.wait = Afterimage;
            return step(g, m, 0);
        }
        m.action = 0;
    } else if (doing(m) == Striking) {
        const u8 phase = phaseOf(m);
        if (phase) {
            m.action = (m.action & 0xFC) | ((phase + 1) & 3);
            m.state &= ~Posing;
            m.picture = m.action & 1;
            return;
        }
        m.action = 0;
    } else {
        m.picture = 0;
        if (phaseOf(m)) { step(g, m, 0); m.picture = m.action & 1; return; }
    }
    if (attack(g, m, 2)) return;
    m.mode &= ~HasTurned;
    roam(g, m, wander, step);
}

// The weapon the third hero has thrown. It turns at a wall, at its victim or after its time (`pace`: it is on its way back);
// where nobody catches it, it stays on the ground. `caster` holds which weapon it is.
void layDown(Game &g, Creature &c) {
    for (;;) {
        const u8 height = heightAt(g, c.place);
        Trap ignored;
        if (height < g.walkLimit && !g.out->mapTrap(c, height, word(c.place), ignored)) break;
        Place back;                           // not here: a square nearer to where it came from
        if (!squareAhead(g, c, (c.action >> 6) ^ 2, back)) return vanish(c);
        c.place = c.target = back;
    }
    GroundItem &i = groundPlace(g);
    i.slot = {u8(c.caster), u8(c.caster >> 8), 0, 1};
    i.place = {u8(c.place.y & 0xFC), u8(c.place.x & 0xFC)};
    vanish(c);
}
void thrownWeapon(Game &g, Creature &c) {
    constexpr u8 ComesNotBack = 0x2F;
    u8 &returning = c.pace;
    auto turnRound = [&](u8 time) {
        c.facing ^= 2;
        c.action ^= 0x80;
        c.wait = time - c.wait;
        returning = 1;
    };
    c.picture ^= 1;
    if (!phaseOf(c)) {
        playSound(g, 0x34, 2);
        bool stopped = !--c.wait;
        for (;;) {
            Place next;
            if (!stopped) stopped = !squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit;
            if (!stopped) break;
            if (returning) return layDown(g, c);
            turnRound(9);
            stopped = false;
        }
    }
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    const bool early = v;
    if (!early) { advance(g, c, 0); v = creatureOver(g, c); }
    if (!v) return;
    if (early) advance(g, c, 0);
    if (u8(c.caster) != ComesNotBack) {
        while (phaseOf(c)) advance(g, c, 0);
        if (!returning) turnRound(10);
    }
    if (v != &g.hero) {
        strike(g, c, *v, c.power());
        return showGauge(g, *v);
    }
    if (g.rightHand.item != 0xFF) return layDown(g, c);
    g.rightHand = {u8(c.caster), u8(c.caster >> 8), 0, 0};
    vanish(c);
    refreshEquipment(g);
    g.out->drawInventory();
}

// The shot of the sixth form.
void shotOfForm(Game &g, Creature &c) {
    Creature *v = flight(g, c, {.flickers = false, .mirrored = false, .anybody = true});
    if (!v) return;
    if (!(v->flags & Object)) { strike(g, c, *v, c.power()); playSound(g, 0x22, 5); }
    vanish(c);
}
}

bool companionProgram(Game &g, Creature &c) {
    switch (g.kind) {
    case 1:
        switch (c.pace) {
        case 0: guardian(g, c); break;
        case 1: golem(g, c); break;
        case 2: salamander(g, c); break;
        case 3: sylph(g, c); break;
        }
        return true;
    case 2: thrownWeapon(g, c); return true;
    case 3: doubleOfHero(g, c); return true;
    case 6: shotOfForm(g, c); return true;
    }
    return false;                             // the others have none
}
}
