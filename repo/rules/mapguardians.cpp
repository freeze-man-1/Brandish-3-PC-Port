// The great creatures of single maps, and those that work together: parts that move with a body, slimes that split and join, sorcerers.
#include "mapcreatures.h"

namespace rules {
namespace {
constexpr u8 Below = 0x20;                    // mode: out of the way

Place far(const Game &g, Place p, u8 direction) { return ahead(g, p, direction & 3, 4); }
// Open for walkers, nobody there: bits as preyAround tells them.
u8 openAround(Game &g, const Creature &c, Place *looked = nullptr) {
    u8 exits = 0;
    for (int i = 0; i < 4; i++) {
        const u8 d = c.facing - 2 + i;
        const bool taken = creatureAhead(g, c, d);
        if (!taken && looked) *looked = far(g, c.place, d);
        exits = exits << 1 | (!taken && !shutAhead(g, c, d));
    }
    return exits;
}
u8 oneOf(Game &g, u8 exits) {                 // one of them by chance, as a turn
    u8 count = 0;
    for (u8 b = exits; b; b &= b - 1) count++;
    u8 pick = count == 1 ? 0 : randomBelow(g, count);
    for (u8 bit = 0;; bit++) if (exits >> bit & 1 && pick-- == 0) return bit ^ 1;
}
// Turns to that side; if it is behind, only halfway. True: it looks there already.
bool facesOrTurns(Creature &m, u8 direction) {
    if (m.facing == direction) return true;
    m.facing = (m.facing ^ 2) == direction ? (direction + 1) & 3 : direction;
    return false;
}
Creature &shot(Game &g, const Creature &m, u8 kind, u8 program, u16 power) {
    Creature &e = missile(g, m, 0, program);
    e.kind = kind;
    e.target = m.place;
    e.setPower(power);
    return e;
}
void sendOut(Game &g, Creature &e, u8 sound, u8 priority) {   // not seen yet
    e.flags |= Passive;
    playSound(g, sound, priority);
    step(g, e, 0);
    step(g, e, 0);
}
void revive(Creature &c, const Creature &m, Place where, u8 doing) {
    c.place = c.target = where;
    c.facing = m.facing;
    c.picture = 0;
    c.life = c.lifeMax;
    c.flags &= ~Free;
    c.state &= ~Posing;
    c.action = (c.action & 0xC0) | doing << 3;
    c.wait = 0;
}

// ---- map 6: a slime. The large one has two sides (the first and the third creature) and falls apart into two, each of those into two
// smaller ones, and so on; small ones that meet join again

enum : u8 { Wobbles = 1, Bites = 2, SpringsApart = 3, Joins = 4, WaitsForOther = 5, BacksOff = 6 };
u8 foot(u8 phase) { return phase == 3 ? 1 : phase; }

void largeSlimeMoves(Game &g, Creature &m) {
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    m.state &= ~(Frozen | Guarding);
    m.picture = 0;
    auto wobbles = [&] {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | 8;
        if (!phase) { m.action &= 0xC0; return; }
        m.action |= phase;
        m.picture = foot(phase);
    };
    if (doing(m) == Wobbles) return wobbles();
    if (doing(m) == Bites) {
        const u8 phase = nextPhase(m);
        m.picture = foot(phase);
        if (!phase) { m.action &= 0xC0; m.state &= ~Posing; return; }
        m.state |= Posing;
        if (m.picture == 1) if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
        return;
    }
    if (const u8 phase = phaseOf(m)) { step(g, m, 0); m.picture = foot((phase + 1) & 3); return; }
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        vanish(m);
        for (int i : {4, 5}) revive(g.creatures[i], m, m.target, SpringsApart);
        return;
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (randomWord(g) > 0xA000) return wobbles();
        begin(m, Bites, 1);
        m.picture = 1;
        return;
    }
    if (around & Behind) turnAtRandom(g, m);
    else if (around) return turnAtCorner(g, m, around);
    else {
        m.mode &= ~HasTurned;
        if (wander(g, m) == Walk::Moved) { m.picture = 1; return; }
    }
    wobbles();
}
void largeSlime(Game &g, Creature &m) {
    g.looker = g.address(&m);
    largeSlimeMoves(g, m);
    const Creature &body = g.creatures[2];
    u8 side = g.hero.facing - 1;
    for (int i : {1, 3}) {
        Creature &c = g.creatures[i];
        if (body.flags & Free) { c.flags |= Free; continue; }
        c.place = ahead(g, body.place, side & 3, 3);
        c.state = body.state;
        c.picture = body.picture;
        c.facing = body.facing;
        c.flags &= ~Free;
        side ^= 2;
    }
}
struct Slime {
    int first, count;                         // its own size among the creatures
    int larger, largerCount;                  // the size above
    int smaller, smallerCount;                // and the one below, 0: none
    u8 biting, bitten, walks;
};
// Another one of its size beside it, not busy.
Creature *otherSlime(Game &g, const Creature &m, const Slime &s, u8 &direction) {
    for (int i = 0; i < 4; i++) {
        direction = m.facing + i;
        const Place p = far(g, m.place, direction);
        Creature *c = g.creatures + s.first;
        for (u8 left = s.count; left; left--, c++) {
            if (c->flags & (Free | Object) || !same(p, c->place)) continue;
            const u8 busy = c->action & 0x38;
            if (!busy || busy == Wobbles << 3) return c;
            left = busy;                      // the original counts on from here with this number, past the end of the list
        }
    }
    return nullptr;
}
void slime(Game &g, Creature &m, const Slime &s) {
    if (s.smaller) g.looker = g.address(&m); else if (gone(g, m)) return;
    if (!ready(m, Frozen | Guarding)) return;
    auto wobbles = [&] {
        const u8 phase = (m.action + 1) & 3;
        m.action = (m.action & 0xF8) | 8;
        if (!phase) m.action &= 0xC0;
        m.picture = phase;
        m.action |= phase;
    };
    auto walkPicture = [&](u8 before) {
        const u8 phase = before & 3;
        return s.walks == 4 ? u8(phase + 4) : s.walks == 3 ? u8(phase == 3 ? 4 : phase + 3) : phase;
    };
    switch (doing(m)) {
    case Wobbles: return wobbles();
    case Bites:
        if (nextPhase(m)) {
            m.state |= Posing;
            m.picture = s.bitten;
            if (Creature *prey = preyAhead(g, m)) hit(g, m, *prey);
            return;
        }
        m.action &= 0xC0;
        m.picture = 0;
        m.state &= ~Posing;
        if (s.walks != 3 || !roomBehind(g, m)) return;
        m.facing ^= 2;
        step(g, m, 0);
        m.action |= BacksOff << 3;
        m.wait = 0;
        m.picture = 4;
        return;
    case SpringsApart: {
        m.picture = 0;
        Creature &e = newEffect(g, m);
        e.program = e.wait = Afterimage;
        e.flags |= Object | Passive;
        e.mode |= Below;
        playSound(g, 0x17, 9);
        if (m.action & 7) {
            step(g, m, 0);
            if (m.action & 7) return;
            m.action &= 0xC0;
            m.wait = 3;
        } else if (wander(g, m) == Walk::TurnedAtCorner) { m.mode &= ~HasTurned; step(g, m, 0); }
        return;
    }
    case Joins: {
        step(g, m, 0);
        if (phaseOf(m)) return;
        m.action &= 0xC0;
        Creature *other = creatureOver(g, m);
        if (!other || other->program != m.program || doing(*other) != WaitsForOther) break;
        vanish(m);
        vanish(*other);
        for (Creature *c = g.creatures + s.larger; c < g.creatures + s.larger + s.largerCount; c++)
            if (c->flags & Free) return revive(*c, m, m.place, Resting);
        break;                                // no room for a larger one: it goes on, though it has left
    }
    case WaitsForOther:
        if (nextPhase(m)) return;
        m.action &= 0xC0;
        break;
    case BacksOff:
        if (s.walks == 3) {
            m.picture = 0;
            if (const u8 phase = phaseOf(m)) { step(g, m, 0); m.picture = walkPicture(phase); return; }
            m.facing ^= 2;
            m.action &= 0xC0;
            break;
        }
        [[fallthrough]];
    default:
        m.picture = 0;
        if (const u8 phase = phaseOf(m)) { step(g, m, 0); m.picture = walkPicture(phase); return; }
    }
    if (s.smaller && !m.life && !(m.state & (WasHit | HitHard)) && !phaseOf(m)) {
        vanish(m);
        int two = 2;
        for (Creature *c = g.creatures + s.smaller; two && c < g.creatures + s.smaller + s.smallerCount; c++)
            if (c->flags & Free) { revive(*c, m, m.target, SpringsApart); two--; }
        return;
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (randomWord(g) > 0x8000) return wobbles();
        begin(m, Bites, 2);
        m.picture = s.biting;
        return;
    }
    if (around & Behind) { turnAtRandom(g, m); return wobbles(); }
    if (around) return turnAtCorner(g, m, around);
    u8 direction;
    if (Creature *other = otherSlime(g, m, s, direction)) {
        m.facing = direction;
        begin(*other, WaitsForOther);
        begin(m, Joins);
        m.picture = other->picture = 0;
        return advance(g, m, 0);
    }
    if (randomWord(g) > 0xA000) return wobbles();
    m.mode &= ~HasTurned;
    if (wander(g, m) != Walk::Moved) return wobbles();
    m.picture = s.walks == 1 ? 1 : 4;
}

// ---- map 9: one that strikes, shoots, and goes up in flames to come down elsewhere

void flameDancer(Game &g, Creature &m) {
    enum : u8 { Lands = 1, GoesUp = 2, Shoots = 3 };
    constexpr u8 Flame = 14, Nothing = 0x3F, ItsLook = 0x3F;
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    auto flamesLeft = [&] {
        for (Creature *e = g.effects; e < g.effects + 16; e++) if (!(e->flags & Free) && e->program == Flame) return true;
        return false;
    };
    auto flame = [&](Place from, u8 direction) {
        Creature &e = shot(g, m, 0x3D, Flame, mind(m));
        e.place = e.target = from;
        e.facing = direction;
        e.action = 0;
        advance(g, e, 0);
        advance(g, e, 0);
    };
    auto goesUp = [&] { begin(m, GoesUp, 1); m.wait = 0; m.picture = 6; };
    auto walks = [&] { step(g, m, 0); m.picture = phaseOf(m) == 3 ? 2 : phaseOf(m); };
    auto flies = [&] {
        if (!(m.mode & HasTurned)) m.facing = directionToHero(g, m);
        flyAround(g, m);
    };
    switch (doing(m)) {
    case Lands: {
        const u8 phase = (m.action + 1) & 3;
        m.action &= 0xF8;
        if (!phase) { m.picture = 0; m.action &= 0xC0; m.flags &= ~(Object | Passive); return; }
        if (phase == 1) {
            if (flamesLeft()) return;
            m.kind = ItsLook;
        }
        m.action |= phase;
        m.picture = phase + 2;
        return;
    }
    case GoesUp: {
        const u8 phase = nextPhase(m);
        if (phase && phase != 3) { m.picture = 7; return; }
        if (!phase && flamesLeft()) return;
        m.kind = g.hero.kind;
        m.picture = Nothing;
        if (phase) {
            m.flags |= Object | Passive;
            for (u8 i = 0; i < 4; i++) flame(m.place, i);
            return;
        }
        begin(m, Lands);
        const u8 x = randomBelow(g, 7), y = randomBelow(g, 7);
        m.place = m.target = {u8(y * 4 + 0x38), u8(x * 4 + 0x34)};
        for (u8 i = 0; i < 4; i++) flame(ahead(g, m.place, i, 16), i ^ 2);
        return;
    }
    case Shoots: {
        const u8 phase = (m.action + 1) & 3;
        m.action &= 0xC0;
        m.picture = 0;
        if (!phase) return flies();
        begin(m, Shoots, phase);
        m.picture = foot(phase);
        return;
    }
    }
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return walks();
        if (lowRandom(g) < 0x40) goesUp();
        return;
    }
    if (m.action & 7) return walks();
    if (lowRandom(g) < 0x10) return goesUp();
    if (preyAround(g, m)) {
        m.facing = directionToHero(g, m);
        m.mode &= ~HasTurned;
        if (!shutAhead(g, m, m.facing)) {
            glide(g, m, 0);
            if (phaseOf(m)) return;
        }
    }
    const bool inLine = g.hero.place.x == m.place.x || g.hero.place.y == m.place.y;
    if (distanceToHero(g, m.place) > 12 || !inLine || !heroInLine(g, m)) return flies();
    m.facing = directionToHero(g, m);
    begin(m, Shoots, 1);
    m.picture = 1;
    Creature &e = missile(g, m, 2, 4);
    e.kind = g.boltTemplate.kind;
    e.target = m.place;
    e.setPower(mind(m));
    sendOut(g, e, 15, 4);
}

