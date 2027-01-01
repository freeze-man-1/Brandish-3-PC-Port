// Hero and monsters on their feet, and the doors they pass.
#include "places.h"

namespace rules {
namespace {
u8 phaseOf(const Creature &c) { return c.action & 3; }
u8 heightAt(const Game &g, Place p) { return g.ground[cellOf(p)] >> 2; }
Place ahead(const Game &g, const Creature &c, u8 direction) { return c.place + square(g.steps[direction & 3]); }

bool heroCanBeSeen(const Game &g) { return !g.hiddenTime && !g.dying && doing(g.hero) != Falling; }

// Bits 3-0: behind, left, ahead, right.
template <class Test> u8 around(const Creature &c, Test open) {
    u8 bits = 0;
    for (int i = 0; i < 4; i++) bits = bits << 1 | (open(u8(c.facing - 2 + i)) ? 1 : 0);
    return bits;
}
}

// ---- what monsters see

u8 preyAround(const Game &g, const Creature &c) {
    return around(c, [&](u8 direction) {
        const Place p = ahead(g, c, direction);
        if (same(p, g.hero.place)) return heroCanBeSeen(g);
        for (int i = 0; i < 2; i++)
            if (!(g.companions[i].flags & Free) && same(p, g.companions[i].place)) return true;
        return false;
    });
}

Creature *preyAt(Game &g, Place p) {
    if (same(p, g.hero.place)) return heroCanBeSeen(g) ? &g.hero : nullptr;
    for (Creature *c = g.companions; c < g.companions + 2; c++)
        if (!(c->flags & Free) && same(p, c->place)) return c;
    return nullptr;
}

Creature *preyAhead(Game &g, const Creature &m) {
    const Place p = ahead(g, m, m.facing);
    auto there = [&](const Creature &c) { return same(p, c.place) || same(p, c.target); };
    if (there(g.hero)) return heroCanBeSeen(g) ? &g.hero : nullptr;
    for (Creature *c = g.companions; c < g.companions + 2; c++)
        if (!(c->flags & Free) && there(*c)) return c;
    return nullptr;
}

bool heroInLine(const Game &g, const Creature &c) {
    const Place from = c.place, to = g.hero.target;
    if ((from.x == to.x) == (from.y == to.y)) return false;
    const u16 step = from.x == to.x ? (from.y < to.y ? 1 : -1) : from.x < to.x ? 32 : -32;
    const u8 wall = g.flyLimit << 2;
    for (u16 cell = cellOf(from) + step; cell != cellOf(to); cell += step)
        if (g.ground[cell] >= wall) return false;
    return true;
}

// Bits of `exits`, and of what is left of it afterwards: 1 east, 2 north, 4 west, 8 south.
u8 awayFromHero(Game &g, Place p, u8 &exits) {
    const Place h = g.hero.place;
    exits &= (p.x > h.x ? 1 : p.x == h.x ? 5 : 4) | (p.y > h.y ? 8 : p.y == h.y ? 10 : 2);
    u8 count = 0;
    for (u8 b = exits; b; b &= b - 1) count++;
    if (!count) return 0xFF;
    u8 pick = count == 1 ? 0 : randomBelow(g, count);
    for (u8 bit = 0;; bit++)
        if (exits >> bit & 1 && pick-- == 0) return bit ^ 1;
}

bool shutToFliers(Game &g, const Creature &c, u8 direction) {
    if (cliffAhead(g, c, direction)) return true;
    const u8 height = heightAt(g, ahead(g, c, direction));
    if (height == 1 || (height >= 4 && height <= 6)) return true;
    return !(c.mode & 0x10) && (height == 7 || height == 8);
}

// ---- wandering

void turnAtRandom(Game &g, Creature &c) { turnBy(g, c, (randomWord(g) & 2) - 1); }

namespace {
constexpr u8 HasTurned = 1;                   // mode: turned on this square already
enum : u8 { Right = 1, Ahead = 2, Left = 4, Behind = 8 };

void chooseSide(Game &g, Creature &c, u8 exits, bool (*rightwards)(u16)) {
    exits &= Left | Right;
    turnBy(g, c, exits == Right || (exits != Left && rightwards(randomWord(g))) ? 1 : -1);
}
bool walkersRight(u16 r) { return u8(r) > 0x7F; }
bool fliersRight(u16 r) { return r < 0x7FFD; }

// Straight on, but at a crossing it turns three times in ten. In a dead end it turns to the hero's side.
Walk roam(Game &g, Creature &c, bool (*shut)(Game &, const Creature &, u8), void (*move)(Game &, Creature &, u8), bool (*rightwards)(u16)) {
    if (!(c.mode & HasTurned)) {
        const u8 exits = around(c, [&](u8 direction) { return !creatureAhead(g, c, direction) && !shut(g, c, direction); });
        if (!exits) { c.facing = directionToHero(g, c); return Walk::Turned; }
        const u8 forward = exits & ~Behind;
        if (!forward) { turnAtRandom(g, c); return Walk::Turned; }
        c.mode |= HasTurned;
        if (forward != Ahead && !(forward & Ahead && randomWord(g) < 0xB32F)) {
            chooseSide(g, c, forward, rightwards);
            return Walk::TurnedAtCorner;
        }
    }
    c.mode &= ~HasTurned;
    move(g, c, 0);
    return Walk::Moved;
}
}
void turnAtCorner(Game &g, Creature &c, u8 exits) { chooseSide(g, c, exits, walkersRight); }
Walk wander(Game &g, Creature &c) { return roam(g, c, shutAhead, step, walkersRight); }
Walk hover(Game &g, Creature &c) { return roam(g, c, shutToFliers, glide, fliersRight); }

// ---- the hero is moved

bool knockHero(Game &g, u8 direction) {
    Creature &h = g.hero;
    h.traits &= ~Untouchable;
    if (h.life == 0 || doing(h) == 3) return false;
    if (h.action & 7) {
        h.action &= 0xC0;
        g.heroStep = 0;
        h.place = h.target;
        h.state &= ~Posing;
        h.mode &= ~1;
        explore(g);
    }
    const u8 turn = (direction - h.facing) & 3;
    step(g, h, turn);
    if (phaseOf(h) == 0) return false;
    step(g, h, turn);
    g.heroStep = 6;
    h.action = (h.action & 0xC7) | Stepping << 3;
    h.wait = 1;
    h.picture = !(turn & 1) ? 0x20 : turn == 1 ? 5 : 4;
    return true;
}

void throwHero(Game &g) {
    Creature &h = g.hero;
    if (doing(h) == 3) return;
    calmHero(g);
    h.action = (h.action & 0xC0) | Stepping << 3;
    g.heroStep = 11;
    h.place = h.target;
    h.picture = 0x23;
    h.flags |= Passive;
    h.mode |= 0x20;
    g.hiddenTime = g.hiddenTime + 10 > 0xFF ? 0xFF : g.hiddenTime + 10;
}

// A step under way turns with him.
void placeHero(Game &g, u8 facing, Place p) {
    Creature &h = g.hero;
    h.action += (facing - h.facing) << 6;
    h.facing = facing;
    h.place = h.target = p;
    explore(g);
}

// ---- pushing a chest

namespace {
// The original asks only for the row, not for the end of the step: pushing along a row, every quarter of it
// counts as a step finished.
void pusherMoved(Game &g, Creature &h, Place d) {
    h.place = h.place + d;
    g.heroMoved = 1;
    g.heroStill = 0;
    h.picture = (h.picture + 1) & 3;
    if ((h.place.y & 3) == 0) finishStep(g, h);
}
}

void pushChest(Game &g, Creature &h) {
    Creature &chest = g.creatureAt(g.pushed);
    if (phaseOf(h) == 0) {
        const Place hero = h.target = h.place, from = chest.target = chest.place;
        const u8 direction = h.facing & 3;
        const Place d = g.steps[direction], one = square(d);
        bool stuck = cliffAhead(g, h, h.facing);
        if (!stuck) {
            // Looks from the next square to where the chest would stand. The chest has been moved as well,
            // so it is not in its own way.
            h.place = hero + one;
            chest.place = from + one;
            stuck = creatureAhead(g, h, h.facing) || wallAhead(g, h, h.facing);
        }
        if (stuck) {
            h.place = h.target;
            h.action |= 3;
            chest.place = chest.target;
            chest.action = 0;
            return;
        }
        h.action = direction << 6 | (h.action & 0x3C);
        h.target = h.place;
        h.place = hero;
        chest.target = chest.place;
        chest.place = from + d;
        chest.action = direction << 6 | 1;
        chest.picture = 1;
        return pusherMoved(g, h, d);
    }
    pusherMoved(g, h, g.steps[h.action >> 6]);
}

// ---- jumping, climbing, being thrown

namespace {
void stand(Game &g, u8 picture, u8 wait) {
    Creature &h = g.hero;
    h.action &= 0xC0;
    h.picture = picture;
    h.wait = wait;
    g.heroStep = 0;
}
constexpr u8 Landed = 0x17;

u8 nextPhase(Creature &h) { h.action = (h.action & 0xFC) | ((h.action + 1) & 3); return phaseOf(h); }
u8 nextLongPhase(Creature &h) { h.action = (h.action & 0xF8) | ((h.action + 1) & 7); return h.action & 7; }

// In the air: bit 2 of the action is set when there was no room to jump to.
void jumping(Game &g, void (*move)(Game &, Creature &, u8), u8 turn) {
    Creature &h = g.hero;
    const u8 phase = h.action & 4 ? nextPhase(h) : (move(g, h, turn), phaseOf(h));
    if (phase) h.picture = 0x13 + phase;
    else if (g.heroStep) stand(g, Landed, 2);  // not if he fell into a trap
}

void outOfPit(Game &g) {
    Creature &h = g.hero;
    if (h.action & 4) {
        h.action = (h.action & 0xC0) | Falling << 3;
        g.heroStep = 0;
        heroFalls(g);
        return;
    }
    step(g, h, 0);
    if (phaseOf(h)) h.picture = 0x13 + phaseOf(h);
    else if (g.heroStep) { h.mode &= ~0x20; stand(g, Landed, 2); }
}

void climbing(Game &g) {
    Creature &h = g.hero;
    const u8 phase = (h.action + 1) & 7;
    if (phase == 5) {
        h.action &= 0xF8;
        g.heroStep++;
        h.picture = 0x3F;
        placeHero(g, g.stairsFacing, place(g.stairsPlace));
        return;
    }
    nextLongPhase(h);
    h.picture = phase == 1 ? 0x26 : phase == 2 ? 0x27 : 0x3F;
    if (phase != 2) playSound(g, 0x2B, 4);
}
void arriving(Game &g) {
    Creature &h = g.hero;
    const u8 phase = (h.action + 1) & 7;
    if (phase == 5) {
        h.action &= 0xC0;
        h.picture = g.heroStep = 0;
        const bool stairs = g.stairsTaken;
        g.stairsTaken = 0;
        if (stairs) { g.heroMoved = 1; g.heroStill = 0; finishStep(g, h); }
        return;
    }
    nextLongPhase(h);
    h.picture = phase >= 1 && phase <= 3 ? 0x28 - phase : 0x24;
    if (phase != 2 && phase != 3) playSound(g, 0x2C, 4);
}

void knocked(Game &g) {
    Creature &h = g.hero;
    step(g, h, 0);
    h.picture = 8;
    const u8 direction = h.action >> 6;
    if (h.facing != direction && h.facing != ((direction + 2) & 3)) h.picture = 0x20;
    if (phaseOf(h)) return;
    h.action &= 0xC7;
    g.heroStep = h.picture = 0;
}

// Into another map: he flies in from ahead, seen only as an image.
void enteringMap(Game &g) {
    Creature &h = g.hero;
    const u8 phase = nextPhase(h);
    if (phase) {
        h.picture = 0x11;
        h.flags |= Passive;
        const Place d = g.steps[h.facing & 3];
        Place p = h.place;
        for (int i = phase == 1 ? 5 : phase == 2 ? 3 : 1; i; i--) p = p + d;
        Creature &image = newEffect(g, g.imageTemplate);
        image.place = p;
        image.facing = h.facing;
        image.kind = h.kind;
        image.program = image.wait = 1;
        return;
    }
    stand(g, Landed, 4);
    h.flags &= ~Passive;
    g.heroMoved = 1;
    g.heroStill = 0;
    if (!stepOnTrap(g, h, h.target)) return;
    h.action = u8(h.action + 1) | Falling << 3;
    h.wait = 0;
    h.picture = FallingPicture;
}

constexpr u8 NinjaDagger = 0x50;
// The fourth hero's dagger never leaves his hand: a shape of it flies, with the strength of his arm in it.
void shootDagger(Game &g, Slot &s, bool leaping) {
    Creature &h = g.hero;
    const u8 arm = h.strength + (h.strength >> (leaping ? 1 : 2));
    const u16 power = arm + g.items[s.item].attack;
    wearItem(g, s);
    Creature &e = newEffect(g, g.boltTemplate);
    e.setPower(power);
    e.picture = 10;
    e.program = 9;
    e.facing = h.facing;
    e.place = e.target = leaping ? h.target : h.place;
    if (leaping) e.traits |= TeachesHero | IsMagic;
    else e.traits &= ~TeachesHero;
    advance(g, e, 0);
    advance(g, e, 0);
    playSound(g, 0x17, 6);
}

void releaseDagger(Game &g) {
    Creature &h = g.hero;
    if (g.kind != 3) return releaseThrown(g);
    if (!g.thrown) return;
    Slot &s = g.slotAt(g.thrown);
    if (s.item != NinjaDagger) return releaseThrown(g);
    g.thrown = h.wait = 0;
    h.picture = 0x29;
    h.action &= 0xC0;
    shootDagger(g, s, false);
}

// Every hero leaps back in his own way. Two of them cannot be touched meanwhile, and the fourth hero can throw a
// dagger in mid-air.
void jumpingBack(Game &g) {
    Creature &h = g.hero;
    const u8 phase = (h.action + 1) & 3;
    const bool plain = g.kind <= 1, atOnce = plain || g.kind == 4 || g.kind == 5 || g.kind == 8 || g.kind == 10;
    const bool untouchable = g.kind == 2 || g.kind == 3;
    if (untouchable) h.traits |= Untouchable;
    if (phase == 0 || (plain && phase == 3)) {
        h.action &= 0xC0;
        h.picture = plain ? 0x0F : 0;
        g.heroStep = 0;
        finishStep(g, h);
        if (untouchable) h.traits &= ~Untouchable;
        return;
    }
    const u8 picture = h.picture;
    auto picked = [&] { h.picture = plain ? 0x0E : picture + 1; };
    if (plain || (atOnce && phase == 2)) {
        step(g, h, 0);
        step(g, h, 0);
        finishStep(g, h);
        if (h.picture == FallingPicture) return;
        picked();
    } else if (atOnce) h.picture++;
    else if (phase == 2) {
        step(g, h, 0);
        picked();
        if (g.kind == 3 && g.button == 2 && g.magicItem.item == NinjaDagger) shootDagger(g, g.magicItem, true);
    } else if (phase == 3) {
        step(g, h, 0);
        finishStep(g, h);
        if (h.picture == FallingPicture) return;
        picked();
    }
    h.action = (h.action & 0xF8) | phase;
}

void thrownDown(Game &g) {
    Creature &h = g.hero;
    const u8 phase = nextLongPhase(h);
    if (phase == 0) {
        g.heroStep = h.picture = 0;
        h.action &= 0xC0;
        h.flags &= ~Passive;
        h.mode &= ~0x20;
    } else if (phase >= 4) h.picture = phase <= 5 ? 0x22 : 0x21;
}
}

void heroSteps(Game &g) {
    switch (g.heroStep) {
    case 1: return jumping(g, step, 0);
    case 2: return outOfPit(g);
    case 4: return climbing(g);
    case 5: return arriving(g);
    case 6: return knocked(g);
    case 7: return enteringMap(g);
    case 9: return jumpingBack(g);
    case 10: return releaseDagger(g);
    case 11: return thrownDown(g);
    case 3: return jumping(g, leap, 0);
    default: return jumping(g, leap, g.heroStep - 11);
    }
}

bool heroFalls(Game &g) {
    Creature &h = g.hero;
    h.mode |= 0x20;
    if (!(h.action & 4)) {
        const u8 phase = phaseOf(h);
        h.picture = FallingPicture + phase;
        h.action = (h.action & 0xF8) | (phase + 1);
        return false;
    }
    h.picture = 0x12;
    if (g.trap.harm) {
        if (g.trap.map != 0xFFFF) {
            h.mode &= ~0x20;
            h.action = (h.action & 0xC0) | Stepping << 3;
            h.picture = 0x11;
            h.wait = 0;
            g.heroStep = 7;
            g.out->changeMap(g.trap.map, g.trap.place);
            return false;
        }
        h.wait = 1;
        const u16 harm = percent(g.trap.harm, tuning->taken);
        h.life = h.life > harm ? h.life - harm : g.frozenWorld ? 1 : 0;
        g.trap.harm = 0;
    }
    return true;
}

// ---- the player's commands

namespace {
void countStep(Game &g) { if (phaseOf(g.hero)) g.stepsTaken++; }
}

void walkForward(Game &g) {
    if (g.target && g.options & 4) return startAttack(g, g.hero);   // option: walking into an enemy strikes it
    step(g, g.hero, 0);
    countStep(g);
}

void walkSideways(Game &g, u8 turn) { step(g, g.hero, turn); countStep(g); }

// Away from an enemy some leap back, and the third and fourth hero cannot be touched meanwhile.
void walkBack(Game &g) {
    Creature &h = g.hero;
    const u8 who = g.heroProgram;
    const Place from = h.place;
    step(g, h, 2);
    if (g.target && who != 1 && who != 4 && who != 5 && who != 8 && !same(h.place, from)) {
        step(g, h, 2);
        h.action = (h.action & 0xC0) | Stepping << 3 | 1;
        g.heroStep = 9;
        h.picture = 0x0D;
        if (who == 2 || who == 3) h.traits |= Untouchable;
    }
    countStep(g);
}

void turnHero(Game &g, u8 turn, u8 keys) {
    if (keys & 4) return;
    Creature &h = g.hero;
    if (doing(h) == Falling) return turnBy(g, h, turn);
    h.action |= 7 << 3;                       // the turn itself comes with the next frame
    h.picture = turn == 1 ? 5 : 4;
    g.turning = turn;
}

// ---- doors and chests

void setGround(Game &g, u16 cell, u8 tile) { g.ground[cell] = tile | (g.ground[cell] & 3); }

namespace {
u16 cellOfSquare(u16 square) { return (square >> 8) * 32 + (square & 0xFF); }
}

// A door that closes kills whoever stands in it. Only six can move at a time.
void moveDoor(Game &g, u16 square, u8 how) {
    if (how & 1) {
        const Place p = place(square * 4);
        for (Creature *c = g.creatures; c < g.creatures + 32; c++)
            if (!(c->flags & Free) && !(c->mode & 0x20) && (same(c->place, p) || same(c->target, p))) {
                c->state |= WasHit | HitHard;
                c->life = 0;
                break;
            }
    }
    for (int i = 0; i < 6; i++)
        if (g.doors.square[i] == 0) {
            g.doors.square[i] = square;
            g.doors.how[i] = (how < 3 ? how : 3) << 6;
            return;
        }
}

void doorsTick(Game &g) {
    if (g.plate.stage) {
        const bool first = g.plate.stage == 1;
        setGround(g, cellOfSquare(g.plate.square), first ? 0x30 : 0x34);
        g.plate.stage = first ? 2 : 0;
    }
    for (int i = 0; i < 6; i++) {
        u16 &square = g.doors.square[i];
        u8 &how = g.doors.how[i];
        if (!square) continue;
        setGround(g, cellOfSquare(square), g.doorFrames[(how >> 6 ^ how >> 7) * 4 + (how & 3)]);
        playSound(g, 0x10, 7);
        how = (how + 1) & 0xF3;
        if ((how & 3) == 0) how = square = 0;
    }
}

void openChest(Game &g, Creature &h, u16 cell) {
    setGround(g, cell, g.chestFrames[phaseOf(h)]);
    if (nextPhase(h) == 0) h.action &= 0xC0;
}
}
