// Rules of the game: chance, items, fights, growth, afflictions.
// Everything works directly on the game's own records; nothing here knows where they are.
#pragma once
#include <cstdint>
#include "tuning.h"
#include "../machine/state.h"

namespace rules {
using u8 = uint8_t; using u16 = uint16_t; using i16 = int16_t; using u32 = uint32_t;

#pragma pack(push, 1)
using Place = state::Place;                    // four steps per square
using Trap = state::Trap;
using DoorMoves = state::Doors;
using Plate = state::Plate;
using Growth = state::Growth;                 // still to be paid out
using Creature = state::Creature;             // hero, monsters, chests, spells and sparks share this record
static_assert(sizeof(Creature) == 46);

using Slot = state::Thing;                     // one place in the inventory

struct ItemType {
    u8 flags, picture, durability, category;
    u8 attack, defence, magicPower, resist;
    u16 price; u8 priceHigh, useEffect, power, unknown0D;
    u16 name;
};
static_assert(sizeof(ItemType) == 16);

struct HandPair { u8 left, right, swap, style; };
struct SwingLook { u8 picture, swing; };
struct LevelRow { u16 life, magic; };
struct GroundItem { Slot slot; Place place; };   // slot.item with bit 7: nothing here
#pragma pack(pop)

// flags
enum : u8 { Free = 0x80, Passive = 0x40, Object = 0x20, Tall = 0x08 };   // nobody jumps over the tall ones
// state
enum : u8 { Posing = 0x01, Guarding = 0x02, WasHit = 0x04, HitHard = 0x08, Hidden = 0x10, Shielded = 0x20, Frozen = 0x40, Venomous = 0x80 };
// traits; the first three belong to attackers and spells
enum : u8 { TeachesHero = 0x01, IsMagic = 0x02, NoExperience = 0x04, Reflects = 0x08, HalvesIce = 0x10, HalvesFire = 0x40, Untouchable = 0x80 };
// condition
enum : u8 { Struck = 0x02, Blind = 0x10, Silenced = 0x20, Poisoned = 0x40 };

enum class Hit : u8 { None, Light, Heavy };
enum class Outcome : u8 { Normal = 1, Blocked = 2, Immune = 3 };   // also the wear of the weapon
enum class Style : u8 { Slash = 1, Bare = 2, Thrust = 5 };
enum class Hand { Left, Right, Both };
enum class Use { Spent, Kept };                                    // does using the item wear it?

struct Sound { u8 priority, id; };

// What the pointer is on (1 to 20 around the hero, 40 to 43 hex buttons, from 80 hex on slots of the inventory) and the buttons.
struct Pointer {
    u8 region, buttons;
    bool left() const { return buttons & 1; }
    bool right() const { return buttons & 2; }
    bool leftHeld() const { return buttons & 4; }             // it was down already last time
    bool rightHeld() const { return buttons & 8; }
};
enum class Screen : u8 { Options, QuickLoad, QuickSave, Status, Hero, Pause };

// Steps of the scenes and other things that only the programs of the maps ask for: number and text go to the routine as it takes them.
enum class Stage : u8 {
    MapMessage,                               // text: in the map's program
    HidePointer, ShowPointer,
    PlayMoves,                                // text: a list of moves for everybody on the map
    Speaker, SpeakerLeaves, Says,             // a big picture and what it says; number: which picture, text: its name
    TalkWindow, TalkText,                     // the small window; text: the creature that speaks, then what it says
    LoadTalk,                                 // number: of the text, it comes to one fixed place
    Bank1, Bank2, Bank3, ShopPictures, Area,  // number: of the file with the pictures
    Background,                               // text: which plane pattern
    Unblank,                                  // number: as for blankWindow
    CloseMessage,
    Name,                                     // text: under the map's name; number: where on the screen
    Pause,                                    // until the game's own timer has run out
    HeroProgram,                              // number: which one, and in the high byte the look of the window
    ForgetTarget,                             // and its gauge
    Menu,                                     // text: a list of choices, only drawn
    FadeIn,
    ShopScene, DoorScene, SceneProgram,       // text: what the program of a shop or a game reads, in the map's program; the first two do all around it
};

// What the rules ask of the rest of the game.
struct Outside {
    virtual void message(u16 text) = 0;
    virtual void flash(u8 times) = 0;
    virtual void closeWindow(u8 window) = 0;
    virtual void palette(u16 which) = 0;
    virtual void drawInventory() = 0;
    virtual void drawLife() = 0;
    virtual void drawMagic() = 0;
    virtual void drawStrength() = 0;
    virtual void drawIntellect() = 0;
    virtual void drawResist() = 0;
    virtual void drawLevel() = 0;
    virtual void drawTargetGauge() = 0;
    virtual void drawHero(u16 programAndStyle) = 0;
    virtual void drawMap() = 0;
    virtual void drawFrame() = 0;
    virtual void waitFrame() = 0;
    // the program of the present map
    virtual bool mapBlocks(u8 height, Place) = 0;                 // may nobody enter?
    virtual bool mapTrap(const Creature &who, u16 height, u16 place, Trap &) = 0;   // special floor; fills in map and place
    virtual void changeMap(u16 map, u16 place) = 0;
    virtual void mapDeath(u8 number) = 0;                         // a monster the map waits for has died
    // Hand (or an item) laid on a square: did the map answer? If not, one map hands back another square, which a bomb then asks about.
    virtual bool mapTakes(Place &, Slot *) = 0;
    virtual bool mapLooks(Place) = 0;                             // a look at a square: did the map answer?
    virtual void mapFrame() = 0;
    virtual void turnOf(Creature &) {}                            // whose program comes now
    // programs of creatures that are not in C++ here
    virtual void creatureProgram(Creature &) = 0;                 // of the map (11 to 16) and of the monsters (20 on)
    virtual void companionProgram(Creature &) = 0;                // of the hero program, number 0
    // the player
    virtual Pointer readPointer() = 0;
    virtual void pointerShape(u8) = 0;
    virtual void pointerOnMap(bool) = 0;
    // screens of their own, they return when closed
    virtual void screen(Screen) = 0;
    virtual void itemSheet(const Slot &) = 0;
    virtual void talk(Creature &) = 0;
    virtual void sign(u8 style, u16 text) = 0;                    // something to read, a text in the map's program
    virtual void openBox(u8 number, Slot &) = 0;
    virtual Use specialEffect(u8 number) = 0;
    // drawing and music
    virtual void drawModes() = 0;
    virtual void drawMiniMap() = 0;
    virtual void drawMarker(u8) = 0;
    virtual void drawField() = 0;
    virtual void moveWater() = 0;                                 // squares whose picture moves
    virtual void blankWindow(u8) = 0;
    virtual void music(u8) = 0;
    virtual void fadeMusic(u8) = 0;
    virtual void loadLastSave() = 0;
    virtual void restart() = 0;
    // in a shop
    virtual void shopSays(u8 line) = 0;                           // 0: takes the last line away
    virtual u8 ask(u16 text) = 0;                                 // 1 yes, 2 no
    virtual u8 choose(u16 menu) = 0;                              // waits for a click on one of its lines, from 1; 0: the right button
    virtual void waitClick() = 0;
    virtual void drawPurse() = 0;
    virtual void drawShelf() = 0;
    virtual void unmarkShelf() = 0;
    // Until the music has gone out. The next step after it has to be another one that the game does, with nothing changed in between.
    virtual void waitFaded() = 0;
    virtual bool stage(Stage, u16 text, u16 number = 0) = 0;      // carry
    virtual void moveCreatures() = 0;                             // each one's program, once
    virtual u16 sceneStep(u16 moves) = 0;                         // one step of a list of moves; where the next one begins
};

struct Shop {
    u32 &price;
    u8 &openBox, &usesBefore, &newUses, &mode;                    // mode: 0 trade, 1 store room, 2 what other shops keep, 3 to 5 the smith
    u8 &shown, &storedHere, &storedElsewhere, &storeCount;
    Slot *here, *elsewhere, *store;                               // 10, 20 and together 30 places
    u8 *elsewhereOwners, *storeOwners, *shelves, *shownBag;
    u8 &shownHere, &shownElsewhere; Place &outside;
};

struct Game {
    Outside *out;
    u8 *memory;                               // start of the game's data, for the few addresses it stores
    state::Now &own;                          // what is not in there any more
    u8 *at(u16 address) const { return own.find(memory, address); }        // where that is now
    Slot &slotAt(u16 address) const { return *reinterpret_cast<Slot *>(at(address)); }
    Creature &creatureAt(u16 address) const { return own.creatureAt(memory, address); }
    u16 address(const void *p) const { return own.address(memory, p); }

