// The view of the dungeon as it is shown step by step, the picture of the sleeping hero, and the curtain of text characters.
#include "painter.h"
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    CurtainOpen = 0x812D, CurtainClosed = 0x8151,
};
constexpr u16 ViewPlace = 0x514;
}


void Painter::frameOfGame() {
    if (course.asleep) return sleepPicture();
    course.newTiles = 0;
    const bool key = b(at::KeysDown) & 4;
    if (!key && console.smallFrames && !(self.options & 1)) {
        console.smallFrames = 0;                // the lines go away with a new picture
        own.forgetView();
    }
    stack -= 16 + 2;
    composeView();
    stack += 16 + 2;
    if (course.overlayOn) overlay();
    sendView();
    if (key || self.options & 1) {
        smallFrames();
        console.smallFrames = 1;
    }
    if (course.dying && !course.revivalRing && !course.noRestart) deadMessage();

    if (!console.pointerHidden) {
        if (console.frameTimer) {                 // not in the middle of a picture
            const u16 now = console.frameCounter;
            host->until(Wait::Frame, [&] { return console.frameCounter != now; });
        }
        console.pointerLeft = 1;
        drawPointerOnNext();
        flipShown();
        flipDrawn();
        erasePointer();
        flipDrawn();
        pointerMoved();
        console.hurried = 0;
        console.flipping = console.pointerLeft = 0;
    } else {
        if (!course.pictureHeld) flipShown();
        console.hurried = 0;
    }
}

void Painter::deadMessage() {
    constexpr u16 Text = 0x769C;
    console.pointerLeft = 1;
    console.onePageOnly = 1;
    window({0xF4, 0x94, 0x18B, 0xAB});
    course.textColour = 1;
    print(Text, 0x2FEF);
    course.textColour = 7;
    print(Text, 0x2F9F);
    console.onePageOnly = 0;
    console.pointerLeft = 0;
}

// ---- asleep: 1000 small pictures of 32 x 16 dots, one for each 19800 frames of play, each drawn in five steps

void Painter::sleepPicture() {
    constexpr u32 FramesEach = 19800;
    constexpr u16 Picture = 0x9F4, WholePicture = 0x9FC;
    const u32 played = course.playTime;
    const u16 step = u16(played / FramesEach);
    auto wide = [&](u16 number, u16 place) { tile(number, place); tile(u16(number + 1), u16(place + 2)); };

    if (course.asleep != 2) {                      // everything up to now at once
        course.asleep = 2;
        hidePointer();
        darken(0x000F);
        if (played < 0x5AA320) print(0x76AF, 0x3225);
        course.sleepShown = step;
        const int all = step % 1000;
        auto placeOf = [&](int i) { return u16(ViewPlace + i / 10 * 0x500 + i % 10 * 4); };
        for (int i = 0; i < all / 5; i++) wide(WholePicture, placeOf(i));
        if (all % 5) wide(u16(Picture + (all % 5 - 1) * 2), placeOf(all / 5));
        return showPointer();
    }
    if (step == course.sleepShown) return;
    hidePointer();
    course.sleepShown = step;
    u16 now = step % 1000;
    if (!now) now = 1000;
    if (!--now) darken(0x000F);
    const u16 place = u16(ViewPlace + now / 50 * 0x500 + now / 5 % 10 * 4);
    auto wait = [&](u8 frames) { waitCounter(console.buttons & 3 ? 0 : frames); };
    if (now % 5 == 4)                          // the last step: from left to right
        for (int half = 0; half < 2; half++)
            for (int i = 0; i < 16; i++) {
                sleepColumn(u16(WholePicture + half), u16(0x8000 >> i), u16(place + half * 2));
                wait(2);
            }
    else
        for (u16 i = 0; i < 16; i++) {
            const u16 number = u16(Picture + now % 5 * 2);
            sleepLine(number, i, place);
            sleepLine(u16(number + 1), i, u16(place + 2));
            wait(4);
        }
    showPointer();
}
void Painter::sleepLine(u16 number, u16 line, u16 place) {
    const u8 *const dots = tileDots(number) + line * 2;
    for (const auto plane : Screen::Planes) s.put(plane, u16(place + line * Screen::Line), dots + plane * 32, 2);
}
void Painter::sleepColumn(u16 number, u16 column, u16 place) {
    const u8 *const dots = tileDots(number);
    const u8 mask[] = {high(column), low(column)};
    for (int i = 0; i < 16; i++, place += Screen::Line)
        for (const auto plane : Screen::Planes) {
            u8 there[2];
            s.get(plane, place, there, 2);
            for (int k = 0; k < 2; k++) there[k] = u8((there[k] & ~mask[k]) | (dots[plane * 32 + i * 2 + k] & mask[k]));
            s.put(plane, place, there, 2);
        }
}

