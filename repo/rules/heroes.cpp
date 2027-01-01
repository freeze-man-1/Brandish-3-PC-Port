// How each of the four heroes, and of the seven forms they can take, strikes.
// g.kind is the hero program: 0 to 3 the heroes, 4 to 10 the forms.
#include "places.h"
#include <initializer_list>

namespace rules {
namespace {
constexpr u8 Resting8 = 0x08, Weapon = 0x2C;  // pictures
constexpr u16 NoMana = 0x730A;
constexpr u8 ThrownSword = 0x09, ThrownClaw = 0x0A, Endless = 0x7F, MapWithoutMagic = 0x33;

u8 random8(Game &g) { return randomWord(g) >> 8; }
u8 opposite(u8 direction) { return direction ^ 2; }
bool settledAndGentle(const Creature &v) { return v.condition & Gentle && settled(v); }
Creature *victimAhead(Game &g) { return g.target ? &g.creatureAt(g.target) : nullptr; }

// Comes more often with the hero's level.
bool skilled(Game &g) {
    u8 luck = randomBelow(g, 0x80);
    return luck + (g.hero.level < 63 ? g.hero.level : 63) >= 0x60;
}
}

void harm(Game &g, Creature &c, u16 damage) {
    if (!damage || c.life == 0) return;
    damage = percent(damage, &c == &g.hero ? tuning->taken : tuning->dealt);
    c.state |= WasHit;
    if (!g.frozenWorld) c.life = c.life > damage ? c.life - damage : 0;
    if (damage >= c.lifeMax >> 2) c.state |= HitHard;
    if (&c == &g.hero && g.asleep) {
        g.asleep = 0;
        g.out->flash(2);
        g.out->closeWindow(3);
    }
}

Creature &sparkAhead(Game &g) {
    Creature &s = newEffect(g, g.hero);
    s.place = s.target = place(g.targetPlace);
    s.program = s.wait = 1;
    s.flags |= Passive;
    s.state &= ~Shielded;
    return s;
}

// ---- the blow itself

namespace {
// Some thrown weapons scatter one or two sparks. The first random word is returned.
u16 scatterSparks(Game &g, u8 picture) {
    auto spark = [&] {
        Creature &s = sparkAhead(g);
        s.kind = 0x10; s.picture = picture; s.action = 0; s.wait = 3; s.program = 7;
        u16 r = randomWord(g);
        s.place.x += (r >> 8 & 2) - 1;
        s.place.y += (r & 2) - 1;
        return r;
    };
    u16 first = spark();
    if (first >= 0x6000) spark();
    return first;
}

u16 swingPower(const Game &g, Hand hand, const Slot *weapon) {
    u16 p = g.hero.strength;
    if (g.kind == 2) {                        // stronger with both hands and without a weapon, and may be furious
        if (hand == Hand::Both) p += p >> 1;
        else if (!weapon) p -= p >> 3;
        if (g.fury) p += p >> 2;
        if (g.powerTime) p += p >> 1;
    } else if (hand == Hand::Both) p += (p >> 2) + (g.powerTime ? p >> (g.kind == 3 ? 1 : 3) : 0);
    else {
        if (!weapon) p -= p >> 2;
        if (g.powerTime) p += p >> 1;
    }
    if (hand == Hand::Both) return p + (u16(g.bonusRight + g.bonusLeft) >> 1);
    return p + (hand == Hand::Left ? g.bonusLeft : g.bonusRight);
}

Sound blowSound(const Game &g, bool armed, bool heavy) {
    const Sound plain = heavy ? Sound{6, 2} : Sound{5, 1}, bare = armed ? plain : Sound{5, 0x2E};
    const u8 s = g.swing;
    switch (g.kind) {
    case 0: return s == 2 ? Sound{5, 0x2F} : s == 5 ? Sound{5, 0x20} : bare;
    case 1: return s == 2 ? Sound{5, 0x2F} : s == 3 ? Sound{5, 0x17} : s == 4 || s == 5 ? Sound{5, 0x21} : bare;
    case 2:
        switch (s) {
        case 3: return {5, 0x20};
        case 2: case 4: case 5: case 7: case 8: case 13: return {5, 0x2F};
        case 16: case 17: return plain;
        default: return bare;
        }
    case 3: return s == 2 ? Sound{5, 0x2F} : s == 7 ? Sound{9, 0x29} : !armed ? bare : s < 7 ? Sound{6, 2} : Sound{5, 1};  // not by the weight of the hit
    case 4: return s == 1 ? Sound{5, 2} : plain;
    case 5: return s == 4 ? Sound{6, 2} : plain;
    case 6: return s == 2 || s == 3 ? Sound{5, 0x21} : plain;
    case 7: return s == 2 ? Sound{5, 0x2F} : s == 3 ? Sound{5, 0x0C} : bare;
    case 8: return s == 3 ? Sound{6, 2} : plain;
    default: return plain;
    }
}
}

// staleHeavy only matters if the blow cannot land (target already dead, or no power at all):
// then the sound follows a leftover of the calculation before it.
void heroSwing(Game &g, Hand hand, Creature &victim, bool staleHeavy) {
    Slot *weapon = hand == Hand::Left ? &g.leftHand : hand == Hand::Right ? &g.rightHand : nullptr;
    if (weapon && weapon->empty()) weapon = nullptr;

    u16 power = swingPower(g, hand, weapon);
    if (hand == Hand::Both) staleHeavy = u16(g.bonusRight + g.bonusLeft) >> 9 & 1;
    else if (g.powerTime) staleHeavy = false;
    g.swingWeapon = weapon ? g.address(weapon) : 0;
    const u8 thrown = (weapon ? weapon : &g.noWeapon)->item;
    if ((g.kind == 0 || g.kind == 10) && thrown == ThrownSword) staleHeavy = scatterSparks(g, 1) >> 8 & 1;
    if (g.kind == 3 && thrown == ThrownClaw) staleHeavy = scatterSparks(g, 3) >> 8 & 1;

    Hit hit = strike(g, g.hero, victim, power + g.swingExtra);
    if (g.kind == 2) g.swingExtra = 0;
    Sound s = blowSound(g, weapon, hit == Hit::None ? staleHeavy : hit == Hit::Heavy);
    playSound(g, s.id, s.priority);

    g.wear = g.outcome;                       // blocked blows cost 2 uses, blows on the untouchable 3
    if (weapon && weapon->uses != Endless && !(g.kind == 1 && g.keepWeapon)) wearItem(g, *weapon);
    g.wear = g.outcome = u8(Outcome::Normal);
    if (g.kind == 1) g.keepWeapon = 0;
}

void heroSwing(Game &g, Hand hand, bool staleHeavy) {
    if (Creature *victim = victimAhead(g)) heroSwing(g, hand, *victim, staleHeavy);
}

// ---- spells and shots of the heroes

namespace {
Creature &shoot(Game &g, const Creature &like, u8 facing, u16 power, u8 picture, u8 program) {
    Creature &e = newEffect(g, like);
    e.place = e.target = g.hero.place;
    e.facing = facing;
    e.setPower(power);
    e.picture = picture;
    e.program = program;
    return e;
}
void launch(Game &g, Creature &e, int quarters) { while (quarters--) advance(g, e, 0); }

u16 magicPower(const Game &g) {
    u16 p = g.hero.intellect + g.magicBonus;
    return p & 0x8000 ? 0 : p;
}

bool pay(Game &g, u16 cost) {
    if (g.hero.magic < cost) { playSound(g, 0x24, 5); g.out->message(NoMana); return false; }
    g.hero.magic -= cost;
    return true;
}

void wearRight(Game &g) { if (g.rightHand.uses != Endless) wearItem(g, g.rightHand); }

// A row of flames up to the next cliff, seven squares at the most. The first one may look different.
void flameRow(Game &g, u16 power, bool withHead) {
    Creature &h = g.hero;
    h.target = h.place;
    for (int i = withHead ? 0 : 1; i < 7; i++) {
        if (cliffAhead(g, h, h.facing)) break;
        squareAhead(g, h, h.facing, h.place);
        Creature &e = shoot(g, g.beamTemplate, h.facing, power, i ? 2 : 0, 6);
        e.wait = 7;
        if (i) e.action = 0;
        e.traits |= TeachesHero | IsMagic;
    }
    h.place = h.target;
}

// ---- how a blow begins

struct Look { u8 picture = Weapon, swing = 0; };

void begin(Game &g, Look look) { g.hero.picture = look.picture; g.swing = look.swing; }

// Someone standing sideways can be seized: it turns to the hero and is held.
Creature *seizable(Game &g, bool free) {
    Creature *v = victimAhead(g);
    const u8 f = g.hero.facing;
    return v && free && !(v->action & 0x3F) && v->picture == 0 && v->facing != f && v->facing != opposite(f) ? v : nullptr;
}
void seize(Game &g, Creature &v, u8 how) {
    v.facing = opposite(g.hero.facing);
    v.action = how << 3;
    v.wait = 0;
    g.hero.caster = g.address(&v);
    g.hero.state |= Posing;
}

void aresBegins(Game &g) {
    const u16 style = g.fightStyle;
    Look look;
    switch (style) {
    case 0: if (randomWord(g) <= 0x4000) look = {g.swings[0].picture, g.swings[0].swing}; break;
    case 1: {
        u16 r = randomWord(g);
        if (g.leftHand.item != 0xFF && r < 0x2000) look = {g.swings[1].picture, g.swings[1].swing};
        else if (skilled(g)) look = {g.swings[4].picture, g.swings[4].swing};
        break;
    }
    case 2: {
        u16 r = randomWord(g);
        if (r < 0x4000) look = {g.swings[2].picture, g.swings[2].swing};
        else if (g.rightHand.item == 0xFF || r >= 0xC000) look = {0x38, 3};
        break;
    }
    case 3: case 6: if (skilled(g)) look = {g.swings[style].picture, g.swings[style].swing}; break;
    }
    begin(g, look);
}

// The second hero fights with staffs that cast.
void staffBegins(Game &g) {
    Creature &h = g.hero;
    const u16 power = magicPower(g);
    const u8 staff = g.rightHand.item;
    Creature *v = victimAhead(g);
    if (staff == 0x25) {
        flameRow(g, power + (power >> 1), true);
        playSound(g, 0x35, 5);
        return begin(g, {0x1E, 7});
    }
    if (staff == 0x24) {                      // only keeps the enemy busy; without one, nothing is begun
        if (v) { v->wait += 4; begin(g, {Weapon, 6}); }
        return;
    }
    if (v) return begin(g, {Weapon, 6});
    if (g.rightHand.uses == 1) {              // the last use is kept for guarding
        h.state |= Guarding;
        h.picture = Resting8;
        h.action &= 0xC0;
        return;
    }
    auto cast = [&](u16 power, u8 picture, u8 program, int quarters, Sound sound) {
        Creature &e = shoot(g, g.beamTemplate, h.facing, power, g.beamTemplate.picture, g.beamTemplate.program);
        e.traits |= TeachesHero | IsMagic;
        wearRight(g);
        e.picture = picture;
        e.program = program;
        launch(g, e, quarters);
        playSound(g, sound.id, sound.priority);
        begin(g, {0x1C, 7});
    };
    switch (staff) {
    case 0x1F: g.quakeTime = 6; wearRight(g); return begin(g, {0x1C, 8});
    case 0x20: return cast(power + (power >> 2), 0, 8, 1, {5, 0x0F});
    case 0x21: cast(power + (power >> 2), 6, 3, 2, {6, 0x0B}); h.action = (h.action & 0xC0) | 0x0C; return;
    case 0x22: return cast(power + (power >> 1), 3, 9, 2, {5, 0x0F});
    case 0x23:
        flameRow(g, power, false);
        playSound(g, 0x0C, 4);
        wearRight(g);
        return begin(g, {0x1E, 7});
    }
    begin(g, {Weapon, 6});
}

void secondHeroBegins(Game &g) {
    if (Creature *v = victimAhead(g); v && (v = seizable(g, v->condition & Light))) {
        seize(g, *v, Held);
        return begin(g, {0x38, 3});
    }
    if (g.fightStyle == 0) return begin(g, random8(g) >= 0xC0 ? Look{0x34, 2} : Look{});
    if (g.fightStyle != 1) return staffBegins(g);
    bool well = skilled(g);
    if (well) g.hero.state |= Posing;
    begin(g, well ? Look{0x30, 5} : Look{Weapon, 4});
}

void thirdHeroBegins(Game &g) {
    Creature &h = g.hero;
    const u16 style = g.fightStyle;
    if (style == 1 || style == 3) {
        u8 swing = style == 1 ? 9 : 11;
        return begin(g, skilled(g) ? Look{0x30, u8(swing + 1)} : Look{Weapon, swing});
    }
    Creature *v = victimAhead(g);
    if (!v) {
        if (g.rightHand.item >= 0x2D && g.rightHand.item <= 0x2F) return begin(g, {Weapon, 16});
    } else if (seizable(g, true)) {
        if (style != 4 && g.fury && v->condition & Gentle) {
            v->facing = opposite(h.facing);
            v->action = 0;
            v->wait = 11;
            h.state |= Posing;
            return begin(g, {0x31, 17});
        }
        if (v->condition & Light) { seize(g, *v, Thrown); return begin(g, {0x31, 3}); }
    }
    const bool strong = g.button == 2;
    if (style == 4) return begin(g, strong ? Look{0x34, 15} : Look{Weapon, 14});
    if (strong && style == 0) return begin(g, {0x38, 5});
    if (strong && style == 2 && !v) { h.action = (h.action & 0xF8) | 4; return begin(g, {0x38, 6}); }
    begin(g, random8(g) >= 0xC0 ? Look{0x34, 2} : Look{});
}

// Over the enemy's head and back at it from behind, if there is room to land.
bool strikeFromBehind(Game &g) {
    Creature &h = g.hero, *v = victimAhead(g);
    if (!v || g.aiming || v->action & 0x3F || v->picture || v->facing == h.facing || v->facing == opposite(h.facing)
        || !(v->condition & Gentle) || v->flags & Tall) return false;
    const Place landing = place(word(place(g.targetPlace) + square(g.steps[h.facing & 3])) >> 2);
    Trap ignored;
    const u8 height = g.ground[landing.x * 32 + landing.y] >> 2;
    if (g.out->mapTrap(h, height, word(landing), ignored)) return false;
    h.action &= 0xC0;
    const Place from = h.place;
    leap(g, h, 0);
    if (!(h.action & 3)) return false;
    v->wait += 6;
    h.caster = g.address(v);
    h.place = from;
    h.action |= 8;
    begin(g, {0x30, 9});
    return true;
}

void fourthHeroBegins(Game &g) {
    Creature &h = g.hero;
    if (g.fightStyle <= 1) return begin(g, random8(g) >= 0xC0 ? Look{0x34, 2} : Look{});
    if (g.fightStyle <= 3) return begin(g, g.target ? Look{Weapon, 3} : Look{0x30, 4});
    if (strikeFromBehind(g)) return;
    h.action = (h.action & 0xC0) | 9;
    begin(g, {Weapon, 5});
}

// The forms have one blow, sometimes a better one, and a special one on the other button.
void formBegins(Game &g) {
    Creature &h = g.hero;
    const bool special = g.button == 2;
    auto fromStart = [&](Look look) { h.action &= 0xF8; begin(g, look); };
    switch (g.kind) {
    case 5:
        if (!special) return random8(g) <= 0x40 ? fromStart({0x34, 2}) : begin(g, {});
        if (pay(g, (h.intellect >> 3) + 1)) fromStart({0x38, 3});
        return;
    case 6:
        if (special) {
            const u16 cost = (h.intellect >> 2) + 1;
            if (h.magic < cost) { h.action &= 0xC0; return; }
            h.magic -= cost;
            return begin(g, {0x28, 4});
        }
        if (g.target) return begin(g, randomWord(g) <= 0x4000 ? Look{0x30, 1} : Look{});
        return begin(g, randomWord(g) <= 0x4000 ? Look{0x38, 3} : Look{0x34, 2});
    case 7:
        if (special) return fromStart({0x38, 3});
        if (skilled(g)) { h.state |= Posing; return begin(g, {0x34, 2}); }
        return begin(g, {});
    case 8: {
        if (special) return fromStart({0x38, 2});
        u8 luck = u8(randomWord(g));
        return begin(g, luck > 0x80 ? Look{} : luck > 0x40 ? Look{0x30, 0} : Look{0x3C, 1});
    }
    case 9: return begin(g, special ? Look{0, 2} : Look{});
    case 10:
        if (skilled(g)) { h.state |= Posing; return begin(g, {0x30, 1}); }
    }
    begin(g, {});
}
}

void startAttack(Game &g, Creature &hero) {
    u8 phase = g.kind == 4 || g.kind == 6 ? 0 : g.kind == 5 ? 2 : 1;
    hero.action = (hero.action & 0xC0) | Striking << 3 | phase;
    switch (g.kind) {
    case 0: return aresBegins(g);
    case 1: return secondHeroBegins(g);
    case 2: return thirdHeroBegins(g);
    case 3: return fourthHeroBegins(g);
    default: return formBegins(g);
    }
}

// ---- the frames of a blow

namespace {
void rest(Game &g, u8 picture) {
    Creature &h = g.hero;
    h.action &= 0xC0;
    h.picture = picture;
    h.state &= ~Posing;
    if (g.kind == 2) g.fury = 0;
    if (g.equipmentChanged) { g.equipmentChanged = 0; refreshEquipment(g); }
}
void rest(Game &g) { rest(g, g.kind == 1 && g.swing == 7 ? 0 : Resting8); }

void right(Game &g) { heroSwing(g, Hand::Right, false); }
void left(Game &g) { heroSwing(g, Hand::Left, false); }
void both(Game &g) { heroSwing(g, Hand::Both, false); }
void extra(Game &g, int shift) { g.swingExtra = g.hero.strength >> shift; }

void setPhase(Game &g, u8 mask, u8 phase) { g.hero.action = (g.hero.action & ~mask) | phase; }

// The next phase of a blow. False: it was the last, and the hero rests.
bool nextPhase(Game &g, u8 count, u8 &phase) {
    phase = (g.hero.action + 1) & (count - 1);
    if (phase == 0) { rest(g); return false; }
    setPhase(g, count - 1, phase);
    return true;
}
// Phases of eight that are written over four: phase 0 would become 4, but a blow ends before.
u8 longPhase(Game &g) {
    u8 phase = (g.hero.action + 1) & 7;
    setPhase(g, 3, phase);
    return phase;
}
u8 countPhase(Game &g) {
    u8 phase = (g.hero.action + 1) & 7;
    setPhase(g, 7, phase);
    return phase;
}
void nextPicture(Game &g) { g.hero.picture++; g.hero.state |= Posing; }

// With an unlimited weapon in the right hand a hero's blow is always followed by a second one.
bool followUp(Game &g, u8 chance, u8 phase) {
    if ((!g.hasStyles() || g.rightHand.uses != Endless) && random8(g) < chance) { rest(g); return false; }
    setPhase(g, 3, phase);
    g.swing = 1;
    g.hero.picture++;
    return true;
}

Creature &wave(Game &g, u8 picture) {
    Creature &e = sparkAhead(g);
    e.picture = picture;
    e.action = 0;
    advance(g, e, 0);
    return e;
}

// Someone caught by the end of a jump is thrown up in the air.
void tossUp(Game &g, Creature &v) {
    if (v.action & 7 || !(v.condition & Light) || !settled(v)) return;
    v.facing = opposite(g.hero.facing);
    v.action = Thrown << 3 | 2;
    v.wait = 3;
    v.picture = 4;
}
void shove(Game &g, Creature &v) {
    if (!(v.action & 7) && settledAndGentle(v)) knock(g, v, g.hero.facing);
}

// The blow also reaches the square behind an empty one.
void reachingBlow(Game &g) {
    if (g.target) return right(g);
    Creature &h = g.hero;
    h.target = h.place;
    if (cliffAhead(g, h, h.facing)) { h.place = h.target; return; }
    squareAhead(g, h, h.facing, h.place);
    Creature *v = creatureOver(g, h);
    if (!v) v = creatureAhead(g, h, h.facing);
    h.place = h.target;
    if (v) heroSwing(g, Hand::Right, *v, false);
}

// Part of a jump that ends in a blow; true on landing.
bool flying(Game &g, int quarters, u8 landingPicture) {
    Creature &h = g.hero;
    launch(g, h, quarters);
    h.state &= ~Posing;
    if (h.picture == FallingPicture) return false;
    h.state |= Posing;
    h.picture = landingPicture;
    return (h.action & 3) == 0;
}
bool walking(Game &g, u8 turn, u8 landingPicture) {
    Creature &h = g.hero;
    step(g, h, turn);
    step(g, h, turn);
    h.state &= ~Posing;
    if (h.picture == FallingPicture) return false;
    h.state |= Posing;
    h.picture = landingPicture;
    return (h.action & 3) == 0;
}
void landingBlow(Game &g, void (*blow)(Game &)) {
    lookAhead(g, g.hero);
    if (!g.target) return;
    tossUp(g, *victimAhead(g));
    extra(g, 2);
    blow(g);
}

void aresFrame(Game &g) {
    Creature &h = g.hero;
    const u16 style = g.fightStyle;
    u8 p;
    // The wave of a long weapon; with the longest one it pushes the enemy back.
    auto waveBlow = [&](u8 picture) {
        wave(g, picture);
        lookAhead(g, h);
        if (style == 6) {
            Creature *v = victimAhead(g);
            if (!v || v->life == 0) return;
            if (!(v->state & Guarding) && settledAndGentle(*v)) knock(g, *v, h.facing);
        }
        extra(g, 2);
        right(g);
    };
    switch (g.swing) {
    case 0:
        p = (h.action + 1) & 3;
        if (p == 0) {
            u8 s = u8(style);
            if (s == 1 || s == 2 || s == 3 || s == 6) rest(g); else followUp(g, 0xC0, 1);
            return;
        }
        setPhase(g, 3, p);
        nextPicture(g);
        if (p == 3) right(g);
        return;
    case 1:
        h.picture++;
        if (!nextPhase(g, 4, p)) return;
        h.state |= Posing;
        if (p != 3) { if (u8(style) == 0 || u8(style) == 5) left(g); }
        else if (u8(style) == 4) left(g);
        else rest(g);
        return;
    case 2:
        p = longPhase(g);
        nextPicture(g);
        if (p == 3) both(g); else if (p >= 5) rest(g);
        return;
    case 3:
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (p == 3) left(g);
        return;
    case 4:
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if ((p == 2 && style == 3) || (p == 3 && style == 6)) waveBlow(0x37);
        return;
    case 5:
        if (!(h.action & 4)) return rest(g);
        if (!flying(g, 2, 0x3D)) return;
        h.action &= ~4;
        return landingBlow(g, both);
    case 6:
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (p == 3) waveBlow(0x33);
        return;
    }
}

void secondHeroFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    switch (g.swing) {
    case 0:
        p = (h.action + 1) & 3;
        if (p == 0) { followUp(g, 0xE0, 1); return; }
        setPhase(g, 3, p);
        nextPicture(g);
        if (p == 3) right(g);
        return;
    case 1:
        h.picture++;
        if (!nextPhase(g, 4, p)) return;
        h.state |= Posing;
        if (p == 2) left(g); else rest(g);
        return;
    case 2:
        p = longPhase(g);
        nextPicture(g);
        if (p == 3) both(g); else if (p >= 5) rest(g);
        return;
    case 3: {                                 // holds the enemy and strikes it again and again
        p = (h.action + 1) & 7;
        if (p == 0 || doing(g.creatureAt(h.caster)) != Held) return rest(g);
        auto pummel = [&] { if (g.target) { g.keepWeapon = 1; right(g); } };
        const bool raised = h.picture & 1;
        if (p == 1) return;
        if (p == 2) { h.picture++; h.wait = 1; }
        else if (p == 3) { h.picture++; setPhase(g, 7, p); return pummel(); }
        else if (raised == (p == 7)) { h.picture++; return pummel(); }
        else h.picture = p == 7 ? 0x3C : h.picture - 1;
        setPhase(g, 7, p);
        return;
    }
    case 4:
        p = countPhase(g);
        h.picture++;
        if (p == 5) return rest(g);
        if (p != 3) { h.state &= ~Posing; return; }
        wave(g, 0x36);
        h.state |= Posing;
        return reachingBlow(g);
    case 5:
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (p != 2) return;
        wave(g, 0x37);
        extra(g, 2);
        return reachingBlow(g);
    case 6:
        if (!nextPhase(g, 4, p)) return;
        h.picture++;
        if (p != 2) return;
        h.state |= Posing;
        return right(g);
    case 7:
        h.picture ^= 1;
        nextPhase(g, 8, p);
        return;
    case 8:                                   // the ground shakes: everyone in sight loses 1 to 4
        if (g.quakeTime & 1)
            for (Creature *c = g.creatures + 1; c < g.creatures + 32; c++) {
                if (c->flags & (Free | Object) || !onScreen(g, c->place) || c->life == 0) continue;
                c->state |= WasHit;
                u16 loss = (randomWord(g) & 3) + 1;
                c->life = c->life > loss ? c->life - loss : 0;
            }
        h.picture ^= 1;
        playSound(g, 0x0E, 6);
        if (!(--g.quakeTime & 0x80)) return;
        g.quakeTime = 0;
        h.action = (h.action & 0xC0) | 0x33;
        return;
    case 9: {                                 // staggers back and forth while the world waits
        const Place end = h.target;
        for (int i = 32; i; i--) {
            g.worldPause = 6;
            if (i > 0x18 || i <= 8) {
                h.action &= 0xFC;
                g.quietMove = 1;
                advance(g, h, i > 0x18 ? 0 : 2);
                g.quietMove = 0;
            }
            h.picture = 0x3F;
            g.out->drawFrame();
            g.out->waitFrame();
        }
        h.target = end;
        return rest(g);
    }
    }
}

void thirdHeroFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    // The jumps start on the spot: bit 2 of the action is set until the hero leaves the ground.
    auto windUp = [&](u8 picture, u8 last) {
        h.action++;
        h.picture = (h.action & 3) + picture;
        if (h.picture != last) return false;
        h.action &= 0xF8;
        return true;
    };
    switch (g.swing) {
    case 0:
        p = (h.action + 1) & 3;
        if (p == 0) {
            if (g.fightStyle == 1) return rest(g);
            if (followUp(g, 0xC0, 1)) h.state &= ~Posing;
            return;
        }
        setPhase(g, 3, p);
        nextPicture(g);
        if (p == 3) right(g);
        return;
    case 1:
        h.picture++;
        p = (h.action + 1) & 3;
        if (p == 3) return rest(g);
        h.state |= Posing;
        setPhase(g, 3, p);
        if (p == 2) left(g);
        return;
    case 2:
        p = countPhase(g);
        nextPicture(g);
        if (p == 4) both(g); else if (p == 5) rest(g);
        return;
    case 3:                                   // a throw
        p = countPhase(g);
        if (doing(g.creatureAt(h.caster)) != Thrown) return rest(g);
        h.picture++;
        if (p == 4) { h.picture = 0x2B; return; }
        h.wait = p == 3 ? 2 : 1;
        if (p == 3) { extra(g, 2); both(g); } else if (p != 2) rest(g);
        return;
    case 4:
        if (h.action & 4) {
            if (!windUp(0x3B, 0x3E)) return;
            launch(g, h, 2);
            h.state |= Posing;
            h.picture = 0x3E;
        } else if (h.action & 3) {
            if (flying(g, 2, 0x3E)) landingBlow(g, both);
        } else if (h.picture == 0x38) rest(g);
        else h.picture = 0x38;
        return;
    case 5:
        p = countPhase(g);
        nextPicture(g);
        h.wait = 1;
        if (p == 5) return rest(g);
        if (p == 4) { h.picture = 0x38; h.wait = 0; }
        if (p == 2) { extra(g, 2); both(g); }
        return;
    case 6:
        if (h.action & 4) {
            if (!windUp(0x38, 0x3A)) return;
            step(g, h, 0);
            step(g, h, 0);
            h.state |= Posing;
            h.picture = 0x3A;
        } else if (!(h.action & 3)) rest(g);
        else if (walking(g, 0, 0x3B)) landingBlow(g, both);
        return;
    case 7: {
        if (!(h.action & 4)) return rest(g);
        const u8 picture = h.picture;
        leap(g, h, 0);
        h.state &= ~Posing;
        if (h.picture == FallingPicture) return;
        h.picture = picture + 1;
        h.state |= Posing;
        if (h.action & 3) return;
        h.action &= ~4;
        h.picture--;
        return landingBlow(g, both);
    }
    case 8:
        if (!(h.action & 4)) return rest(g);
        if (!flying(g, 2, h.picture + 1)) return;
        h.action &= ~4;
        return landingBlow(g, both);
    case 9: case 10: {
        const bool first = g.swing == 9;
        p = countPhase(g);
        nextPicture(g);
        if (p == 3 && first) { wave(g, 0x36); right(g); }
        if ((p == 4 && first) || p == 6) rest(g, 0);
        if (p != 5) return;
        if (first) return rest(g);
        wave(g, 0x37);
        extra(g, 2);
        return right(g);
    }
    case 11: case 12: {
        const bool first = g.swing == 11;
        if (((h.action + 1) & 7) == 5) return rest(g);
        p = countPhase(g);
        nextPicture(g);
        if (p == 3 && first) right(g);
        if (p != 4) return;
        if (first) return rest(g);
        wave(g, 0x2F);
        extra(g, 2);
        return right(g);
    }
    case 13:
        p = h.action & 3;
        if (h.action & 4) {
            h.state &= ~Posing;
            if (p != 3) { setPhase(g, 3, p + 1); h.picture = p + 1 + 0x36; return; }
            finishStep(g, h);
            if (h.picture != FallingPicture) rest(g, 0x39);
            return;
        }
        step(g, h, p);
        if (p == 1) { h.picture = 0x35; return; }
        step(g, h, p);
        h.action = (h.action & 0xC0) | 0x0C;
        h.picture = 0x36;
        h.state |= Posing;
        lookAhead(g, h);
        if (!g.target) return;
        shove(g, *victimAhead(g));
        extra(g, 1);
        return left(g);
    case 14:
        p = countPhase(g);
        nextPicture(g);
        if (p == 3) right(g); else if (p == 5) rest(g);
        return;
    case 15: {                                // throws three stones that count as magic
        p = countPhase(g);
        h.picture++;
        if (p == 2) { wave(g, 0x3B); h.state |= Posing; return; }
        if (p == 6) return rest(g);
        if (p < 3 || p > 5) return;
        if (p == 3) playSound(g, 0x36, 5);
        Creature &e = sparkAhead(g);
        e.action = 0;
        e.kind = 0x10;
        e.picture = p - 3;
        e.program = 10;
        const u16 half = (h.intellect + (h.intellect >> 1));
        e.setPower(half + (h.intellect >> 2));
        e.traits |= TeachesHero | IsMagic;
        return;
    }
    case 16: {                                // the weapon itself is thrown, and comes back
        h.state &= ~Posing;
        p = (h.action + 1) & 3;
        if (p == 0) return rest(g);
        setPhase(g, 7, p);
        if (p == 1) return;
        h.picture = 0x26 + p;
        if (p != 3) return;
        h.state |= Posing;
        Creature &e = newCompanion(g, g.boltTemplate);
        e.place = e.target = h.place;
        e.picture = 0x0C;
        e.wait = 8;
        e.pace = 0;
        e.program = 0;
        e.setPower(h.strength + (h.strength >> 2) + g.bonusRight);
        e.facing = h.facing;
        launch(g, e, 2);
        g.rightHand.bonus = g.rightHand.extra = 0xFF;
        e.caster = g.rightHand.item | g.rightHand.uses << 8;
        g.rightHand.item = g.rightHand.uses = 0xFF;
        refreshEquipment(g);
        g.out->drawInventory();
        return;
    }
    case 17: {                                // a flurry on an enemy that cannot fall
        h.state |= Posing;
        const u8 picture = h.picture + 1;
        switch (picture) {
        case 0x38: return rest(g);
        case 0x31:
            h.picture = 0x34;
            if (h.action & 4) return;
            h.action |= 4;
            if (u8(randomWord(g)) <= 0x40) h.picture = 0x2D;
            return;
        case 0x32: {
            h.picture = 0x0A;
            h.wait = 2;
            Creature &e = sparkAhead(g);
            e.picture = 0x0B;
            e.wait = 3;
            return;
        }
        case 0x0B: h.picture = 0x2D; return;
        }
        h.picture = picture;
        if (picture == 0x2E) right(g);
        if (picture == 0x30) left(g);
        if (picture != 0x36) return;
        lookAhead(g, h);
        if (!g.target) return;
        shove(g, *victimAhead(g));
        extra(g, 2);
        return both(g);
    }
    }
}

void fourthHeroFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    switch (g.swing) {
    case 0:
        p = (h.action + 1) & 3;
        if (p == 0) { followUp(g, 0xC0, 1); return; }
        setPhase(g, 3, p);
        nextPicture(g);
        if (p == 3) right(g);
        return;
    case 1:
        h.picture++;
        if (!nextPhase(g, 4, p)) return;
        h.state |= Posing;
        if (p == 2) left(g); else rest(g);
        return;
    case 2:
        p = longPhase(g);
        nextPicture(g);
        if (p == 3) both(g); else if (p >= 5) rest(g);
        return;
    case 3:
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (p == 3) right(g);
        return;
    case 4:
        p = longPhase(g);
        nextPicture(g);
        if (p == 3) { wave(g, 0x36); reachingBlow(g); }
        else if (p == 4) h.state &= ~Posing;
        else if (p == 5) rest(g);
        return;
    case 5:
        p = countPhase(g);
        nextPicture(g);
        if (p == 2) right(g);
        else if (p == 4) { if (random8(g) >= 0x80) { extra(g, 3); right(g); } else rest(g); }
        else if (p == 5) h.state &= ~Posing;
        else if (p == 6) rest(g);
        return;
    case 6:                                   // an eighth of the life for a storm in all directions
        if (!nextPhase(g, 8, p)) return;
        h.picture++;
        if (p == 6) h.wait = 2;
        if (p == 7) rest(g);
        if (p != 2) return;
        playSound(g, 0x0C, 6);
        harm(g, h, h.lifeMax >> 3);
        h.state &= ~(WasHit | HitHard);
        if (h.life == 0) h.life = 1;
        playSound(g, 0x37, 10);
        for (int i = 0; i < 4; i++) {
            Creature &e = shoot(g, g.boltTemplate, i ? (h.facing + i) & 3 : h.facing, h.strength + h.intellect + 20, 0x16, 0x11);
            e.action = 0x10;
            e.wait = 4;
            launch(g, e, 2);
        }
        return;
    case 7:
        p = (h.action + 1) & 3;
        if (p == 0) return rest(g);
        setPhase(g, 7, p);
        if (p == 3 || !g.target) return;
        shove(g, *victimAhead(g));
        g.swingExtra = h.intellect >> 1;
        h.wait = 2;
        return both(g);
    case 8: {                                 // whirls three weapons about
        p = h.action & 3;
        if (p == 1) { h.picture = 0x2B; setPhase(g, 7, 2); }
        if (++h.picture == 0x31) {
            p = (h.action + 1) & 3;
            if (p == 0) return rest(g);
            h.picture = 0x2D;
            setPhase(g, 7, p);
        }
        const bool start = h.picture == 0x2C;
        if (start) h.state &= ~Posing; else h.state |= Posing;
        for (u8 turn : {0, 1, 3}) {
            u8 direction = (h.facing + turn) & 3;
            const Place d = g.steps[direction];
            Creature &e = newEffect(g, g.beamTemplate);
            e.place = place(g.targetPlace) + square(d);
            if (!start) e.place = place(g.targetPlace) + d + d + d;
            e.target = {0, 0};
            e.facing = opposite(direction);
            e.picture = (h.picture & 1) + 1;
            e.kind = 0x10;
            e.program = e.wait = 1;
            if (start) e.state |= HitHard;
        }
        if (h.picture == 0x2D || h.picture == 0x2F) { extra(g, 2); right(g); }
        return;
    }
    case 9: {                                 // over the enemy and back; images follow
        const Place d = g.steps[h.facing & 3], back = g.steps[opposite(h.facing) & 3];
        auto images = [&](int n) {
            Place p = h.place;
            while (n--) {
                Creature &e = newEffect(g, g.boltTemplate);
                e.place = p = p + back;
                e.facing = h.facing;
                e.kind = 0;
                e.picture = 0x34;
                e.program = e.wait = 1;
            }
        };
        h.wait = 0;
        p = countPhase(g);
        switch (p) {
        case 2: h.picture = 8; h.place = h.place + d; return;
        case 3:
            h.picture = 0x34;
            h.place = h.place + d + d;
            images(1);
            g.swingExtra = h.strength + (h.strength >> 1);
            g.target = h.caster;
            return heroSwing(g, Hand::Right, back.x & 1);
        case 4: h.picture = 0x34; h.place = h.place + square(d); return images(3);
        case 5: h.picture = 0x34; h.place = h.place + d; return images(1);
        case 6: h.picture = 8; h.wait = 2; return;
        }
        g.heroMoved = 1;
        g.heroStill = 0;
        finishStep(g, h);
        if (h.picture != FallingPicture) rest(g);
        return;
    }
    }
}

void fourthFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    if (g.swing == 0) {
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (p == 2) right(g);
        return;
    }
    if (!(h.action & 4)) { h.wait = 1; return rest(g, 0x35); }
    p = h.action & 3;
    advance(g, h, 0);
    if (h.picture == FallingPicture) return;
    h.picture = p + 0x30;
    if (h.action & 3) {
        Creature &e = newEffect(g, h);
        e.picture += 8;
        e.action = 0;
        e.program = e.wait = 1;
        return launch(g, e, 2);
    }
    h.action &= ~4;
    landingBlow(g, both);
}

void fifthFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    switch (g.swing) {
    case 0:
        p = (h.action + 1) & 3;
        if (p == 0) {
            if (random8(g) < 0xC0) return rest(g);
            setPhase(g, 3, 2);
            g.swing = 1;
            h.picture = 0x30;
            return;
        }
        setPhase(g, 3, p);
        h.picture = p + 0x2A;
        h.state |= Posing;
        if (p == 3) right(g);
        return;
    case 1:
        h.picture++;
        if (!nextPhase(g, 4, p)) return;
        h.state |= Posing;
        return left(g);
    case 2:
        p = (h.action + 1) & 7;
        if (p == 0) return rest(g);
        setPhase(g, 3, p);
        h.picture++;
        h.state &= ~Posing;
        if (p == 1 || p == 3) { h.state |= Posing; both(g); }
        return;
    case 3:
        if (!nextPhase(g, 4, p)) return;
        h.picture++;
        h.state &= ~Posing;
        if (p == 1 || p == 3) {
            h.state |= Posing;
            Creature &e = shoot(g, g.beamTemplate, h.facing, h.strength, g.beamTemplate.picture, 3);
            e.flags |= Passive;
            launch(g, e, 2);
            playSound(g, 0x0C, 4);
        }
        return;
    case 4:
        if (!(h.action & 4)) return rest(g);
        if (!flying(g, 2, 0x3D)) return;
        h.action &= ~4;
        lookAhead(g, h);
        extra(g, 2);
        return both(g);
    }
}

void sixthFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    if (g.swing == 1) h.picture++;
    if (g.swing == 4) {                       // a shot that comes back
        p = (h.action + 1) & 3;
        setPhase(g, 3, p);
        if (p == 2) return rest(g);
        h.picture = 0x29;
        playSound(g, 0x23, 5);
        Creature &e = newCompanion(g, g.beamTemplate);
        e.place = e.target = h.place;
        e.picture = e.program = 0;
        e.setPower(h.strength + g.bonusRight);
        e.facing = h.facing;
        return launch(g, e, 2);
    }
    if (!nextPhase(g, 4, p)) return;
    h.state |= Posing;
    if (g.swing != 1) h.picture++;
    if (p != 3) return;
    switch (g.swing) {
    case 0: return right(g);
    case 1:
        if (Creature *v = victimAhead(g)) {
            if (v->life && v->condition & Gentle) knock(g, *v, h.facing);
            left(g);
        }
        return;
    case 2: wave(g, 0x3C); return reachingBlow(g);
    case 3: wave(g, 0x3D); extra(g, 2); return reachingBlow(g);
    }
}

void seventhFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p = (h.action + 1) & 3;
    if (g.swing == 0 && p == 0) { followUp(g, 0xC0, 1); return; }
    if (g.swing == 1) h.picture++;
    if (!nextPhase(g, 4, p)) return;
    h.state |= Posing;
    if (g.swing != 1) h.picture++;
    switch (g.swing) {
    case 0: if (p == 3) right(g); return;
    case 1: if (p == 3) left(g); return;
    case 2: if (p == 2) { extra(g, 3); both(g); } return;
    case 3: if (p == 3) { extra(g, 2); left(g); } return;
    }
}

void eighthFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p;
    if (g.swing < 3) {
        if (!nextPhase(g, 4, p)) return;
        nextPicture(g);
        if (g.swing == 0 && p == 2) right(g);
        if (g.swing == 1 && p == 2) left(g);
        if (g.swing != 2) return;
        if (p == 3) h.state &= ~Posing;
        if (p != 2) return;
        wave(g, 0x33);
        g.swingExtra = h.intellect >> 3;
        return left(g);
    }
    if (!(h.action & 4)) {
        if (h.action & 1) return rest(g);
        h.action |= 1;
        h.picture = 0x37;
        h.wait = 1;
        return;
    }
    p = h.action & 3;
    if (p == 0) { flying(g, 2, 0x35); return; }
    if (!walking(g, p, 0x36)) return;
    h.action &= ~4;
    lookAhead(g, h);
    extra(g, 2);
    left(g);
}

// The form that casts: up to four bolts, the more the cleverer.
void fourBolts(Game &g) {
    Creature &h = g.hero;
    h.action = (h.action & 0xC0) | 0x33;
    h.picture = 0x1C;
    playSound(g, 0x0F, 5);
    if (!pay(g, (h.intellect >> 3) + 1) || g.mapNumber == MapWithoutMagic) return rest(g);
    auto bolt = [&](u8 direction) {
        Creature &e = shoot(g, g.beamTemplate, direction, h.intellect, 0, 3);
        e.traits |= TeachesHero | IsMagic;
        launch(g, e, 2);
    };
    const u8 side = (h.facing + 1) & 3;
    bolt(h.facing);
    if (h.intellect >= 10) bolt(side);
    if (h.intellect >= 20) bolt(opposite(side));
    if (h.intellect >= 30) bolt(opposite(h.facing));
    rest(g);
}

