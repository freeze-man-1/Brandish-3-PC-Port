// What flies, burns, dies and falls to the ground.
#include "places.h"

namespace rules {
namespace {
enum Text : u16 { Cured = 0x72B7, NotNeeded = 0x72D3, CannotDoHere = 0x7328, FoundTrap = 0x731B, NothingHere = 0x7333, RingBurst = 0x76F4, Heads = 0x7882, Tails = 0x7885 };
constexpr u8 HallOfMirrors = 0x10, MirrorA = 0x34, MirrorB = 0x35;
constexpr u8 Spent8 = 0x18;                   // spells of this kind and above go on after a hit
constexpr u8 HalvesBlast = 0x20;

u8 phaseOf(const Creature &c) { return c.action & 3; }
u8 heightAt(const Game &g, Place p) { return g.ground[cellOf(p)] >> 2; }
bool onMap(Place p) { return p.x < 0x80 && p.y < 0x80; }
void vanish(Creature &c) { c.flags |= Free; }
void gauge(Game &g, const Creature &v) { if (&v != &g.hero) showGauge(g, v); }

void thaw(Creature &v) { if (v.state & Frozen) { v.state &= ~Frozen; v.wait = 0; } }

enum class Way { Free, Wall, Lost };
// May something in flight go on? `wall` is the height that stops it.
// Spells that fly the way the hero looks are drawn from another place, hence the different square.
Way clearWay(Game &g, const Creature &c, u8 &wall) {
    const bool along = c.facing == g.hero.facing;
    if (along && phaseOf(c)) return Way::Free;
    const Place p = along ? c.place : c.target;
    if (!onMap(p)) return Way::Lost;
    if ((wall = heightAt(g, p)) >= g.flyLimit) return Way::Wall;
    if (phaseOf(c) || along) return Way::Free;
    Place next;
    if (!squareAhead(g, c, c.facing, next)) return Way::Lost;
    return (wall = heightAt(g, next)) >= g.flyLimit ? Way::Wall : Way::Free;
}

void turnRound(Creature &c, u8 phases) { c.facing ^= 2; c.action ^= 0x80 | phases; }
void ring(Game &g) { playSound(g, 7, 9); }

// Mirrors throw a spell back, and it then belongs to nobody.
bool mirrored(Game &g, Creature &c, u8 wall, int quarters) {
    if (g.floorTile != HallOfMirrors || (wall != MirrorA && wall != MirrorB)) { vanish(c); return false; }
    turnRound(c, 0);
    while (quarters--) advance(g, c, 0);
    ring(g);
    c.traits &= ~TeachesHero;
    return true;
}
}

void fadeProgram(Game &g, Creature &c) {
    g.looker = g.address(&c);
    c.state &= ~Frozen;
    const u8 left = c.wait - 1;
    if (left == 0) vanish(c);
    else if (!(left & 0x80)) c.wait = left;
}

// A thrown weapon hits, or falls to the ground where an item can lie.
void thrownProgram(Game &g, Creature &c) {
    auto land = [&] {
        while (c.pace == 0) {
            Trap ignored;
            const u8 height = heightAt(g, c.place);
            if (height < g.walkLimit && !g.out->mapTrap(c, height, word(c.place), ignored)) {
                GroundItem &i = groundPlace(g);
                i.slot = {u8(c.picture + 0x2C), 1, 0, 1};
                i.place = c.place;
                break;
            }
            Place back;
            if (!squareAhead(g, c, c.action >> 6 ^ 2, back)) break;
            c.place = c.target = back;
        }
        vanish(c);
    };
    if (phaseOf(c) == 0) {
        Place next;
        if (--c.wait == 0 || !squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit) return land();
    }
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (v) advance(g, c, 0);
    else {
        advance(g, c, 0);
        if (!(v = creatureOver(g, c))) return;
    }
    while (phaseOf(c)) advance(g, c, 0);
    if (!(v->traits & Untouchable)) {
        strike(g, c, *v, c.power());
        playSound(g, 1, 3);
        gauge(g, *v);
    }
    land();
}

void boltProgram(Game &g, Creature &c) {
    const bool ice = c.program == 4;
    c.picture ^= 1;
    u8 wall;
    switch (clearWay(g, c, wall)) {
    case Way::Lost: return vanish(c);
    case Way::Wall: mirrored(g, c, wall, 2); return;
    case Way::Free: break;
    }
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    const bool early = v;
    if (!early) advance(g, c, 0), v = creatureOver(g, c);
    if (!v) return;
    if (!ice) thaw(*v);
    if (early) advance(g, c, 0);
    if (v->traits & Reflects) {
        turnRound(c, early ? 2 : 0);
        advance(g, c, 0);
        advance(g, c, 0);
        ring(g);
    } else if (ice) return freeze(g, c, *v);
    else {
        u16 power = c.power();
        if (v->traits & HalvesFire) {
            if (v != &g.hero) return vanish(c);
            power >>= 1;
        }
        castAt(g, c, *v, power);
    }
    gauge(g, *v);
    if (c.kind >= Spent8 && !(v->traits & Reflects)) vanish(c);
}

// Every second frame it hits whoever stands in it, always from the front, but never its caster.
void blastProgram(Game &g, Creature &c) {
    g.looker = g.address(&c);
    c.picture ^= 1;
    const u8 left = c.wait - 1;
    if (left == 0) return vanish(c);
    c.wait = left;
    if (!(left & 1)) return;
    Creature *v = creatureOver(g, c);
    if (!v || c.caster == g.address(v)) return;
    u16 power = c.power();
    if (v->traits & HalvesBlast) {
        if (v != &g.hero) return;
        power >>= 1;
    }
    const u8 facing = c.facing;
    c.facing = v->facing;
    if (c.traits & TeachesHero) gauge(g, *v);
    if (c.traits & TeachesHero || v->resist != 0xFF) castAt(g, c, *v, power);
    c.facing = facing;
}

void flameProgram(Game &g, Creature &c) {
    Creature *v = creatureOver(g, c);
    if (v && !(v->flags & Object)) {
        if (!(c.wait & 1)) {
            const u8 facing = c.facing;
            c.facing = v->facing;
            castAt(g, c, *v, c.power());
            c.facing = facing;
            if (g.fightStyle == 5 && c.action != 1) {
                Creature &smoke = newEffect(g, c);
                smoke.picture = smoke.wait = 4;
                smoke.program = 7;
                advance(g, smoke, randomWord(g) & 3);
                c.action = 1;
            }
        }
        if (c.traits & TeachesHero) gauge(g, *v);
    }
    c.picture ^= 1;
    if (--c.wait == 0) vanish(c);
}

void smokeProgram(Game &, Creature &c) {
    c.picture++;
    if (--c.wait == 0) vanish(c);
}

// Up to ten points of the life it takes go to the hero.
void leechProgram(Game &g, Creature &c) {
    c.picture ^= 1;
    u8 wall;
    switch (clearWay(g, c, wall)) {
    case Way::Lost: return vanish(c);
    case Way::Wall: mirrored(g, c, wall, 1); return;
    case Way::Free: break;
    }
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v) return;
    if (v->traits & Reflects) {
        turnRound(c, 2);
        advance(g, c, 0);
        ring(g);
    } else {
        if (v == &g.hero || v->flags & Object) return vanish(c);
        const u16 before = v->life;
        castAt(g, c, *v, c.power());
        u16 gain = before - v->life;
        if (!g.dying) {
            Creature &h = g.hero;
            gain = u16((gain < 10 ? gain : 10) + h.life);
            h.life = gain > h.lifeMax ? h.lifeMax : gain;
            playSound(g, 0x1D, 6);
        }
    }
    if (v == &g.hero) return vanish(c);
    showGauge(g, *v);
    if (!(v->traits & Reflects)) vanish(c);
}

