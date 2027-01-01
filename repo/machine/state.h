// All that the game works on while it runs: the hero, all creatures, the floor he is on, all things, the panel, shops, the course of the game, and what
// every program has: pointer, counters, colours. The original had it in its data segment; its programs bring first values for some of it, and saved games
// still have it there. In the data are still: tables and texts from the disks, settings, files, keys, sound, and the places where texts are put together.
#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace state {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

#pragma pack(push, 1)
struct Place {                                 // four steps per square
    u8 y, x;
    u16 number() const { return u16(y | x << 8); }                       // as the original handed it on
    static Place of(u16 n) { return {u8(n), u8(n >> 8)}; }
};

struct Creature {                             // hero, monsters, chests, spells and sparks share this record
    u8 flags, mode, state, traits, condition;
    u8 action;                                // bits 0-2 phase, 3-5 what it is doing, 6-7 direction of the step
    u8 picture, kind;
    Place place, target;
    u8 facing;                                // 0 north, 1 east, 2 south, 3 west
    u8 program, pace, wait;
    u16 life, lifeMax, magic, magicMax;
    u8 strength, strengthPart;                // for spells the two together are the power
    u16 defence;
    u8 intellect, intellectPart, resist, resistPart;
    u16 unknown20;
    u8 level, levelPart;
    Place home;
    u16 drop, caster;
    u16 leaves, unknown2C;                    // the item it drops: number, uses
    u16 power() const { return u16(strength | strengthPart << 8); }
    void setPower(u16 p) { strength = u8(p); strengthPart = u8(p >> 8); }
};
struct Trap { u16 harm, map, place; };        // what the last special floor does; map FFFF = a fall
struct Doors { u16 square[6]; u8 how[6]; };   // up to six doors on the move; how: kind of move in bits 6-7, phase in 0-1
struct Plate { u8 stage, unknown; u16 square; };  // a floor plate being pressed
struct Growth { u16 life, magic, strengthUnused, strength, intellect, resist, experience; };  // still to be paid out
// What is with the hero in his file, before his things ...
struct Hero {
    u8 map, unknown01, program, unknown03;     // program: which of the heroes, 0 to 3; 4 to 10 others that he may turn into
    Growth owed;
    u8 hiddenTime, guardTime, stopTime, powerTime, poisonTime, silenceTime, blindTime, unknownRing;
    u8 magicPause, areaSeen;                   // areaSeen: how much of the map of the whole country he may see
    u8 poisonCures, unknown1D, silenceCures, unknown1F, blindCures, unknown21, fury, step;
    u16 attackScratch, bonusLeft, bonusRight, defenceBonus, magicBonus, resistBonus, unknown30;
    u16 options;                               // the high byte: paces of talk and game
    u8 marker, unknown35[11];
};
// ... and behind them.
struct Story {
    u8 time[16];                               // that he has played, as the counters of the game had it when this was saved
    u8 unknown64[4];                           // the game has no use for them: the Godot version's mark of a randomized game
    u16 seenSum; u8 savedRandom[4];            // the check of the file
    u32 gold, medals;
    u8 notes[256];                             // a bit for each thing that has happened
    u16 visited[64];                           // how many squares he has seen of each map
    u8 onQuickDisk[64];                        // whether a map's file is with the game that is played
};
#pragma pack(pop)

// The floor: what the file of a map has behind its creatures and things, in the same order. Behind it the file has the tables and texts of
// the map's own program; these are still in the data segment, the texts know each other by their addresses.
struct Floor {
    static constexpr int Side = 32, Squares = Side * Side, Bytes = 0x99D;
    u8 notes[128]{};                           // of the map's program: what has happened here
    u16 squaresSeen = 0;                       // how many; the hero has the same number, so the file is known to be the right one
    u8 seen[Squares]{};                        // his own map, column after column from the west; 80h: he has been there
    u8 ground[Squares]{};                      // the height (it says what is there) and in bits 0-1 the way the picture lies
    u16 eventSquares[64]{}, tileTexts[64]{};   // where the map's program does something; addresses of what a look at each height tells
    char name[16]{};
    u8 land = 0, creatures[3]{}, monsters = 0, music = 0;      // numbers of the files with pictures, of the program for monsters, of the tune; FF as before
    u16 waterPace = 0;
    u8 disk = 0, borderTile = 0, borderHigh = 0;               // which disk has its files; what lies around it, as the drawing takes it

    u16 border() const { return u16(borderTile | borderHigh << 8); }
};

struct Thing {                                 // in one place of the bag, of a box, of a shelf, on the ground
    u8 item, uses, bonus, extra;
    bool empty() const { return item == 0xFF && uses == 0xFF; }
    void clear() { item = uses = bonus = extra = 0xFF; }
};
struct Lying { Thing thing; u8 y, x; };        // thing.item with bit 7: nothing here