// The whirl: he turns once round himself in every frame and strikes at all who stand settled around him. It costs a
// point of magic every second frame and ends with the magic, or with the right button. Meanwhile he can be steered.
void countWhirlStep(Game &g, u8 turn) {
    Creature &h = g.hero;
    const u8 picture = h.picture;
    step(g, h, turn);
    h.picture = picture;
    if (h.action & 3) g.stepsTaken++;
}

void whirl(Game &g) {
    Creature &h = g.hero;
    h.picture ^= 1;
    if (h.picture & 1 && h.magic) h.magic--;
    if (h.action & 3) {
        const u8 picture = h.picture;
        step(g, h, 0);
        h.picture = picture;
        return;
    }
    if (g.struggles) return rest(g);
    auto end = [&] {
        h.picture = 0x3C;
        h.wait = 0;
        h.action = (h.action & 0xF8) | 1;
        g.swing = 5;
    };
    if (!h.magic) return end();
    for (int i = 0; i < 4; i++) {
        h.facing = (h.facing + 1) & 3;
        Creature *v = creatureAt(g, h, h.place + square(g.steps[h.facing]));
        if (!v || v->state & (WasHit | HitHard) || !settled(*v)) continue;
        strike(g, h, *v, u16(h.strength + (h.strength >> 1) + g.bonusRight));
        playSound(g, 2, 5);
        if (v->life && v->condition & Gentle) knock(g, *v, h.facing);
    }
    const Pointer p = playersInput(g);
    if (p.right()) return end();
    if (p.left()) {
        const bool fresh = !p.leftHeld();
        switch (p.region) {
        case 4: case 12: if (fresh) turnBy(g, h, -1); return;
        case 6: case 14: if (fresh) turnBy(g, h, 1); return;
        case 5: case 11: case 20: return countWhirlStep(g, 0);
        case 8: case 15: return countWhirlStep(g, 2);
        case 7: case 16: return countWhirlStep(g, 3);
        case 9: case 17: return countWhirlStep(g, 1);
        }
        return;
    }
    const u8 arrows = g.keys[7];
    if (!(arrows & 0x1C)) { g.commandHeld = 0; return; }
    if (g.commandHeld) return;
    g.commandHeld = 1;
    if (arrows & 0x18) { if (!(arrows & 4)) turnBy(g, h, arrows & 8 ? -1 : 1); return; }
    countWhirlStep(g, 0);
}