// ---- map 11: lies under its lid, which is a square of the map, and closes when it has been beaten

void lidded(Game &g, Creature &m) {
    constexpr u8 Thing = 0x5B;
    g.looker = g.address(&m);
    const u16 lid = m.caster;
    if (m.life) {
        if (!ready(m, Frozen | Guarding)) return;
        m.facing = directionToHero(g, m);
        return;
    }
    if (!(m.flags & Object)) {
        m.flags |= Passive | Object;
        m.mode |= Below;
        m.state = 0;
        m.picture = 6;
        m.wait = 60;
        if (doing(m)) m.action &= 0xC0;
        return put(g, lid, 0);
    }
    if (--m.wait == 0) {
        m.picture = 0;
        m.life = m.lifeMax;
        m.flags &= ~Object;
        put(g, lid, 0x38);
        if (word(g.hero.place) != u16(lid << 2)) return;
        calmHero(g);                          // he stood on it: down he goes
        begin(g.hero, Falling, 1);
        g.hero.wait = 0;
        g.hero.picture = FallingPicture;
        g.heroStep = 0;
        g.trap = {12, Down, 12};
        return;
    }
    if (m.wait == 1) { m.picture = 6; return put(g, lid, 0x30); }
    if (m.wait != 2) { m.picture = 7; return; }
    auto blocked = [&] {
        if (creatureOver(g, m)) return true;
        for (int i = 31; i >= 0; i--) {
            const GroundItem &t = g.groundItems[i];
            if (t.slot.item & 0x80 || !same(t.place, m.target)) continue;
            if (t.slot.item == Thing || word(g.hero.target) == lid) return true;
            break;
        }
        return heightAt(g, m.target) >= g.walkLimit;
    };
    if (blocked()) { m.wait = 30; m.picture = 7; return; }
    m.mode &= ~Below;
    m.flags &= ~Passive;
}