void stoneProgram(Game &g, Creature &c) {
    c.picture ^= c.kind == 0x10 ? 4 : 1;
    u8 wall;
    if (clearWay(g, c, wall) != Way::Free) return vanish(c);
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v) advance(g, c, 0), v = creatureOver(g, c);
    if (!v) return;
    if (!(v->traits & Untouchable) && !(v->flags & Object)) {
        strike(g, c, *v, c.power());
        gauge(g, *v);
    }
    vanish(c);
}

// A whole square in every frame, through everybody.
void quickBoltProgram(Game &g, Creature &c) {
    Place next;
    if (!squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit) return vanish(c);
    Creature *v = creatureOver(g, c);
    c.place = c.target = next;
    if (!v) v = creatureOver(g, c);
    if (!v || v->flags & Object) return;
    castAt(g, c, *v, c.power());
    playSound(g, 0x29, 5);
    gauge(g, *v);
}

// First it burns down, then it bursts into four pieces that fly on.
void bombProgram(Game &g, Creature &c) {
    auto hit = [&](Creature *v) {
        thaw(*v);
        if (v->flags & Object) return vanish(c);
        if (!(v->traits & HalvesFire)) strike(g, c, *v, c.power());
        gauge(g, *v);
    };
    switch (doing(c)) {
    case 0: {
        const u8 first = c.facing ^= 1;
        if (!(--c.wait & 0x80)) return;
        for (int i = 0; i < 4; i++) {
            u8 facing = i ? (first + i) & 3 : first;
            const Place from = c.place;
            Creature &piece = newEffect(g, g.boltTemplate);
            piece.setPower(100);
            piece.picture = 0x16;
            piece.program = 17;
            piece.wait = 4;
            piece.action = 0x10;
            piece.facing = facing;
            piece.place = piece.target = &piece == &c ? piece.place : from;
            advance(g, piece, 0);
            advance(g, piece, 0);
        }
        playSound(g, 0x37, 5);
        c.action = 8;
        c.picture = 0x14;
        if (Creature *v = creatureOver(g, c)) hit(v);
        return;
    }
    case 1:
        if (c.picture == 0x15) return vanish(c);
        c.picture = 0x15;
        if (Creature *v = creatureOver(g, c)) hit(v);
        return;
    case 2: {
        c.picture ^= 1;
        if (!onMap(c.target) || heightAt(g, c.target) >= g.flyLimit) return vanish(c);
        Place next;
        if (phaseOf(c) == 0 && (--c.wait == 0 || !squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.walkLimit)) return vanish(c);
        advance(g, c, 0);
        Creature *v = creatureOver(g, c);
        advance(g, c, 0);
        if (!v) v = creatureOver(g, c);
        if (v) hit(v);
    }
    }
}

