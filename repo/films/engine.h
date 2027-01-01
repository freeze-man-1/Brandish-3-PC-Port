// What the menu and the films share: frames, pages, colours, pictures, plain drawing and text.
#pragma once
#include "data.h"
#include "machine.h"
#include <utility>

namespace films {

constexpr int Line = Screen::Line;                 // bytes in one line of dots
enum class Archive : u8 { System = 0, Opening1 = 5, Opening2 = 6, Ending = 7 };

// Where each of the two programs keeps the working places of its text output.
struct TextPlaces {
    u16 dots;                                      // the dots of the character being drawn
    u16 colour, end;                               // colour; where the last text ended
    u16 dash;                                      // a zero is shown as "-"
    u16 digits, wholeNumber, decimal;              // eight digits and an end mark; never set; the number as packed decimals
    u16 random;
    Machine::Text routine;                         // the original's
    char widest;                                   // the greatest width a format may name
    bool longNumbers;                              // knows "@l"
};

class Engine {
public:
    Engine(Machine &machine, const TextPlaces &text) : machine(machine), screen(machine.screen), d(machine.memory()), places(text) {}
    virtual ~Engine() = default;

protected:
    Machine &machine;
    Screen &screen;
    Data d;
    const TextPlaces &places;

    u8 *segment(u16 number) const { return machine.memory() + number * 16; }


    // ---- time
    template <class Condition> void waitWhile(Condition c) { while (c()) machine.idle(); }
    void frameEnds() { waitWhile([&] { return d.shortTimer != 0; }); }           // the time given to this picture is over
    void show(u8 frames) { d.shortTimer = frames; frameEnds(); }
    void timerEnds() { waitWhile([&] { return d.timer != 0; }); }
    void musicEnds() { waitWhile([&] { return !(d.musicState & 1); }); }

    // ---- the pointer: what is below it, and the buttons of now (1 left, 2 right) and of the last time (4, 8)
    struct Poll { u8 place, buttons; };
    Poll poll();
    enum : u8 { LeftButton = 1, RightButton = 2, AnyButton = 3, WasHeld = 12 };

    // ---- pages and colours
    void otherPage();                              // draw on the other page from now on
    void showOtherPage();
    template <class Draw> void onBothPages(Draw draw) { draw(); if (d.onePage) return; otherPage(); draw(); otherPage(); }
    void setPalette(u16 colours);
    void sendColours();                            // the palette in the brightness of the moment
    void fadeOutNow();                             // these two wait until it is done
    void fadeInNow();
    void beginBlend(u16 colours);
    void blendColours();                           // one step

    // ---- drawing
    void fillPlanes(u16 at, u8 dots, int bytes) { for (auto p : Screen::Planes) screen.fill(p, at, dots, bytes); }
    void clearPage() { fillPlanes(0, 0, 0x8000); }
    void fillColour(u16 at, u8 colour, int bytes) { for (auto p : Screen::Planes) screen.fill(p, at, colour >> p & 1 ? 0xFF : 0, bytes); }
    void fillRows(u16 at, u8 colour, int words, int rows) { for (; rows--; at += Line) fillColour(at, colour, words * 2); }
    // the dots of a straight line, from left to right
    template <class Plot> static void straight(int x, int y, int toX, int toY, Plot plot);
    // words of 16 dots in rows, from one plane's rows in memory
    void putRows(Screen::Plane, u16 at, const u8 *from, int words, int rows, int fromLine);
    void getRows(Screen::Plane, u16 at, u8 *to, int words, int rows);
    void copyPage(u16 buffer);                     // the drawn page <-> the other one, by way of a memory block

    // ---- text
    u16 print(u16 text, u16 at);                   // gives the place behind the string and its arguments
    virtual void hidePointer() {}
    virtual void showPointer() {}
    void fetchCharacter(u16 jis);
    void drawWide(u16 at);
    void drawNarrow(u16 at);
    static u16 jisOf(u8 first, u8 second);
    static bool isWide(u8 c) { return (c >= 0x80 && c < 0xA0) || c >= 0xE0; }
    static bool narrowInWide(u16 jis) { return jis >= 0x2921 && jis <= 0x2B7E; }      // half width characters with two bytes
    static u16 narrowCode(u8 c) { u16 n = u16(0x2900 | c); return n < 0x297F ? n : u16(n + 0x80); }
    void toDigits(u32 number);
    void printNumber(u16 at, u32 number, int width);
    void printPadded(u16 at, u8 number, int width);
    static void toDecimal(u32 number, u8 *packed, int bytes);
    static void spellDigits(const u8 *packed, int bytes, u8 *to);
    void lastDigit(u8 *end);

    void addEffect(u8 importance, u8 number);
    u16 random();

    // ---- services
    Registers service(Service s, Registers r = {}) { return machine.service(s, r); }
    void unpack(u16 segment, u16 offset) { d.unpacked.segment = segment; d.unpacked.offset = offset; unpackMore(); }
    void unpackMore() { service(Service::Unpack); }
    void unpackMore(int times) { while (times--) unpackMore(); }
    void unpackFrom(u16 segment, u16 offset) { d.packed.segment = segment; d.packed.offset = offset; }

    void countDown();                              // the timers, each frame
    void readKeys();
    void restoreInterrupt();
    void markRegions(u16 list);                    // rectangles of 8x8 dots: lines, width, left, top, value
};

template <class Plot> void Engine::straight(int x, int y, int toX, int toY, Plot plot) {
    if (toX < x) { std::swap(x, toX); std::swap(y, toY); }
    const int across = toX - x, down = toY < y ? y - toY : toY - y, up = toY < y ? -1 : 1;
    const bool flat = across >= down;
    const int most = flat ? across : down, least = flat ? down : across;
    int rest = most / 2;
    for (int i = 0; i <= most; i++) {
        plot(x, y);
        const bool both = (rest -= least) < 0;
        if (both) rest += most;
        if (flat || both) x++;
        if (!flat || both) y += up;
    }
}
}