// ---- map 13: a winged sorcerer. The first of them makes others out of itself

void wingedSorcerer(Game &g, Creature &m) {
    enum : u8 { Spins = 1, Casts = 2, Gathers = 3, Divides = 4 };
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.mode &= ~HasTurned;
    auto hovers = [&] {
        const Walk w = hover(g, m);
        if (w == Walk::Turned) return;
        if (w == Walk::TurnedAtCorner) { glide(g, m, 0); m.mode &= ~HasTurned; }
        m.picture |= 1;
    };
    auto freeTwin = [&]() -> Creature * { for (int i = 2; i < 5; i++) if (g.creatures[i].flags & Free) return g.creatures + i; return nullptr; };
    auto casts = [&] { m.picture = 6; begin(m, Casts); };
    auto spins = [&] {                        // true: once round, and it looks at him
        m.picture = 4;
        const u8 phase = (m.action + 1) & 7;
        m.action &= 0xC0;
        if (phase) m.action = phase | 8;
        else if (directionToHero(g, m) == m.facing) { m.picture = 0; return true; }
        m.facing = (m.facing + 1) & 3;
        return false;
    };
    auto chooses = [&](auto &again) -> void {
        auto turns = [&] { if (spins()) again(again); };
        if (preyAround(g, m)) return hovers();
        if (g.dying) {
            const u8 dying = g.dying;
            g.dying = 0;
            const u8 around = preyAround(g, m);
            g.dying = dying;
            return around ? turns() : hovers();
        }
        if (g.hiddenTime) return hovers();
        if (doing(g.hero) == Falling) return turns();
        const u16 luck = randomWord(g);
        if (luck < 0x1800) {                  // out of the ground beside him, in one corner of the map
            const Place h = g.hero.target;
            if (squareAt(h) >> 8 > 10 || u8(squareAt(h)) < 0x17) return hovers();
            const u8 exits = openAround(g, g.hero);
            if (!exits) return hovers();
            const Place p = far(g, h, oneOf(g, exits) + g.hero.facing);
            casts();
            Creature &e = shot(g, m, 0x2F, 12, mind(m));
            e.facing = g.boltTemplate.facing;
            e.place = e.target = p;
            e.flags |= Passive;
            playSound(g, 12, 4);
            return;
        }
        if (luck < 0x3000) {
            // The original asks the wrong way round about the last twin: it also gathers when all three are out.
            const Creature *twin = g.creatures + 2;
            if (&m != g.creatures + 1 || (!(twin[0].flags & Free) && !(twin[1].flags & Free) && twin[2].flags & Free)) return hovers();
            begin(m, Gathers);
            m.picture = 8;
            return;
        }
        if (luck < 0x4000) return turns();
        const bool inLine = g.hero.place.x == m.place.x || g.hero.place.y == m.place.y;
        if (!inLine || !heroInLine(g, m) || lowRandom(g) < 0x40) return hovers();
        m.mode &= ~HasTurned;
        if (!facesOrTurns(m, directionToHero(g, m))) return;
        casts();
        sendOut(g, shot(g, m, 0x2B, 14, mind(m)), 11, 4);
    };
    switch (doing(m)) {
    case Spins: if (spins()) chooses(chooses); return;
    case Casts: {
        static constexpr u8 Pictures[] = {0, 7, 4, 5};
        const u8 phase = nextPhase(m);
        if (!phase) m.action &= 0xC0;
        m.picture = Pictures[phase];
        return;
    }
    case Gathers: {
        if (const u8 phase = nextPhase(m, 7)) { m.picture = (phase & 1) + (phase > 4 ? 10 : 8); return; }
        begin(m, Divides);
        m.picture = 10;
        if (&m != g.creatures + 1) return;
        Creature *twin = freeTwin();
        if (!twin) return;
        const u8 exits = openAround(g, m);
        if (!exits) return;
        playSound(g, 0x2C, 2);
        *twin = m;
        twin->place = twin->target = far(g, m.target, oneOf(g, exits) + m.facing);
        twin->life = 2;
        twin->level = 1;
        g.events[8]++;
        return;
    }
    case Divides:
        if (const u8 phase = nextPhase(m, 7)) { m.picture = (phase & 1) + (phase < 4 ? 10 : 8); return; }
        m.action &= 0xC0;
        m.picture = 0;
        return;
    }
    m.picture = 0;
    if (m.action & 7) { glide(g, m, 0); m.picture = m.action & 1; return; }
    chooses(chooses);
}

// ---- map 25: a sorcerer who at last changes places with the hero

void sorcerer(Game &g, Creature &m) {
    enum : u8 { Bolt = 1, Pillars = 2, Ring = 3, Changes = 4, Gone = 5 };
    u8 &pause = g.events[10], &other = g.events[11];
    constexpr u8 Strong = 0x70;               // traits
    m.flags &= ~Object;
    m.traits &= ~Strong;
    m.state &= ~Shielded;
    if (gone(g, m) || !ready(m, Frozen)) return;
    auto raisesArms = [&] { m.picture = 4; for (int i = 27; i < 30; i++) g.creatures[i].picture = 0x2C; };
    auto shimmers = [&] {
        m.flags |= Object;
        m.traits |= Strong;
        m.state |= Shielded;
        m.picture = m.picture + 1 == 9 ? 7 : m.picture + 1;
    };
    auto becomes = [&](Creature &c, const Creature &who, u16 life) {
        c.life = c.lifeMax = c.drop = life;
        c.place = c.target = who.place;
        c.kind = 0x23;
        c.picture = c.action = 0;
        c.facing = who.facing;
        c.wait = 5;
        c.caster = g.address(&who);
        c.flags &= ~Free;
    };
    switch (const u8 what = doing(m)) {
    case Bolt: case Pillars: case Ring: {
        const u8 phase = nextPhase(m);
        if (!phase) { m.picture = 0; m.action &= 0xC0; return; }
        m.picture = phase + 3;
        if (phase != 3) return;
        m.wait = 3;
        if (what == Bolt) return sendOut(g, shot(g, m, 0x44, 25, mind(m) >> 1), 11, 4);
        if (what == Pillars) {                // two beside the hero, in the middle of the hall
            const Place h = g.hero.target;
            const u16 at = squareAt(h);       // between two squares he is not found
            if (at >> 8 < 13 || at >> 8 > 18 || u8(at) < 4 || u8(at) > 9) return;
            for (int i = 0; i < 2; i++) {     // meant for beside him, but counted from the last square that was looked at
                Place looked = h;
                const u8 exits = openAround(g, g.hero, &looked);
                if (!exits) continue;
                Creature &e = shot(g, m, 0x3B, 26, mind(m));
                e.facing = g.boltTemplate.facing;
                e.wait = 6;
                e.place = e.target = far(g, looked, oneOf(g, exits) + g.hero.facing);
                playSound(g, 12, 4);
            }
            return;
        }
        for (int i = 0; i < 3; i++) {
            Creature &e = shot(g, m, 0x37, 27, mind(m) >> 1);
            e.facing = (m.facing - 1 + i) & 3;
            e.wait = 15;
            e.place = e.target = far(g, m.place, e.facing);
        }
        playSound(g, 0x2B, 4);
        return;
    }
    case Changes: {
        const bool over = ((m.action + 1) & 7) == 0;
        const u8 phase = (m.action + 1) & 3;
        m.action &= 0xF8;
        if (over) { begin(m, Gone); return shimmers(); }
        m.action |= phase;
        m.picture = (phase & 1) + 7;
        if (g.hero.action & 0x3F || int8_t(g.hero.target.y) >= 0x28) return;
        m.action |= 7;
        Creature &e = newEffect(g, m);
        e.picture = 9;
        e.program = 28;
        e.wait = 3;
        e.place = e.target = m.place;
        becomes(g.creatures[25], m, m.life < 20 ? m.life : 20);
        becomes(g.creatures[26], g.hero, g.hero.life);
        g.hero.wait = 5;
        return;
    }
    case Gone: return shimmers();
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 1; return; }
    auto casts = [&](u8 what) { begin(m, what, 1); raisesArms(); };
    auto walks = [&] {
        if (wander(g, m) == Walk::Moved) { m.mode &= ~HasTurned; m.picture = 1; }
        else if (lowRandom(g) <= 0x80) m.wait = 3;
    };
    if (m.life <= m.lifeMax >> 1) {
        if (pause) { pause--; return walks(); }
        const u8 which = other;
        other ^= 1;
        if (which) { pause = 28; return casts(Ring); }
        begin(m, Changes);
        raisesArms();
        playSound(g, 0x3C, 9);
        return;
    }
    if (preyAround(g, m)) return walks();
    if (g.hero.place.x != m.place.x && g.hero.place.y != m.place.y) return lowRandom(g) < 0x20 ? casts(Pillars) : walks();
    if (!heroInLine(g, m)) return walks();
    if (facesOrTurns(m, directionToHero(g, m))) casts(Bolt);
}