// ---- death

// The list is moved up by one, which forgets its first entry. If that is something the hero must not lose,
// the original means to forget the next ordinary item instead, but it exchanges only the items and not their
// places: the precious one is then found where the other lay.
GroundItem &groundPlace(Game &g) {
    GroundItem *first = g.groundItems, *other = first + 1;
    auto precious = [&](const GroundItem &i) { return !(i.slot.item & 0x80) && g.items[i.slot.item].flags & 0x10; };
    if (precious(*first)) {
        while (precious(*other)) other++;
        Slot s = first->slot; first->slot = other->slot; other->slot = s;
    }
    for (GroundItem *i = first; i < first + 31; i++) *i = i[1];
    first[31].slot.item = 0x80;
    return first[31];
}

void die(Game &g, Creature &c) { if (!c.life && !(c.state & (WasHit | HitHard))) perish(g, c); }

void perish(Game &g, Creature &c) {
    if (distanceToHero(g, c.place) <= 20) playSound(g, 10, 8);
    vanish(c);
    if (c.flags & 1) {
        const u8 item = u8(c.leaves), uses = c.leaves >> 8;
        if (item >= 0x80) return g.out->mapDeath(item - 0x80);
        GroundItem &i = groundPlace(g);
        i.slot = {item, uses, 0, uses};
        i.place = c.target;
        return;
    }
    if (!(c.flags & 2)) return;
    // It will be back: it waits at home, unseen, its kind and flags kept in its magic.
    c.state = 0;
    c.action &= 0xF8;
    c.life = c.lifeMax;
    c.place = c.target = c.home;
    c.mode |= 2;
    c.picture = 0x3F;
    c.flags &= 0x7E;
    c.magic = c.flags | c.kind << 8;
    c.kind = 0;
    c.flags = (c.flags | Passive | Object) & ~Tall;
    c.wait = 250;
}

// Only while the hero is far away.
void comeBack(Game &g, Creature &c) {
    if (--c.wait) return;
    c.wait = 1;
    if (distanceToHero(g, c.home) < 28) return;
    c.action = 0;
    c.wait = 4;
    c.flags = u8(c.magic);
    c.kind = c.magic >> 8;
    c.magic = c.magicMax;
    c.picture = 0;
    c.mode &= ~2;
}

void recoverFromKnock(Game &g, Creature &c, u8 turn) {
    step(g, c, turn);
    step(g, c, turn);
    c.condition &= ~8;
}

// ---- items

// More than a hundred uses are lost, and one time in four an eighth of them. Then the ring gives off its power.
void joinRings(Game &g, Slot &into, Slot &from, u8 uses) {
    u8 sum = into.uses + uses;
    bool burst = false;
    if (randomWord(g) > 0xC000 && sum >> 3) { sum -= sum >> 3; burst = true; }
    if (sum > 100) { sum = 100; burst = true; }
    into.uses = sum;
    from.clear();
    if (!burst) return;
    u8 sound = 15;
    switch (into.item) {
    case 0x46: sound = 11; break;             // fire
    case 0x47: sound = 13; break;             // ice
    case 0x48: sound = 12; break;             // nova
    case 0x4A: case 0x4B: break;
    default:
        g.hero.state |= Shielded;
        g.guardTime = g.guardTime + 120 > 0xFF ? 0xFF : g.guardTime + 120;
    }
    playSound(g, sound, 2);
    g.out->flash(1);
    g.drawing = 0;
    g.out->message(RingBurst);
    g.drawing = 1;
}

