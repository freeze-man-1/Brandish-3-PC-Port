// The drawing of MAIN, the game itself. Works on the game's own memory (the records and tables of places.h) and on a
// Screen; whatever it leaves behind in memory is what the original leaves.
#pragma once
#include <cstdlib>
#include "places.h"
#include "scratch.h"
#include "../machine/state.h"
#include "host.h"
#include <initializer_list>

namespace draw {

inline u16 word(u8 low, u8 high) { return u16(low | high << 8); }
inline u8 low(u16 v) { return u8(v); }
inline u8 high(u16 v) { return u8(v >> 8); }

// A word in the game's memory.
class Word {
public:
    explicit Word(u8 *p) : p_(p) {}
    operator u16() const { return word(p_[0], p_[1]); }
    Word &operator=(u16 v) { p_[0] = low(v); p_[1] = high(v); return *this; }
    Word &operator=(const Word &v) { return *this = u16(v); }
    Word &operator+=(u16 v) { return *this = u16(*this + v); }
private:
    u8 *p_;
};

struct Row { u16 at; int bytes; };             // a piece of a line on the screen

class Painter {
public:
    // memory: the first megabyte as the game sees it; code, data: its segments
    Painter(u8 *memory, u16 code, u16 data, Screen &screen) : s(screen), memory_(memory), code_(memory + code * 16), data_(memory + data * 16), codeSegment_(code), dataSegment_(data) {}

    // ---- pages and pointer (pages.cpp)
    void hidePointer();                        // 021C, counts
    void showPointer();                        // 0209
    void drawPointer();                        // 0431, on the page that is seen
    void drawPointerOnNext();                  // 06C3, on the page about to be shown
    void erasePointer();                       // 0954
    void pointerMoved();                       // 0A8D: the next page is now the one that is seen
    void choosePointer(u8 shape);              // 02B6
    void markerPointer(u8 marker);             // 0304
    void shiftPointer() { own.pointer.shift(); }   // 03F1
    void setArea(u16 list);                    // 037A: which place on the screen means what
    void flipDrawn();                          // 1014
    void flipShown();                          // 1048
    template <class Draw> void onBothPages(Draw draw) {
        draw();
        if (console.onePageOnly) return;
        console.flipping = 1;
        flipDrawn();
        draw();
        flipDrawn();
        console.flipping = 0;
    }
    void pen(u8 colour, u8 planes = 0x0F);     // 0FDA
    void penDone();                            // 100C
    void sendColours();                        // 11A7
    void newColours(u16 list);                 // 1360
    void clear();                              // 20AE, both pages
    void clearPage();                          // 20CF
    void copyPages();                          // 2425: the page seen becomes like the one drawn on
    void clearText(u16 character);             // 5E6C

    // ---- text (text.cpp)
    struct Printed { u16 end, next; };         // place behind the last character; what follows the text and its arguments
    Printed print(u16 text, u16 place);        // 20F9: 16 dots high
    Printed printSmall(u16 text, u16 place);   // 275C: 10 dots high, digits and capitals
    Printed printNarrow(u16 text, u16 place);  // 400B: wide characters squeezed to 8 dots
    void copyFromCode(u16 text);               // 4622
    void wideGlyph(u16 jis);                   // 1057
    void narrowGlyph(u16 jis);                 // 10DD
    void printWide(u16 place);                 // 2300
    void printHalf(u16 place);                 // 2345
    void smallCharacter(u8 c, u16 place);      // 286F
    void decimals(u32 value);                  // 4B33, 4B38, 4B3F
    static u16 jisOf(u16 shiftJis);            // 22E0
    static u8 smallIndex(u8 c);

    // ---- frames and boxes (boxes.cpp). Dots from the upper left corner, the ends included
    struct Box { u16 left, top, right, bottom; };
    void frame(Box, u8 colour, u8 planes = 0x0F);      // 313D
    void frameSized(u16 place, u16 firstDot, u16 width, u16 height, u8 colour, u8 planes);   // 31E3
    void block(Box, u8 colour, u8 planes = 0x0F);      // 3264
    void line(Box, u8 colour, u8 planes = 0x0F);       // 305A
    void blockOfWords(u16 place, u16 words, u16 lines, u8 colour, u8 planes);  // 330E
    void window(Box);                          // 3FF0
    void titledWindow(Box, u16 title);         // 3F7B
    void keep(u16 place, u16 words, u16 lines);        // 3E8D: part of the screen into the buffer
    void bringBack();                          // 3EDC
    void putPicture(u16 segment, u16 from, u16 place, u16 words, u16 lines);   // 3EF3: planes line by line
    void putPlanes(u16 segment, u16 from, u16 place);  // 4964: size first, then one plane after the other
    void slideButton(u8 button);               // 3F31
    void clearMessage();                       // 25D5
    void clearMessagePage();                   // 25F6
    void scrollMessage();                      // 2688