// ---- map 56: three giants in one row, each with three parts before it and a chain of five behind it

void giant(Game &g, Creature &m, u8 first, u8 last) {         // between which columns it stays
    enum : u8 { Sways = 1, Aims = 2, Beams = 3, Breathes = 4, Whirls = 5, Conjures = 6 };
    if (gone(g, m)) return;
    const u8 *looks = g.memory + 0x212A;      // pictures of the body, of its first part and of the other two, 16 each
    auto look = [&](u8 which) { m.magic = (m.magic & 0xFF00) | which; };
    auto rests = [&] { m.action &= 0xC0; look(0); };
    auto reaches = [&](u8 kind, u8 picture, u8 program, u8 wait, u16 power, u8 sound) {
        m.target = m.place;
        for (int i = 0; i < 6; i++) {
            Place p;
            if (cliffAhead(g, m, m.facing) || !squareAhead(g, m, m.facing, p)) break;
            m.place = p;
            Creature &e = shot(g, m, kind, program, power);
            e.picture = picture;
            e.place = ahead(g, p, m.facing & 3, 2);
            e.wait = wait;
            e.action = 0;
        }
        m.place = m.target;
        playSound(g, sound, 5);
    };
    auto sidles = [&] {
        u8 exits = 0;
        for (int i = 0; i < 4; i++) exits = exits << 1 | shutAhead(g, m, m.facing - 2 + i);
        const u8 column = m.place.x >> 2;
        if (column <= last) exits |= Right;
        if (column >= first) exits |= Left;
        exits ^= 15;
        if (!exits) return;
        auto go = [&](u8 turn) { m.mode &= ~HasTurned; advance(g, m, turn); };
        if (exits == Behind) return go(2);
        if (exits == Ahead) return go(0);
        if (const u8 along = exits & (Ahead | Behind); along && !(exits == Right || exits == Left)) {
            if (along != (Ahead | Behind)) return go(along == Behind ? 2 : 0);
            const u8 luck = lowRandom(g);
            if (luck < 0x80) return go(luck < 0x40 ? 2 : 0);
        }
        const u8 sides = exits & (Left | Right);
        if (sides) go(sides == Right ? 1 : sides == Left ? 3 : randomWord(g) < 0x8000 ? 1 : 3);
    };
    auto chooses = [&] {
        u8 direction;
        if (seesHeroNear(g, m, 0x14, direction, false) && m.facing == direction) {
            const u8 luck = lowRandom(g);
            if (luck < 0x30) { begin(m, Aims); look(11); m.wait = 1; return; }
            if (luck < 0x60) { begin(m, Breathes); look(5); m.wait = 1; return; }
            if (luck < 0xC0) { m.action |= Conjures << 3 | 2; look(4); return; }
        }
        if (lowRandom(g) >= 0x40) return sidles();
        m.action |= Sways << 3 | 1;
        look(1);
    };
    auto acts = [&] {
        switch (doing(m)) {
        case Sways: { const u8 phase = nextPhase(m); if (!phase) return rests(); look(phase & 1); return; }
        case Aims: begin(m, Beams, 4); look(12); m.wait = 0; return reaches(0x2F, 1, 14, 4, mind(m) + (mind(m) >> 3), 11);
        case Beams:
            if (nextPhase(m, 7)) { m.magic ^= 1; return; }
            rests();
            m.wait = m.pace + 2;
            return;
        case Breathes: begin(m, Beams); look(6); m.wait = 0; return reaches(0x2D, 0, 15, 8, mind(m), 12);
        case Whirls: {
            const u8 phase = nextPhase(m);
            if (!phase) { rests(); m.wait = 0; return; }
            look((phase & 1) + 2);
            if (!(phase & 1)) return;
            u8 back = m.facing ^ 2;
            for (int i = 0; i < 4; i++) {
                if (Creature *prey = preyAhead(g, m)) {
                    prey->state &= ~Guarding;
                    hit(g, m, *prey);
                    if (prey == &g.hero && prey->life) {
                        if (m.facing == back) { calmHero(g); placeHero(g, 0, place(0x4064)); g.out->flash(1); }
                        else {                // knocked out of a step: the original keeps his square where it kept its back
                            const u8 row = g.hero.target.y;
                            const bool walks = g.hero.action & 7 && doing(g.hero) != 3;
                            knockHero(g, m.facing);
                            if (walks) back = row;
                        }
                    }
                }
                m.facing = (m.facing + 1) & 3;
            }
            return;
        }
        case Conjures: {
            if (nextPhase(m)) { look(9); m.wait = 0; return; }
            rests();
            m.wait = 6;
            Creature &e = shot(g, m, 0x31, 16, mind(m) + (mind(m) >> 2));
            e.picture = 1;
            e.place = e.target = far(g, m.place, m.facing);
            e.action = 0;
            e.flags &= ~Passive;
            playSound(g, 0x17, 5);
            return;
        }
        }
        if (m.action & 7) return step(g, m, 0);
        if (!preyAround(g, m)) return chooses();
        look(2);
        begin(m, Whirls);
        m.wait = 0;
    };
    if (ready(m, Frozen | Guarding)) acts();
    // the chain, back to where it is fastened
    const Place base = place(m.caster);
    const int8_t across = m.place.x - base.x, down = m.place.y - base.y;
    for (int i = 1; i <= 5; i++) {
        Creature &c = (&m)[-i];
        c.place = place(word(m.place) - word({u8(down * i / 6), u8(across * i / 6)}));      // as one number: a borrow goes over to x
        auto nearest = [](u8 v) { return u8((v & 0xFC) + (v & 2 ? 4 : 0)); };
        c.target = {nearest(c.place.y), nearest(c.place.x)};
        c.flags = same(c.target, m.place) ? c.flags | Passive : c.flags & ~Passive;
    }
    if (m.flags & Free) return;
    const u8 which = u8(m.magic);
    m.picture = looks[which];
    auto part = [&](int i, u8 direction, u8 picture) {
        Creature &c = (&m)[i];
        c.place = ahead(g, m.place, direction & 3, 3);
        c.state = m.state;
        c.picture = picture;
    };
    part(1, m.facing, looks[which + 16]);
    part(2, m.facing + 1, looks[which + 32]);
    part(3, (m.facing + 1) ^ 2, looks[which + 32]);
}
void giants(Game &g, Creature &m, int which) {
    u8 &first = g.memory[0x2128], &last = g.memory[0x2129];
    const Creature &left = g.creatures[6], &middle = g.creatures[15], &right = g.creatures[24];
    auto column = [](const Creature &c) { return u8(c.target.x >> 2); };
    auto here = [](const Creature &c) { return !(c.flags & Free); };
    last = 12;
    first = 18;
    if (which == 0) { if (here(middle)) first = column(middle) - 1; else if (here(right)) first = column(right) - 1; }
    if (which == 1) { if (here(left)) last = column(left) + 1; if (here(right)) first = column(right) - 1; }
    if (which == 2) { if (here(middle)) last = column(middle) + 1; else if (here(left)) last = column(left) + 1; }
    giant(g, m, first, last);
}