Use antidote(Game &g, Creature &h) {
    if (!(h.condition & Poisoned)) { g.refused = 1; g.out->message(NotNeeded); return Use::Kept; }
    h.condition &= ~Poisoned;
    playSound(g, 0x28, 5);
    g.out->message(Cured);
    return Use::Spent;
}

// Looks for a trap on the square in front.
Use searchScroll(Game &g, Creature &c) {
    auto nothing = [&](u16 text) { g.out->message(text); g.refused = 1; return Use::Kept; };
    if (wallAhead(g, c, c.facing)) return nothing(CannotDoHere);
    Place p;
    squareAhead(g, c, c.facing, p);
    p = {u8(p.y & 0xFC), u8(p.x & 0xFC)};
    const u8 height = heightAt(g, p);
    Trap ignored;
    if (!g.out->mapTrap(c, height, word(p), ignored)) { playSound(g, 0x19, 4); return nothing(NothingHere); }
    if (height == 0x0A || height == 0x0B) { g.plate.stage = 1; g.plate.square = word(p) >> 2; }
    g.seen[cellOf(p)] = 0x89;
    g.mapMarked = 0xFF;
    g.out->drawMap();
    playSound(g, 0x1A, 6);
    g.out->message(FoundTrap);
    return Use::Spent;
}

Use coinToss(Game &g) {
    g.out->message(g.tick & 1 ? Heads : Tails);
    playSound(g, 0x1F, 4);
    g.refused = 1;
    return Use::Kept;
}

namespace {
bool readyToThrow(Game &g, Creature &h, const Slot &s) {
    if (g.aheadTile >> 8 >= g.flyLimit) return false;
    h.action = (h.action & 0xC0) | Stepping << 3 | 1;
    g.heroStep = 10;
    h.picture = 0x28;
    g.thrown = g.address(&s);
    return true;
}
}
Use throwDagger(Game &g, Creature &h, Slot &s) { readyToThrow(g, h, s); return Use::Spent; }
Use throwNinjaDagger(Game &g, Creature &h, Slot &s) {
    if (g.heroProgram == 3 && readyToThrow(g, h, s)) h.wait = 1;
    else g.out->message(CannotDoHere);
    g.refused = 1;
    return Use::Kept;
}

void releaseThrown(Game &g) {
    Creature &h = g.hero;
    g.heroStep = 0;
    h.wait = 1;
    h.picture = 0x29;
    h.action &= 0xC0;
    if (!g.thrown) return;
    Slot &s = g.slotAt(g.thrown);
    g.thrown = 0;
    const ItemType type = g.items[s.item];
    s.clear();
    Creature &e = newEffect(g, g.boltTemplate);
    e.setPower(type.attack);
    e.picture = type.picture - 0x2C;
    e.program = 2;
    e.pace = 0;
    e.wait = (0x12 - e.picture) * 2 + 2;
    e.facing = h.facing;
    e.place = e.target = h.place;
    e.traits |= TeachesHero | IsMagic;
    advance(g, e, 0);
    advance(g, e, 0);
    playSound(g, 0x23, 6);
    g.out->drawInventory();
}

Use bomb(Game &g, Creature &c, Slot &s, u16 asked) {
    Trap ignored;
    if (g.aheadTile >> 8 >= g.walkLimit || g.out->mapTrap(c, g.aheadTile >> 8, asked, ignored)) return Use::Spent;
    s.clear();
    Creature &e = newEffect(g, g.boltTemplate);
    e.setPower(100);
    e.picture = 0x13;
    e.program = 17;
    e.wait = 16;
    e.facing = c.facing;
    e.place = e.target = place(g.targetPlace);
    g.out->drawInventory();
    return Use::Spent;
}

Use bell(Game &g) { playSound(g, 0x31, 5); g.refused = 1; return Use::Kept; }

Use strangeRing(Game &g, Creature &c) {
    c.action = (c.action & 0xC0) | 0x33;
    c.picture = 0x1C;
    playSound(g, 15, 5);
    g.unknownRing = g.unknownRing + 100 > 0xFF ? 0xFF : g.unknownRing + 100;
    return Use::Spent;
}
}
