// What the hero does with things: picking up, putting down, using them, chests, doors and locks.
#include "../draw/layers.h"
#include "places.h"

namespace rules {
namespace {
enum Text : u16 {
    Unlocked = 0x72A8, NothingHappens = 0x72C4, CannotBreak = 0x72F9, CannotDropHere = 0x73A6, ChestIsShut = 0x73BD, IsLocked = 0x73D2,
    WillNotOpen = 0x73E5, ChestIsEmpty = 0x73F0, HandsFull = 0x7405, ChestIsFull = 0x741A, WrongKey = 0x747C, NotIntoChest = 0x748B,
    CannotBeDropped = 0x74B9, NowTheEnemysLife = 0x7B0A, GotIt = 0x780D, PutIntoChest = 0x781F, Dropped = 0x7835, GotGold = 0x8295,
};
// kinds of squares, by their height
enum : u8 { DoorOpen = 7, DoorShut = 0x25, DoorLocked = 0x24, ChestLocked = 0x20, ChestShut = 0x21, ChestOpen = 0x22, WeakWall = 0x36, SignA = 0x38, SignB = 0x39, SignFromBehind = 0x3C };
constexpr u8 TileChestShut = 0x84, TileChestOpen = 0x88, TileDoorShut = 0x94;
constexpr u8 Precious = 0x80;                 // item flag: must not be dropped
constexpr u8 LastWeapon = 8, Shield = 0x0D, Key = 0x12;      // categories
constexpr u8 MasterKey = 0x6D, Gold = 0x7F, FirstBox = 0x61;
constexpr u8 LastArea = 0x18;
constexpr u8 KeyGraph = 0x08;                 // in key group 14

u8 aheadHeight(const Game &g) { return g.aheadTile >> 8; }
void say(Game &g, u16 text) { g.out->message(text); }
// The name of the thing goes into the next message.
void sayItem(Game &g, u16 text, u8 item) { g.brokenItem = g.address(&g.items[item]); say(g, text); }

Slot *freeSlot(Game &g) {
    for (Slot *s = &g.leftHand + 6; s < &g.leftHand + 21; s++) if (s->empty()) return s;
    say(g, HandsFull);
    return nullptr;
}

const Slot *boxContents(const Game &g, int box) { return &g.leftHand + 21 + 12 * box; }
}

bool boxHoldsPrecious(const Game &g, u8 item) {
    u8 seen = 0;
    auto look = [&](auto self, int box) -> bool {
        seen |= 1 << box;
        const Slot *s = boxContents(g, box);
        for (int i = 0; i < 12; i++) {
            if (s[i].item & 0x80) continue;
            if (g.items[s[i].item].flags & Precious) return true;
            const u8 inner = s[i].item - FirstBox;
            if (inner < 4 && !(seen >> inner & 1) && self(self, inner)) return true;
        }
        return false;
    };
    const u8 box = item - FirstBox;
    return look(look, box < 3 ? box : 3);
}

bool nothingAt(const Game &g, Place p) {
    for (const Creature *c = g.creatures; c < g.creatures + 32; c++)
        if (!(c->flags & Free) && !(c->mode & 0x20) && (same(c->place, p) || same(c->target, p))) return false;
    return true;
}

// Special floors, and the covers of pits.
bool trapped(Game &g, Place square) {
    const u8 height = g.ground[square.x * 32u + square.y] >> 2;
    Trap t;
    if (g.out->mapTrap(g.hero, height, word(square), t) || (height >= 0x0A && height <= 0x0F)) {
        g.trap = {10, 0xFFFF, 0xFFFF};
        return true;
    }
    return false;
}

// ---- using

namespace {
void openLock(Game &g, Slot &s, u8 tile) {
    if (s.item != MasterKey) return say(g, WrongKey);
    setGround(g, (g.aheadSquare >> 8) * 32 + (g.aheadSquare & 0xFF), tile);
    say(g, Unlocked);
    playSound(g, 0x14, 3);
    wearItem(g, s);
}

Use effect(Game &g, u8 number, Slot &s, Place asked) {
    Creature &h = g.hero;
    switch (number) {
    case 5: return fireSpell(g, h);
    case 6: return iceSpell(g, h);
    case 7: return novaSpell(g, h);
    case 8: return guardSpell(g, h);
    case 9: return powerSpell(g, h);
    case 10: return healSpell(g, h);
    case 12: return fireRing(g, h);
    case 13: return iceRing(g, h);
    case 14: return novaRing(g, h);
    case 15: return guardRing(g, h);
    case 16: return powerRing(g, h);
    case 17: return strangeRing(g, h);
    case 18: return Use::Kept;
    case 19: return healingPotion(g, h);
    case 20: return healingPoison(g, h);
    case 21: return magicPotion(g, h);
    case 22: return magicPoison(g, h);
    case 23: return hidingPotion(g, h);
    case 24: return antidote(g, h);
    case 25: return searchScroll(g, h);
    case 26: return hammer(g, h);
    case 27: return bomb(g, h, s, word(asked));
    case 28: return coinToss(g);
    case 29: return throwDagger(g, h, s);
    case 30: return throwNinjaDagger(g, h, s);
    case 32: return bell(g);
    default: return g.out->specialEffect(number);     // ways out and into other maps, programs of the monsters
    }
}
}

Use hammer(Game &g, Creature &h) {
    if (aheadHeight(g) != WeakWall) {
        g.refused = 1;
        say(g, CannotBreak);
        playSound(g, 6, 5);
        return Use::Kept;
    }
    h.action = (h.action & 0xC0) + (3 << 3);
    setGround(g, g.aheadCell, g.chestFrames[0]);
    playSound(g, 0x1C, 2);
    return Use::Spent;
}

void useSlot(Game &g, Slot &s) {
    if (s.empty()) return;
    g.refused = 0;
    Place asked = place(g.targetPlace);
    if (g.out->mapTakes(asked, &s)) return;
    const ItemType &type = g.items[s.item];
    if (type.useEffect) {
        if (type.useEffect <= 4) return g.out->openBox(type.useEffect, s);
        if (effect(g, type.useEffect, s, asked) == Use::Spent) return wearItem(g, s);
    }
    // the item may have gone, but not the type it had
    if (type.category <= LastWeapon || type.category == Shield) {
        if (&s == &g.rightHand || &s == &g.leftHand) return startAttack(g, g.hero);
        return say(g, NothingHappens);
    }
    if (type.category == Key) {
        if (aheadHeight(g) == DoorLocked) return openLock(g, s, TileDoorShut);
        if (aheadHeight(g) == ChestLocked) return openLock(g, s, TileChestShut);
    }
    if (g.refused != 1) say(g, NothingHappens);
}

// ---- looking and taking

void useFront(Game &g, Pointer p) {
    if (g.button == 1) lookFront(g, p);
    else if (g.button == 2) takeFront(g, p);
    else walkForward(g);
}

void lookFront(Game &g, Pointer p) {
    if (p.leftHeld() || g.out->mapLooks(place(g.targetPlace))) return;
    auto at = [&](u16 a) -> Creature & { return g.creatureAt(a); };
    if (g.target) {
        Creature &c = at(g.target);
        if (c.mode & 4) return g.out->talk(c);
        const u16 before = g.looker;
        g.looker = g.target;
        showGauge(g, c);
        if (g.keys[14] & KeyGraph) say(g, NowTheEnemysLife);
        g.looker = before;
        return;
    }
    if (g.aheadThing && at(g.aheadThing).mode & 4) return g.out->talk(at(g.aheadThing));
    if (g.aheadItem) {
        const Slot &s = g.slotAt(g.aheadItem);
        g.inspected = g.aheadItem;
        g.brokenItem = g.address(&g.items[s.item]);
        return g.out->itemSheet(s);
    }
    u8 kind = aheadHeight(g);
    if ((kind == SignA || kind == SignB) && ((g.aheadTile & 3) ^ 2) != g.hero.facing) kind = SignFromBehind;
    if (kind == DoorLocked || kind == ChestLocked) { B3_LOCKED; }
    B3_LOOKED;
    say(g, g.tileTexts[kind]);
}

namespace {
void pickUp(Game &g) {
    Slot *s = freeSlot(g);
    if (!s) return;
    GroundItem *i = reinterpret_cast<GroundItem *>(g.at(g.aheadItem));
    *s = i->slot;
    for (; i > g.groundItems; i--) *i = i[-1];
    g.groundItems[0].slot.item = 0x80;
    g.out->drawInventory();
    sayItem(g, GotIt, s->item);
}

void lookIntoChest(Game &g) {
    GroundItem *i = g.chestItems;
    while (i < g.chestItems + 16 && word(i->place) != g.targetPlace) i++;
    auto open = [&] { setGround(g, g.aheadCell, TileChestOpen); playSound(g, 0x12, 3); };
    if (i == g.chestItems + 16 || i->slot.item & 0x80) { say(g, ChestIsEmpty); return open(); }
    if (i->slot.item == Gold) {
        open();
        i->slot.item = 0x80;
        addGold(g, i->slot.uses * 100);
        return say(g, GotGold);
    }
    Slot *s = freeSlot(g);
    if (!s) return;
    *s = i->slot;
    i->slot.item = 0x80;
    g.brokenItem = g.address(&g.items[s->item]);
    open();
    say(g, GotIt);
    g.out->drawInventory();
}
}

void wideDigits(u8 *text, u16 number) {
    bool started = false;
    u16 unit = 10000;
    for (int i = 0; i < 5; i++, unit /= 10) {
        const u8 digit = number / unit;
        number %= unit;
        started |= digit != 0 || i == 4;
        text[2 * i] = started ? 0x82 : 0x81;  // a digit, or a wide space
        text[2 * i + 1] = started ? 0x4F + digit : 0x40;
    }
}
// Purse full at 9999999. The message has room for five digits.
void addGold(Game &g, u16 amount) {
    amount = percent(amount, tuning->gold);
    g.gold = g.gold + amount > 9999999 ? 9999999 : g.gold + amount;
    wideDigits(g.goldText, amount);
}

void takeFront(Game &g, Pointer p) {
    if (p.leftHeld()) return;
    if (g.aheadItem) return pickUp(g);
    Creature &h = g.hero;
    if (g.aheadThing && g.creatureAt(g.aheadThing).flags & 0x10) {
        g.pushed = g.aheadThing;
        h.action = h.facing << 6 | Pushing << 3 | 3;
        g.out->drawHero(g.heroProgram << 8 | 9);
        h.picture = 0;
        h.state |= Posing;
        return;
    }
    const Place ahead = place(g.targetPlace);
    Place asked = ahead;
    if (g.out->mapTakes(asked, nullptr)) return;
    switch (aheadHeight(g)) {
    case DoorShut: return moveDoor(g, g.aheadSquare, 0);
    case DoorOpen: if (nothingAt(g, ahead)) moveDoor(g, g.aheadSquare, 1); return;
    case DoorLocked: return say(g, WillNotOpen);
    case ChestLocked: return say(g, IsLocked);
    case ChestShut: return lookIntoChest(g);
    case ChestOpen: return setGround(g, g.aheadCell, TileChestShut);
    }
}

// ---- putting down, on the floor or into the open chest in front

void dropItem(Game &g, Slot &s) {
    if (g.areaNumber == LastArea) return say(g, CannotDropHere);
    if (s.empty()) return;
    if (trapped(g, place(g.aheadSquare))) return say(g, CannotDropHere);
    const bool chest = aheadHeight(g) == ChestOpen;
    const bool box = s.item >= FirstBox && s.item < FirstBox + 4;
    if ((box && boxHoldsPrecious(g, s.item)) || g.items[s.item].flags & Precious) return say(g, chest ? NotIntoChest : CannotBeDropped);
    GroundItem *i = g.chestItems;
    if (chest) {
        while (i < g.chestItems + 16 && !(i->slot.item & 0x80)) i++;
        if (i == g.chestItems + 16) return say(g, ChestIsFull);
    } else i = &groundPlace(g);
    i->slot = s;
    s.clear();
    if (!chest) i->slot.item &= 0x7F;
    i->place = place(g.targetPlace);
    sayItem(g, chest ? PutIntoChest : Dropped, i->slot.item);
    if (chest) setGround(g, g.aheadCell, TileChestShut);
    refreshEquipment(g);
    g.out->drawInventory();
}

// ---- pushing a chest: it goes on as long as the player holds the button on it

void pushFrame(Game &g) {
    Creature &h = g.hero;
    const u8 phase = (h.action + 1) & 3;
    if (phase) {
        h.action = (h.action & 0xFC) | phase;
        return pushChest(g, h);
    }
    lookAhead(g, h);
    const Pointer p = playersInput(g);
    if (p.leftHeld() || p.rightHeld()) return;
    if (p.right()) {
        h.state &= ~Posing;
        h.action &= 0xC0;
        refreshEquipment(g);
        h.picture = 0;
        h.wait = 2;
    } else if (p.left() && p.region == 11) {
        h.action &= 0xFC;
        pushChest(g, h);
    }
}
}