// ---- map 15: one that hides in the ground, comes up beside the hero and seizes him. It has six parts around it

void lurker(Game &g, Creature &m) {
    enum : u8 { Hides = 2, ComesUp = 3, GoesDown = 4, Holds = 5 };
    constexpr int Hand = 14, Mounds = 6;      // creatures: what holds him; from here on (counted from itself) four mounds
    u8 &time = g.events[4], &grip = g.events[5];
    if (gone(g, m)) return;
    auto letsGo = [&] { m.action = m.picture = 0; m.state &= ~Posing; };
    auto holds = [&] {
        Creature *prey = g.creatures[Hand].flags & Free ? nullptr : preyAhead(g, m);
        if (!prey) return letsGo();
        m.state &= ~Posing;
        grip = (grip + 1) & 3;
        if (grip) return;
        m.state |= Posing;
        hit(g, m, *prey);
    };
    auto oneFurther = [&](auto look) {        // as if it stood on the square before it
        if (wallAhead(g, m, m.facing)) return;
        const Place here = m.place;
        m.place = far(g, here, m.facing);
        look();
        m.place = here;
    };
    auto acts = [&] {
        switch (doing(m)) {
        case Striking: {
            const u8 phase = nextPhase(m);
            if (!phase) { m.action &= 0xC0; m.picture = 0; m.state &= ~Posing; return; }
            m.state |= Posing;
            if (phase != 1) return;
            m.picture = 1;
            Creature *prey = preyAhead(g, m);
            if (prey == &g.hero && !g.struggles) {
                calmHero(g);
                g.hero.place = g.hero.target;
                Creature &hand = g.creatures[Hand];
                g.snare = g.address(&hand);
                g.struggles = 6;
                hand.flags &= ~Free;
                hand.picture = 0;
                grip = 3;
                m.action = Holds << 3;
                return holds();
            }
            if (!prey) oneFurther([&] { prey = preyAhead(g, m); });
            if (prey) hit(g, m, *prey);
            return;
        }
        case Hides: {
            const Place h = g.hero.target;
            if (u8((squareAt(h) >> 8) - 0x15) > 3 || u8(squareAt(h) - 0x13) > 3) return;
            const u8 start = randomBelow(g, 4);
            for (u8 i = 0; i < 4; i++) {
                Creature &c = (&m)[Mounds + i];
                c.place = c.target = far(g, h, start + i);
                c.picture = 0;
                c.program = 13;
                c.flags &= ~Free;
            }
            m.action = ComesUp << 3;
            return;
        }
        case ComesUp:
            switch ((m.action + 1) & 3) {
            case 1: {
                Creature *mounds = &m + Mounds, *nearest = nullptr;
                if (!(mounds->flags & Free)) return;
                u8 least = 0xFF;
                for (Creature *c = mounds; c < mounds + 4; c++)
                    if (const u8 distance = distanceToHero(g, c->place); distance <= least) { least = distance; nearest = c; }
                m.place = m.target = nearest->place;
                nearest->flags &= ~Free;
                m.facing = directionToHero(g, m);
                m.action++;
                playSound(g, 0x3C, 5);
                return;
            }
            case 2: m.flags &= ~Passive; m.picture = 2; (&m)[-1].picture = 0; m.action++; return;
            case 3: m.picture = 3; m.action++; return;
            }
            m.picture = m.action = time = 0;
            m.flags &= ~Object;
            return;
        case GoesDown:
            switch ((m.action + 1) & 3) {
            case 1: m.picture = 3; m.action++; m.flags |= Object; return;
            case 2: m.picture = 2; m.action++; return;
            }
            m.flags |= Passive;
            m.picture = 0x2F;
            m.action = Hides << 3;
            m.wait = randomBelow(g, 15) + 15;
            return;
        case Holds: return holds();
        }
        if (++time & 7) { if (time >= 0x20) m.action = GoesDown << 3; return; }
        if (const u8 around = preyAround(g, m)) { if (around & Ahead) { begin(m, Striking); m.place = m.target; } return; }
        m.target = m.place;
        oneFurther([&] { if (preyAround(g, m) & Ahead) begin(m, Striking); });
    };
    if (ready(m, Frozen | Guarding)) acts();
    Creature &root = (&m)[-1];
    if (m.flags & Passive) {
        root.flags |= Free;
        for (int i = 1; i < 6; i++) (&m)[i].flags |= Free;
        return;
    }
    root.flags &= ~Free;
    root.place = m.place;
    root.state = m.state;
    root.facing = m.facing;
    root.picture ^= 1;
    static constexpr struct { u8 part, turn; } Round[] = {{1, 1}, {3, 0}, {4, 3}, {5, 3}, {2, 2}};        // each beside the last one
    Place p = m.place;
    for (auto &r : Round) {
        Creature &c = (&m)[r.part];
        p = far(g, p, m.facing + r.turn);
        c.place = c.target = p;
        c.state = m.state;
        c.picture = m.picture;
        c.facing = m.facing;
        c.flags &= ~Free;
    }
}

// ---- map 18: a guardian with a crown of its own (the seventh creature). It calls sleepers; angry, it leaps on the hero