// The eight dark colours change to their opposites and back.
void Painter::flash(u8 times) {
    for (int i = times * 2; i; i--) {
        console.counter = 2;
        for (int k = 0; k < 24; k++) console.allColours[k] ^= 0x0F;
        sendColours();
        host->until(Wait::Counter, [&] { return !console.counter; });
    }
}

// ---- the curtain: 20 x 20 kanji of the user's own on the text layer, 16 patterns from light to dark

static void curtain(Painter &p, u16 kinds, u8 kind) {
    p.finishCover();
    const u16 entry = u16(kinds + kind * 6);
    p.course.curtainCharacter = p.w(entry);
    p.course.curtainPace = p.b(entry + 2);
    p.course.curtainWait = p.b(entry + 3);
    p.course.curtainStep = p.b(entry + 4);
    p.course.curtainOpens = p.b(entry + 5);
    p.finishCover();
}
void Painter::openCover(u8 kind) { curtain(*this, CurtainOpen, kind); }
void Painter::closeCover(u8 kind) { curtain(*this, CurtainClosed, kind); }
void Painter::finishCover() {
    while (course.curtainStep != 0xFF) {
        console.counter = 1;
        coverStep();
        host->until(Wait::Counter, [&] { return !console.counter; });
    }
}
void Painter::coverStep() {
    if (--course.curtainWait) return;
    course.curtainWait = course.curtainPace;
    u16 character = course.curtainCharacter;
    const u8 step = ++course.curtainStep;
    const bool closes = course.curtainOpens == 0xFF, last = step == 16;
    character = word(u8(low(character) + (closes ? step : -step)), high(character));
    if (last) {
        character = closes ? 1 : 0;            // all dark, or nothing
        course.curtainStep = 0xFF;
    }
    coverWith(character);
}
void Painter::coverWith(u16 character) {
    u16 left = character ? 0x87 : 0, right = left;
    if (character > 1) {
        left = word(u8(high(character) - 0x20), low(character));
        right = left | 0x80;
    }
    for (int line = 0; line < 20; line++)
        for (int i = 0; i < 40; i++) {
            const u16 cell = u16(100 + line * 80 + i);
            s.textAttribute(cell, 1);
            s.text(cell, i & 1 ? right : left);
        }
}

// ---- text layer

u16 Painter::printText(u16 text, u8 line, u8 column) {
    u16 cell = u16(line * 80 + column);
    for (;;) {
        const u8 c = b(text++);
        if (!c) return text;
        if (c < 0x20) continue;
        if (c < 0x80 || (c >= 0xA0 && c < 0xE0)) { s.text(cell++, c); continue; }
        const u16 jis = jisOf(word(b(text++), c)), both = word(u8(high(jis) - 0x20) & 0x7F, low(jis));
        s.text(cell++, both);
        s.text(cell++, both | 0x80);
    }
}
void Painter::textAttributes(u8 line, u8 column, u16 cells, u8 attribute) {
    for (u16 i = 0; i < cells; i++) s.textAttribute(u16(line * 80 + column + i), attribute);
}

void Painter::showView(u8 kind) {
    stack -= 2;
    frameOfGame();
    stack += 2;
    openCover(kind);
}
}
