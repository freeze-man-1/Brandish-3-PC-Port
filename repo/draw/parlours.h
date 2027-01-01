// The programs that take over the screen: shop, healer, prize exchange, card game, slot machine, map of the area and two test pages.
// Each is loaded to C700 over the program of the monsters. Those that wait for the player come in pieces: the opening ends where the
// original looks at the pointer, each look is one call, the closing begins where the original's loop comes back.
#pragma once
#include "painter.h"

namespace draw {
class Parlour {
public:
    explicit Parlour(Painter &painter) : p(painter) {}

    // ---- the shop (00)
    void shopOpens(const Registers &);         // C700
    bool shopLook();                           // CA50: true = look again
    void shopCloses();                         // C7C5
    void say(u8 line);                         // C9B4, healer C88F, exchange C895, cards D13E
    void quiet();                              // C9E8 C8C3 C8C9 D18A
    void purse();                              // C95D C838 C83E
    void markGoods(u8 area);                   // CF86

    // ---- the healer (02)
    void healerOpens(const Registers &);       // C700
    u16 healerLook();                          // C92B: where the original goes on
    void healerCloses();                       // C79F
    void healerQuiet();
    void healerSays(u8 line);

    // ---- medals for things (05)
    void exchangeOpens(const Registers &);     // C700
    bool exchangeLook();                       // C92E
    void exchangeCloses();                     // C7A2
    void exchangeQuiet();
    void exchangeSays(u8 line);

    // ---- cards (03)
    void cardsOpen(const Registers &);         // C700
    bool cardsBegin();                         // C9D7: false = no medals
    enum Next : u8 { Again, Over, Bet, Choose };
    Next betLook();                            // CA77
    Next chooseLook();                         // CACF
    void cardsClose();                         // C73B
    void showCards();                          // CE81
    u16 rankCards();                           // D1ED

    // ---- three reels (04)
    void reelsOpen();                          // C700
    void reelsReady();                         // C808
    Next reelsLook(u8 frame);                  // C87C
    void reelsClose();                         // C7BA
    void countLines();                         // CC23

    // ---- map of the area (01)
    void areaOpens();                          // C700
    bool areaLook();                           // C7CC

    // ---- pages for tests (06): music, and what has happened in the story
    u16 testOpens(u8 page);                    // C700
    bool storyLook();                          // C721
    bool musicLook();                          // C7D2

private:
    Painter &p;
    Word cw(u16 at) { return Word(&p.code(at)); }
    void below(u16 bytes, void (Painter::*what)()) { p.stack = u16(p.stack - bytes); (p.*what)(); p.stack = u16(p.stack + bytes); }

    enum class Blank : u8 { Usual, Wide, Short };
    void blank(Blank);
    void lines(u8 line, Blank);
    void loadTexts(u8 number);
    void takeRecord(u16 record, u16 bytes);
    void openRoom(u8 firstLine, void (Parlour::*contents)(), Blank);
    void roomAround();
    void closeRoom();
    void shopContents(); void healerContents(); void exchangeContents();
    void forgetShelf();
    void arrows(u8 held);
    void buttons();
    void aroundButton(u16 place);
    void markRow(u8 row);
    bool moveMark(u8 row, bool there);
    void nameOfThing(u16 slot);
    void openBag(u8 box);
    void sheet(Wait);
    void magnifier();
    void talkAbout(Blank);
    void leaveRoom(u8 line, Blank, bool bag);
    u32 fullPrice(u16 slot, u16 type);
    void setPrice(u32 v);
    bool agreed(u16 text, Blank);
    void work(u16 routine, u16 slot, u16 type, u8 number = 0);
    void clickInBag(u8 number), clickOnShelf(u8 row), chooseMode(u8 mode);
    void scroll(bool down, u16 top, u16 lines, u8 rows, void (Parlour::*thing)(u16, u16));
#ifdef B3_LAYERS
    bool wheel(u16 top, u16 lines, u8 rows, void (Parlour::*thing)(u16, u16));       // the mouse wheel over a shop: true, it has moved the shelf
#endif
    void shopThing(u16 slot, u16 place), exchangeThing(u16 slot, u16 place);

    void exchangeShelf(), medals(), markPrize(u8 area), clickOnPrize(u8 row), buyMedals(), takePrize(u16 slot);
    void addMedals(u32 more);

    void tiles(u16 first, u16 place, int count = 4);
    void felt(u16 tile), medalPurse(), table(), bet(), button(u16 first, u16 place);
    void cardWindow(), sayCards(u8 line), cardMessage(u8 line), click(), pause(u16 frames);
    void deal(), shuffle(), exchangeCards(), sortCards(bool byRank);
    u8 nextCard();
    void layCards(), oneCard(u8 card, u16 *cell);
    void showCells(u16 place, int columns, int rows);
    void swapPages();

    void reelCounters(), lamps(u8 which), lamp(u8 number, bool dark), light(u16 picture, u16 place), blinkText(u16 text, u8 frame), freeGames();
    void spin(), judge(), tick();
    u8 lineWorth(u8 a, u8 b, u8 c);
    void drawReels();

    void areaMarks(), showArea(), areaFrame(), areaClick(u16 x, u16 y), areaScroll(u16 x, u16 y);
    void storyGrid(), musicGrid(), gridCell(u16 text, u16 place);
};
}