void ninthFormFrame(Game &g) {
    Creature &h = g.hero;
    u8 p = (h.action + 1) & 3;
    switch (g.swing) {
    case 0:
        if (p == 0) { followUp(g, 0xD0, 2); break; }
        setPhase(g, 3, p);
        h.picture++;
        if (p == 3) { h.state |= Posing; right(g); }
        break;
    case 1:
        h.picture++;
        if (!nextPhase(g, 4, p)) break;
        h.state |= Posing;
        wave(g, 0x31);
        extra(g, 2);
        right(g);
        break;
    case 2: fourBolts(g); break;
    case 3:
        if (p) { setPhase(g, 3, p); h.picture = p + 0x34; break; }
        h.picture = 0x38;
        h.action &= 0xF8;
        g.swing = 4;
        break;
    case 4: return whirl(g);
    case 5: if (nextPhase(g, 4, p)) h.picture = p + 0x3B; break;
    }
}

void tenthFormFrame(Game &g) {
    u8 p;
    if (!nextPhase(g, 4, p)) return;
    g.hero.picture++;
    if (g.swing == 0) g.hero.state |= Posing;
    if (p != 3) return;
    if (g.swing == 1) { wave(g, 0x33); extra(g, 2); }
    right(g);
}
}

// ---- strength gathered by holding the button, let loose with the other button

namespace {
constexpr u8 MapsWithoutCompany[] = {0x23, 0x24};
constexpr u16 CannotCallHere = 0x7348, FirstFamiliar = 0x84F4;   // four records of looks, 16 bytes each

void moreByQuarter(u16 &v) { v = v + (v >> 2) > 0xFFFF ? 0xFFFF : v + (v >> 2); }
u16 atLeastNothing(u16 v) { return v & 0x8000 ? 0 : v; }

bool roomAhead(Game &g) {
    const u8 height = g.aheadTile >> 8;
    Trap ignored;
    Place ahead;
    squareAhead(g, g.hero, g.hero.facing, ahead);
    if (!g.aheadThing && !g.out->mapTrap(g.hero, height, word(ahead), ignored) && !(height >= 4 && height <= 6) && height < g.walkLimit) return true;
    g.out->message(CannotCallHere);
    return false;
}

void companionLife(const Game &g, Creature &c) {
    const u16 life = g.hero.lifeMax;
    c.life = c.lifeMax = u16(life + (u16(life + 50) >> 1));
}

// The second hero's staffs each call another familiar. Staff 24 instead lets her rush three squares ahead.
void callFamiliar(Game &g) {
    Creature &h = g.hero;
    Slot &staff = g.rightHand;
    const bool rush = staff.item == 0x24;
    if (staff.uses == 1) { g.combo = 0; return; }
    if (rush) {
        const Place from = h.target = h.place;
        bool room = true;
        for (int i = 0; i < 3 && room; i++) {
            Place p;
            if ((room = squareAhead(g, h, h.facing, p)) && i < 2) h.place = p;
        }
        h.place = from;
        if (!room) { g.combo = 0; return; }
    } else if (!roomAhead(g)) return;
    g.combo = 0;
    Creature *made = freeCompanion(g);
    if (!made) return;
    Creature &c = *made = g.shadowTemplate;
    c.facing = h.facing;
    c.place = c.target = c.home = place(g.targetPlace);
    companionLife(g, c);
    c.setPower(atLeastNothing(h.strength + g.bonusRight));
    // the original forgets to clear the upper half, so a strength of 256 and more counts for the magic too
    u16 magic = atLeastNothing((c.power() & 0xFF00 | h.intellect) + g.magicBonus);
    auto setMagic = [&] { c.intellect = u8(magic); c.intellectPart = magic >> 8; };
    setMagic();
    c.defence = g.defenceBonus;
    wearRight(g);
    const u8 item = staff.item;               // it may have broken
    if (item == 0x24) {
        c.picture = 8;
        c.kind = h.kind;
        c.place = h.place;
        c.program = 1;
        c.wait = 2;
        h.action = (h.action & 0xC0) | Striking << 3;
        g.swing = 9;
        return;
    }
    const u8 which = item >= 0x20 && item <= 0x22 ? item - 0x1F : 0;
    c.program = 0;
    c.wait = 1;
    c.pace = which;
    c.unknown2C = FirstFamiliar + 16 * which;
    if (which == 1) {
        c.kind = 0;
        c.picture = 0x3E;
        c.action = 0x10;
        c.life = c.lifeMax = c.lifeMax + (c.lifeMax >> 1) > 0xFFFF ? 0xFFFF : c.lifeMax + (c.lifeMax >> 1);
        c.flags |= Passive;
    } else { c.state |= WasHit; c.picture = 0; }
    if (which == 0) { c.kind = 0x14; moreByQuarter(c.defence); }
    if (which == 1 || which == 3) { u16 p = c.power(); moreByQuarter(p); c.setPower(p); }
    if (which == 2) { moreByQuarter(magic); setMagic(); }
    if (which <= 1) c.mode &= ~0x40;
    else c.mode |= 8;
}

// The fourth hero's charms, for an eighth of his magic: 4D hides him, 4E calls his double, 4F strikes.
void useCharm(Game &g) {
    Creature &h = g.hero;
    Slot &charm = g.magicItem;
    auto wear = [&] { if (charm.uses != Endless) wearItem(g, charm); };
    if (charm.item < 0x4D || charm.item > 0x4F) return;
    const u16 cost = h.magicMax >> 3 ? h.magicMax >> 3 : 1;
    if (h.magic < cost) return g.out->message(NoMana);
    h.magic -= cost;
    if (charm.item == 0x4D) {
        wear();
        g.hiddenTime = g.hiddenTime + 50 > 0xFF ? 0xFF : g.hiddenTime + 50;
        h.state |= Hidden;
    } else if (charm.item == 0x4F) {
        wear();
        h.action = (h.action & 0xC0) | Striking << 3 | 1;
        begin(g, {0x38, 6});
    } else if (roomAhead(g)) {
        wear();
        Creature *made = freeCompanion(g);
        if (!made) return;
        Creature &c = *made = h;
        c.action = 0x10;
        c.defence += g.defenceBonus;
        c.strengthPart = 0;
        companionLife(g, c);
        c.kind = 0x10;
        c.picture = c.program = c.mode = 0;
        c.wait = 1;
        c.unknown2C = FirstFamiliar + 64;
        c.state = WasHit;
        c.traits = (c.traits | NoExperience) & ~TeachesHero;
        step(g, c, 0);
    }
}
}