    u16 &random;
    Creature *creatures;                      // [0] is the hero
    Creature &hero;
    Creature *effects;                        // 16 spells and sparks
    Creature &boltTemplate, &novaTemplate;
    const ItemType *items;
    const u8 *betterArmour;
    const HandPair *handPairs; int handPairCount;
    const LevelRow *levels;
    const u8 *pointSize;                      // hundredths for a point of strength, intellect, resistance: 100, or 120 for a slow learner
    const SwingLook *swings;                  // the special blow of each fighting style
    const Place *steps;                       // one step for each direction, then the four slanting ones: north-east, south-east, south-west, north-west

    // carried and worn
    Slot &leftHand, &rightHand, &body, &magicItem, *charms, &noWeapon;
    // worked out from the equipment
    u16 &bonusLeft, &bonusRight, &attackScratch, &defenceBonus, &magicBonus, &resistBonus, &fightStyle, *statusTexts;
    u16 &shownLeft, &shownRight, &shownDefence;

    Growth &owed;
    u8 &hiddenTime, &guardTime, &unknownTime, &powerTime, &poisonTime, &silenceTime, &blindTime, &lastTime;
    u8 &magicPause, &poisonCures, &silenceCures, &blindCures;

    u8 &tick; u16 &frame;
    u8 &heroProgram, &mapNumber, &dying, &asleep, &frozenWorld, &floorTile;
    u8 &refused;                              // "nothing happened" when an item is used
    u8 &heroStep, &equipmentChanged;