void crowned(Game &g, Creature &m) {
    enum : u8 { Calls = 2, Leaps = 3 };
    if (gone(g, m) || !ready(m, Frozen)) return;
    Creature &crown = g.creatures[7], &body = g.creatures[1];
    const bool angry = g.events[3];
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto blow = [&](Creature &prey, u16 power) {              // past his shield, which stays up
        const u8 guard = prey.state & (Guarding | HitHard);
        prey.state &= ~Guarding;
        blowSound(g, strike(g, m, prey, power));
        prey.state |= guard;
    };
    auto calls = [&] {
        if (angry) return;
        const u8 phase = (m.action + 1) & 7;
        m.action &= 0xC0;
        crown.picture = phase & 3;
        body.picture = phase & 1;
        if (!phase) return playSound(g, 0x16, 4);
        m.action |= Calls << 3 | phase;
        if (phase & 1) return;
        playSound(g, 0x16, 4);
        if (phase != 4) return;
        for (Creature *c = g.creatures + 9; c < g.creatures + 16; c++) {
            if (!(c->flags & Free)) continue;
            do {
                const u8 y = randomBelow(g, 5), x = randomBelow(g, 5);
                c->place = c->target = {u8((y + 4) * 4), u8((x + 0x15) * 4)};
            } while (creatureOver(g, *c));
            c->facing = directionToHero(g, *c);
            c->flags = (c->flags & ~(Free | Passive)) | Object;
            c->mode |= Below;
            c->action = 2 << 3;
            c->state = 0;
            c->picture = 2;
            c->program = 13;
            c->life = c->lifeMax;
        }
    };
    auto roomToLeap = [&] {                   // over one square on to the next
        m.target = m.place;
        if (cliffAhead(g, m, m.facing)) return false;
        const Place over = far(g, m.place, m.facing), here = m.place;
        m.place = over;
        const bool shut = wallAhead(g, m, m.facing) || heightAt(g, far(g, over, m.facing)) == 1;
        m.place = here;
        if (shut) return false;
        m.action = (m.facing & 3) << 6;
        m.target = far(g, over, m.facing);
        return true;
    };
    auto strolls = [&] {
        if (angry) {
            m.mode &= ~HasTurned;
            const Walk w = wander(g, m);
            if (w == Walk::Turned) return;
            if (w == Walk::TurnedAtCorner) step(g, m, 0);
            crown.picture |= 1;
            return;
        }
        const u8 exits = openAround(g, m);
        auto goes = [&](u8 turn) { step(g, m, turn); crown.picture |= 1; };
        if (!exits) return turnAtRandom(g, m);
        if (distanceToHero(g, m.place) > 8) { // round him, never straight to him
            const u8 direction = directionToHero(g, m);
            if (!((direction ^ m.facing) & 0xFD)) return turnAtRandom(g, m);
            const u8 beside = (direction + 1) & 3;
            if (exits & Left && m.facing == beside) return goes(0xFF);
            if (exits & Right && m.facing == (beside ^ 2)) return goes(1);
        }
        const u8 sides = exits & (Left | Right);
        if (!sides) return turnAtRandom(g, m);
        if (sides != (Left | Right)) return goes(sides == Right ? 1 : 0xFF);
        const u8 luck = lowRandom(g);
        if (luck < 0x20) return turnAtRandom(g, m);
        goes(luck > 0x90 ? 1 : 0xFF);
    };
    auto leaps = [&] {
        if (!angry || !roomToLeap()) return strolls();
        for (int i = 0; i < 3; i++) advance(g, m, 0);
        begin(m, Leaps, 1);
        crown.picture = 5;
    };
    switch (what) {
    case Striking: {
        const u8 phase = (m.action + 1) & 3;
        if (phase == 3) {
            m.action &= 0xC0;
            m.picture = crown.picture = 0;
            body.picture = 0;
            m.wait = m.pace + 2;
            m.state &= ~Posing;
            return;
        }
        m.action = (m.action & 0xF8) | phase;
        body.picture = phase;
        if (phase != 2) return;
        m.state |= Posing;
        m.wait = 1;
        m.picture = 1;
        crown.picture = 4;
        Creature *prey = preyAhead(g, m);
        if (!prey) return;
        blow(*prey, angry ? m.power() + (m.power() >> 2) : m.power());
        if (prey == &g.hero) knockHero(g, m.facing);
        return;
    }
    case Calls: return calls();
    case Leaps: {
        crown.picture = 0;
        const u8 phase = m.action & 7;
        if (phase != 5) {
            m.action = (m.action & 0xF8) | 1;
            if (phase >= 1 && phase <= 4) advance(g, m, 0);
            if (phase == 1) advance(g, m, 0);
            m.action = (m.action & 0xF8) | ((phase + 1) & 7);
            crown.picture = 5;
            m.facing = (m.facing + 1) & 3;
            return;
        }
        m.wait = 1;
        m.action &= 0xC0;
        playSound(g, 14, 5);
        g.quakeTime = 2;
        m.target = m.place;
        if (Creature *prey = preyAt(g, m.place)) { blow(*prey, m.power()); knockHero(g, m.facing); }
        return;
    }
    }
    crown.picture = 0;
    if (m.action & 7) { step(g, m, 0); crown.picture = phaseOf(m); return; }
    if (angry) {
        const Place p = ahead(g, m.place, m.facing & 3, 8);
        if (same(p, g.hero.place) || same(p, g.hero.target)) return leaps();
    }
    const u8 around = preyAround(g, m);
    if (around & Ahead) { if (lowRandom(g) >= 0x80) begin(m, Striking); return; }
    if (turnToPrey(g, m, around)) return;
    const u8 luck = lowRandom(g);
    if (luck < 0x60) return;
    luck < 0x70 ? calls() : luck < 0xB0 ? leaps() : strolls();
}

// ---- map 21: a swordsman. Beaten, he kneels until the hero comes near, and fights once more