    // ---- panel (panel.cpp)
    void allGauges();                          // 338C
    void drawLife(); void drawMagic(); void drawStrength(); void drawIntellect(); void drawResist(); void drawLevel();   // 339F 33F2 3409 345F 3478 3491
    void drawTarget();                         // 359D
    void forgetTarget();                       // 419A
    void clearTarget();                        // 413B
    void paper(u16 place, int bytes);          // 416E on both pages: 16 lines of the colour of paper
    void paperHere(u16 place, int bytes);      // 416E, only on the page that is drawn on
    void clearSmall(u16 place);                // 374E
    void gauge(u8 part, u8 whole, u16 place);  // 37B4
    void number(u16 text, u16 place);          // 36B4
    void inventory();                          // 3951
    void item(u16 slot, u8 item, u8 uses, u16 place);   // 3A0F
    void emptySlot(u16 place, u8 colour);      // 3A76, 3AB9
    void itemPicture(u16 shape, u16 place);    // 3AE1
    void count(u8 value, u16 place);           // 3B1E
    void bar(u16 place, u8 colour, u8 planes); // 3C2B: 8 x 16 dots
    void bigDigit(u16 digit, u16 place, u16 ink, u16 shade);   // 3B6A
    void solidTile(u16 tile, u16 place, u16 step = Screen::Line - 2);       // 3C71: all but the white dots
    void tile(u16 tile, u16 place, u16 step = Screen::Line - 2);       // 3D18: 16 x 16 dots
    void tileOnBoth(u16 tile, u16 place, u16 step = Screen::Line - 2); // 3CF7
    void modes();                              // 463B
    void modePicture(u16 &seen, u16 first, u16 place, bool near);       // 46D3, 46ED: four tiles, unless they are there
    void gaugeOfTwo(u16 now, u16 most, u16 &seenNow, u16 &seenMost, u16 place);   // 3518
    void gaugeOfOne(u16 value, u8 whole, u16 &seen, u16 place); // 34A3

    // ---- dungeon (dungeon.cpp)
    void composeView();                        // 6458: which tile goes where
    void putTile(u16 tile, u16 place);         // 615B: 16 x 16 dots, returns nothing, the place moves on by 2
    void darken(u16 colour);                   // 3E04
    void coverView(u16 tile);                  // 3E3A
    void overlay();                            // 6EB7
    void smallFrames();                        // 6DA6
    void moveWater();                          // 4F45
    void tileKinds(u16 first, u16 count);      // 4BB3
    void renumber(u16 segment, u16 from, u16 count, u16 by);   // 4BFD
    u16 groundPicture(u8 y, u8 x);             // 6787
    bool outOfView(u8 y, u8 x);                // 6D6D
    u16 merge(u16 below, u16 above);           // 6A3B
    void sprite(u16 record, u16 picture, u8 y, u8 x);  // 69D1
    void creature(u16 record, u16 picture, u8 y, u8 x);// 695A
    u8 *shapes() { return segment(w(at::ShapeSegment)); }
    void sendView();                           // 6049-60DD
    void smallMap();                           // 2A17
    void stageStep(u16 &at, u16 who);          // AAFB
    u8 questionInTheMiddle(u16 text, u16 x, u16 y);        // 53CE
    void leapAfterLoading(const Registers &);              // 8FF8: two keys held while loading
    void leapAfterLoadingDone();                           // 911D
    void heroOnMap();                          // 29B7
    void heroOffMap();                         // 299A
    void wholeMap();                           // 2CDB
    void marker();                             // 2F46
    void markerNow();                          // 2F4E
    void showMarkers();                        // 293E
    void hideMarkers();                        // 3022
    void keepMarkers();                        // 333A
    void bigMarker();                          // 2FAB