    // the current fight
    u16 &target, &targetPlace, &power, &victimLevel;
    u8 &side, &outcome, &wear, &swing; u16 &swingWeapon, &swingExtra;
    u16 &gaugeTime, &gaugeOf, &brokenItem;
    u32 &kills;

    u8 &soundOff; Sound &sound;
    u16 &shownStrength, &shownMagic, &shownMagicMax; u16 &smallInk;
    // hero programs 0 to 3 are the four heroes; 4 to 10 have one way of fighting only
    int kind = 0;
    bool hasStyles() const { return kind < 4; }

    Creature &beamTemplate, &imageTemplate;
    Creature *companions;                     // [0] and [1]: thrown weapons that come back, and the like
    GroundItem *groundItems;                  // 32
    u8 *ground, *seen; u8 &borderTile;        // 32 x 32 squares
    u8 &walkLimit, &flyLimit;                 // floors from this height on stop walkers, fliers
    // the square in front of the last one that looked
    u16 &looker, &aheadTile, &aheadCell, &aheadSquare, &aheadItem, &aheadThing;
    u8 &heroMoved, &heroStill, &quietMove, &trapState; Trap &trap; Plate &plate;
    u32 &stepsTaken;
    u8 &button, &aiming, &fury, &keepWeapon, &quakeTime, &worldPause;
    DoorMoves &doors; const u8 *doorFrames, *chestFrames;   // four phases for each kind of move
    u16 &stairsPlace; u8 &stairsFacing, &stairsTaken;
    u8 &turning, &mapMarked, &options, &unknownRing; u16 &thrown, &drawing, &pushed;
    Place &view; const Place *viewShift;
    u16 &shownLife, &shownLifeMax;