void swordsman(Game &g, Creature &m) {
    enum : u8 { Gloats = 2, Drinks = 3, Leaps = 4, Lands = 5 };
    constexpr u8 Statue = 0x2F, Prize = 0x58;
    u8 &stage = g.events[5];
    g.looker = g.address(&m);
    auto strikes = [&] {
        const u8 phase = nextPhase(m);
        if (!phase) {
            m.action &= 0xC0;
            m.picture = 0;
            m.wait = m.pace + 2;
            m.state &= ~Posing;
            return;
        }
        m.wait = 1;
        m.picture = 5;
        m.state |= Posing;
        Creature *sword = g.creatures + 1;
        while (sword < g.creatures + 30 && !(sword->flags & Free)) sword++;
        if (sword == g.creatures + 30) sword = g.creatures + 1;
        *sword = m;
        sword->picture = 6;
        sword->program = Afterimage;
        sword->wait = 2;
        sword->mode |= Below;
        sword->place = sword->target = far(g, m.place, m.facing);
        Creature *prey = preyAhead(g, m);
        if (!prey) {
            Place p;
            if (!squareAhead(g, m, m.facing, p) || heightAt(g, p) != Statue) return;
            playSound(g, 4, 5);
            g.events[2] = p.y;
            g.events[3] = p.x;
            return;
        }
        if (stage == 3) prey->state &= ~Guarding;
        hit(g, m, *prey);
        if (prey != &g.hero) return;
        if (stage == 3) knockHero(g, m.facing);
        if (m.lifeMax >> 2 < m.life) return;
        Slot *prize = carried(g, Prize);
        if (!prize) return;
        wearItem(g, *prize);
        begin(m, Drinks);
        m.state &= ~Posing;
    };
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        if (stage == 3) { if (gone(g, m)) return; }
        else if (stage == 2) {
            if (!(--m.wait & 0x80)) return;
            m.wait = 10;
            const u8 before = m.facing, direction = directionToHero(g, m);
            m.facing = direction;
            Creature *prey = preyAhead(g, m);
            m.facing = before;
            if (prey != &g.hero) return;
            m.facing = direction;
            begin(m, Striking, 2);
            m.life = m.lifeMax;
            m.flags &= ~Object;
            stage = 3;
            return strikes();
        } else {
            stage = 2;
            m.picture = 14;
            m.place = m.target;
            m.action &= 0xC0;
            m.state &= ~Posing;
            m.flags |= Object;
            m.wait = 50;
        }
    }
    if (m.picture == 3) { playSound(g, 5, 8); m.picture = 2; }
    if (!ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto strongBlow = [&](Creature &prey) {
        prey.state &= ~Guarding;
        blowSound(g, strike(g, m, prey, m.power() + (m.power() >> 2)));
    };
    auto blockedAhead = [&] {
        if (wallAhead(g, m, m.facing)) return true;
        const u8 height = heightAt(g, far(g, m.place, m.facing));
        return height == 1 || height == 7 || height == 8;
    };
    // Two squares on in one leap. `over`: only over the prey.
    auto leapsAhead = [&](bool over) {
        m.target = m.place;
        if ((over && creatureAhead(g, m, m.facing)) || blockedAhead()) return false;
        const Place here = m.place, next = far(g, here, m.facing);
        m.place = next;
        const bool stops = (over && !preyAhead(g, m)) || blockedAhead();
        m.place = here;
        if (stops) return false;
        m.target = next;
        advance(g, m, 0);
        advance(g, m, 0);
        begin(m, Leaps, 1);
        m.wait = 0;
        return true;
    };
    auto readies = [&] { begin(m, Striking, 2); m.picture = 4; m.wait = 1; };
    auto guards = [&] { m.picture = 2; m.state |= Guarding; };
    auto gloats = [&](auto &chooses) -> void {
        const u8 phase = (m.action + 1) & 7;
        m.action &= 0xC0;
        if (!phase) { m.picture = 0; return chooses(chooses); }
        m.action |= Gloats << 3 | phase;
        m.picture = (phase & 1) + 12;
        m.wait = 0;
    };
    auto chooses = [&](auto &again) -> void {
        auto goesOn = [&] {
            m.mode &= ~HasTurned;
            const u8 direction = directionToHero(g, m);
            if (!creatureAhead(g, m, direction)) {
                if (!shutAhead(g, m, direction)) {
                    const bool turned = m.facing != direction;
                    m.facing = direction;
                    if (turned) return;
                    step(g, m, 0);
                    m.picture = 1;
                    return;
                }
                if (const Place p = far(g, m.place, direction); !offMap(p) && !effectAt(g, m, p) && heightAt(g, p) == Statue) { m.facing = direction; return readies(); }
            }
            if (wander(g, m) == Walk::Moved) m.picture = 1;
        };
        const u8 around = preyAround(g, m);
        if (around & Ahead) {
            const u16 luck = randomWord(g);
            if (luck > 0x5000) return guards();
            if (luck <= 0x4000) return readies();
            if (!leapsAhead(false)) return guards();
            m.picture = 7;
            m.flags |= Passive;
            return;
        }
        if (turnToPrey(g, m, around)) return;
        if (g.dying) {
            const u8 dying = g.dying;
            g.dying = 0;
            const u8 near = preyAround(g, m);
            g.dying = dying;
            if (!near) return goesOn();
            m.facing = directionToHero(g, m);
            return gloats(again);
        }
        if (leapsAhead(true)) { m.picture = 15; return; }
        goesOn();
    };
    switch (what) {
    case Striking: return strikes();
    case Drinks:
        playSound(g, 0x28, 10);
        m.life = u16(m.life + 5) < m.lifeMax ? m.life + 5 : m.lifeMax;
        m.action &= 0xC0;
        return gloats(chooses);
    case Gloats: return gloats(chooses);
    case Leaps: {
        const u8 before = m.action;
        if (phaseOf(m)) {
            advance(g, m, 0);
            m.action = before;
            advance(g, m, 0);
            if ((before & 3) == 3) if (Creature *prey = preyAt(g, m.place)) {
                strongBlow(*prey);
                if (prey == &g.hero && prey->life) { throwHero(g); prey->wait = 9; m.wait = 3; }
            }
            m.picture = 15;
            return;
        }
        m.action &= 0xC0;
        m.flags &= ~Passive;
        m.picture = 0;
        Creature *prey = preyAt(g, far(g, m.place, m.facing ^ 2));
        if (!prey) return chooses(chooses);
        begin(m, Lands);
        m.picture = 10;
        m.wait = 1;
        strongBlow(*prey);
        return;
    }
    case Lands: m.picture = 11; m.action &= 0xC0; return;
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); if (!(before & 1)) m.picture++; return; }
    chooses(chooses);
}

// ---- map 34: a sorceress with a double; with half her life left she becomes something else

void sorceress(Game &g, Creature &m) {
    enum : u8 { Casts = 1, Flees = 2, Fades = 3, Changes = 4, Returns = 5 };
    u8 &pause = g.events[6];
    if (pause) pause--;
    if (gone(g, m)) return;
    auto glow = [&](const Creature &c, u8 wait) {
        Creature &e = missile(g, c, c.picture, Afterimage);
        e.kind = 0x2C;
        e.wait = wait;
        e.place = e.target = far(g, c.place, g.hero.facing);
    };
    if (m.picture == 15 && m.state & Guarding) {              // the blow has met only her image
        m.action &= 0xC0;
        m.state &= ~Guarding;
        Creature &copy = newEffect(g, m);
        m.action |= Flees << 3;
        m.mode &= ~HasTurned;
        const u16 chance = g.random;
        const Walk w = wander(g, m);
        if (w == Walk::TurnedAtCorner) { m.mode &= ~HasTurned; step(g, m, 0); }
        // Where she is shut in on all sides the original loses the copy and does the rest to the hero.
        Creature &image = w == Walk::Turned && g.random == chance ? g.hero : copy;
        m.facing = image.facing;
        m.wait = 0;
        image.action |= Fades << 3;
        image.wait = 3;
        image.flags |= Object;
        image.traits |= 0xF0;
        return glow(image, 4);
    }
    if (!ready(m, Frozen | Guarding)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    switch (what) {
    case Casts: {
        const u8 phase = nextPhase(m);
        m.picture = phase ? phase + 4 : 0;
        if (!phase) m.action &= 0xC0;
        return;
    }
    case Flees:
        m.picture = 0;
        if (m.action & 7) { step(g, m, 0); m.picture = 15; }
        else m.action &= 0xC0;
        return;
    case Fades:
        if (++m.picture > 0x13) return vanish(m);
        if (m.picture > 0x11) return;
        if (m.picture <= 0x10) { m.picture = 0x10; playSound(g, 0x3C, 8); }
        return glow(m, 1);
    case Changes: {
        const u8 phase = nextPhase(m, 7);
        if (phase >= 4) { m.picture = phase + 4; return; }
        if (phase) { m.facing = (m.facing + 1) & 3; m.picture = 0; return; }
        m.picture = 12;
        m.program = 14;
        m.action &= 0xC0;
        m.magic = 20;
        m.traits |= 0x70;
        return;
    }
    case Returns: {
        const u8 phase = nextPhase(m, 7);
        m.picture = 0;
        if (!phase) m.action &= 0xC0;
        else if (phase <= 3) m.picture = 11 - phase;
        else m.facing = (m.facing - 1) & 3;
        return;
    }
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture = (before + 1) & 3; return; }
    if (m.life <= m.lifeMax >> 1) {
        if (!m.magic) return begin(m, Changes);
        m.magic--;
    }
    auto walks = [&] { stroll(g, m, true); };
    auto casts = [&] { begin(m, Casts, 1); m.wait = 1; m.picture = 4; };
    auto sixStones = [&] {                    // in a wedge before her
        if (pause) return walks();
        pause = 34;
        if (m.facing != directionToHero(g, m)) return walks();
        Creature *c = g.creatures + 24;
        auto stone = [&](u8 direction, u8 quarters) {
            c->action = c->picture = 0;
            c->kind = 0x44;
            c->program = 13;
            c->facing = m.facing;
            c->place = c->target = ahead(g, m.place, direction, quarters);
            c->setPower(mind(m));
            c->flags &= ~Free;
            c->mode |= Below;
            c++;
        };
        const u8 left = ((m.facing - 1) & 3) + 4, right = (m.facing & 3) + 4;
        stone(left, 4); stone(left, 8);
        stone(m.facing & 3, 8);
        stone(right, 4); stone(right, 8);
        casts();
    };
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        if (lowRandom(g) < 0x40) return walks();
        m.state |= Guarding;
        m.picture = 14;
        return;
    }
    if (around & Behind) return walks();
    if (around) return turnAtCorner(g, m, around);
    if (g.dying) return walks();
    if (g.hero.place.x != m.place.x && g.hero.place.y != m.place.y) return lowRandom(g) < 0x40 ? sixStones() : walks();
    if (!heroInLine(g, m)) return walks();
    const u16 luck = randomWord(g);
    const u8 direction = directionToHero(g, m);
    if (m.facing != direction) {
        if (luck >> 8 < 0x40) return walks();
        facesOrTurns(m, direction);
        return;
    }
    if (!pause && lowRandom(g) <= 0x60) return sixStones();
    sendOut(g, shot(g, m, 0x3E, 12, mind(m) >> 2), 11, 4);
    casts();
}