    // ---- the view as it is shown each step, and what happens over it (view.cpp). These let time pass
    void frameOfGame();                        // 6006
    void frameBelow(u16 bytes) { stack = u16(stack - bytes); frameOfGame(); stack = u16(stack + bytes); }    // where the original has pushed that much, its call included
    void deadMessage();                        // 6E73
    void sleepPicture();                       // 6245: the game goes on without the view, a picture fills up instead
    void sleepLine(u16 tile, u16 line, u16 place);     // 63AE
    void sleepColumn(u16 tile, u16 dots, u16 place);   // 63F9
    void flash(u8 times);                      // 2466
    void openCover(u8 kind);                   // 5E97: text characters over the view go away in 16 steps
    void closeCover(u8 kind);                  // 5E9C
    void finishCover();                        // 5ED0
    void showView(u8 kind);                    // 5FF6, 5FFE: with the curtain opening
    void coverStep();                          // 5EE7
    void coverWith(u16 character);             // 5F2C
    u16 printText(u16 text, u8 line, u8 column);       // 5F77: text layer, returns the place behind the text
    void textAttributes(u8 line, u8 column, u16 cells, u8 attribute);  // 5FC3, 5FC9, 5FCF

    // ---- windows with text and questions (windows.cpp)
    struct Pointer { u16 x, y; u8 area, buttons; bool pressed() const { return buttons & 3; } bool still() const { return buttons & 0x0C; } };
    Pointer readPointer();                     // 022E: buttons 1 left 2 right, times 4: they were down before, too
    void sound(u16 what);                      // 1282
    void message(u16 text);                    // 2494
    void messageFromCode(u16 text);            // 2491
    void messageLine();                        // 2635
    void talk(u16 text);                       // 41E6
    void clearTalk();                          // 4358
    void talkLine();                           // 44BA
    void scrollTalk();                         // 44F3
    u8 waitForPlayer();                        // 4574
    u8 question(u16 texts);                    // 53E2: 1 yes, 2 no
    bool flag(u16 number, u8 &mask, u16 &place);       // 4CCB: of the story
    void narration(u16 text, u16 place);       // 4997: letters appear slowly, from left to right
    void scrollNarration(u16 place);           // 4AAD
    void blinkMessage(bool on);                // 26E5
    void talkInWindow(u16 text);               // 7F7A
    bool chooseFromList(u16 list, u8 &number); // 5DB7: false = given up
    void listOfTexts(u16 list);                // 5D8C
    void listEntry(u16 list, u8 number, bool chosen);  // 5E07, 5E3A

    // ---- screens (screens.cpp)
    void sign(u8 picture, u16 text);           // 48C9
    void openTalk(u16 record);                 // 7EA2
    void statusFrames();                       // 5600
    void switches();                           // 56F5
    void pointerSpeed();                       // 5742
    void talkSpeed();                          // 5778
    void gameSpeed();                          // 57AA
    void routeSwitches();                      // 57E3
    void mapScreen();                          // 2E61
    void markScreen();                         // 2EC7
    void itemSheet();                          // 7960
    void talkTo(u16 record);                   // 7E4A
    void loadTalk(u8 number);                  // 7F9F
    void heroSheet();                          // hero program 0: ED27
    void heroSheetText();                      // ED53
    void heroPage(const Registers &, u16 look);        // EC93; the page is at another place in each hero program
    u16 heroPageLook(Registers, u16 look, u16 afterCarrying, u16 done);                  // ECBD
    void itemSheetText();                      // 79BC
    u16 defenceOf(u8 item, u8 grade);          // 534E
    u32 priceOf(u8 item, u8 grade);            // 538E
    void boxContents();                        // 86A1
    void shelf();                              // 47A6
    void shelfItem(u16 slot, u8 item, u16 place);      // 47E6
    void clearShelfItem(u16 place);            // 4898
    void portrait(u8 number, u16 name);        // AA0B
    void endPortrait();                        // AA97
    void picture(u8 number, u16 place);        // 1744
    void nothingShown();                       // 4725
    void drawAll();                            // 4737: the whole screen anew
    void markSmallMap();                       // 7CA6
    void markWholeMap();                       // 7D02
    u8 markOfSmallMap();                       // 7D5B
    u8 markOfWholeMap();                       // 7D93
    void chooseMarker();                       // 7DBB
    void pointerOverMap(bool over, bool marks);        // 5C00, 5D26
    void keepUnderThing(u16 x, u16 y);         // 87C6
    void bringBackUnderThing();                // 87EF
    void thingAt(u16 x, u16 y);                // 8797