// Both buttons at once, just after stepping back: the fourth hero answers an enemy that can be pushed.
bool counterBlow(Game &g) {
    if (g.kind != 3 || g.dodge != 0xFFFF) return false;
    g.dodge = 0;
    Creature &h = g.hero;
    Creature *v = victimAhead(g);
    if (!v || !(v->condition & Gentle)) return false;
    if (g.fightStyle >= 4) {
        if (g.magicItem.item != 0x4E) return false;
        v->wait += 8;
        h.action = (h.action & 0xC0) | Striking << 3 | 1;
        begin(g, {0x2C, 8});
        return true;
    }
    if (g.fightStyle > 1) return false;
    v->wait = 2;
    h.action = (h.action & 0xC0) | Striking << 3 | 1;
    begin(g, {0x33, 7});
    // The original takes the first word of the pattern for its address; what it copies lies there by chance.
    const u16 wrong = *reinterpret_cast<const u16 *>(&g.beamTemplate);
    Creature &e = newEffect(g, g.creatureAt(wrong));
    e.kind = 0x10;
    e.picture = 3;
    e.program = 7;
    e.wait = 3;
    e.place = e.target = h.place;
    e.facing = h.facing;
    launch(g, e, 3);
    return true;
}

void letLoose(Game &g) {
    Creature &h = g.hero;
    if (g.combo < 13) return;
    const bool alone = g.mapNumber == MapWithoutMagic || g.mapNumber == MapsWithoutCompany[0] || g.mapNumber == MapsWithoutCompany[1];
    switch (g.kind) {
    case 1:
        if (alone) g.combo = 0;
        else callFamiliar(g);
        return;
    case 3:
        g.combo = 0;
        if (!alone) useCharm(g);
        return;
    case 9:                                   // the ninth form begins to whirl
        g.combo = 0;
        if (g.mapNumber == MapWithoutMagic) return;
        h.action = (h.action & 0xC0) | Striking << 3;
        begin(g, {0x34, 3});
        return;
    }
}

void blowFrame(Game &g) {
    lookAhead(g, g.hero);
    if (g.kind != 2) g.swingExtra = 0;
    switch (g.kind) {
    case 0: return aresFrame(g);
    case 1: return secondHeroFrame(g);
    case 2: return thirdHeroFrame(g);
    case 3: return fourthHeroFrame(g);
    case 4: return fourthFormFrame(g);
    case 5: return fifthFormFrame(g);
    case 6: return sixthFormFrame(g);
    case 7: return seventhFormFrame(g);
    case 8: return eighthFormFrame(g);
    case 9: return ninthFormFrame(g);
    case 10: return tenthFormFrame(g);
    }
}

// ---- blows out of a jump

namespace {
// Is there one creature in front that can be jumped at? The hero then aims at its square.
bool aimAtNext(Game &g) {
    Creature &h = g.hero;
    const Place from = h.target = h.place;
    if (creatureAhead(g, h, h.facing) || wallAhead(g, h, h.facing)) return false;
    squareAhead(g, h, h.facing, h.place);
    Creature *v = creatureAhead(g, h, h.facing);
    if (v && !(v->flags & Object)) { h.target = h.place; h.place = from; return true; }
    h.place = from;
    return false;
}

void charge(Game &g, u8 picture, u8 swing) {
    g.hero.action = (g.hero.action & 0xC0) | 0x0C;
    begin(g, {picture, swing});
}

// Two squares, over a creature that lets itself be jumped over.
bool aimOverNext(Game &g) {
    Creature &h = g.hero;
    const Place from = h.target = h.place;
    auto fail = [&] { h.place = from; return false; };
    if ((creatureAhead(g, h, h.facing) || wallAhead(g, h, h.facing)) && cliffAhead(g, h, h.facing)) return fail();
    squareAhead(g, h, h.facing, h.place);
    const Creature *under = creatureOver(g, h);
    if ((under && under->flags & Tall) || creatureAhead(g, h, h.facing) || wallAhead(g, h, h.facing)) return fail();
    squareAhead(g, h, h.facing, h.place);
    const Creature *v = creatureAhead(g, h, h.facing);
    if (!v || v->flags & Object) return fail();
    h.target = h.place;
    h.place = from;
    return true;
}
}

void startCharge(Game &g, u8 keys) {
    Creature &h = g.hero;
    const u16 style = g.fightStyle;
    switch (g.kind) {
    case 0: if ((style == 2 || style == 3 || style == 5) && aimAtNext(g)) { charge(g, 0x3C, 5); h.wait = 1; return; } break;
    case 4: if (aimAtNext(g)) { charge(g, 0x30, 1); h.wait = 1; return; } break;
    case 5: if (aimAtNext(g)) { charge(g, 0x3C, 4); h.wait = 1; return; } break;
    case 8: if (aimAtNext(g)) { charge(g, 0x34, 3); h.wait = 1; return; } break;
    case 2:
        if (style == 0 && g.rightHand.item != 0xFF && aimAtNext(g)) return charge(g, 0x38, 4);
        if (style == 2) {
            if (aimAtNext(g)) return charge(g, 0x3C, 8);
            if (aimOverNext(g)) {
                leap(g, h, 0);
                charge(g, 0x3C, 7);
                h.action |= 1;
                return;
            }
        }
        if (style == 3 && aimAtNext(g)) {
            h.target = h.place;
            h.action = (h.action & 0xC0) | 8;
            step(g, h, 0);
            return begin(g, {0x34, 13});
        }
    }
    jump(g, keys);
}
}