// All things that somebody may have or take. Others tell them by the addresses that they had in the original (Now::find, Now::address).
struct Items {
    enum Place { LeftHand, Body, RightHand, Magic, Charms, Bag = 6, Boxes = 21, InBox = 12, All = Boxes + 4 * InBox };
    // with the hero in his file
    Thing own[All]{};                          // worn, in the bag, then in each of the four boxes
    struct Store { u8 count; Thing things[30]; u8 owners[30]; } store{};      // left in the store rooms of shops, and in which
    // with the map in its file
    struct Field { Lying ground[32], chests[16]; } field{};                   // what lies about, the newest last; in closed chests
    // while a shop is open: what it sells, what lies here and in other shops, and in which of them; the original clears it as one piece
    struct Shelves { Thing goods[24], here[10], there[20]; u8 owners[60]; } shelves{};
    // carried by the pointer, and the box that is open: 1 to 3, 0 the fourth, FF none
    struct Hand { u16 thing, from, x, y, boxAt; u8 box, drawn; } hand{};
    u16 boxSeen[24]{};                         // what the box shows by now, two for each
};

struct Panel {
    // the hero's numbers as they stand there
    u16 life = 0, mostLife = 0, magic = 0, mostMagic = 0, strength = 0, intellect = 0, resist = 0, level = 0;
    u8 strengthLook = 0, lifeLook = 0;         // 0 in the colours of alarm, 40 as usual
    // name and life of the one that was hit last: their addresses among the creatures, FFFF nobody
    u16 target = 0, targetFrames = 0, nextTarget = 0, targetLife = 0, targetMost = 0;
    // colours of a gauge (its second line has its own) and of the small numbers on things
    u16 ink = 0, empty = 0, inkEdge = 0, emptyEdge = 0, countInk = 0, countShade = 0;
    u16 things[46]{};                          // two for each thing: hands and what is worn, then the bag
    u8 button = 0;                             // the one held of the three: 0 arrow, 1 eye, 2 hand

    void usualColours() { ink = 0x050F; empty = 0x010F; inkEdge = 0x070F; emptyEdge = 0x050F; }
    void forgetNumbers() { life = mostLife = magic = mostMagic = strength = intellect = resist = level = 0xFFFF; }
    void forgetThings() { std::memset(things, 0xFF, sizeof things); }
};

struct Shop {
    // what the map says of it: as it lies in the map's program
    struct Record { u8 portrait; u16 name, talk; u8 texts, modes, goods; };
    static constexpr int RecordBytes = 8;

    Record record{};
    u8 number = 0, music = 0, musicOutside = 0;
    u8 outside[2]{};                           // where a thing is laid that he has sent for
    u8 mode = 0;                               // 0 trade, 1 store room, 2 what other shops keep, 3 to 5 the smith; FF none
    u8 openBox = 0, talked = 0, marked = 0;    // marked: the row below the pointer, FF none
    u16 firstShown = 0;
    u16 list = 0, listHere = 0, listThere = 0; // addresses of the things on the shelf now, of the store room, of the other shops
    u8 count = 0, countHere = 0, countThere = 0;
    u16 shelf[20]{};                           // what the ten rows show, two for each
    u8 bag[60]{};                              // the bag, while it shows what is in a box

    void take(const u8 *from);
    void forgetShelf() { for (u16 &v : shelf) v = 0xFFFE; }
};