// ---- map 36: slides about in eight directions, and seizes the hero and carries him off his feet

void slider(Game &g, Creature &m) {
    enum : u8 { Seizes = 2 };
    constexpr u8 Seized = 0x40;               // condition
    const u8 *round = g.memory + 0x216B, *directions = g.memory + 0x2173, *pictures = g.memory + 0x2152;
    if (gone(g, m) || !ready(m, Frozen)) return;
    const u8 what = doing(m);
    if (what) m.wait = 0;
    auto slides = [&] {
        const Place d = g.steps[m.facing & 7];
        if (const u8 phase = phaseOf(m)) m.action = (m.action & 0xFC) | ((phase + 1) & 3);
        else {
            const Place p = ahead(g, m.place, m.facing & 7, 4);
            if (g.walkLimit < g.ground[cellOf(p)]) return;    // the original compares the wrong number: only the lowest squares let it by
            m.target = p;
            m.action = (m.action & 0xFC) | 1;
        }
        m.place = m.place + d;
    };
    auto turnsOn = [&] { m.facing = directions[u8(round[m.facing] + 1)]; };
    auto roams = [&] {
        if (!(m.mode & HasTurned)) {
            m.facing &= 3;
            const u8 exits = openAround(g, m), forward = exits & (Left | Ahead | Right);
            if (!exits) { m.facing = directionToHero(g, m); return; }
            if (!forward) return turnAtRandom(g, m);
            m.mode |= HasTurned;
            const u8 sides = forward & (Left | Right);
            if (forward != Ahead && (sides == forward || randomWord(g) >= 0x7FFD)) {
                const int8_t turn = sides == Right ? 1 : sides == Left ? -1 : lowRandom(g) > 0x7F ? 1 : -1;
                if (forward & Ahead) m.facing = directions[round[m.facing] + turn];           // aslant
                else turnBy(g, m, turn);
            }
        }
        m.mode &= ~HasTurned;
        slides();
    };
    auto rests = [&] { m.action &= 0xC0; m.picture = 0; roams(); };
    auto carries = [&] {
        turnsOn();
        slides();
        if (!phaseOf(m)) return rests();
        m.condition |= Seized;
    };
    if (what == Striking) {
        const u8 phase = (m.action + 1) & 7;
        m.action &= 0xF8;
        if (!phase) return rests();
        m.action |= phase;
        m.picture = pictures[phase];
        if (m.picture != 4) return;
        Creature &e = shot(g, m, m.kind, 13, m.power() >> 1);
        e.facing = g.boltTemplate.facing;
        e.picture = 12;
        e.place = e.target = far(g, m.place, m.facing);
        return;
    }
    if (what == Seizes) {
        if (phaseOf(m)) { m.picture = 0; return slides(); }
        if (m.condition & Seized) {
            m.facing = directionToHero(g, m);
            Creature *prey = preyAhead(g, m);
            if (!prey) return rests();
            if (++m.picture == 4) return;
            m.condition &= ~Seized;
            m.state |= Posing;
            m.picture = 4;
            m.wait = 1;
            prey->state &= ~Guarding;
            hit(g, m, *prey);
            return;
        }
        if (--m.picture) return;
        m.state &= ~Posing;
        return carries();
    }
    m.picture = 0;
    if (phaseOf(m)) return slides();
    m.facing &= 3;
    m.pace = randomWord(g) & 1;
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) {
        if (turnToPrey(g, m, around)) return;
        m.flags |= Passive;
        return roams();
    }
    m.action &= 0xC0;
    m.flags &= ~Passive;
    if (lowRandom(g) <= 0x80 || preyAhead(g, m) != &g.hero) { m.action |= Striking << 3; return; }
    g.hero.wait = 4;
    g.hero.place = g.hero.target;
    calmHero(g);
    m.magic = 0;
    m.action |= Seizes << 3;
    m.picture = m.wait = 0;
    carries();
}
}

bool mapGuardian(Game &g, Creature &m, int name) {
    switch (name) {
    case 611: largeSlime(g, m); break;
    case 612: slime(g, m, {.first = 4, .count = 2, .larger = 2, .largerCount = 1, .smaller = 6, .smallerCount = 4, .biting = 8, .bitten = 9, .walks = 4}); break;
    case 613: slime(g, m, {.first = 6, .count = 4, .larger = 4, .largerCount = 2, .smaller = 10, .smallerCount = 8, .biting = 0, .bitten = 6, .walks = 3}); break;
    case 614: slime(g, m, {.first = 10, .count = 8, .larger = 6, .largerCount = 4, .smaller = 0, .smallerCount = 0, .biting = 0, .bitten = 4, .walks = 1}); break;
    case 913: flameDancer(g, m); break;
    case 1112: lidded(g, m); break;
    case 1311: wingedSorcerer(g, m); break;
    case 1512: lurker(g, m); break;
    case 1812: crowned(g, m); break;
    case 2112: swordsman(g, m); break;
    case 2511: sorcerer(g, m); break;
    case 3411: sorceress(g, m); break;
    case 3611: slider(g, m); break;
    case 5611: case 5612: case 5613: giants(g, m, name - 5611); break;
    default: return false;
    }
    return true;
}
}