    // the hero's frame and the player's commands
    const u8 *code;                           // for the routes that maps prescribe
    const u8 *keys;                           // key bits as the PC-98 has them, group by group
    u8 &stopTime;                             // while it runs nobody but the hero moves
    u8 &stepHeld; u16 &revivalRing; u8 &noRestart, &screenOpen, &snoreCount, &snorePace, &pictureBefore, &musicBefore, &musicNow, &musicOn;
    u8 &struggles; u16 &snare; u8 &spaceHeld;
    u16 &frameTimer, &commandHeld, &combo, &dodge;
    u8 &speedOptions, &marker; u16 &trapCell, &mapCorner, &pointerRead, &pointerX, &pointerY; u8 &pointerInMap;
    u8 &heroRedraw, &mapStep, &pauseTimer, &areaNumber; u16 &deaths;
    u16 &route; u8 &routeSteps, &routeStruck;
    u32 &gold; GroundItem *chestItems;        // what lies in the 16 closed chests
    u16 &inspected; u8 *goldText; const u16 *tileTexts;
    Creature &shadowTemplate; u8 *glitter;
    const u16 *gradePrices; Shop shop;
    bool lastFight = false;                   // the program of the last map has put other damage rules in place of the usual ones
    u16 *eventSquares; u8 &windOptions, &stairsMap;            // squares where the map's program does something
    u8 *events; u16 &waterPhase;              // notes of the map programs (kept with the map); picture of moving squares
};

// chance
u16 randomWord(Game &);
u8 randomBelow(Game &, u8 limit);

void playSound(Game &, u8 id, u8 priority);

// places
u8 distanceToHero(const Game &, Place);
u8 directionToHero(const Game &, const Creature &);
bool squareAhead(const Game &, const Creature &, u8 direction, Place &out);
Creature *creatureAhead(Game &, const Creature &, u8 direction);
Creature *thingAhead(Game &, const Creature &, u8 direction);      // chests and spells too
GroundItem *itemAhead(Game &, const Creature &, u8 direction);
Creature *creatureOver(Game &, const Creature &);                 // on or stepping to the same square
Creature *creatureAt(Game &, const Creature &except, Place);
bool effectAt(const Game &, const Creature &except, Place);
bool wallAhead(Game &, const Creature &, u8 direction);           // for walkers
bool cliffAhead(Game &, const Creature &, u8 direction);          // for whatever flies
bool shutAhead(Game &, const Creature &, u8 direction);           // for monsters: special floors too
void lookAhead(Game &, Creature &);
bool onScreen(const Game &, Place);

// moving: a quarter of a square per call, the direction is chosen on the first of the four
void advance(Game &, Creature &, u8 turn);                        // through everything
void step(Game &, Creature &, u8 turn);                           // stopped by walls and creatures
void glide(Game &, Creature &, u8 turn);                          // stopped by high walls only
void leap(Game &, Creature &, u8 turn);                           // two squares, over one creature
void turnBy(Game &, Creature &, u8 turn);
void explore(Game &);
void finishStep(Game &, Creature &);
bool stepOnTrap(Game &, const Creature &, Place);
void calmHero(Game &);
void knock(Game &, Creature &victim, u8 direction);
void jump(Game &, u8 keys);
Creature &newEffect(Game &, const Creature &like);
Creature &newCompanion(Game &, const Creature &like);
Creature *freeCompanion(Game &);
Creature &sparkAhead(Game &);                 // a copy of the hero on the square in front

// items
u16 armourOf(const Game &, u8 item, u8 bonus);
bool updateEquipment(Game &);                 // false: these two cannot be held together
void refreshEquipment(Game &);
void removeSparks(Game &);
void wearItem(Game &, Slot &);
void shownPowers(Game &, const Creature &);

// fights
Hit strike(Game &, const Creature &attacker, Creature &victim, u16 power);
void castAt(Game &, const Creature &spell, Creature &victim, u16 power);
void freeze(Game &, Creature &spell, Creature &victim);
void startAttack(Game &, Creature &hero);
void heroSwing(Game &, Hand, bool staleHeavy);
void heroSwing(Game &, Hand, Creature &victim, bool staleHeavy);
void blowFrame(Game &);                       // one frame of a blow under way
void startCharge(Game &, u8 keys);            // the blow out of a jump over the creature in front
bool counterBlow(Game &);
void letLoose(Game &);                        // both buttons after a long hold: familiars, charms, the whirl
void wideDigits(u8 *text, u16 number);        // five of them, as wide as the other letters
void harm(Game &, Creature &, u16 damage);    // past every defence
void teachStrength(Game &, const Creature &victim);
void teachIntellect(Game &, const Creature &victim);
void teachExperience(Game &, const Creature &victim);
void showGauge(Game &, const Creature &);

// time
void heroTick(Game &);
void countDown(Game &);
void recoverMagic(Game &);
bool painfulGround(Game &);
void loseLevel(Game &);

// afflictions, each turned away by a stock of cures
void poison(Game &, Creature &, u8 time);
void silence(Game &, Creature &, u8 time);
void blind(Game &, Creature &, u8 time);

// using items
Use healingPotion(Game &, Creature &);
Use magicPotion(Game &, Creature &);
Use healingPoison(Game &, Creature &);
Use magicPoison(Game &, Creature &);
Use healSpell(Game &, Creature &);
Use fireSpell(Game &, Creature &);
Use fireRing(Game &, Creature &);
Use iceSpell(Game &, Creature &);
Use iceRing(Game &, Creature &);
Use novaSpell(Game &, Creature &);
Use novaRing(Game &, Creature &);
Use guardSpell(Game &, Creature &);
Use guardRing(Game &, Creature &);
Use powerSpell(Game &, Creature &);
Use powerRing(Game &, Creature &);
Use hidingPotion(Game &, Creature &);

// ---- world.cpp: what flies, burns, dies and falls to the ground

// one frame of each program of spells and thrown things
void fadeProgram(Game &, Creature &);         // 1
void thrownProgram(Game &, Creature &);       // 2
void boltProgram(Game &, Creature &);         // 3 fire, 4 ice
void blastProgram(Game &, Creature &);        // 5
void flameProgram(Game &, Creature &);        // 6
void smokeProgram(Game &, Creature &);        // 7
void leechProgram(Game &, Creature &);        // 8
void stoneProgram(Game &, Creature &);        // 9, 10
void quickBoltProgram(Game &, Creature &);    // 10
void bombProgram(Game &, Creature &);         // 17

GroundItem &groundPlace(Game &);              // for one more item; the oldest one goes
void die(Game &, Creature &);                 // if it has no life left and nothing hits it any more
void perish(Game &, Creature &);
void comeBack(Game &, Creature &);
void recoverFromKnock(Game &, Creature &, u8 turn);

void joinRings(Game &, Slot &into, Slot &from, u8 uses);
Use antidote(Game &, Creature &);
Use searchScroll(Game &, Creature &);
Use coinToss(Game &);
Use throwDagger(Game &, Creature &, Slot &);
Use throwNinjaDagger(Game &, Creature &, Slot &);
Use bomb(Game &, Creature &, Slot &, u16 asked);     // asked: the place whose floor the map is asked about
Use bell(Game &);
Use strangeRing(Game &, Creature &);

// ---- walk.cpp: hero and monsters on their feet

u8 preyAround(const Game &, const Creature &);                    // bits 3-0: behind, left, ahead, right
Creature *preyAt(Game &, Place);                                  // the hero or a companion
Creature *preyAhead(Game &, const Creature &);
bool heroInLine(const Game &, const Creature &);                  // clear view along a row or column
u8 awayFromHero(Game &, Place, u8 &exits);                        // one of the open directions, FF if all lead to him
bool shutToFliers(Game &, const Creature &, u8 direction);
enum class Walk { Turned, TurnedAtCorner, Moved };
Walk wander(Game &, Creature &);
Walk hover(Game &, Creature &);
void turnAtCorner(Game &, Creature &, u8 exits);
void turnAtRandom(Game &, Creature &);

bool knockHero(Game &, u8 direction);         // true if it moves him
void throwHero(Game &);
void placeHero(Game &, u8 facing, Place);
void pushChest(Game &, Creature &hero);
void heroSteps(Game &);                       // a frame of jumping, climbing, being thrown and the like
bool heroFalls(Game &);                       // true: he lies on the ground and may move again
void walkForward(Game &); void walkBack(Game &); void walkSideways(Game &, u8 turn);
void turnHero(Game &, u8 turn, u8 keys);
void releaseThrown(Game &);

void moveDoor(Game &, u16 square, u8 how);    // how: 0 to 3
void doorsTick(Game &);
void setGround(Game &, u16 cell, u8 tile);
void openChest(Game &, Creature &hero, u16 cell);

// ---- frame.cpp: one frame of the game, one of the hero, and what the player orders
void choosePace(Game &);
void frame(Game &);                           // everything between two waits for the clock
void allCreatures(Game &);
void heroFrame(Game &);
Pointer playersInput(Game &);
void followRoute(Game &);

// ---- monsters.cpp
// leftover: what the register AL holds; one of them (47.6) looks at a square by it
bool monsterProgram(Game &, Creature &, u8 file, u8 number, u8 leftover = 0);     // false: there is none
// ---- masters.cpp
bool masterProgram(Game &, Creature &, u8 file, u8 number, u8 leftover);

// ---- companions.cpp
bool companionProgram(Game &, Creature &);    // the program 0 of this hero; false: he has none

// ---- shop.cpp
u32 unitPrice(const Game &, u8 item, u8 bonus);
void buyingPrice(Game &, const Slot &); void sellingPrice(Game &, const Slot &); void storageFee(Game &, const Slot &);
bool repairPrice(Game &, const Slot &);       // false: it needs none
void sell(Game &, Slot &); void buy(Game &, const Slot &);
void repair(Game &, Slot &, bool armour); void engrave(Game &, Slot &);
void openStore(Game &, u8 shop); void closeStore(Game &, u8 shop); void tidyStore(Game &);
enum class Cure { Silence, Poison, Blindness };
void refillCures(Game &, Cure); void healAll(Game &);
void deposit(Game &, Slot &); void withdraw(Game &, Slot &); void reclaim(Game &, Slot &);

// ---- pack.cpp: picking up, putting down, using
bool boxHoldsPrecious(const Game &, u8 box);
bool nothingAt(const Game &, Place);
bool trapped(Game &, Place square);
void useSlot(Game &, Slot &);
Use hammer(Game &, Creature &);
void useFront(Game &, Pointer);               // walk, look or take, as the mode is
void lookFront(Game &, Pointer);
void takeFront(Game &, Pointer);
void dropItem(Game &, Slot &);
void putDown(Game &, Slot &);                 // the same if there is room before him, else he says why not
void addGold(Game &, u16);
void pickMarker(Game &);
void pushFrame(Game &);
}