// The course of the game, one value for each thing that it has to remember from one picture to the next.
struct Course {
    // text; the colours of small letters: planes in the low byte, colour in the high one
    u8 textColour = 0;
    u16 smallInk = 0, smallShade = 0;
    u8 messageLine = 0, messageColumn = 0, messageScroll = 0, lastColour = 0, messageOver = 0;
    u16 talkAt = 0;
    u8 talkLine = 0, talkColumn = 0, talkFull = 0, talkLinesFree = 0, dashes = 0;
    u16 textEnd = 0, narrationAt = 0, narrationDown = 0;
    // what the hero does and how he is
    u8 tick = 0;
    u16 listChosen = 0;
    u8 listNumber = 0;
    u16 swingWeapon = 0, swingExtra = 0, shownLeft = 0, shownRight = 0, shownDefence = 0, revivalRing = 0;
    u8 dying = 0, noRestart = 0, heroMoved = 0, heroStill = 0, stepHeld = 0, ghost = 0, windowOpen = 0, asleep = 0, snoreCount = 0, snorePace = 0;
    u8 pictureBefore = 0, turning = 0, struggles = 0;
    u16 snare = 0, stairsPlace = 0;
    u8 stairsFacing = 0, stairsMap = 0, stairsTaken = 0;
    u32 playTime = 0, stepsTaken = 0, kills = 0;
    u16 deaths = 0, clockUnused = 0;
    u8 musicBefore = 0, musicOfScene = 0, loadedByScroll = 0;
    u16 fightStyle = 0;
    u8 swing = 0, equipmentChanged = 0, wear = 0, outcome = 0, keepWeapon = 0;
    u16 thrown = 0, shapeSizes = 0;
    // which files are there
    u8 lettersLoaded = 0, monstersLoaded = 0, areaNumber = 0;
    u16 heroShapes = 0;
    u8 shapesC = 0, shapesB = 0, shapesA = 0, landLoaded = 0, spaceHeld = 0;
    u16 damageRules[4]{};
    // view of the dungeon
    u16 wallsEnd = 0;
    u8 walkHeight = 0, flyHeight = 0;
    Doors doors{};
    u8 squareBefore = 0;
    Plate plate{};
    Place viewCorner{};
    u16 newTiles = 0;
    u8 blend = 0, pictureHeld = 0;
    u16 sleepShown = 0, tileRowStep = 0;
    u8 waterTiles[4]{};
    u16 waterPhase = 0, waterWait = 0;
    // the way that he walks by himself, small map
    u16 wayQueueIn = 0, wayQueueOut = 0, wayQueued = 0, way = 0;
    u8 wayLegs = 0, onHisWay = 0, trapsAs = 0, wayStruck = 0, side = 0, messageBlink = 0;
    u16 mapRedraw = 0;
    u8 mapUnder = 0, mapFacing = 0, markerMode = 0, markerShown = 0, markerShownBig = 0;
    u16 mapCorner = 0, gameNumber = 0;
    u8 refused = 0;
    Trap trap{};
    // the curtain between scenes
    u8 curtainStep = 0, curtainOpens = 0, curtainPace = 0, curtainWait = 0;
    u16 curtainCharacter = 0;
    // chance, and what the picture shows
    u16 random = 0;
    u8 tinted = 0, tintedBefore = 0, overlayOn = 0, pauseSteps = 0;
    u16 heroFlies = 0;
    // the square that somebody looked at last, and the blow under way
    u16 looker = 0, aheadTile = 0, aheadCell = 0, aheadCreature = 0, aheadItem = 0, aheadThing = 0, pushed = 0, aheadPlace = 0, aheadSquare = 0, power = 0;
    u16 victimLevel = 0, sheetItem = 0, sheetSlot = 0, combo = 0, dodge = 0;
    u8 scene = 0, saved = 0;
    // in a shop
    u32 price = 0;
    u8 usesBefore = 0, newUses = 0;
};
// What the game, the menu and the films have in common: it goes on when one of them ends and the next begins.
struct Console {
    // pointer: what it covers begins at these places of the screen, FFFF nothing; limits: left, top, right, bottom
    u16 pointerUnder = 0, nextPointerUnder = 0, pointerLimits[4]{}, pointerHidden = 0;
    u8 buttons = 0, buttonsBefore = 0;
    u16 pointerX = 0, pointerY = 0, shownX = 0, shownY = 0, nextX = 0, nextY = 0;
    // as it was asked for last: area in the low byte, buttons in the high one
    u16 readArea = 0, readX = 0, readY = 0;
    u8 flipping = 0, pointerLeft = 0, hurried = 0, smallFrames = 0, pointerShape = 0;
    // counters that go down with each picture
    u16 frameTimer = 0, messageFrames = 0, frameCounter = 0, onePageOnly = 0;
    u8 timers[2]{}, letterPause = 0, counter = 0, stepTimer = 0, walkCounter = 0, messageStays = 0;
    // colours and pages
    u8 brightness = 0, blink = 0, fadeStep = 0, crossFade = 0, coloursChanged = 0;
    u16 fadeTo = 0;
    u8 cyclePlace = 0, cycleOff = 0, allColours[48]{}, colourSteps[48]{}, pageDrawn = 0, pageShown = 0;

    u8 light() const { return brightness & blink; }        // of all colours, FF as they are
    void count() {                             // with each picture
        for (u8 *const t : {&timers[0], &timers[1], &letterPause, &counter, &stepTimer, &walkCounter, &messageStays}) if (*t) --*t;
        if (frameTimer) frameTimer--;
        if (messageFrames) messageFrames--;
    }
};

struct Now {
    Hero hero{};
    Story story{};
    Creature creatures[48]{};                  // the hero himself, 29 of the map, two companions, 16 effects
    Floor floor;
    Items items;
    Panel panel;
    Shop shop;
    Course course;
    Console console;                           // the last one: this is here in every program
    bool here = false;                         // the game itself runs, not the menu or a film: these have their own things at the same places

    // The places in the data segment: of a program that has just been loaded, and of a saved game. While the game itself does not run, only the console is kept there.
    void keep(u8 *data) const;
    void bring(const u8 *data);
    void keep(u8 *data, unsigned from, unsigned bytes) const;     // only what stands there: for the files
    void bring(const u8 *data, unsigned from, unsigned bytes);
    Creature &creatureAt(u8 *data, u16 at) {   // creatures know each other by their addresses; patterns for new ones are in the data
        const u16 n = u16(at - 0x0BD2);
        return *reinterpret_cast<Creature *>(here && n < sizeof creatures ? reinterpret_cast<u8 *>(creatures) + n : find(data, at));
    }
    u8 *find(u8 *data, u16 at);                // the programs of the maps and the texts know some of it by its address; all else is in the data
    u16 address(const u8 *data, const void *p) const;      // and back
};
Now &now();                                    // the one there is
}
