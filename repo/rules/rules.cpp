#include "../machine/memory.h"
#include "rules.h"
#include "places.h"
#include "team.h"
#include <initializer_list>

namespace rules {
namespace {
enum Text : u16 {
    NoMana = 0x730A, Mute = 0x74E9, NotNeeded = 0x72D3, StillHealing = 0x72E2,
    ToolBroke = 0x7851, WeaponBroke = 0x7867,
    StrengthUp = 0x7436, IntellectUp = 0x7447, ResistUp = 0x7456, LevelUp = 0x746B,
    StatusNone = 0x7ADE, StatusVenom = 0x7AE3, StatusFire = 0x7AE8, StatusIce = 0x7AED,
    StatusBit5 = 0x7AF2, StatusReflect = 0x7AF7, StatusImmune = 0x7AFC,
};
constexpr u8 MapWithoutMagic = 0x33, SafeTile = 0x15;
constexpr u8 ThrownSword = 0x09, DarkCharm = 0x55, LastArmour = 0x3B;
constexpr u8 Staff = 4, WeaponCategories = 8, BodyArmour = 9, KeyCategory = 0x12;
constexpr u8 NeverWears = 0xFF, OneUse = 0xFE, Endless = 0x7F;

bool negative(u16 v) { return v & 0x8000; }
u16 notNegative(u16 v) { return negative(v) ? 0 : v; }
void addCapped(u8 &v, u8 n) { v = v + n > 0xFF ? 0xFF : v + n; }
void addCapped(u16 &v, u16 n) { v = v + n > 0xFFFF ? 0xFFFF : v + n; }

// Item values from 0x8C up are negative.
u16 itemValue(u8 v) { return v < 0x8C ? v : 0xFF00 | v; }

}

// ---- chance

u16 randomWord(Game &g) {
    u16 r = g.random;
    return g.random = u16(r << 1 | ((r ^ r >> 14) & 1));
}

u8 randomBelow(Game &g, u8 limit) {
    return limit ? (randomWord(g) & 0xFF) * limit >> 8 : 0;
}

void playSound(Game &g, u8 id, u8 priority) {
    if (g.soundOff != 1 && priority >= g.sound.priority) g.sound = {priority, id};
}

// ---- places

u8 distanceToHero(const Game &g, Place p) {
    i16 dx = int8_t(g.hero.place.x - p.x), dy = int8_t(g.hero.place.y - p.y);
    return u8((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy));
}

u8 directionToHero(const Game &g, const Creature &c) {
    int8_t dx = int8_t(c.place.x - g.hero.place.x), dy = int8_t(c.place.y - g.hero.place.y);
    u8 ax = u8(dx < 0 ? -dx : dx), ay = u8(dy < 0 ? -dy : dy);
    if (ax >= ay) return dx < 0 ? 1 : 3;
    return dy < 0 ? 2 : 0;
}

bool squareAhead(const Game &g, const Creature &c, u8 direction, Place &out) {
    out = c.place + square(g.steps[direction & 3]);
    return out.x < 0x80 && out.y < 0x80;
}

// When all sixteen are in use the first one is lost.
Creature &newEffect(Game &g, const Creature &like) {
    Creature *e = g.effects;
    while (e < g.effects + 16 && !(e->flags & Free)) e++;
    if (e == g.effects + 16) e = g.effects;
    return *e = like;
}

Creature *freeCompanion(Game &g) {
    for (Creature *c = g.companions; c < g.companions + 2; c++) if (c->flags & Free) return c;
    return nullptr;
}

// Only two at a time. The original does not notice a third and writes it over the start of its data.
Creature &newCompanion(Game &g, const Creature &like) {
    for (Creature *c = g.companions; c < g.companions + 2; c++)
        if (c->flags & Free) return *c = like;
    return *reinterpret_cast<Creature *>(g.memory) = like;
}

// ---- items

u16 armourOf(const Game &g, u8 item, u8 bonus) {
    const ItemType &t = g.items[item];
    if (bonus && t.category > WeaponCategories) {
        if (item > LastArmour) return g.betterArmour[bonus];   // shares the table, by bonus
        if ((bonus & 0x0F) != 1) return g.betterArmour[item];
    }
    return itemValue(t.defence);
}

namespace {
struct Hands { u16 attack, defence; };

void putOn(Game &g, const Slot &s) {
    const ItemType &t = g.items[s.item];
    if (g.kind == 1) { if (t.category == Staff) g.magicBonus += s.bonus & 0x0F; }   // her better blades are no better
    else if (t.category <= WeaponCategories) g.attackScratch += s.bonus & 0x0F;
    g.attackScratch += itemValue(t.attack);
    g.defenceBonus += armourOf(g, s.item, s.bonus);
    g.magicBonus += itemValue(t.magicPower);
    g.resistBonus += itemValue(t.resist);
    g.hero.traits |= t.power & 0xF8;
    if (t.power & 4 || s.bonus & 0x10) g.hero.state |= Venomous;
}

void swapHands(Game &g) { Slot s = g.rightHand; g.rightHand = g.leftHand; g.leftHand = s; }

// Weapons made for one of the other heroes.
bool belongsToOthers(const Game &g, u8 item) {
    if (g.kind == 1 || g.kind == 2) return false;
    return item == 0x0F || item == (g.kind == 3 ? 0x09 : 0x0A);
}

// Returns the matching row, or nothing if the two hands do not go together.
const HandPair *pairInHands(const Game &g) {
    for (const Slot *s : {&g.leftHand, &g.rightHand})
        if (belongsToOthers(g, s->item)) return nullptr;
    u8 left = g.leftHand.empty() ? 0xFF : g.items[g.leftHand.item].category;
    u8 right = g.rightHand.empty() ? 0xFF : g.items[g.rightHand.item].category;
    for (const HandPair *p = g.handPairs; p < g.handPairs + g.handPairCount; p++)
        if (p->right == right && p->left == left) return p->style == 0xFF ? nullptr : p;
    return nullptr;
}

// Some weapons change the way of fighting. False: this hero cannot use the weapon.
bool chooseStyle(Game &g, u8 style) {
    const u8 item = g.rightHand.item;
    g.fightStyle = style;
    if (g.kind == 1) {
        if (style == 0) return item == 0xFF || item <= 0x0C;
        if (style != 2) return true;
        switch (item) {                       // one for each kind of staff
        case 0x1F: case 0x22: g.fightStyle = 4; break;
        case 0x20: case 0x23: g.fightStyle = 3; break;
        case 0x25: g.fightStyle = 5; break;
        }
    }
    if (g.kind == 2) {
        if (item == 0x0C || item == 0x0E) g.fightStyle = 2;
        if (item == 0x0F) g.fightStyle = 4;
    }
    return true;
}

bool fitsMagicPlace(Game &g, u8 item) {
    const ItemType &t = g.items[item];
    if (t.flags & 4) return true;
    if (g.kind != 3) return false;
    if (t.category != 0x0E) return t.picture == 0x50;
    if (item == 0x4E) g.fightStyle |= 1;      // held in the magic place, it lends a second weapon
    return true;
}

// Each hand strikes with its own weapon and half of the other.
void holdWeapons(Game &g) {
    if (!g.leftHand.empty()) putOn(g, g.leftHand);
    Hands left{g.attackScratch, g.defenceBonus};
    g.attackScratch = g.defenceBonus = 0;
    if (!g.rightHand.empty()) putOn(g, g.rightHand);
    u16 right = g.attackScratch;
    g.attackScratch = 0;
    g.bonusRight = (left.attack >> 1) + right;
    g.bonusLeft = left.attack + (right >> 1);
    g.defenceBonus = (g.defenceBonus >> 1) + left.defence;
}

void listStatus(Game &g) {
    u16 *line = g.statusTexts;
    if (g.hero.state & Venomous) *line++ = StatusVenom;
    if (g.hero.traits & Untouchable) *line++ = StatusImmune;
    if (g.hero.traits & Reflects) *line++ = StatusReflect;
    if (g.hero.traits & HalvesFire) *line++ = StatusFire;
    if (g.hero.traits & 0x20) *line++ = StatusBit5;
    if (g.hero.traits & HalvesIce) *line++ = StatusIce;
}
}

namespace {
bool holdAndWear(Game &g) {
    const u16 oldStyle = g.fightStyle;
    g.attackScratch = g.bonusRight = g.bonusLeft = g.defenceBonus = g.magicBonus = g.resistBonus = 0;
    g.fightStyle = 0;
    g.hero.defence = g.kind == 2 || g.kind == 3 ? g.hero.level >> 2 : 0;
    g.hero.traits = TeachesHero;
    g.hero.state &= ~Venomous;
    for (int i = 0; i < 4; i++) g.statusTexts[i] = StatusNone;

    bool allowed = true, swapped = false;
    if (const HandPair *pair = pairInHands(g)) {
        if ((swapped = pair->swap != 0)) swapHands(g);
        allowed = !g.hasStyles() || chooseStyle(g, pair->style);
        if (allowed) holdWeapons(g);
    } else allowed = false;

    auto wear = [&](const Slot &s, bool fits) { if (fits) putOn(g, s); else allowed = false; return fits; };
    if (!g.body.empty()) wear(g.body, g.items[g.body.item].category == BodyArmour + (g.hasStyles() ? g.kind : 0));
    if (!g.magicItem.empty()) wear(g.magicItem, fitsMagicPlace(g, g.magicItem.item));
    if (!g.charms[0].empty()) wear(g.charms[0], g.items[g.charms[0].item].flags & 8);
    if (g.charms[1].empty() || wear(g.charms[1], g.items[g.charms[1].item].flags & 8)) listStatus(g);

    g.bonusRight = notNegative(g.bonusRight + g.attackScratch);
    g.bonusLeft = notNegative(g.bonusLeft + g.attackScratch);
    g.attackScratch = notNegative(g.attackScratch);
    g.defenceBonus = notNegative(g.defenceBonus);
    if (!allowed && swapped) swapHands(g);
    if (g.kind == 1 ? oldStyle != g.fightStyle : g.kind == 3 && (oldStyle ^ g.fightStyle) & 1) removeSparks(g);
    return allowed;
}
}

bool updateEquipment(Game &g) {
    if (holdAndWear(g)) return true;
    if (!team::now.started || !g.hasStyles()) return false;
    Slot *const worn[] = {&g.leftHand, &g.rightHand, &g.body, &g.charms[0], &g.charms[1]};      // made for one of the others: he has something like it
    Slot before[std::size(worn)];
    bool other = false;
    for (std::size_t i = 0; i < std::size(worn); i++) { before[i] = *worn[i]; other |= team::fit(g, *worn[i]); }
    if (!other) return false;
    if (holdAndWear(g)) return true;
    for (std::size_t i = 0; i < std::size(worn); i++) *worn[i] = before[i];
    holdAndWear(g);
    return false;
}

void refreshEquipment(Game &g) {
    updateEquipment(g);
    g.out->drawHero(g.heroProgram << 8 | u8(g.fightStyle));
}

void removeSparks(Game &g) {
    for (Creature *c = g.creatures; c < g.creatures + 48; c++)
        if (!(c->flags & Free) && c->kind >= 0x10 && c->kind < 0x18) c->flags |= Free;
}

void wearItem(Game &g, Slot &s) {
    if (s.item == 0xFF) return;
    const ItemType &t = g.items[s.item];
    if (t.durability == NeverWears) return;
    if (!tuning->weaponsWear && t.category <= WeaponCategories && s.uses) return;
    bool broken = t.durability == OneUse || s.uses == 0;
    if (!broken) {
        s.uses -= g.wear;
        broken = s.uses == 0 || s.uses & 0x80;
    }
    if (broken) {
        s.clear();
        g.brokenItem = g.address(&t);
        if (t.category != KeyCategory) {
            g.out->message(t.flags & 1 ? WeaponBroke : ToolBroke);
            playSound(g, 8, 9);
        }
    }
    g.equipmentChanged = 1;
    updateEquipment(g);
    g.out->drawInventory();
}

// The numbers in the status window. Bare hands are rounded differently from a real blow.
void shownPowers(Game &g, const Creature &c) {
    auto shown = [&](const Slot &s, u16 bonus) {
        u16 p = c.strength;
        if (s.item == 0xFF) p = g.kind == 2 ? p - (p >> 3) : (p >> 1) + (p >> 2);
        if (g.powerTime) p += p >> 1;
        return u16(p + bonus);
    };
    g.shownLeft = shown(g.leftHand, g.bonusLeft);
    g.shownRight = shown(g.rightHand, g.bonusRight);
    u16 d = notNegative(c.defence + g.defenceBonus);
    if (g.guardTime) d += d >> 1;
    g.shownDefence = d;
}

// ---- fights

namespace {
u16 atLeastOne(u16 level, u8 own) { return level > own ? level - own : 1; }

// How many guard poses the victim shows, 0 if it is not guarding against this side.
u8 guardPoses(const Game &g, const Creature &victim, u8 side) {
    if (victim.state & Frozen || !(victim.state & Guarding)) return 0;
    if (side == 2) return 1;
    if (&victim != &g.hero || g.heroProgram != 0 || g.fightStyle != 5) return 0;
    return side == 1 ? 1 : 2;                 // Ares with two blades guards every side
}

void wakeHero(Game &g) {
    playSound(g, 4, 4);
    g.asleep = 0;
    g.out->flash(2);
    g.out->closeWindow(3);
}

// A sleeping hero takes double damage and ten more.
u16 sleepersDamage(u16 d) {
    u32 sum = u32(u16(d + 10)) + d;
    return sum > 0xFFFF ? 0xFFFF : sum;
}

void addPart(u16 &d, int shift) { addCapped(d, d >> shift); }

bool hurt(Game &g, Creature &victim, u16 damage) {
    damage = percent(damage, &victim == &g.hero ? tuning->taken : tuning->dealt);
    victim.state |= WasHit;
    u16 left = victim.life > damage ? victim.life - damage : 0;
    if (!g.frozenWorld) victim.life = left;
    bool heavy = damage >= victim.lifeMax >> 2;
    if (heavy) victim.state |= HitHard;
    return heavy;
}

void teach(Game &g, const Creature &attacker, const Creature &victim) {
    if (!(attacker.traits & TeachesHero)) return;
    if (victim.life == 0) { teachExperience(g, victim); g.kills++; }
    if (attacker.traits & IsMagic) teachIntellect(g, victim); else teachStrength(g, victim);
}
}

void teachStrength(Game &g, const Creature &victim) {
    if (!(victim.traits & NoExperience)) addCapped(g.owed.strength, percent(atLeastOne(g.victimLevel, g.hero.strength), tuning->growth));
}

void teachIntellect(Game &g, const Creature &victim) {
    if (!(victim.traits & NoExperience) && g.victimLevel) addCapped(g.owed.intellect, percent(atLeastOne(g.victimLevel, g.hero.intellect), tuning->growth));
}

void teachExperience(Game &g, const Creature &victim) {
    if (!(victim.traits & NoExperience)) addCapped(g.owed.experience, percent(atLeastOne(g.victimLevel, g.hero.level) * 2, tuning->experience));
}

void showGauge(Game &g, const Creature &c) { g.gaugeTime = 40; g.gaugeOf = g.address(&c); }

// ---- the last fight: only few things can do harm there, and it does not matter how strong they are

namespace {
constexpr u8 NewFang = 0x09, OldFang = 0x0A, LastBlade = 0x0F, LastStaff = 0x25;     // the few
void wound(Game &g, const Creature &attacker, Creature &victim, u16 damage) {
    victim.state |= WasHit;
    if (!g.frozenWorld) victim.life = victim.life > damage ? victim.life - damage : 0;
    teach(g, attacker, victim);
}
Hit strikeLast(Game &g, const Creature &attacker, Creature &victim, u16 power) {
    auto immune = [&] {
        playSound(g, 6, 8);
        g.outcome = u8(Outcome::Immune);
        if (&victim != &g.hero) showGauge(g, victim);
        return Hit::Light;
    };
    const u8 right = g.rightHand.item;
    if (&attacker == &g.hero && right != NewFang && right != OldFang && right != LastBlade && right != LastStaff && g.leftHand.item != LastBlade) return immune();
    g.outcome = u8(Outcome::Normal);
    if (victim.life == 0 || power == 0) return Hit::None;
    g.power = power;
    if (victim.traits & Untouchable) return immune();
    g.victimLevel = victim.level;
    wound(g, attacker, victim, 6 + (randomWord(g) & 2) + (g.powerTime ? 2 : 0));
    if (&victim != &g.hero) showGauge(g, victim);
    return Hit::None;                         // light or heavy: chance
}
// Magic does nothing but for the stones of the blade and the flames of the staff.
void castLast(Game &g, const Creature &spell, Creature &victim, u16 power) {
    constexpr u8 Stone = 10, Flame = 6;
    const u8 right = g.rightHand.item;
    if (right == LastBlade || g.leftHand.item == LastBlade) { if (spell.program != Stone) return; }
    else if (right != LastStaff || spell.program != Flame) return;
    if (victim.life == 0 || power == 0 || victim.flags & Object) return;
    g.victimLevel = victim.level;
    wound(g, spell, victim, 2 + (randomWord(g) & 1));
}
}

Hit strike(Game &g, const Creature &attacker, Creature &victim, u16 power) {
    if (g.lastFight) return strikeLast(g, attacker, victim, power);
    g.outcome = u8(Outcome::Normal);
    if (victim.life == 0 || power == 0) return Hit::None;
    g.power = power;
    const bool isHero = &victim == &g.hero;

    auto finish = [&](bool heavy) {
        if (!isHero) {
            showGauge(g, victim);
            if (attacker.state & Venomous) victim.condition |= Struck;
        }
        return heavy ? Hit::Heavy : Hit::Light;
    };
    auto immune = [&] {
        playSound(g, 6, 8);
        g.outcome = u8(Outcome::Immune);
        return finish(false);
    };

    if (victim.traits & Untouchable) return immune();
    g.victimLevel = victim.level;
    const u8 side = g.side = (attacker.facing - victim.facing) & 3;
    u16 defence = victim.defence;
    if (isHero) defence = notNegative(defence + g.defenceBonus);
    if (defence >= 999) return immune();

    if (u8 poses = guardPoses(g, victim, side)) {
        victim.picture |= poses;
        if (power < defence || power - defence <= 40) {
            g.outcome = u8(Outcome::Blocked);
            return finish(false);
        }
        g.power -= 30;
        power -= defence + 30;                // the defence counts a second time below
    }
    if (victim.state & Shielded) defence += defence >> 1;

    u16 damage = power > defence ? power - defence : g.frame & 4 ? 2 : 1;
    if (g.asleep && isHero) { damage = sleepersDamage(damage); wakeHero(g); }
    if (side == 0) addPart(damage, 1);        // from behind
    else if (side & 1) addPart(damage, 2);    // from the flank

    bool heavy = hurt(g, victim, damage);
    teach(g, attacker, victim);
    return finish(heavy);
}

void castAt(Game &g, const Creature &spell, Creature &victim, u16 power) {
    if (g.lastFight) return castLast(g, spell, victim, power);
    if (victim.life == 0 || power == 0) return;
    g.power = power;
    const bool isHero = &victim == &g.hero;
    auto immune = [&] { playSound(g, 7, 9); };

    u16 resist = victim.resist;
    if (isHero) resist = notNegative(resist + g.resistBonus);
    if (victim.resist == 0xFF) return immune();
    if (u8 poses = guardPoses(g, victim, (spell.facing - victim.facing) & 3)) {
        victim.picture |= poses;
        if (power < resist || power - resist <= 30) return immune();
        g.power = power -= 30;
    }
    g.victimLevel = victim.level;
    if (victim.state & Shielded) resist += resist >> 1;

    u16 damage = power > resist ? power - resist : 1;
    if (isHero) {
        if (g.asleep) { damage = sleepersDamage(damage); wakeHero(g); }
        g.owed.resist += percent(damage - 1, tuning->growth);          // not capped
    }
    hurt(g, victim, damage);
    teach(g, spell, victim);
}

// Ice: no damage, but the victim cannot move for a while.
void freeze(Game &g, Creature &spell, Creature &victim) {
    const bool isHero = &victim == &g.hero;
    auto vanish = [&] { spell.flags |= Free; };
    u16 time = 28 + spell.strength;
    if (victim.traits & HalvesIce) {
        if (!isHero) return vanish();
        time >>= 1;
    }
    time = time > victim.resist ? time - victim.resist : 0;
    if (isHero) {
        if (time > 27) g.owed.resist += time - 27;
        g.target = 0;
    }
    if (victim.state & Frozen) return vanish();
    victim.wait = time + 4 < 100 ? time + 4 : 100;
    victim.state |= Frozen;
    playSound(g, 13, 6);
    if (!(spell.traits & TeachesHero)) return vanish();
    g.victimLevel = victim.level;
    teachIntellect(g, victim);
    if (!isHero) showGauge(g, victim);
    if (spell.kind >= 0x18 && !(victim.traits & Reflects)) vanish();
}

// ---- time

namespace {
void plainText(Game &g) {
    g.smallInk = 0x070F; g.own.panel.usualColours();
}

// A hundredth at a time. True if a whole point was gained.
bool growPart(u8 &whole, u8 &part, u8 last, u8 size) {
    if (++part < size) return false;
    if (whole >= last) { part = size - 1; whole = last; return false; }
    part -= size;
    whole++;
    return true;
}

bool payOut(u16 &owed, u8 whole, u8 part, u8 last, u8 size) {
    if (!owed) return false;
    owed--;
    return whole != last || part != size - 1;
}

void announce(Game &g, u16 text) { playSound(g, 0x15, 10); g.out->message(text); }

// True if there was anything to pay out.
bool growStat(Game &g, u16 &owed, u8 &whole, u8 &part, u8 size, u16 text) {
    if (!payOut(owed, whole, part, 99, size)) return false;
    if (growPart(whole, part, 99, size)) { part = 0; announce(g, text); }
    return true;
}

void tickLife(Game &g) {
    Creature &h = g.hero;
    if (h.condition & Poisoned && (h.life == 0 || (g.tick & 3) == 0)) {
        if (h.life > 1 && tuning->poisonHurts) { h.life--; playSound(g, 0x22, 0); }   // poison never takes the last point
        return;
    }
    if (!g.owed.life) return;
    g.owed.life--;
    if (h.life == 0 || h.life == h.lifeMax) return;
    h.life++;
    playSound(g, h.life == h.lifeMax ? 0x30 : 0x1D, 0);
}

void tickMagic(Game &g) {
    Creature &h = g.hero;
    if (!g.owed.magic) return;
    u16 step = (h.intellect >> 3) + 1;
    if (step > g.owed.magic) step = g.owed.magic;
    g.owed.magic -= step;
    if (h.magic == h.magicMax) return;
    h.magic = h.magic + step > h.magicMax ? h.magicMax : h.magic + step;
    playSound(g, h.magic == h.magicMax ? 0x30 : 0x1D, 0);
}

void setLevelMaxima(Game &g) {
    const LevelRow &row = g.levels[u8(g.hero.level - 1)];
    g.hero.lifeMax = row.life;
    g.hero.magicMax = row.magic;
}

void tickLevel(Game &g) {
    Creature &h = g.hero;
    if (!payOut(g.owed.experience, h.level, h.levelPart, 200, 100)) return;
    if (growPart(h.level, h.levelPart, 200, 100)) {
        announce(g, LevelUp);
        g.out->drawLevel();
        setLevelMaxima(g);
        if (h.life > h.lifeMax) h.life = h.lifeMax;
        if (h.magic > h.magicMax) h.magic = h.magicMax;
        g.out->drawLife();
        g.out->drawMagic();
        if (g.kind == 2 || g.kind == 3) updateEquipment(g);   // their skin hardens with the level
    } else g.out->drawLevel();
}
}

void heroTick(Game &g) {
    if (g.dying) return;
    Creature &h = g.hero;
    // Poison spares the last point, but the original has already taken it off the number it compares.
    const bool lastPoint = h.condition & Poisoned && h.life == 1 && (g.tick & 3) == 0;
    tickLife(g);
    if (g.kind != 6 || (lastPoint ? 0 : h.life) != g.shownLife || h.lifeMax != g.shownLifeMax) g.out->drawLife();
    tickMagic(g);
    if (g.kind == 6) { g.out->drawLife(); plainText(g); g.own.panel.ink = 0x060F; }   // life twice, magic never
    else if (h.magic != g.shownMagic || h.magicMax != g.shownMagicMax) g.out->drawMagic();

    growStat(g, g.owed.strength, h.strength, h.strengthPart, g.pointSize[0], StrengthUp);
    g.out->drawStrength();
    plainText(g);
    if (growStat(g, g.owed.intellect, h.intellect, h.intellectPart, g.pointSize[1], IntellectUp)) g.out->drawIntellect();
    if (growStat(g, g.owed.resist, h.resist, h.resistPart, g.pointSize[2], ResistUp)) g.out->drawResist();
    tickLevel(g);
    g.out->drawTargetGauge();
}

void countDown(Game &g) {
    auto ends = [](u8 &time) { return time && --time == 0; };
    auto endsSlowly = [&](u8 &time, u8 mask) { return (g.tick & mask) == 0 && ends(time); };
    if (ends(g.hiddenTime)) g.hero.state &= ~Hidden;
    if (ends(g.guardTime)) g.hero.state &= ~Shielded;
    if (ends(g.powerTime)) g.shownStrength = 0xFFFF;
    if (endsSlowly(g.poisonTime, 3)) g.hero.condition &= ~Poisoned;
    if (endsSlowly(g.silenceTime, 3)) g.hero.condition &= ~Silenced;
    if (endsSlowly(g.blindTime, 1)) { g.hero.condition &= ~Blind; g.out->palette(memory::GameAreas); }
    endsSlowly(g.lastTime, 1);
    ends(g.unknownTime);
}

// The cleverer the hero, the shorter the pause between two points.
void recoverMagic(Game &g) {
    if (--g.magicPause) return;
    g.magicPause = g.hero.intellect < 80 ? 80 - g.hero.intellect : 1;
    if (g.hero.magic < g.hero.magicMax) g.hero.magic++;
}

// The dark charm eats life except on one kind of floor; two of them eat it everywhere.
bool painfulGround(Game &g) {
    Creature &h = g.hero;
    int charms = (g.charms[0].item == DarkCharm) + (g.charms[1].item == DarkCharm);
    if (!charms) return false;
    if ((charms == 1 && g.floorTile == SafeTile) || h.life == 0 || g.frozenWorld) return true;
    g.owed.life = 0;
    if (h.life > 1) h.life--;
    bool slept = g.asleep;
    g.asleep = 0;
    if (slept) g.out->closeWindow(3);
    return true;
}

// The price of being brought back: one point of everything.
void loseLevel(Game &g) {
    Creature &h = g.hero;
    g.heroStep = 4;
    h.action = (h.action & 0xC0) | 0x20;
    for (u8 *v : {&h.level, &h.strength, &h.intellect, &h.resist}) if (--*v == 0) *v = 1;
    const LevelRow &row = g.levels[h.level - 1];
    h.life = h.lifeMax = row.life;
    h.magic = h.magicMax = row.magic;
}

namespace {
void afflict(Game &g, Creature &c, u8 &cures, u8 &timer, u8 condition, u8 time) {
    if (cures) { cures--; playSound(g, 7, 5); return; }
    if (&c != &g.hero || c.life == 0) return;
    c.condition |= condition;
    addCapped(timer, time);
}
}
void silence(Game &g, Creature &c, u8 time) { afflict(g, c, g.silenceCures, g.silenceTime, Silenced, time); }
void poison(Game &g, Creature &c, u8 time) { afflict(g, c, g.poisonCures, g.poisonTime, Poisoned, time); }
void blind(Game &g, Creature &c, u8 time) { afflict(g, c, g.blindCures, g.blindTime, Blind, time); }

// ---- using items

namespace {
Use notNeeded(Game &g) { g.refused = 1; g.out->message(NotNeeded); return Use::Kept; }

void pose(Game &g, Creature &c) {
    c.action = (c.action & 0xC0) | 0x33;
    c.picture = 0x1C;
    playSound(g, 15, 5);
}

bool pay(Game &g, Creature &c, u16 cost) {
    if (c.magic < cost) { playSound(g, 0x24, 5); g.out->message(NoMana); return false; }
    c.magic -= cost;
    return true;
}

bool mute(Game &g, const Creature &c) {
    if (!(c.condition & Silenced)) return false;
    playSound(g, 0x24, 5);
    g.out->message(Mute);
    return true;
}

bool magicWorks(const Game &g) { return g.mapNumber != MapWithoutMagic; }
u16 spellPower(const Game &g, const Creature &c) { return notNegative(c.intellect + g.magicBonus); }
u16 ringPower(const Creature &c) { return c.intellect + (c.intellect >> 1); }

void aim(Creature &spell, const Creature &c, u16 power, u8 picture, u8 program) {
    spell.setPower(power);
    spell.picture = picture;
    spell.program = program;
    spell.facing = c.facing;
    spell.place = spell.target = c.place;
    spell.traits |= TeachesHero | IsMagic;
}

// A bolt starts half a square ahead.
void shootBolt(Game &g, const Creature &c, u16 power, u8 picture, u8 program) {
    Creature &bolt = newEffect(g, g.boltTemplate);
    aim(bolt, c, power, picture, program);
    advance(g, bolt, 0);
    advance(g, bolt, 0);
}

void shootFire(Game &g, Creature &c, u16 power) {
    playSound(g, 11, 6);
    pose(g, c);
    if (magicWorks(g)) shootBolt(g, c, power, 0, 3);
}

void shootIce(Game &g, Creature &c, u16 power) {
    pose(g, c);
    if (magicWorks(g)) shootBolt(g, c, power, 2, 4);
}

// One blast on the caster and one on each neighbouring square.
void shootNova(Game &g, Creature &c, u16 power) {
    playSound(g, 12, 6);
    pose(g, c);
    if (!magicWorks(g)) return;
    Creature &blast = g.novaTemplate;
    blast.caster = g.address(&c);
    blast.wait = 4;
    aim(blast, c, power, 4, 5);
    newEffect(g, blast);
    blast.picture = 6;
    for (int i = 0; i < 4; i++) {
        u8 direction = (c.facing + i) & 3;
        blast.facing = direction ^ 2;
        Place p;
        if (!squareAhead(g, c, direction, p)) continue;
        blast.place = blast.target = p;
        newEffect(g, blast);
    }
}

void raiseGuard(Game &g, Creature &c, u8 time) { c.state |= Shielded; addCapped(g.guardTime, time); }
void raisePower(Game &g) { g.shownStrength = 0xFFFF; addCapped(g.powerTime, 100); }
}

Use healingPotion(Game &g, Creature &c) {
    if (c.life == c.lifeMax) return notNeeded(g);
    c.life = c.lifeMax;
    playSound(g, 0x28, 5);
    return Use::Spent;
}

Use magicPotion(Game &g, Creature &c) {
    if (c.magic == c.magicMax) return notNeeded(g);
    g.owed.magic += c.magicMax;
    playSound(g, 0x28, 5);
    return Use::Spent;
}

// Half of the life is gone (all of it, if it was 1), but sight comes back.
Use healingPoison(Game &g, Creature &c) {
    playSound(g, 4, 4);
    c.life >>= 1;
    c.condition &= ~Blind;
    g.blindTime = 0;
    g.out->palette(memory::GameAreas);
    g.owed.resist += 4;
    return Use::Spent;
}

Use magicPoison(Game &g, Creature &c) {
    playSound(g, 4, 4);
    c.magic >>= 1;
    c.condition &= ~Silenced;
    g.silenceTime = 0;
    return Use::Spent;
}

Use healSpell(Game &g, Creature &c) {
    if (g.owed.life) { g.out->message(StillHealing); return Use::Spent; }
    if (!pay(g, c, c.lifeMax >> 3)) return Use::Spent;
    if (magicWorks(g)) g.owed.life = c.lifeMax + (c.lifeMax >> 2);
    pose(g, c);
    return Use::Spent;
}

Use fireSpell(Game &g, Creature &c) {
    if (!mute(g, c) && pay(g, c, (c.intellect >> 3) + 1)) shootFire(g, c, spellPower(g, c));
    return Use::Spent;
}
Use iceSpell(Game &g, Creature &c) {
    if (!mute(g, c) && pay(g, c, c.intellect >> 2)) shootIce(g, c, spellPower(g, c));
    return Use::Spent;
}
Use novaSpell(Game &g, Creature &c) {
    if (!mute(g, c) && pay(g, c, c.intellect >> 2)) shootNova(g, c, spellPower(g, c));
    return Use::Spent;
}
Use fireRing(Game &g, Creature &c) { shootFire(g, c, ringPower(c)); return Use::Spent; }
Use iceRing(Game &g, Creature &c) { shootIce(g, c, ringPower(c)); return Use::Spent; }
Use novaRing(Game &g, Creature &c) { shootNova(g, c, ringPower(c)); return Use::Spent; }

Use guardSpell(Game &g, Creature &c) {
    if (mute(g, c)) return Use::Spent;
    pose(g, c);
    if (pay(g, c, c.level >> 2) && magicWorks(g)) raiseGuard(g, c, 80);
    return Use::Spent;
}
Use powerSpell(Game &g, Creature &c) {
    if (mute(g, c)) return Use::Spent;
    pose(g, c);
    if (pay(g, c, c.strength >> 1) && magicWorks(g)) raisePower(g);
    return Use::Spent;
}
Use guardRing(Game &g, Creature &c) { raiseGuard(g, c, 100); pose(g, c); return Use::Spent; }
Use powerRing(Game &g, Creature &c) { raisePower(g); pose(g, c); return Use::Spent; }

Use hidingPotion(Game &g, Creature &c) {
    addCapped(g.hiddenTime, 50);
    c.state |= Hidden;
    playSound(g, 0x28, 5);
    return Use::Spent;
}
}