    // ---- disks (files.cpp)
    void loadGame();                           // 1810
    void loadHero();                           // 182A
    void storeHero();                          // 1B4B
    void loadHeroProgram(u8 number, u8 disk);  // 1B15
    void refreshHero();                        // 1F4A
    void loadHeroShapes(u8 style, u8 hero);    // 1CCF
    void dress(u8 style, u8 hero, u8 form);    // costume.cpp
    static inline int costumeTiles = 0;        // what the last one needed
    void creaturesA(u8 number, u8 disk);       // 1D38
    void creaturesB(u8 number, u8 disk);       // 1DDA
    void creaturesC(u8 number, u8 disk);       // 1E1C
    void thingShapes();                        // 1E8D
    void effectShapes();                       // 1ED8
    void ownCharacters(u8 set);                // 1E51
    void land(u8 number, u8 disk);             // 1BC7
    void talkPicture(u16 member, u8 number);   // 1F5C 1F62 1F68
    void music(u8 number, u8 leftover);        // 1F23
    void fadeMusic(u8 pace);                   // 1298
    void monsterProgram(u8 number);            // 1AD7
    void loadMap();                            // 1961
    void enterMap(u8 map);                     // 18BC
    void storeMap();                           // 1A10
    void countSeen();                          // 503C
    u16 checksum(u16 segment, u16 at);         // 1B89
    void copyHero();                           // 1FAF
    void copyMaps();                           // 2019
    void saveGame();
    void saveHero();
    u16 random();                              // 4B1E

    // ---- the player's own screens and the loops that wait for him (options.cpp)
    void dropMessage();                        // 13FD
    bool pauseOfLoop();                        // 1411: true = time for the next frame
    bool playersInput(Pointer &);              // 6F3C: true = a button, or time is up
    // Those that wait for the player come in pieces: the opening ends where the original looks at the pointer, then each look is one call.
    void optionScreen(const Registers &);      // 55A1
    bool options(const Registers &);                         // 5811
    void optionScreenDone();                   // 55DB
    void chooseMarks(const Registers &);       // 5C57
    bool marksLook();                          // 5C87
    void fadeOut();                            // 12A8
    void fadeIn();                             // 12C6
    Pointer waitForClick();                    // 0269

    // ---- from map to map; things in the hand (travel.cpp)
    [[noreturn]] void changeMap(u8 map, u8 facing, u16 place); // 1549: ends in the main loop
    [[noreturn]] void playMap();               // 15C8
    void leaveMap(u8 to);                      // 1667
    void sceneBetween();                       // 1698
    void showMap();                            // 1725
    void finishDoor(int number);      // 1620
    void groundAt(u16 place, u8 picture);
    void freeCompanions();                     // 508D
    void carryThing(const Registers &);        // 83AA
    u16 carryLook();                           // 840E
    [[noreturn]] void carryOver();             // 8640
    void flashMessage(u16 text);               // 8649
    void ringBreaks(u8 ring);                  // 865E
    void openBox(u8 kind, Registers);          // 8A0C 8A10 8A14 8A18
    u16 closeBox();                            // 8A7D

    // ---- the hero finds a way (route.cpp)
    void planRoute(const Registers &);         // A418
    u16 routeLook(const Registers &);          // A450
    void showMapForChoice();                   // A500
    bool squareOnMap(u8 area, u16 &square);    // 9133
    void squaresForWay(Registers);             // A51A
    bool spreadWay(u16 goal);                  // A59D
    void writeWay(u16 creature);               // A786
    void leapSpell(const Registers &);         // 8F3F
    bool leapLook(const Registers &);          // 8F5E

    // ---- scenes (stage.cpp)
    void playMoves(u16 commands, u16 creature);// AAC8
    void speaker(u8 number, u16 name);         // A9F6
    void monsterScene(Registers);              // 81F3: up to the call of the program at C700 ...
    void monsterSceneDone();                   // 8201: ... and what comes after it
    void doorScene(Registers);                 // 8158, 818E
    void doorSceneDone(Registers);
    void prepareScreen();                      // 00BD
    void beginGame();                          // 1370
    void beginPlay();                          // 13AC
    void movePointer(u16 x, u16 y);            // 03C3
    void routeWindow();                        // 7020
    void saveWindow();                         // 7056
    void loadWindow();                         // 70AB
    void pauseWindow();                        // 711D
    void pauseWindowDone();                    // 7172
    void slidingPictures();                    // map 23: C556
    void shipInWindow();                       // map 54: C212
    void clockOfMap();                         // map 59: B793
    [[noreturn]] void toTheEnding();           // map 59: B924
    void routeChosen(bool givenUp);            // 58E9
    void routeWindowDone();                    // 7038
    void overMarks(u8 area);                   // 5D26
    Host *host = nullptr;
    Translation *translation = nullptr;

