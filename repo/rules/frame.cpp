// One frame of the game: everybody moves once, and the hero does what the player wants.
#ifdef B3_LAYERS
#include "quick.h"
#include "team.h"
#endif
#include "places.h"
#include <algorithm>

namespace rules {
namespace {
u8 phaseOf(const Creature &c) { return c.action & 3; }
constexpr u8 GuardPose = 0x08, HidingGain = 50;
enum Text : u16 { NoMana = 0x730A, RingBroke = 0x738F, CannotDropHere = 0x73A6, ChestIsShut = 0x73BD };
enum : u8 { ChestShut = 0x21, ChestOpen = 0x22, DoorShut = 0x25 };         // squares
constexpr u8 RevivalRing = 0x4C, HealingArmour = 0x2C, HidingCharm = 0x4D, MapWithoutMagic = 0x33;
constexpr u16 Used = 0xFFFF;

// key groups of the keyboard, eight keys each
struct Keys {
    const u8 *k;
    bool escape() const { return k[0] & 0x01; }
    bool enter() const { return k[3] & 0x10; }
    bool space() const { return k[6] & 0x10; }
    bool stop() const { return k[12] & 0x01; }
    bool shift() const { return k[14] & 0x01; }
    bool anyCommand() const { return k[6] || k[7] || k[8] || k[9] || k[10]; }
};
Keys keysOf(const Game &g) { return {g.keys}; }

Slot &slot(Game &g, int n) { return (&g.leftHand)[n]; }
}

// ---- the game

// Frames to wait: the player's setting, but slow while he stands still; asleep, as fast as it goes.
void choosePace(Game &g) {
    u16 pace = 8;
    if (g.asleep || g.speedOptions & 2) pace = 1;
    else if (g.speedOptions & 1) pace = 4;
    else if (g.options & 0x80) {
        const Creature &h = g.hero;
        const u8 now = doing(h);
        const bool busy = g.heroMoved || now == Stepping || now == Thrown || (now == Resting && h.action & 7);
        pace = busy ? 4 : 6;
    } else if (g.options & 0x40) pace = 6;
    if (tuning->walkPace != 100 && !g.asleep && (g.heroMoved || doing(g.hero) == Stepping)) pace = std::max(1, pace * 100 / tuning->walkPace);
    g.frameTimer = pace;
}

void frame(Game &g) {
    choosePace(g);
    g.tick++;
    g.out->mapFrame();
    doorsTick(g);
    g.out->moveWater();
    heroTick(g);
    g.out->drawModes();
    g.out->drawFrame();
    allCreatures(g);
    heroFrame(g);
}

namespace {
void runProgram(Game &g, Creature &c) {
    switch (c.program) {
    case 0: return g.out->companionProgram(c);
    case 1: return fadeProgram(g, c);
    case 2: return thrownProgram(g, c);
    case 3: case 4: return boltProgram(g, c);
    case 5: return blastProgram(g, c);
    case 6: return flameProgram(g, c);
    case 7: return smokeProgram(g, c);
    case 8: return leechProgram(g, c);
    case 9: return stoneProgram(g, c);
    case 10: return quickBoltProgram(g, c);
    case 17: return bombProgram(g, c);
    case 18: g.looker = g.address(&c); return die(g, c);
    case 19: return;
    default: return g.out->creatureProgram(c);
    }
}
}

// The last ones first, so what a creature sends out waits for the next frame.
void allCreatures(Game &g) {
    if (g.stopTime) return;
    for (Creature *c = g.creatures + 47; c > g.creatures; c--) {
        if (c->flags & Free) continue;
        g.out->turnOf(*c);
        if (c->mode & 2) comeBack(g, *c);
        else if (c->condition & 8) recoverFromKnock(g, *c, 0);
        else runProgram(g, *c);
    }
}

// ---- the player

namespace {
constexpr u8 OverMap = 0x10, AtEnemy = 0x0E;

u8 pointerShape(const Game &g, u8 region) {
    static constexpr u8 shapes[] = {15, 3, 4, 12, 6, 8, 7, 9, 3, 3, 3};
    if (region == 0x12 || region == 0x13) return OverMap;
    if (region >= 0x80) return g.button == 1 ? 1 : g.button == 2 ? 13 : 0;
    if (region < 10 || region > 20) return 0;
    if (region == 11 && g.button) return g.button;
    if (region == 13 && g.target) return AtEnemy;
    return shapes[region - 10];
}

// A blinded hero sees colours dance.
void dazzle(Game &g) {
    static constexpr u8 colours[] = {10, 11, 12, 13, 14, 15, 16, 17, 20};
    auto entry = [&](int i) -> u16 & { return *reinterpret_cast<u16 *>(g.glitter + 6 * i + 4); };
    for (int i = 0; i < 9; i++) entry(i) = colours[i];
    for (int i = 0; i < 9; i++) {
        const u16 r = randomWord(g) & 0x107;
        if (!(r & 0x100)) entry(i) = r + 10;
    }
    g.out->palette(g.address(g.glitter));
}
}

// Waits for a button until little of the frame's time is left.
Pointer playersInput(Game &g) {
    if (g.hero.condition & Blind) dazzle(g);
    for (;;) {
        const Pointer p = g.out->readPointer();
        const u8 shape = pointerShape(g, p.region);
        const bool inMap = shape == OverMap;
        if (inMap && g.pointerInMap != 1) {
            g.out->stage(Stage::HidePointer, 0);
            g.out->pointerShape(shape);
            g.pointerInMap = 1;
            g.out->pointerOnMap(true);
            g.out->stage(Stage::ShowPointer, 0);
        } else if (!inMap && g.pointerInMap) {
            g.pointerInMap = 0;
            g.out->stage(Stage::HidePointer, 0);
            g.out->pointerShape(shape);
            g.out->pointerOnMap(false);
            g.out->stage(Stage::ShowPointer, 0);
        } else g.out->pointerShape(shape);
        const bool both = p.left() && p.right() && !p.leftHeld() && !p.rightHeld();
        if (g.dodge && p.region == 13 && both) g.dodge = 0xFFFF;
        if (p.left() || p.right() || g.frameTimer <= 2) return p;
    }
}

// ---- notes on the map: the player chooses one of 16 marks and sets it where he likes

namespace {
u8 &noteUnderPointer(Game &g) {
    const u16 across = u8(g.pointerX - 8) >> 3, down = u8(g.pointerY - 0x100) >> 3;
    return g.seen[u16(across * 32 + down + g.mapCorner)];
}
void setNote(Game &g) {
    u8 &note = noteUnderPointer(g);
    const bool under = g.trapCell == u16(&note - g.seen);
    const u8 old = under ? g.trapState : note, now = g.marker | (old & 0x80);
    note = now;
    if (now == old) return;
    if (under) g.trapState = now;
    g.out->drawMiniMap();
}
void copyNote(Game &g) {
    const u8 mark = noteUnderPointer(g) & 0x7F;
    if (mark >= 16) return;
    g.marker = mark;
    g.out->drawMarker(mark);
}
}

void pickMarker(Game &g) {
    if (g.pointerRead & 0x400 || g.pointerY < 0xEB || g.pointerY > 0xFA) return;
    g.marker = u16(g.pointerX - 0x10) >> 3;
    g.out->drawMarker(g.marker);
}

// ---- commands

namespace {
void setMode(Game &g, u8 button) { g.button = button; g.out->drawModes(); }
void toggleMode(Game &g, u8 button, Pointer p) {
    if (!p.leftHeld()) g.button = g.button == button ? 0 : button;
    g.out->drawModes();
}

void guard(Game &g) {
    g.hero.state |= Guarding;
    g.hero.picture = GuardPose;
}

void sleep(Game &g) {
    if (g.kind == 1) g.snoreCount = 1;
    g.asleep = 1;
    g.out->closeWindow(2);
}

// An enemy two squares away, with nothing high in between.
bool enemyBeyond(Game &g) {
    Creature &h = g.hero;
    const Place from = h.target = h.place;
    if (cliffAhead(g, h, h.facing)) return false;
    squareAhead(g, h, h.facing, h.place);
    const Creature *c = creatureAhead(g, h, h.facing);
    h.place = from;
    return c && !(c->flags & Object);
}

// Whom the button strikes at: some weapons reach further, some fly.
bool canAttack(Game &g) {
    if (g.target) return true;
    const u8 weapon = g.rightHand.item, height = g.aheadTile >> 8;
    const bool taking = g.button == 2;
    switch (g.kind) {
    case 1:
        if (weapon >= 0x1F && g.mapNumber != MapWithoutMagic && (weapon <= 0x23 || weapon == 0x25)) return true;
        return g.fightStyle == 1 && enemyBeyond(g);
    case 2:
        if (g.fightStyle == 2) return taking && height < g.walkLimit;
        if (weapon == 0x0F) return taking && height < g.walkLimit;
        if (weapon == 0x0B || weapon == 0x0D) return taking;
        return weapon >= 0x2D && weapon <= 0x2F && height < g.flyLimit;
    case 3: return (g.fightStyle == 2 || g.fightStyle == 3) && enemyBeyond(g);
    case 5: case 9: return taking;
    case 6: return taking || enemyBeyond(g);
    default: return false;
    }
}

// Holding the button and nobody to strike, some heroes gather themselves, which lets them glow or rage.
void gather(Game &g) {
    Creature &h = g.hero;
    const u16 c = g.combo;
    if (g.kind == 2) {
        guard(g);
        if (c <= 11) return;
        if (u8(c) == 15) { g.fury = 80; return; }
        Creature &shadow = newEffect(g, g.shadowTemplate);
        shadow.place = h.place;
        shadow.picture = u8(c - 11);
        shadow.program = shadow.wait = 1;
        return;
    }
    const bool able = g.kind == 1 || g.kind == 9 || (g.kind == 3 && g.magicItem.item >= 0x4D && g.magicItem.item <= 0x4F);
    if (!able || c < 14) return guard(g);
    h.picture = c == 14 ? 0x1C : 0x1D;
    if (c > 14) g.combo -= 2;
}

void attackButton(Game &g, Pointer p) {
    if (!p.leftHeld() && canAttack(g)) return startAttack(g, g.hero);
    gather(g);
}

bool gathers(const Game &g) {
    const u8 weapon = g.rightHand.item;
    switch (g.kind) {
    case 1: return weapon == 0x24 || (weapon >= 0x1F && weapon <= 0x22);
    case 2: return g.fightStyle == 0 || g.fightStyle == 2;
    case 3: case 9: return true;
    default: return false;
    }
}
bool canGather(const Game &g) { return (g.kind >= 1 && g.kind <= 3) || g.kind == 9; }

void clickedSlot(Game &g, u8 n, Pointer p) {
    if (n <= 2 && g.button == 0) return attackButton(g, p);
    if (p.leftHeld()) return;
    Slot &s = slot(g, n);
    if (g.button == 0) return useSlot(g, s);
    if (g.button == 1) {
        if (s.empty()) return;
        g.inspected = g.address(&s);
        g.brokenItem = g.address(&g.items[s.item]);
        return g.out->itemSheet(s);
    }
    if (n <= 5) return;                       // what is worn has to be taken off first
    putDown(g, s);
}
}

void putDown(Game &g, Slot &s) {
    const u8 height = g.aheadTile >> 8;
    if (height == ChestShut) return g.out->message(ChestIsShut);
    if (height != ChestOpen && (height == 5 || height == 6 || g.out->mapBlocks(height, place(g.targetPlace)) || height >= g.walkLimit))
        return g.out->message(CannotDropHere);
    dropItem(g, s);
}

namespace {

void command(Game &g, u8 region, Pointer p) {
    const u8 keys = p.buttons;
    switch (region) {
    case 1: return setMode(g, 0);
    case 2: return toggleMode(g, 1, p);
    case 3: return toggleMode(g, 2, p);
    case 4: case 12: return turnHero(g, -1, keys);
    case 6: case 14: return turnHero(g, 1, keys);
    case 5: case 20: return walkForward(g);
    case 7: case 16: return walkSideways(g, 3);
    case 9: case 17: return walkSideways(g, 1);
    case 8: case 15: return walkBack(g);
    case 10: return startCharge(g, keys);
    case 11: return useFront(g, p);
    case 13: return attackButton(g, p);
    case 18: return pickMarker(g);
    case 19: return setNote(g);
    }
}

void leftButton(Game &g, Pointer p) {
    const u8 region = p.region;
    if (region == 0x41) { if (!p.leftHeld()) g.out->screen(Screen::Status); return; }
    if (region == 0x42) { if (!p.leftHeld()) sleep(g); return; }
    if (region == 0x43) { if (!p.leftHeld() && !(g.hero.state & 0x0F)) g.out->screen(Screen::Hero); return; }
    if (region == 0xA1) return;
    if (region >= 0x80) return clickedSlot(g, region - 0x80, p);
    if (region < 1 || region > 0x2C) return;
    if (canGather(g)) g.combo = region == 13 && p.leftHeld() && gathers(g) ? (g.combo + 1) & 15 : 0;
    command(g, region, p);
}

void rightButton(Game &g, Pointer p) {
    if (p.rightHeld()) return;
    Creature &h = g.hero;
    switch (p.region) {
    case 13: {
        if (doing(h) == Falling) return;
        Slot &s = g.magicItem;
        if (g.kind == 3 && s.item == HidingCharm && g.mapNumber != MapWithoutMagic) {
            // the fourth hero's charm hides him for an eighth of his magic
            const u16 cost = h.magicMax >> 3 ? h.magicMax >> 3 : 1;
            if (cost <= h.magic) {
                h.magic -= cost;
                if (s.uses != 0x7F) wearItem(g, s);
                g.hiddenTime = g.hiddenTime + HidingGain > 0xFF ? 0xFF : g.hiddenTime + HidingGain;
                h.state |= Hidden;
                return;
            }
            g.out->message(NoMana);
        }
        return useSlot(g, s);
    }
    case 0x12: return;
    case 0x13: return copyNote(g);
    case 0x41: return g.out->screen(Screen::Options);
    case 0x42: return g.out->screen(Screen::QuickLoad);
    case 0x43: return g.out->screen(Screen::QuickSave);
    default: return g.button == 1 ? toggleMode(g, 2, p) : g.button == 2 ? setMode(g, 0) : toggleMode(g, 1, p);
    }
}

// Lying where he fell he can only turn, or jump up.
void leftButtonFallen(Game &g, Pointer p) {
    switch (p.region) {
    case 0x41: if (!p.leftHeld()) g.out->screen(Screen::Status); return;
    case 1: return toggleMode(g, 1, p);
    case 2: case 10: return jump(g, p.buttons);
    case 3: return toggleMode(g, 2, p);
    case 4: case 12: return turnHero(g, -1, p.buttons);
    case 6: case 14: return turnHero(g, 1, p.buttons);
    case 18: return pickMarker(g);
    case 19: return setNote(g);
    }
}

void fallenHero(Game &g) {
    lookAhead(g, g.hero);
    const Pointer p = playersInput(g);
    if (p.right()) return rightButton(g, p);
    if (p.left()) return leftButtonFallen(g, p);
    const u8 arrows = g.keys[7];
    if (!(arrows & 0x1C)) { g.commandHeld = 0; return; }
    if (g.commandHeld) return;
    g.commandHeld = 1;
    if (arrows & 0x08) return turnHero(g, -1, arrows);
    if (arrows & 0x10) return turnHero(g, 1, arrows);
    if (keysOf(g).shift()) return jump(g, 0);
    g.commandHeld = 0;
}

// Nothing to do. An enemy in front is awaited with the weapon raised; a spear guards all four sides.
void idle(Game &g) {
    Creature &h = g.hero;
    if (g.kind == 0 && g.fightStyle == 5) {
        for (int i = 0; i < 4; i++)
            if (creatureAt(g, h, h.place + square(g.steps[(h.facing - 2 + i) & 3]))) return guard(g);
        return;
    }
    if (g.target && !(g.creatureAt(g.target).flags & Object)) guard(g);
}

// The keys: arrows and the shift key, two for look and take, the number block for the bag.
void keyboard(Game &g) {
    const u8 *k = g.keys;
    const bool shift = keysOf(g).shift();
    const u16 held = g.commandHeld;
    g.commandHeld = 0;
    enum : u8 { Insert = 0x01, Delete = 0x02, Up = 0x04, Left = 0x08, Right = 0x10, Down = 0x20, Home = 0x40, Help = 0x80 };
    const u8 a = k[7], b = k[8], c = k[9], d = k[10];
    const Pointer fresh{0, 0};
    // The seven of the number block is taken for a mouse button held down, and then these do nothing.
    const bool blocked = b & 4;
    if (a & Insert) { if (!blocked) sleep(g); return; }
    if (a & Delete) { if (!blocked) g.out->screen(Screen::Status); return; }
    if (a & Up) {
        if (!shift) return walkForward(g);
        g.commandHeld = 0xFF;
        return held ? idle(g) : startCharge(g, b);
    }
    if (a & Down) return walkBack(g);
    // these act once for each time they are pressed, but sidesteps go on
    g.commandHeld = held;
    if (held) return idle(g);
    g.commandHeld = 0xFF;
    if (a & Left) { if (!shift) return turnHero(g, -1, b); g.commandHeld = 0; return walkSideways(g, 3); }
    if (a & Right) { if (!shift) return turnHero(g, 1, b); g.commandHeld = 0; return walkSideways(g, 1); }

    struct Key { u8 group, bit; int does; };
    enum { OptionsKey = -1, LoadKey = -2, SaveKey = -3 };
    const Key table[] = {{a, 6, 0}, {a, 7, 1}, {b, 0, 2}, {b, 1, OptionsKey}, {b, 2, 3}, {b, 3, 4}, {b, 4, 5}, {b, 5, LoadKey}, {b, 6, 6}, {b, 7, 7},
                         {c, 0, 8}, {c, 1, SaveKey}, {c, 2, 9}, {c, 3, 10}, {c, 4, 11}, {c, 6, 12}, {c, 7, 13}, {d, 0, 14}};
    for (const Key &key : table) {
        if (!(key.group >> key.bit & 1)) continue;
        switch (key.does) {
        case OptionsKey: return g.out->screen(Screen::Options);
        case LoadKey: return g.out->screen(Screen::QuickLoad);
        case SaveKey: return g.out->screen(Screen::QuickSave);
        default: return useSlot(g, slot(g, 6 + key.does));
        }
    }
    if (k[6] & 0x80) return takeFront(g, fresh);
    if (k[6] & 0x40) return lookFront(g, fresh);
    g.commandHeld = 0;
    idle(g);
}

// Caught in something, he frees himself click by click.
void struggle(Game &g, Pointer p) {
    Creature &trap = g.creatureAt(g.snare);
    trap.picture &= 0xFE;
    if (g.kind == 3) g.dodge = 0;
    const bool space = keysOf(g).space();
    if (!space) g.spaceHeld = 0;
    if (space && !g.spaceHeld) g.spaceHeld = 1;
    else if (p.leftHeld() || p.rightHeld() || !(p.left() || p.right())) return;
    g.hero.picture = 2;
    trap.picture++;
    if (--g.struggles == 0) trap.flags |= Free;
}

void listen(Game &g) {
    Creature &h = g.hero;
    if (g.equipmentChanged) { g.equipmentChanged = 0; refreshEquipment(g); }
    h.picture = 0;
    lookAhead(g, h);
    const Pointer p = playersInput(g);
    if (g.struggles) return struggle(g, p);
    if (counterBlow(g)) return;
#ifdef B3_LAYERS
    if (team::wanted >= 0 && team::change(g)) return;
    if (g.own.course.heroShapes >> 8 != team::look(g.heroProgram)) g.out->drawHero(g.heroProgram << 8 | u8(g.fightStyle));
    if (quick::wish.what != quick::Do::Nothing && quick::work(g)) return;
#endif
    if (p.buttons == 7 && (g.kind == 1 || g.kind == 3 || g.kind == 9)) { if (p.region == 13) letLoose(g); return; }
    if (p.left()) return leftButton(g, p);
    if (p.right()) return rightButton(g, p);
    const Keys keys = keysOf(g);
    if (keys.space() && g.button == 0) {      // the space bar is the button on the enemy
        const u8 held = g.commandHeld >> 8 & 4;
        g.commandHeld = 0xFFFF;
        return leftButton(g, {13, u8(1 | held)});
    }
    if (keys.anyCommand()) return keyboard(g);
    if (keys.stop()) return g.out->screen(Screen::Pause);
    g.commandHeld = 0;
    idle(g);
}

// ---- death and sleep

bool fallen(const Creature &h) { return doing(h) == Falling; }

void startDying(Game &g) {
    Creature &h = g.hero;
    if (g.struggles) { g.struggles = 0; g.creatureAt(g.snare).flags |= Free; }
    g.revivalRing = 0;
    for (int i = 5; i >= 0; i--) if (slot(g, i).item == RevivalRing) g.revivalRing = g.address(&slot(g, i));
    g.dying = 20;
    g.pictureBefore = h.picture;
    playSound(g, 9, 11);
    g.musicBefore = g.musicNow;
    g.out->fadeMusic(2);
    g.screenOpen = 1;
    h.mode |= 0x20;
    h.flags |= Passive;
    h.picture = fallen(h) ? 0x13 : 0x20;
}

void dyingHero(Game &g) {
    Creature &h = g.hero;
    g.aiming = 0;
    if (--g.dying) {
        if (g.dying > 16) return;
        h.picture = fallen(h) ? 0x13 : g.dying > 13 ? 0x21 : g.dying > 10 ? 0x22 : 0x23;
        return;
    }
    if (g.revivalRing == Used) { g.revivalRing = 0; h.picture = g.pictureBefore; return; }
    if (g.revivalRing) {
        playSound(g, 8, 11);
        g.out->flash(8);
        g.slotAt(g.revivalRing).clear();
        g.out->drawInventory();
        g.out->message(RingBroke);
        g.screenOpen = 0;
        g.out->music(g.musicBefore);
        h.life = h.lifeMax;
        h.mode &= ~0x20;
        h.flags &= ~Passive;
        g.revivalRing = Used;
        g.dying = 1;
        h.picture = fallen(h) ? 0x0F : 0x14;
        return;
    }
    // that was all; a click goes back to the last save
    if (g.musicOn & 1) g.out->music(0);
    g.out->pointerShape(0);
    g.dying++;
    const Pointer p = g.out->readPointer();
    if (p.leftHeld() || p.rightHeld() || !(p.left() || p.right()) || g.noRestart) return;
    g.dying = 0;
    g.out->stage(Stage::HidePointer, 0);
    g.out->blankWindow(0);
    g.out->drawField();
    g.out->fadeMusic(4);
    g.pauseTimer = 60;
    g.mapStep = 0;
    g.out->loadLastSave();
    g.out->waitFrame();
    g.screenOpen = 0;
    g.deaths++;
    g.heroRedraw = 0xFF;
    g.out->restart();
}

// A button or key wakes him, and each few frames he regains a point of life.
void sleepingHero(Game &g) {
    Creature &h = g.hero;
    do {
        const Keys keys = keysOf(g);
        bool wake = keys.escape() || keys.enter();
        if (!wake) {
            const Pointer p = g.out->readPointer();
            if (!p.leftHeld() && !p.rightHeld()) wake = p.left() ? p.region == 0x42 : p.right();
        }
        if (wake) {
            g.asleep = 0;
            g.out->closeWindow(3);
            return;
        }
    } while (g.frameTimer > 1);
    if (--g.snoreCount & 0x80) { g.owed.life++; g.snoreCount = g.snorePace; }
    h.picture = 0;
    h.state &= ~Guarding;
}

// The second hero's robe heals her, the fourth hero's charm heals him while he is hidden.
void healingClothes(Game &g, bool painful) {
    const bool robe = g.kind == 1 && !painful && g.body.item == HealingArmour;
    const bool charm = g.kind == 3 && g.magicItem.item == HidingCharm;
    if (!(robe || charm) || g.asleep) return;
    if (!(--g.snoreCount & 0x80)) return;
    g.snoreCount = 16;
    Creature &h = g.hero;
    if (h.life && !(charm && !g.hiddenTime) && h.life != h.lifeMax) h.life++;
}

void turningHero(Game &g) {
    Creature &h = g.hero;
    h.picture = 0;
    h.action &= 0xC7;
    turnBy(g, h, g.turning);
}

// What holds him shakes him to and fro.
void heldHero(Game &g) {
    Creature &h = g.hero;
    if (h.action & 4) { h.picture = 0; h.action &= 0xC0; return; }
    h.picture ^= 1;
    h.action = (h.action & 0xF8) | ((h.action + 1) & 7);
}

void act(Game &g) {
    Creature &h = g.hero;
    switch (doing(h)) {
    case Striking: return blowFrame(g);
    case Pushing: return pushFrame(g);
    case 3: return openChest(g, h, g.aheadCell);
    case Stepping: return heroSteps(g);
    case Falling: if (heroFalls(g)) fallenHero(g); return;
    case Held: return heldHero(g);
    case Thrown: return turningHero(g);
    }
    if (phaseOf(h)) return step(g, h, 0);
    listen(g);
}
}

void heroFrame(Game &g) {
    Creature &h = g.hero;
    g.out->turnOf(h);
    if (g.kind == 2 || g.kind == 3) h.traits &= ~Untouchable;
    if (g.kind == 3 && g.dodge) g.dodge--;
    const bool creeping = g.kind == 2 ? h.picture == 9 : h.picture >= 9 && h.picture <= 11;
    if (creeping) {                           // these pictures last two frames
        if (g.stepHeld != 1) { playSound(g, 5, 8); g.stepHeld = 1; return; }
        g.stepHeld = 0;
        if (g.kind == 3) g.dodge = 2;
    }
    g.heroStill = g.heroMoved != 0;
    g.heroMoved = 0;
    countDown(g);
    if (g.kind == 2 && g.fury) g.fury--;
    if (g.dying) return dyingHero(g);
    if (h.life == 0 && !(h.state & (WasHit | HitHard))) return startDying(g);
    recoverMagic(g);
    healingClothes(g, painfulGround(g));
    if (g.asleep) return sleepingHero(g);
    if (!(--h.wait & 0x80)) return;
    h.wait = h.pace;
    h.state &= ~(Guarding | Frozen);
    if (g.aiming) return followRoute(g);
    act(g);
}

// ---- a route the map prescribes: bytes of a direction and a number of steps, F0 ends it

namespace {
constexpr u8 EndOfRoute = 0xF0;
enum class Way { Open, Closed, Jump, Wait };

bool nextLeg(Game &g, u8 &direction) {
    const u8 leg = g.code[g.route++];
    if (leg == EndOfRoute) return false;
    direction = leg >> 4;
    g.routeSteps = leg & 15;
    return true;
}
bool sunken(u8 height) { return height >= 4 && height <= 6; }
}

namespace {
// Doors are opened and gaps leapt over if the player's options allow it.
Way wayAhead(Game &g) {
    Creature &h = g.hero;
    Place p;
    if (!squareAhead(g, h, h.facing, p)) return Way::Closed;
    const Creature *c = creatureAhead(g, h, h.facing);
    const u8 height = g.ground[cellOf(p)] >> 2;
    if (!c || !(c->flags & Object)) {
        if (effectAt(g, h, p) || g.out->mapBlocks(height, p)) return Way::Closed;
        if (height == DoorShut) {
            if (!(g.options & 8)) return Way::Closed;
            moveDoor(g, word(p) >> 2 & 0x3F3F, 0);
            h.wait = 4;
            g.routeSteps++;
            return Way::Wait;
        }
        if (height >= g.flyLimit) return Way::Closed;
        if (height < g.walkLimit) {
            Trap ignored;
            if (sunken(height)) return Way::Closed;
            if (!g.out->mapTrap(h, height, word(p), ignored)) return Way::Open;
        }
    }
    if (!(g.options & 2)) return Way::Closed;
    const Place from = h.place;
    h.place = p;
    const bool wall = wallAhead(g, h, h.facing);
    Place beyond{};
    squareAhead(g, h, h.facing, beyond);
    h.place = from;
    if (wall) return Way::Closed;
    const u8 landing = g.ground[cellOf(beyond)] >> 2;
    Trap ignored;
    if (sunken(landing) || g.out->mapTrap(h, landing, word(beyond), ignored)) return Way::Closed;
    if (g.routeSteps == 1) {                  // the leap takes the first step of the next leg as well
        u8 direction;
        if (!nextLeg(g, direction) || direction != h.facing) return Way::Closed;
    } else g.routeSteps--;
    return Way::Jump;
}
}

void followRoute(Game &g) {
    Creature &h = g.hero;
    const Pointer p = g.struggles ? Pointer{0, 1} : g.out->readPointer();
    if (p.left() || p.right()) { g.aiming = 0; return act(g); }
    switch (doing(h)) {
    case Striking:
        if (!g.routeStruck) { g.routeStruck = 1; g.routeSteps++; }
        return blowFrame(g);
    case Thrown:
        g.route--;
        g.routeSteps = 1;
        return turningHero(g);
    case Stepping:
        if (g.heroStep != 3) g.aiming = 0;
        return act(g);
    case Falling:
        g.aiming = 0;
        return act(g);
    }
    if (phaseOf(h)) return step(g, h, 0);
    g.routeStruck = 0;
    lookAhead(g, h);
    if (g.routeSteps == 1) {
        u8 direction;
        if (!nextLeg(g, direction)) { g.aiming = 0; return; }
        if (direction != h.facing) {
            const bool right = direction == ((h.facing + 1) & 3);
            h.action = (h.action & 0xC0) | Thrown << 3;
            h.picture = right ? 5 : 4;
            g.turning = right ? 1 : -1;
            return;
        }
    } else g.routeSteps--;
    switch (wayAhead(g)) {
    case Way::Closed: g.aiming = 0; return;
    case Way::Wait: return;
    case Way::Jump: return jump(g, 0);
    case Way::Open: break;
    }
    const Place from = h.place;
    walkForward(g);
    if (doing(h) != Striking && same(from, h.place)) g.aiming = 0;
}
}
