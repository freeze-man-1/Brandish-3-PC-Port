// The last masters: creatures of maps 37, 46, 48, 57 and 58 that are more than one thing at once.
#include "mapcreatures.h"

namespace rules {
namespace {
constexpr u8 Below = 0x20;                    // mode: out of the way

Place far(const Game &g, Place p, u8 direction) { return ahead(g, p, direction & 3, 4); }
Creature &shot(Game &g, const Creature &m, u8 kind, u8 program, u16 power) {
    Creature &e = missile(g, m, 0, program);
    e.kind = kind;
    e.target = m.place;
    e.setPower(power);
    return e;
}
void halfOut(Game &g, Creature &e) { advance(g, e, 0); advance(g, e, 0); }
void parries(Game &g, Creature &m) { if (m.picture == 7) { playSound(g, 5, 8); m.picture = 6; } }
bool crosses(const Game &g, const Creature &m) { return g.hero.place.x == m.place.x || g.hero.place.y == m.place.y; }
// Turns to that side; `turn`: what it does if that is behind it. True: it looks there already.
bool looksThere(Creature &m, u8 direction, u8 turn) {
    if (m.facing == direction) return true;
    m.facing = (m.facing ^ 2) == direction ? (direction + turn) & 3 : direction;
    return false;
}
u8 sideOf(const Game &g, const Creature &m) { // where the hero is, if he is in its row or column
    const u8 down = g.hero.place.y - m.place.y, across = g.hero.place.x - m.place.x;
    return !across ? (down & 0x80 ? 0 : 2) : across & 0x80 ? 3 : 1;
}
bool looksForHero(Game &g, const Creature &m, u8 farthest, u8 &direction) {
    if (g.dying || g.hiddenTime || doing(g.hero) == Falling || distanceToHero(g, m.place) > farthest || !crosses(g, m) || !heroInLine(g, m)) return false;
    direction = sideOf(g, m);
    return true;
}
Creature *freeOne(Game &g) {                  // the first is never given away
    for (Creature *c = g.creatures + 1; c < g.creatures + 30; c++) if (c->flags & Free) return c == g.creatures + 1 ? nullptr : c;
    return nullptr;
}

// ---- map 37: a warrior with a cloak of three parts. With half his life left he begins to whirl

void cloak(Game &g, const Creature &m) {
    Creature *part = const_cast<Creature *>(&m) + 1;
    if (m.flags & Free) { for (int i = 0; i < 3; i++) part[i].flags |= Free; return; }
    const u8 looks[] = {m.picture, g.memory[0x2144 + m.picture], g.memory[0x2152 + m.picture]};
    const u8 sides[] = {g.hero.facing, u8(m.facing + 1), u8(m.facing - 1)};
    for (int i = 0; i < 3; i++) {
        part[i].picture = looks[i];
        part[i].place = m.place + g.steps[sides[i] & 3];
        part[i].target = m.target;
        part[i].facing = m.facing;
        part[i].state = m.state;
    }
    if (m.picture != 12) return;
    Creature &e = missile(g, m, 0x22, Afterimage);
    e.wait = 1;
    e.place = m.place + g.steps[m.facing & 3];
    e.target = m.target;
}
void warriorMoves(Game &g, Creature &m) {
    enum : u8 { Charges = 2 };
    if (!ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto walks = [&] { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 1; };
    auto seeks = [&] {
        u8 direction;
        if (m.mode & HasTurned || g.hiddenTime || doing(g.hero) == Falling || g.dying) { stroll(g, m, false, true); return; }
        if (distanceToHero(g, m.place) <= 16 && crosses(g, m)) {
            if (!heroInLine(g, m)) { stroll(g, m, false, true); return; }
            direction = sideOf(g, m);
            if (!looksThere(m, direction, -1)) return;
            if (!shutAhead(g, m, m.facing)) {
                begin(m, Charges);
                step(g, m, 0);
                m.picture = 1;
                m.wait = 0;
                return;
            }
        }
        if (!stepToHero(g, m)) stroll(g, m, false, true);
    };
    if (what == Striking) {
        const u8 phase = (m.action + 1) & 7;
        if (!phase || phase > 5) {
            m.action &= 0xC0;
            m.picture = 0;
            m.wait = m.pace + 2;
            m.state &= ~Posing;
            return;
        }
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase;
        m.state |= Posing;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        const bool last = phase == 5;
        if (last) prey->state &= ~Guarding;
        blowSound(g, strike(g, m, *prey, last ? m.power() + (m.power() >> 2) : m.power()));
        if (last && prey == &g.hero) knockHero(g, m.facing);
        return;
    }
    m.picture = 0;
    if (what == Charges) {
        if (phaseOf(m)) return walks();
        m.action &= 0xC0;
        if (!(preyAround(g, m) & Ahead)) seeks();
        return;
    }
    if (phaseOf(m)) return walks();
    if (m.life <= m.lifeMax >> 1) {
        m.program = m.picture = 12;
        m.pace = 0;
        g.out->flash(1);
        return;
    }
    const u8 around = preyAround(g, m);
    if (!around) return seeks();
    m.mode &= ~HasTurned;
    if (!(around & Ahead)) { turnToPrey(g, m, around); return; }
    if (randomWord(g) > 0x6000) { m.picture = 6; m.state |= Guarding; return; }
    begin(m, Striking, 1);
    m.wait = 0;
}
void warrior(Game &g, Creature &m) {
    if (gone(g, m)) return;
    parries(g, m);
    warriorMoves(g, m);
    cloak(g, m);
}
void whirls(Game &g, Creature &m) {
    enum : u8 { Throws = 1, Storms = 2 };
    u8 &rest = g.events[10];
    if (!ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto spins = [&] { m.facing = (m.facing + 1) & 3; };
    auto sparks = [&] {                       // four, one behind the other
        const u8 other = m.action & 1;
        const u8 looks[] = {u8(0x24 + other), u8(0x26 + other), u8(0x26 + other), u8(0x28 + other)};
        Place p = m.place;
        for (u8 look : looks) {
            Creature &e = shot(g, m, m.kind, 14, 50);
            p = far(g, p, m.facing);
            e.place = e.target = p;
            e.wait = 0;
            e.picture = look;
        }
    };
    auto goes = [&] {                         // false: it only turned
        const Walk w = wander(g, m);
        if (w == Walk::Turned) return false;
        if (w == Walk::TurnedAtCorner) step(g, m, 0);
        spins();
        m.mode &= ~HasTurned;
        return true;
    };
    auto storms = [&](auto &chooses) {
        m.wait = 0;
        m.picture = 12;
        if (phaseOf(m)) { step(g, m, 0); spins(); return sparks(); }
        if (distanceToHero(g, m.place) > 0x28 || lowRandom(g) < 0x20) { m.action &= 0xC0; return chooses(chooses); }
        playSound(g, 0x2C, 5);
        goes();
        sparks();
    };
    auto chooses = [&](auto &again) -> void {
        u8 direction;
        const u8 around = preyAround(g, m);
        if (around) m.mode &= ~HasTurned;
        else if (!(m.mode & HasTurned) && !rest && looksForHero(g, m, 16, direction)) {
            if (looksThere(m, direction, -1)) m.action = (m.action & 0x60) | Throws << 3;
            return;
        }
        if (lowRandom(g) < 0x20) { begin(m, Storms); return storms(again); }
        m.picture = 12;
        goes();
    };
    if (what == Throws) {
        m.wait = 1;
        const u8 phase = (m.action + 1) & 7;
        m.action = (m.action & 0xF8) | phase;
        if (phase == 5) { m.action &= 0xC0; m.picture = 12; rest = 70; return; }
        m.picture = phase + 7;
        playSound(g, 11, 4);
        Creature &e = shot(g, m, m.kind, 13, m.power());
        e.picture = 0x2A;
        e.wait = 60;
        e.place = e.target = far(g, m.place, m.facing);
        return;
    }
    if (what == Storms) return storms(chooses);
    m.picture = 12;
    if (phaseOf(m)) { step(g, m, 0); return spins(); }
    chooses(chooses);
}
void whirling(Game &g, Creature &m) {
    if (gone(g, m)) return;
    whirls(g, m);
    cloak(g, m);
}

// ---- map 46: a fighter with a venomous blade who leaps, and who throws the hero when he has caught his weapon

void champion(Game &g, Creature &m) {
    enum : u8 { Throws = 2, StepsBack = 3, Leaps = 4, Conjures = 5, Has = 0x1A };
    if (gone(g, m)) return;
    auto heroAhead = [&] { return preyAhead(g, m) == &g.hero; };
    if (m.picture == Has) {
        if (heroAhead()) {
            g.hero.picture = 0x20;
            g.hero.state |= Posing;
            begin(m, Throws);
            m.state |= Posing;
            m.picture = 0x19;
            m.wait = 2;
            return;
        }
    } else if (m.picture == 7) {
        parries(g, m);
        if (heroAhead()) {
            calmHero(g);
            g.hero.wait = 5;
            g.hero.picture = 0;
            m.picture = Has;
            begin(m, Throws);
            return;
        }
    }
    if (!ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto ends = [&] { m.action &= 0xC0; m.picture = 6; m.wait = m.pace + 2; m.state &= ~Posing; };
    auto spark = [&](u8 kind, u8 picture) -> Creature & {
        Creature &e = missile(g, m, picture, Afterimage);
        e.kind = kind;
        e.target = m.place;
        e.wait = 1;
        return e;
    };
    switch (what) {
    case Held: case Thrown:
        inHerosHands(m);
        if (!stillInHands(m)) m.state |= Guarding;
        return;
    case Striking: {
        const u8 phase = (m.action + 1) & 7;
        if (phase) m.action = (m.action & 0xF8) | phase;
        switch (phase) {
        case 1: m.picture = 2; m.state |= Posing; return;
        case 2: {
            m.picture = 3;
            m.state |= Posing;
            Creature *prey = preyAhead(g, m);
            if (!prey) return;
            const u16 before = prey->life;
            hit(g, m, *prey);
            if (prey->life != before) poison(g, *prey, 10);
            return;
        }
        case 5: m.picture = 0x11; return;
        case 6: {
            m.picture = 0x12;
            m.state |= Posing;
            m.wait = 2;
            Creature &e = spark(0x40, 0);
            e.program = 12;
            e.setPower(m.power());
            e.flags &= ~Passive;
            halfOut(g, e);
            playSound(g, 0x23, 5);
            return;
        }
        }
        return ends();
    }
    case Throws: {
        const u8 phase = nextPhase(m);
        if (!phase) return ends();
        m.picture = phase + 13;
        m.state |= Posing;
        if (phase != 3) return;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        prey->state &= ~Posing;
        const u16 before = prey->life;
        hit(g, m, *prey);
        if (prey->life != before && prey == &g.hero && prey->life) knockHero(g, m.facing);
        return;
    }
    case StepsBack:
        if (phaseOf(m)) { step(g, m, 0); m.picture++; }
        else { m.action &= 0xC0; m.wait = 1; }
        return;
    case Leaps:
        if (m.action & 4) { m.picture = 13; m.wait = 1; begin(m, Throws); return; }
        leap(g, m, 0);
        if (++m.picture != 12) return;
        m.action |= 4;
        if (Creature *prey = preyAhead(g, m)) blowSound(g, strike(g, m, *prey, m.power() + (m.power() >> 2)));
        return;
    case Conjures: {
        const u8 phase = (m.action + 1) & 7;
        if (phase) m.action = (m.action & 0xF8) | phase;
        if (!phase || phase > 4) return ends();
        m.picture = phase == 1 ? 0x13 : 0x14;
        if (phase == 1) return;
        if (phase == 2) playSound(g, 0x36, 5);
        spark(m.kind, phase == 3 ? 0x2D : 0x2C);
        if (phase != 3) return;
        for (int i = 0; i < 4; i++) {
            Creature &e = spark(0x46, 0);
            e.setPower(mind(m));
            e.program = 13;
            halfOut(g, e);
            m.facing = (m.facing + 1) & 3;
        }
        return;
    }
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 1; return; }
    m.action &= 0xC0;
    const u8 around = preyAround(g, m);
    if (!around) {
        u8 direction;
        if (!looksForHero(g, m, 24, direction)) { if (wander(g, m) == Walk::Moved) m.picture = 1; return; }
        m.mode &= ~HasTurned;
        if (!looksThere(m, direction, 1)) return;
        const u8 distance = distanceToHero(g, m.place);
        if (distance >= 12 && distance < 16) { m.action |= Leaps << 3; m.state |= Posing; m.picture = 8; }
        else if (m.life < m.lifeMax >> 1) { m.action |= Conjures << 3; m.picture = 6; }
        else if (distance <= 16) m.action |= Striking << 3 | 4;
        return;
    }
    m.mode &= ~HasTurned;
    if (!(around & Ahead)) { turnToPrey(g, m, around); if (around & Behind) m.mode &= ~HasTurned; return; }
    m.picture = 6;
    const u8 luck = lowRandom(g);
    if (luck > 0x50) m.state |= Guarding;
    else if (luck > 0x28) m.action |= Striking << 3;
    else if (luck <= 0x10) m.action |= Throws << 3;
    else if (roomBehind(g, m)) { step(g, m, 2); m.action |= StepsBack << 3; m.picture = 0x15; }
}

// ---- map 48: a beast on six squares; the first creature leads, five follow it

// Stones over the hero, meant for squares near him. They come in from the side he looks to.
void rain(Game &g, const Creature &m) {
    playSound(g, 12, 4);
    for (int stones = (randomWord(g) & 1) + 1; stones--;) {
        Creature &e = shot(g, m, 0x40, 13, mind(m));
        e.facing = g.boltTemplate.facing;
        e.wait = 7;
        u16 at = squareAt(g.hero.target);
        do {
            const u8 x = (at >> 8) + randomBelow(g, 3) - 2;
            at = u16(x << 8 | u8(u8(at) + randomBelow(g, 3) - 2));
        } while (g.walkLimit < g.ground[cellOfSquare(at)] >> 2);
        e.target = place(at << 2);
        e.place = ahead(g, e.target, g.hero.facing & 3, 16);
    }
}
bool beastMoves(Game &g, Creature &m) {       // false: its parts do not follow for once
    enum : u8 { Shoots = 1, Shakes = 2, Rains = 3, Rages = 4 };
    if (!ready(m, Frozen)) return true;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto growls = [&] { playSound(g, 0x3C, 2); };
    auto shakes = [&] { begin(m, Shakes); m.picture = 0; m.wait = m.pace; };
    auto chooses = [&] {
        if (m.life != m.caster) { m.caster = m.life; begin(m, Rages); m.picture = 0; m.wait = m.pace; return growls(); }
        if (lowRandom(g) < 0x20) { begin(m, Rains, 1); m.picture = 0; m.wait = m.pace; return growls(); }
        auto strolls = [&] {
            const Walk w = wander(g, m);
            if (w == Walk::Turned) return;
            if (w == Walk::TurnedAtCorner) { m.mode &= ~HasTurned; step(g, m, 0); }
            m.picture = 1;
        };
        const u8 around = preyAround(g, m);
        if (!(around & Ahead)) {
            if (turnToPrey(g, m, around)) return;
            u8 direction;
            if (!looksForHero(g, m, 12, direction)) return strolls();
            m.mode &= ~HasTurned;
            if (!looksThere(m, direction, -1)) return;
        }
        const u8 luck = lowRandom(g);
        if (luck < 0x40) return shakes();
        if (luck < 0x80) return strolls();
        begin(m, Shoots, 2);
        growls();
    };
    switch (what) {
    case Shoots: {
        if (!nextPhase(m)) { shakes(); return true; }
        growls();
        m.picture = 2;
        Creature &e = shot(g, m, 0x46, 12, mind(m));
        e.action = 0;
        e.flags &= ~Passive;
        halfOut(g, e);
        playSound(g, 0x2B, 5);
        return true;
    }
    case Shakes:
        m.wait = m.pace;
        if (const u8 phase = nextPhase(m)) { m.picture = phase & 1; return true; }
        m.action &= 0xC0;
        m.picture = 0;
        m.mode &= ~HasTurned;
        chooses();
        return true;
    case Rains: case Rages: {
        const u8 phase = nextPhase(m);
        if (!phase) { shakes(); return true; }
        m.picture = phase + 2;
        growls();
        if (phase != 3) return true;
        if (what == Rains) {
            const u16 at = squareAt(g.hero.target);
            if (at >> 8 < 11 || at >> 8 > 21 || u8(at) < 12 || u8(at) > 19) return true;
            rain(g, m);
            return false;
        }
        Creature &e = shot(g, m, 0x3C, 14, mind(m));
        e.wait = 7;
        halfOut(g, e);
        shot(g, m, 0x3E, 14, mind(m)).wait = 7;
        return true;
    }
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 1; return true; }
    chooses();
    return true;
}
void beast(Game &g, Creature &m) {
    if (gone(g, m) || !beastMoves(g, m)) return;
    const Creature &head = g.creatures[1];
    Creature *part = g.creatures + 2;
    if (head.flags & Free) { for (int i = 0; i < 5; i++) part[i].flags |= Free; return; }
    const u8 f = head.facing;
    const Place back = far(g, head.place, f + 2);
    const Place where[] = {far(g, head.place, f + 1), far(g, head.place, f + 3), back, far(g, back, f + 1), far(g, back, f + 3)};
    for (int i = 0; i < 5; i++) {
        part[i].place = where[i];
        part[i].target = head.place;
        part[i].facing = f;
        part[i].picture = head.picture;
        part[i].state = head.state;
    }
}

// ---- map 57: a magician with doubles; he goes where one of them has been

struct Doubles {                              // kept among the game's data
    u16 &count, *who;
    explicit Doubles(Game &g) : count(*reinterpret_cast<u16 *>(g.memory + 0x2234)), who(&count + 1) {}
};
void sendsDouble(Game &g, Creature &m, int squares, u8 side, u8 wait) {
    Place p = m.place;
    while (squares--) p = far(g, p, m.facing + side);
    const u8 height = heightAt(g, p);
    if (g.out->mapBlocks(height, p) || height >= g.walkLimit) return;
    const u8 x = p.x >> 2, y = p.y >> 2;
    if (x <= 7 || x >= 0x17 || y <= 7 || y >= 0x17 || (x == 0x16 && y == 0x16)) return;
    Creature *c = freeOne(g);
    if (!c) return;
    *c = m;
    c->place = c->target = p;
    c->program = 13;
    c->wait = wait;
    c->action = 0;
    c->flags |= Object | Passive;
    if (shutAhead(g, *c, (m.facing + side) & 3)) return vanish(*c);
    advance(g, *c, side);
    playSound(g, 0x2C, 2);
    Doubles all(g);
    all.who[all.count++] = g.address(c);
}
void sendsFlame(Game &g, Creature &m, u8 slanting) {
    Creature *c = freeOne(g);
    if (!c) return;
    *c = m;
    c->flags = (c->flags & ~Passive) | Object;
    c->traits |= 0xF0;
    c->picture = c->action = 0;
    c->kind = 0x30;
    c->program = 14;
    c->wait = 100;
    c->place = c->target = ahead(g, m.place, slanting & 7, 4);
}
void sendsSerpent(Game &g, Creature &m) {     // a head and five that follow one another
    Place p;
    if (shutAhead(g, m, m.facing)) return;
    squareAhead(g, m, m.facing, p);
    u16 before = 0;
    for (int i = 0; i < 6; i++) {
        Creature *c = freeOne(g);
        if (!c) return;
        *c = m;
        c->flags |= Object | Passive;
        c->traits |= 0x70;
        c->place = c->target = p;
        c->kind = m.magic >> 8;
        c->picture = c->action = 0;
        c->setPower(mind(m));
        c->program = i ? 16 : 15;
        if (i) c->caster = before;
        else { c->wait = 40; playSound(g, 11, 4); }
        before = g.address(c);
    }
}
void magician(Game &g, Creature &m) {
    enum : u8 { Vanishes = 1, Divides = 2, Flames = 3, Serpent = 4, Flies = 5 };
    if (gone(g, m) || !ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto rests = [&] { m.action &= 0xC0; m.picture = 0; };
    switch (what) {
    case Vanishes: {
        const u8 phase = nextPhase(m, 7);
        if (phase == 7) { m.picture = 7; m.wait = 2; return; }
        if (phase >= 4) { playSound(g, 0x2B, 5); m.flags |= Passive; m.picture = 6; playSound(g, 0x2B, 4); return; }
        if (phase) { m.picture ^= 1; return; }
        const bool east = g.hero.place.x >> 2 >= 15, south = g.hero.place.y >> 2 >= 15;     // to the other side; the corner is the far one only from the east
        m.place = m.target = {u8(east == south ? 0x30 : 0x48), u8(east ? 0x30 : 0x48)};
        rests();
        m.traits = (m.traits & 0x0F) | HalvesIce;
        m.flags &= ~Passive;
        m.mode &= ~HasTurned;
        playSound(g, 0x2C, 5);
        return;
    }
    case Divides: {
        const u8 phase = nextPhase(m, 7);
        if (phase) m.wait = 3;
        switch (phase) {
        case 1: case 2: case 3:
            for (u8 side : {1, 3}) sendsDouble(g, m, phase - 1, side, 13 - 3 * phase);
            if (phase == 3) m.wait = 5;
            return;
        case 4: {
            m.picture = 2;
            m.wait = 0;
            const u16 spell = m.magic;
            m.magic = 0;
            halfOut(g, shot(g, m, spell >> 8, u8(spell), mind(m)));
            playSound(g, 13, 5);
            return;
        }
        case 5: m.picture = 3; m.wait = 0; return;
        case 7: return;
        }
        rests();
        m.wait = 20;
        Doubles all(g);
        if (!all.count) return;
        Creature &c = g.creatureAt(all.who[randomBelow(g, all.count)]);
        const Place here = m.place;
        m.place = m.target = c.place;
        c.place = c.target = here;
        return;
    }
    case Flames: {
        const u8 phase = nextPhase(m);
        if (!phase) { rests(); m.wait = 4; return; }
        m.picture = phase;
        if (phase != 2) return;
        sendsFlame(g, m, m.facing + 4);
        sendsFlame(g, m, ((m.facing - 1) & 3) + 4);
        return;
    }
    case Serpent: {
        const u8 phase = nextPhase(m);
        if (!phase) return rests();
        m.picture = phase;
        if (phase == 2) sendsSerpent(g, m);
        return;
    }
    case Flies: {
        m.picture = 8;
        if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture |= (before + 1) & 1; return; }
        if (preyAround(g, m) & Ahead) if (Creature *prey = preyAhead(g, m)) {
            prey->state &= ~Guarding;
            strike(g, m, *prey, m.power());
            playSound(g, 4, 5);
            if (prey == &g.hero && prey->life) knockHero(g, m.facing);
        }
        glide(g, m, 0);
        if (phaseOf(m)) { m.picture = 9; return; }
        rests();
        m.wait = 10;
        return;
    }
    }
    m.picture = 0;
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 1; return; }
    auto strolls = [&] {
        const Walk w = wander(g, m);
        if (w == Walk::Turned) return;
        if (w == Walk::TurnedAtCorner) { step(g, m, 0); m.mode &= ~HasTurned; }
        m.picture = 1;
    };
    auto wanders = [&] {
        if (g.dying) return strolls();
        const u8 luck = lowRandom(g);
        if (luck > 0x20) return strolls();
        begin(m, Serpent);
        m.magic = luck < 0x10 ? 0x2C01 : 0x2800;
    };
    const u8 around = preyAround(g, m);
    if (around) {
        m.mode &= ~HasTurned;
        if (!(around & Ahead)) { turnToPrey(g, m, around); return; }
        begin(m, Vanishes);
        m.picture = 4;
        m.traits |= 0xF0;
        return;
    }
    u8 direction;
    if (!looksForHero(g, m, 16, direction)) return wanders();
    m.mode &= ~HasTurned;
    if (!looksThere(m, direction, -1)) return;
    m.action &= 0xC0;
    if (m.life < m.lifeMax >> 1) {
        glide(g, m, 0);
        if (!phaseOf(m)) return strolls();
        m.action |= Flies << 3;
        m.picture = 9;
        return;
    }
    const u8 luck = lowRandom(g);
    if (luck >= 0xC0) return wanders();
    static constexpr u16 Spells[] = {0x241E, 0x261F, 0x3420, 0x3621};         // picture and program of what comes of it
    const int spell = luck < 0x40 ? 0 : luck < 0x80 ? 1 : luck < 0xA0 ? 2 : 3;
    m.magic = Spells[spell];
    if (spell > 1) { m.action |= Flames << 3 | 1; return; }
    m.action |= Divides << 3;
    m.picture = 10;
    Doubles all(g);
    all.count = 0;
    std::fill_n(all.who, 6, 0);
}

// ---- map 58: the great one before it falls apart, and its head afterwards. It is three squares wide

constexpr u16 Crushes = 999;
const Place *widths(const Game &g) { return reinterpret_cast<const Place *>(g.memory + 0x22D6); }      // three times four
bool wideShut(Game &g, const Creature &m, u8 direction) {
    for (int i = 0; i < 3; i++) {
        const Place p = m.place + widths(g)[i * 4 + (direction & 3)];
        if (offMap(p) || heightAt(g, p) >= g.walkLimit) return true;
    }
    return false;
}
u8 wideOpen(Game &g, const Creature &m) {
    u8 exits = 0;
    for (int i = 0; i < 4; i++) exits = exits << 1 | !wideShut(g, m, m.facing - 2 + i);
    return exits;
}
Creature *widePrey(Game &g, const Creature &m, u8 direction) {
    for (int i = 0; i < 3; i++) {
        const Place p = m.place + widths(g)[i * 4 + (direction & 3)];
        auto there = [&](const Creature &c) { return same(p, c.place) || same(p, c.target); };
        if (there(g.hero) && !(g.hero.flags & Passive) && !g.dying) return &g.hero;
        for (Creature *c = g.companions; c < g.companions + 2; c++) if (!(c->flags & Free) && there(*c)) return c;
    }
    return nullptr;
}
template <class F> auto evenHidden(Game &g, F look) { const u8 hidden = g.hiddenTime; g.hiddenTime = 0; auto r = look(); g.hiddenTime = hidden; return r; }
// Which way to go; 0 also when it goes on.
int8_t sideways(Game &g, u8 exits) {
    if (exits == Ahead) return 0;
    if (exits & Ahead && exits != Ahead && randomWord(g) < 0x9996) return 0;
    const u8 sides = exits & (Left | Right);
    return sides == Right ? 1 : sides == Left ? -1 : lowRandom(g) > 0x7F ? 1 : -1;
}
void greatBody(Game &g, Creature &m) {
    u8 &mood = g.events[3], &shimmer = g.events[4], &look = g.events[6];
    shimmer = (shimmer + 1) & 3;
    m.picture = shimmer == 3 ? 1 : shimmer;
    m.state &= ~Frozen;
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    auto drawsHands = [&] { for (int i = 0; i < 4; i++) g.creatures[9 + i].picture = g.memory[0x225F + look * 24 + 2 * i]; };
    auto stamps = [&] {
        Creature *prey = evenHidden(g, [&] { return preyAt(g, m.place); });
        if (prey && prey->life) harm(g, *prey, Crushes);
        const u8 phase = (m.action + 1) & 3;
        m.action &= 0xC0;
        look = phase;
        if (phase) m.action |= Striking << 3 | phase;
    };
    if (doing(m) == Striking) return stamps();
    look = 0;
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); look = (before + 1) & 3; return drawsHands(); }
    for (int i = 1; i < 5; i++) {             // its four hands strike on their own
        Creature &hand = g.creatures[i];
        if (hand.flags & Object || doing(hand)) continue;
        if (!(evenHidden(g, [&] { return preyAround(g, hand); }) & Ahead) || !preyAhead(g, hand)) continue;
        m.action = hand.action = Striking << 3;
        hand.wait = 4;
        hand.picture = 2;
    }
    if (doing(m)) return;
    if (--mood & 0x80) {
        const bool calm = m.pace;
        m.pace = !calm;
        mood = calm ? 15 : 30;
        playSound(g, calm ? 0x2B : 0x2C, 10);
        return stamps();
    }
    const u8 luck = lowRandom(g);
    if (luck < 0x20 && m.pace) {
        Creature &e = shot(g, m, 0x28, 21, mind(m));
        e.facing = g.boltTemplate.facing;
        e.wait = 10;
    }
    if (luck < 0x20 ? m.pace != 0 : luck < 0x50) { m.action &= 0xC0; return stamps(); }
    int8_t turn = 0;
    bool goes = false;
    if (!m.pace) { m.facing = directionToHero(g, m); goes = wideOpen(g, m) & Ahead; }
    if (!goes) {
        const u8 exits = wideOpen(g, m) & (Left | Ahead | Right);
        if (!exits) { turnAtRandom(g, m); return drawsHands(); }
        turn = sideways(g, exits);
        if (turn && lowRandom(g) <= 0x40) { turnBy(g, m, turn); return drawsHands(); }
    }
    m.mode &= ~HasTurned;
    if (!g.dying) if (Creature *prey = widePrey(g, m, m.facing + turn)) {
        if (m.pace) return stamps();
        prey->state &= ~Guarding;
        harm(g, *prey, prey->state & Shielded ? 12 : 25);
        playSound(g, 4, 5);
        const bool hero = prey == &g.hero;
        if (!hero || prey->life) {
            if (hero) m.wait = 10;
            if (!hero || !knockHero(g, (m.facing + turn) & 3)) harm(g, *prey, Crushes);      // he cannot give way
            return stamps();
        }
    }
    glide(g, m, turn);
    look = 1;
    drawsHands();
}
void greatOne(Game &g, Creature &m) {
    g.looker = g.address(&m);
    greatBody(g, m);
    const Creature &body = g.creatures[13];
    const Place *shape = reinterpret_cast<const Place *>(g.memory + 0x21FE + body.facing * 24);
    for (int i = 0; i < 12; i++) {
        Creature &c = g.creatures[1 + i];
        c.place = body.place + shape[i];
        c.target = body.target + shape[i];
        c.facing = g.memory[0x225E + body.facing * 24 + 2 * i];
    }
}

constexpr int LastPiece = 14;
void greatHead(Game &g, Creature &m) {
    enum : u8 { Strikes = 1, Follows = 2, Dives = 3, Comes = 4, Spits = 5 };
    u8 &pause = g.events[5], &look = g.events[6], &next = g.events[7];
    auto number = [&](u16 at) -> u16 & { return *reinterpret_cast<u16 *>(g.memory + at); };
    g.looker = g.address(&m);
    if (const u16 lost = m.caster - m.life) {
        number(0x21F8) = g.address(&m);
        harm(g, g.creatures[1], lost);
        m.life = m.caster;
    }
    m.state &= ~Frozen;
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    Creature *head = &g.creatureAt(number(0x21FC));
    auto curls = [&] {                        // the others lie down round it
        const Place *curl = reinterpret_cast<const Place *>(g.memory + 0x22BE);
        Creature *c = head;
        for (int i = 0; i < 12 && --c > g.creatures + 1; i++) if (!(c->flags & Free)) c->target = head->place + *curl++;
    };
    auto busy = [&] {
        Creature *c = head;
        for (int i = 0; i < 12 && --c > g.creatures + 1; i++)
            if (!(c->flags & Free) && (doing(*c) == Follows || doing(*c) == Dives || doing(*c) == Comes)) return true;
        return false;
    };
    auto shows = [&](u8 picture) { m.picture = look = picture; };
    auto strikes = [&] {
        const u8 phase = (m.action + 1) & 3;
        m.action &= 0xC0;
        shows(phase);
        if (phase) m.action |= Strikes << 3 | phase;
    };
    auto glows = [&] { look = (look + 1) & 3; m.wait = 0; };
    auto under = [](Creature &c, u8 what) { c.action = what << 3; c.flags |= Object | Passive; };
    auto chooses = [&] {
        pause = 5;
        int left = 0;
        for (int i = 2; i <= LastPiece; i++) left += !(g.creatures[i].flags & Free);
        if (left == 13) {                     // all of them dive and come up in the middle
            m.target = {0x3C, 0x3C};
            under(m, Dives);
            m.wait = 1;
            next = 23;
            const Place *shape = reinterpret_cast<const Place *>(g.memory + 0x22EE);
            Creature *c = &m;
            for (int i = 0; i < 12 && --c > g.creatures + 1; i++) {
                if (c->flags & Free) continue;
                c->target = m.target + *shape++;
                under(*c, Dives);
                c->wait = 4 + 2 * i;
            }
            return;
        }
        if (left == 8 || left == 4) {         // round the hero
            const Place h = g.hero.place;
            if (h.x < 0x30 || h.x > 0x48 || h.y < 0x30 || h.y > 0x48) { curls(); return strikes(); }
            next = 24;
            const Place *shape = reinterpret_cast<const Place *>(g.memory + 0x2306);
            Creature *c = &m;
            for (int i = 0; i < 13; i++) {
                if (!(c->flags & Free)) {
                    const Place d = *shape++;
                    c->facing = d.y & 7;
                    c->target = g.hero.target + Place{u8(d.y & 0xF8), d.x};
                    under(*c, Dives);
                    c->wait = ((i + 1) >> 1) + 1;
                }
                if (--c <= g.creatures + 1) break;
            }
            m.wait = 0;
            return;
        }
        if (left == 5) {                      // in one row, each as far as a list says
            next = 25;
            const u8 direction = directionToHero(g, m);
            const u8 *distance = g.memory + 0x2316;
            Creature *c = &m;
            for (int i = 0; i < 13 && --c > g.creatures + 1; i++) {
                if (c->flags & Free) continue;
                c->magic = (c->magic & 0xFF00) | direction;
                c->target = m.place;
                under(*c, Follows);
                c->wait = 0;
                Place p;
                do {
                    p = m.place;
                    (direction & 1 ? p.y : p.x) += *distance++;
                    c->drop = word(p);
                } while (heightAt(g, p) >= g.walkLimit);
            }
            m.magic = (m.magic & 0xFF00) | direction;
            m.program = 25;
            m.wait = 0;
            return;
        }
        if (left >= 3) { curls(); return strikes(); }
        m.facing = directionToHero(g, m);
        m.picture = 8;
        begin(m, Spits);
        glows();
    };
    switch (doing(m)) {
    case Strikes: return strikes();
    case Follows: {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | phase;
        shows(phase);
        const u8 way = eightWays(m.place, m.target);
        if (way != 0xFF) { m.facing = way; m.place = m.place + g.steps[way]; return; }
        if (busy()) return;
        for (int i = 2; i <= LastPiece; i++) {
            Creature &c = g.creatures[i];
            if (c.flags & Free) continue;
            c.action = 0;
            c.wait = 1;
            c.flags &= ~(Object | Passive);
        }
        m.wait = 0;
        return;
    }
    case Dives:
        if (const u8 phase = nextPhase(m, 7)) { m.picture = 0x20 + phase; m.wait = 0; return; }
        m.wait = 4;
        m.place = m.target;
        m.picture = 0x26;
        begin(m, Comes);
        return;
    case Comes:
        if (const u8 phase = nextPhase(m)) { m.wait = 0; m.picture = 0x24 - phase; return; }
        if (!busy()) { m.program = next; m.action &= 0xC0; }
        shows((m.picture + 1) & 3);
        m.wait = m.pace;
        return;
    case Spits: {
        const u8 phase = (m.action + 1) & 7;
        m.action = (m.action & 0xF8) | phase;
        m.picture = phase + 8;
        if (!phase) { m.picture = 0x10; m.action &= 0xC0; }
        if (phase == 7) {
            Creature &e = shot(g, m, 0x29, 26, mind(m));
            e.picture = 4;
            e.wait = 10;
            advance(g, e, 0);
            playSound(g, 0x29, 4);
        }
        return glows();
    }
    }
    Creature *prey = evenHidden(g, [&] { return preyAt(g, m.place); });
    if (prey && prey->life) harm(g, *prey, 40);
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); shows((before + 1) & 3); return curls(); }
    if (--pause & 0x80) return chooses();
    if (lowRandom(g) > 0x80) { curls(); return strikes(); }
    const u8 exits = wideOpen(g, m) & (Left | Ahead | Right);
    if (!exits) return turnAtRandom(g, m);
    if (const int8_t turn = sideways(g, exits)) turnBy(g, m, turn);
    if (!g.dying && widePrey(g, m, m.facing)) { curls(); return strikes(); }
    glide(g, m, 0);
    shows(1);
    curls();
}
}

bool mapKing(Game &g, Creature &m, int name) {
    switch (name) {
    case 3711: warrior(g, m); break;
    case 3712: whirling(g, m); break;
    case 4611: champion(g, m); break;
    case 4811: beast(g, m); break;
    case 5712: magician(g, m); break;
    case 5811: greatOne(g, m); break;
    case 5813: greatHead(g, m); break;
    default: return false;
    }
    return true;
}
}