    u8 &b(u16 at) { return data_[at]; }
    Word w(u16 at) { return Word(data_ + at); }
    u8 &code(u16 at) { return code_[at]; }
    u8 *segment(u16 number) { return memory_ + number * 16; }
    u8 *tileDots(u16 tile) { return segment(u16(tile * 8 + w(at::TileSegment))); }     // 32 bytes for each plane
    u8 *data() { return data_; }
    Screen &s;
    Scratch &own = scratch();
    state::Floor &floor = state::now().floor;
    // Squares by their number; what lies beyond the last one is what lay there in the original's memory.
    u8 &seen(u16 square) { return square < floor.Squares ? floor.seen[square] : named(u16(at::saved::HeroMap + square)); }
    u8 &ground(u16 square) { return square < floor.Squares ? floor.ground[square] : named(u16(at::saved::Ground + square)); }
    Word note(u8 i) { return Word(floor.notes + i); }
    void clocksOf(state::Story &, state::Course &, bool keep);
    u8 &named(u16 at) { return *state::now().find(data_, at); }        // what a text or a list knows by its address, wherever it is now
    Word namedPair(u16 at) { return Word(&named(at)); }
    state::Items &items = state::now().items;
    state::Hero &self = state::now().hero;
    state::Story &story = state::now().story;
    state::Creature *const creatures = state::now().creatures;         // [0]: the hero
    state::Creature &creatureAt(u16 at) { return state::now().creatureAt(data_, at); }
    u16 namedWord(u16 at) { return word(named(at), named(u16(at + 1))); }
    state::Panel &panel = state::now().panel;
    state::Shop &shop = state::now().shop;
    state::Course &course = state::now().course;
    state::Console &console = state::now().console;
    u16 pushed = 0;                            // bytes put on the original's stack by the routine that runs
    u16 stack = 0x7F0;                         // the original's stack pointer: it limits how far one can see (dungeon.cpp)

    void service(u16 which, u16 ax, u16 archive, u16 member, u16 at, u16 bytes);
    void waitCounter(u8 frames);
    void waitFrame(Wait);
    // The original goes on with a routine of its own (or one that is in C++ as well) and then at `back`.
    [[noreturn]] void goOnWith(u16 routine, u16 back, const Registers *with = nullptr, u16 above = 0) {
        const u16 sp = u16((above ? above : stack) - 2);
        w(sp) = back;
        host->leave(routine, sp, with);
        std::abort();
    }
    [[noreturn]] void returnAll(u16 at, int carry = Registers::Nobody);        // all registers and the return address are on the stack there
    void push(u16 v) { pushed = u16(pushed + 2); w(u16(stack - pushed)) = v; }
    void pushAll(const Registers &);
    // Registers for a routine of the original's: everything in the data segment.
    Registers forCall(u16 ax) const { Registers r; r.ax = ax; r.ds = r.es = dataSegment_; return r; }
private:
    Registers callWith(u16 routine, int al, u16 creature);     // al -1: the routine does not look at it
    void throughDoor(u8 down, u8 right);       // 81D3
    void sceneOver();
    void unpackTo(u16 segment, u16 at);
    void archive(u16 record, u8 disk);
    void shapes(u16 segment, u16 archiveRecord, u16 member, u16 list, u16 words, u16 firstTile, u16 tiles);
    u16 creatureShapes(u8 number, u8 disk, u16 to, u16 list, u16 firstTile);
    [[noreturn]] void playLoaded();
    void setMarker(u8 marker);
    bool option(const Pointer &, Registers);
    bool putThing(u16 from, u16 to);
    u16 slotOfArea(u8 area);
    void loadChosen();
    [[noreturn]] void endGame(u8 reason);
    bool mark(u16 square);
    u8 *const memory_, *const code_, *const data_;
    const u16 codeSegment_, dataSegment_;
};
}
