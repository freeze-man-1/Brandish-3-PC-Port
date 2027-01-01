// The opening, scene by scene. Its clock is the music: musicAt() waits for a place in the song.
#include "opening.h"
#include <algorithm>

namespace films {

namespace {
constexpr u16 Colours = FilmData::Palette, ColoursA = FilmData::PaletteA, ColoursB = FilmData::PaletteB, ColoursC = FilmData::PaletteC;
constexpr auto First = Archive::Opening1, Second = Archive::Opening2;
constexpr auto FadesOut = FilmData::FadeOut, FadesIn = FilmData::FadeIn, SpecialRuns = FilmData::Special, Blends = FilmData::Blend;
constexpr int RollLines = 400, RollShown = 336;    // the rolling text goes round in 400 lines, 336 can be seen
constexpr u16 FullPlane = 0x7D0;                   // 32000 bytes as a distance of segments
}

const u16 Opening::sceneEntries[Scenes] = {
    0x453A, 0x4B0E, 0x4BF2, 0x4D38, 0x5196, 0x553A, 0x5A21, 0x623A, 0x62E6, 0x63E2, 0x64DE, 0x6A3A,
    0x6BF2, 0x6CDA, 0x6DF9, 0x6EFF, 0x723A, 0x7577, 0x7942, 0x7C3A, 0x7C91, 0x7E50, 0x81FA };

bool Opening::scene(int number) {
    switch (number) {
    case 0: return rollingStory();
    case 1: title(); break;
    case 2: titleMoves(); break;
    case 3: townsOfThePast(); break;
    case 4: lastWords(); break;
    case 5: fallingView(); break;
    case 6: fourPictures(); break;
    case 7: wings(); break;
    case 8: threePictures(); break;
    case 9: theyMeet(); break;
    case 10: redFlash(); break;
    case 11: battle(); break;
    case 12: afterBattle(); break;
    case 13: twoFaces(); break;
    case 14: whiteFlash(); break;
    case 15: sideways(); break;
    case 16: tunnel(); break;
    case 17: threeWindows(); break;
    case 18: longFall(); break;
    case 19: quietPicture(); break;
    case 20: joinedHalves(); break;
    case 21: lastPicture(); break;
    case 22: downfall(); break;
    }
    return true;
}

// ---- the story rolls up in front of a night sky

bool Opening::rollingStory() {
    prepareStars();
    play(7, 5);
    d.timer = 60;
    timerEnds();
    f.special = Torches;
    f.glowPace = 1;
    f.glowAt = 0;
    f.glowWait = 0;
    fadeIn();
    fadesEnd();
    static constexpr struct { int at; u8 held; } secret[] = {{0, 0x08}, {2, 0x88}, {3, 0xE0}, {4, 0x04}, {5, 0x60}};
    if (std::ranges::all_of(secret, [&](auto s) { return d.keys[s.at] == s.held; })) return false;
    start(SpecialRuns);
    musicAt(0x318);
    rollStory();
    pageZero();
    return true;
}

void Opening::prepareStars() {
    load(First, 1);
    takePalette();
    dark();
    setPalette(Colours);
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockB, 0);
    unpackFrom(d.blockB, 0);
    unpack(d.blockD, 0);
    unpack(u16(d.blockD + FullPlane), 0);
    load(First, 91);
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockB, 0);
    unpackFrom(d.blockB, 0);
    unpack(u16(d.blockD + 2 * FullPlane), 0);
    unpack(u16(d.blockD + 3 * FullPlane), 0);
    drawFullPages(d.blockD);
    otherPage();
    drawFullPages(d.blockD);
    otherPage();
    load(First, 2);
    takePalette(ColoursA);
    unpackFrom(d.picture, PaletteSize);            // the second sky, for later
    unpack(d.frames, 0);
    unpackPlanes(d.frames, d.blockD, FullPlane);
    u16 to = u16(d.blockA + 0x400);
    for (auto p : Screen::Planes) { screen.get(p, 0, segment(to), 0x7D00); to += FullPlane; }
}

void Opening::clearRollBlock() { memset(segment(d.picture), 0, 0x7D00); }

// The next line of the text below the last one, 16 lines of dots and 16 empty ones. False: the text is over.
bool Opening::newRollText(bool sky) {
    f.rollNew = u16((f.roll + RollShown) % RollLines);
    for (;;) {
        const u8 sign = d.byte(f.rollText);
        if (sign == 4) return false;
        if (sign > 4 || !sign) break;
        ++f.rollText;
        if (sky) d.blendTo = 0x69D0;               // from here on the sky changes its colours
        else { f.rollCue = 1; f.rollCueNumber = sign; }
    }
    u16 text = f.rollText, width = 0;
    rollLine(text, u16(f.rollNew * Line + 2), width);
    f.rollText = text;
    for (int i = 0; i < 32; i++) f.rollWidths[(f.rollNew + i) % RollLines] = u8(i < 16 ? width / 2 : 0);
    f.rollCount = 32;
    return true;
}

// The text in white; the four lines at the edges only with every second dot.
void Opening::drawRoll(bool sky) {
    u16 at = f.rollPlace;
    int line = f.roll;
    screen.pen(7);
    for (int left = RollShown; left; left--) {
        const u8 *const from = segment(d.picture) + line * Line + 2;
        const int bytes = f.rollWidths[line] * 2;
        if (left > RollShown - 4 || left <= 4) {
            const u8 dots = left & 1 ? 0x55 : 0xAA;
            for (int i = 0; i < bytes; i++) screen.write(Screen::Blue, u16(at + i), from[i] & dots);
        } else {
            screen.put(Screen::Blue, at, from, bytes);
        }
        at += Line;
        if (sky && at >= 0x7D02) at = 2;
        if (++line == RollLines) line = 0;
    }
    screen.penMode(Screen::PenOff);
}

void Opening::rollStory() {
    f.rollPlace = 0xA02;
    f.roll = f.rollBefore = 0;
    f.starsBlock = u16(d.blockA + 0x400);
    f.rollText = 0x6BBE;
    clearRollBlock();
    otherPage();
    for (;;) {
        if (!newRollText(false)) break;
        do {
            if (f.rollCue) cueAction();
            f.roll = u16((f.roll + 1) % RollLines);
            drawRoll(false);
            frameEnds();
            d.shortTimer = 4;
            flip();
            otherPage();
            u16 block = f.starsBlock;
            for (auto p : Screen::Planes) { copyRoll(p, block, false); block += FullPlane; }
            f.rollBefore = f.roll;
            --f.rollCount;
        } while (f.rollCount);
    }
}

// The sky again where the text was on this page.
void Opening::copyRoll(Screen::Plane p, u16 block, bool sky) {
    u16 at = sky ? f.rollPlaceBefore : f.rollPlace, from = sky ? u16(0xAA2) : at;
    int line = f.rollBefore;
    for (int left = RollShown; left; left--) {
        screen.put(p, at, segment(block) + from, f.rollWidths[line] * 2);
        at += Line;
        from += Line;
        if (sky && at >= 0x7D02) at = 2;
        if (++line == RollLines) line = 0;
    }
}

void Opening::movePlanePart(u16 fromBlock, u16 apart, Screen::Plane p, bool lowerHalf) {
    const u16 at = lowerHalf ? 0x3E80 : 0;
    screen.put(p, at, segment(u16(fromBlock + apart)) + at, 0x3E80);
}
// Signs in the text start a change of the sky, one little step each time a line has moved: colours away but for the
// text's, the other sky half a plane at a time on both pages, colours again.
void Opening::cueAction() {
    u8 &cue = f.rollCue;
    switch (cue) {
    case 1:
        stop(SpecialRuns);
        memset(d.at(Colours), 0, 7 * 3);
        memset(d.at(Colours + 8 * 3), 0, 8 * 3);
        blendTo(Colours, 4);
        break;
    case 2: if (f.running & Blends) return; break;
    case 3:
        memset(segment(u16(f.starsBlock + 3 * FullPlane)), 0xFF, 0x7D00);
        f.starsBlock = d.blockD;
        break;
    case 4: case 5: screen.fill(Screen::Blue, 0, 0, 0x3E80); break;
    case 6: case 7: screen.fill(Screen::Blue, 0x3E80, 0, 0x3E80); break;
    case 8: case 9: movePlanePart(f.starsBlock, 3 * FullPlane, Screen::Bright, false); break;
    case 10: case 11: movePlanePart(f.starsBlock, 3 * FullPlane, Screen::Bright, true); break;
    case 12: case 13: movePlanePart(f.starsBlock, FullPlane, Screen::Red, false); break;
    case 14: case 15: movePlanePart(f.starsBlock, FullPlane, Screen::Red, true); break;
    case 16: case 17: movePlanePart(f.starsBlock, 2 * FullPlane, Screen::Green, false); break;
    case 18: case 19: movePlanePart(f.starsBlock, 2 * FullPlane, Screen::Green, true); break;
    case 20: case 21: movePlanePart(f.starsBlock, 0, Screen::Blue, false); break;
    case 22: case 23: movePlanePart(f.starsBlock, 0, Screen::Blue, true); break;
    case 24:
        memmove(d.at(Colours), d.at(ColoursA), PaletteSize);
        blendTo(Colours, 4);
        break;
    case 25: if (!(f.running & Blends)) cue = 0; return;
    }
    cue++;
}

// ---- the title

void Opening::title() {
    load(First, 3);
    takePalette();
    memcpy(d.at(ColoursA), segment(d.picture) + PaletteSize, PaletteSize);
    unpackPicture(d.picture, 2 * PaletteSize, d.blockA, d.picture);
    pictureOnPage(0x1B93);
    musicAt(0x1C8C);
    d.fadeStep = 4;
    fadeOutNow();
    showOtherPage();
    setPalette(Colours);
    d.fadeStep = 4;
    fadeInNow();
    musicAt(0x1CEC);
    auto lightning = [&](u16 frames) {
        setPalette(ColoursA);
        d.timer = frames;
        timerEnds();
    };
    setPalette(ColoursA);
    coloursSent();
    d.timer = 5;
    timerEnds();
    blendTo(Colours, 16);
    blendEnds();
    d.timer = 60;
    timerEnds();
    lightning(2);
    setPalette(Colours);
    d.timer = 4;
    timerEnds();
    lightning(1);
    setPalette(Colours);
}

void Opening::showTitleLines(Changes &c, u8 frames) {
    d.shortTimer = frames;
    otherPage();
    applyChanges(c, Screen::Blue, 0x1F54);
    applyChanges(c, Screen::Red, 0x1F54);
    frameEnds();
    flip();
}
void Opening::titleMoves() {
    d.timer = 60;
    load(First, 4);
    blendEnds();
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(8);
    timerEnds();
    dark();
    setPalette(Colours);
    coloursSent();
    clearBoth();
    for (int page = 0; page < 2; page++) {
        otherPage();
        screen.put(Screen::Blue, 0x1F54, segment(d.frames), 0x38E0);
        screen.put(Screen::Red, 0x1F54, segment(d.frames) + 0x38E0, 0x38E0);
    }
    bright();
    d.coloursChanged++;
    show(12);
    Changes c = changes();
    for (u8 frames : {4, 2, 2, 2, 4, 5, 6, 20}) showTitleLines(c, frames);
}

// ---- more of the story in front of a sky that sinks

void Opening::townsOfThePast() {
    load(First, 5);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    unpack(u16(d.frames + 0x2800), 0);
    load(First, 6);
    unpackFrom(d.picture, PaletteSize);
    unpack(u16(d.frames + 0x1400), 0);
    unpack(u16(d.frames + 0x3C00), 0);
    for (int i = 0; i < 4; i++) memset(segment(u16(d.frames + 0xBB8 + i * 0x1400)), 0, 0x8000);
    fadeOut();
    fadesEnd();
    clearBoth();
    bright();
    setPalette(Colours);
    d.blendTo = 0;
    f.glowPace = 4;
    f.glowAt = 0;
    f.glowWait = 0;
    startSpecial(SkyAndStars);
    rollTowns();
    stop(SpecialRuns);
    d.timer = 180;
    timerEnds();
    fadeOut();
    done(FadesOut);
    d.timer = 120;
    pageZero();
    noScroll();
    clearBoth();
    print(0x7659, 0x3E80);
    print(0x768E, 0x4600);
    timerEnds();
    start(FadesIn);
    done(FadesIn);
    d.timer = 240;
}

void Opening::rollTowns() {
    f.rollPlace = f.rollPlaceBefore = 0xA02;
    f.skyLine = f.skyLineBefore = 3000;
    f.roll = f.rollBefore = 0;
    f.rollText = 0x718C;
    clearRollBlock();
    f.left = 600;
    otherPage();
    for (;;) {
        if (!newRollText(true)) break;
        do {
            f.roll = u16((f.roll + 1) % RollLines);
            drawRoll(true);
            frameEnds();
            d.shortTimer = 4;
            ++f.skySteps;
            flip();
            otherPage();
            u16 block = u16(d.frames + f.skyLineBefore);
            for (auto p : Screen::Planes) {
                // the line that comes in at the top, and the one below it
                if (f.left) screen.put(p, u16(f.scrollAt * 2), segment(block), Line);
                const u16 second = u16(f.scrollAt * 2 + Line);
                screen.put(p, second < 0x7D00 ? second : u16(0), segment(block) + Line, Line);
                copyRoll(p, block, true);
                block += 0x1400;
            }
            f.rollPlaceBefore = f.rollPlace;
            f.skyLineBefore = f.skyLine;
            f.rollBefore = f.roll;
            if (f.left) {
                f.skyLine = u16(f.skyLine >= 5 ? f.skyLine - 5 : 0);
                f.rollPlace = u16(f.rollPlace >= Line ? f.rollPlace - Line : 0x7CB2);
            }
            --f.rollCount;
        } while (f.rollCount);
    }
}

void Opening::lastWords() {
    picture(First, 7, d.blockB);
    otherPage();
    clearPage();
    drawFullPages(d.picture);
    timerEnds();
    fadeOut();
    fadesEnd();
    dark();
    setPalette(Colours);
    showOtherPage();
    fadeIn();
    fadesEnd();
    d.timer = 420;
    timerEnds();
}

// ---- a deep view with lines of light, which opens downwards and upwards

namespace view {
constexpr u16 Top = 0x690E, TopAt = 0x6910, Bottom = 0x6912, BottomAt = 0x6914, Turned = 0x6916, Ends = 0x6918, Quarter = 0x6920,
    UpperEdge = 0x6906, LowerEdge = 0x690A, Lines = 0x6A79, Place = 0x1F54;
constexpr u16 FirstUpper = 0x7620, FirstLower = 0x7630;      // characters the program has made itself: edges in 16 heights
}

void Opening::drawView(u16 from, u16 at) {
    u16 block = d.frames;
    for (auto p : {Screen::Blue, Screen::Red, Screen::Green}) { putRows(p, at, segment(block) + from, 20, 200, 40); block += 0x800; }
}
void Opening::drawTwoLines(u16 from, u16 at) {
    u16 block = d.frames;
    for (auto p : {Screen::Blue, Screen::Red, Screen::Green}) { putRows(p, at, segment(block) + from, 20, 2, 40); block += 0x800; }
}
void Opening::line(int x, int y, int toX, int toY) {
    straight(x, y, toX, toY, [&](int px, int py) {
        const u16 at = u16(py * Line + (px >> 3));
        screen.write(Screen::Bright, at, u8(screen.read(Screen::Bright, at) | 0x80 >> (px & 7)));
    });
}
// 18 lines from the far point to the front, each a quarter of its length, and that quarter runs along it.
void Opening::drawFrameLines() {
    for (int row = 0; row < RollLines; row++) screen.fill(Screen::Bright, u16(0x14 + row * Line), 0, 40);
    const u16 turned = d.word(view::Turned);
    u16 at = view::Lines;
    for (int i = 0; i < 18; i++) {
        Word *const ends = &d.word(view::Ends);    // x, x, y, y
        for (int k = 0; k < 4; k++, at += 4) {
            const u16 from = d.word(at), to = d.word(u16(at + 2));
            const u16 part = u16(u32(to < from ? from - to : to - from) * turned / 420);
            ends[k] = u16(to < from ? from - part : from + part);
        }
        for (int k = 2; k < 4; k++) ends[k] = u16(ends[k] >= turned ? ends[k] - turned : 0);
        const u16 quarter = (d.word(at) + 1) & 3;
        d.word(at) = d.word(view::Quarter) = quarter;
        at += 2;
        for (int k = 0; k < 4; k += 2) {
            const int from = ends[k], length = (ends[k + 1] - from) / 4;
            ends[k] = u16(from + length * quarter);
            ends[k + 1] = u16(from + length * (quarter + 1));
        }
        line(ends[0], ends[2], ends[1], ends[3]);
    }
}
void Opening::coverStrip(u16 table) { cover(d.word(u16(table + 2)), d.word(table), 1, 20); }

void Opening::fallingView() {
    load(Second, 8);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    for (u16 plane : {0, 0x800, 0x1000}) unpack(u16(d.frames + plane), 0);
    musicEnds();
    fadeOut();
    fadesEnd();
    dark();
    setPalette(Colours);
    clearBoth();
    window(0x488, 11, 20);
    cover(view::FirstUpper + 4, 0x3E8, 1, 20);
    cover(view::FirstLower + 4, 0xB68, 1, 20);
    Word &top = d.word(view::Top), &topAt = d.word(view::TopAt), &bottom = d.word(view::Bottom), &bottomAt = d.word(view::BottomAt),
        &turned = d.word(view::Turned);
    turned = 0;
    drawView(0, view::Place);
    play(8, 6);
    fadeIn();
    top = 0;
    auto nextFrame = [&](auto draw) {
        d.shortTimer = 3;
        otherPage();
        draw();
        drawFrameLines();
        frameEnds();
    };
    for (int i = 0; i < 30; i++) { nextFrame([&] { drawView(top, view::Place); }); flip(); }
    f.glowPace = 2;
    f.glowAt = 0;
    f.glowWait = 0;
    startSpecial(Clouds);
    u16 last = 0;
    for (int i = 0; i < 420; i++) {
        last = top;
        nextFrame([&] { drawView(top, view::Place); });
        flip();
        top += 40;
        ++turned;
    }
    otherPage();
    drawView(last, view::Place);
    drawFrameLines();
    flip();
    top = 0x4150;
    topAt = 0x1F04;
    bottom = 0x6090;
    bottomAt = 0x5D84;
    auto bothEnds = [&] { drawTwoLines(top, topAt); drawTwoLines(bottom, bottomAt); };
    auto open = [&](int direction) {
        top -= 40 * direction;
        topAt -= Line * direction;
        bottom += 40 * direction;
        bottomAt += Line * direction;
    };
    for (int i = 0; i < 80; i++) {
        nextFrame(bothEnds);
        coverStrip(view::UpperEdge);
        coverStrip(view::LowerEdge);
        flip();
        open(1);
        auto nextEdge = [&](u16 table, u16 first, int rows) {
            Word &edge = d.word(u16(table + 2));
            --edge;
            if (edge < first) { d.word(table) += rows; edge = u16(first + 15); }
        };
        nextEdge(view::UpperEdge, view::FirstUpper, -0xA0);
        nextEdge(view::LowerEdge, view::FirstLower, 0xA0);
    }
    open(-1);
    otherPage();
    bothEnds();
    drawFrameLines();
    frameEnds();
    flip();
    do { nextFrame([] {}); flip(); } while (d.musicClock < 0x758);
    stop(SpecialRuns);
    fadeOut();
    do { nextFrame([] {}); flip(); } while (f.running & FadesOut);
    clearBoth();
    coverNothing();
}

// ---- pictures one after the other, and between them parts of a tall one that slides up

// 42 bytes a line, three planes; `from` chooses the part
void Opening::drawTallPicture(u16 from) {
    u16 block = d.blockD;
    for (auto p : {Screen::Blue, Screen::Red, Screen::Green}) { putRows(p, 0x13, segment(block) + from, 21, 400, 42); block += 0x690; }
}
void Opening::slideUp(u8 mode) {
    f.scrollMode = mode;
    start(SpecialRuns);
    flip(ColoursA);
}

void Opening::fourPictures() {
    auto slideFromBelow = [&] {
        f.scrollAt = 0xF00;
        f.scrollLines = 0x1300;
        f.left = 120;
        slideUp(1);
    };
    auto slideMayEnd = [&] { f.scrollMode &= 0xFE; done(SpecialRuns); };
    clearBoth();
    f.special = PictureUp;
    window(0x3C0, 13, 40);
    picture(Second, 10, d.blockB);
    drawPicture(0x1E12);
    dark();
    setPalette(Colours);
    start(FadesIn);
    fadesEnd();
    d.timer = 300;
    load(Second, 13);
    takePalette();
    memmove(d.at(ColoursA), d.at(Colours), PaletteSize);
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockD, 0);
    unpackMore(2);
    otherPage();
    drawTallPicture(0x2760);
    timerEnds();
    slideFromBelow();

    picture(Second, 12, d.blockB);
    pictureOnPage(0x1E11);
    slideMayEnd();
    setPalette(Colours);
    start(FadesIn);
    fadesEnd();
    d.timer = 300;
    otherPage();
    drawTallPicture(0x13B0);
    timerEnds();
    slideFromBelow();

    load(Second, 14);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockB, 0);
    rememberChanges();
    unpackMore();
    rememberChanges2();
    unpackMore(3);
    unpackPlanes(d.blockB, d.picture);
    pictureOnPage(0x1E13);
    slideMayEnd();
    setPalette(Colours);
    pictureOnPage(0x1E13);
    otherPage();
    fadeIn(8);
    d.timer = 300;
    Changes once = changes();
    changePicture(once, 0x1E13, 6);
    auto again = [&] { Changes c = changes2(); changePictures(c, 0x1E13, 9, 3); };
    do again(); while (d.timer);
    start(FadesOut);
    do again(); while (f.running & FadesOut);
    clearBoth();
    bright();
    d.coloursChanged++;
    coloursSent();
    frameEnds();
    otherPage();
    drawTallPicture(0);
    slideFromBelow();

    load(Second, 16);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(3);
    memmove(d.at(ColoursB), segment(d.packed.segment) + d.packed.offset, PaletteSize);
    unpackPlanes(d.frames, d.blockB);
    pictureOnPage(d.blockB, 0x1E13);
    slideMayEnd();
    setPalette(Colours);
    pictureOnPage(d.blockB, 0x1E13);
    otherPage();
    start(FadesIn);
    fadesEnd();
    d.timer = 180;
    load(Second, 17);
    takePalette();
    memcpy(d.at(ColoursC), segment(d.picture) + PaletteSize, PaletteSize);
    unpackPicture(d.picture, 2 * PaletteSize, d.blockB, d.picture);
    timerEnds();
    Changes c = changes();
    changePictures(c, 0x1E13, 6, 3);
    pictureOnPage(0x1E13);
    blendTo(ColoursB, 4);
    blendEnds();
    flip(ColoursC);
    blendTo(Colours, 4);
    blendEnds();
    d.timer = 300;
    otherPage();
    clearPage();
    drawTallPicture(0);
    timerEnds();
    f.left = 72;
    slideUp(3);

    load(Second, 18);
    takePalette();
    memmove(d.at(ColoursA), d.at(Colours), PaletteSize);
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(12);
    unpackPlanes(d.frames, d.blockE);
    load(Second, 19);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockB, 0);
    rememberChanges2();
    unpackMore(19);
    unpackPlanes(d.blockB, d.blockD);
    slideMayEnd();
    d.timer = 180;
    pictureOnPage(d.blockE, 0x1913);
    timerEnds();
    fadeOut();
    fadesEnd();
    noScroll();
    coverNothing();
    pictureOnPage(d.blockE, 0x1913);
    setPalette(ColoursA);
    start(FadesIn);
    fadesEnd();
    d.timer = 120;
    timerEnds();
    c = changes();
    changePictures(c, 0x1913, 6, 8);
    for (u8 frames : {12, 15, 15, 12}) changePicture(c, 0x1913, frames);
    d.shortTimer = 4;
    pictureOnPage(d.blockD, 0x3217);
    frameEnds();
    dark();
    d.coloursChanged++;
    coloursSent();
    pictureOnPage(d.blockD, 0x3217);
    bright();
    setPalette(Colours);
    c = changes2();
    changePictures(c, 0x3217, 6, 19);
}

void Opening::wings() {
    bright();
    memset(d.at(ColoursA), 15, PaletteSize);
    blendTo(ColoursA, 4);
    d.timer = 180;
    picture(Second, 22, d.blockB);
    pictureOnPage(0x1E15);
    blendEnds();
    timerEnds();
    showOtherPage();
    blendTo(Colours, 4);
    blendEnds();
    startSpecial(Wings);
    d.timer = 120;
}

void Opening::threePictures() {
    picture(Second, 23, d.blockB);
    pictureOnPage(0x1E13);
    musicAt(0x16F8);
    stop(SpecialRuns);
    changeOver();
    d.timer = 300;
    picture(Second, 24, d.blockB);
    pictureOnPage(0x1E13);
    timerEnds();
    changeOver();
    d.timer = 300;
    picture(Second, 25, d.blockB);
    pictureOnPage(0x1E14);
    timerEnds();
    changeOver();
}

void Opening::theyMeet() {
    d.timer = 300;
    load(Second, 26);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(12);
    unpackPlanes(d.frames, d.blockB);
    pictureOnPage(d.blockB, 0x1E13);
    timerEnds();
    start(FadesOut);
    fadesEnd();
    pictureOnPage(d.blockB, 0x1E13);
    setPalette(Colours);
    start(FadesIn);
    fadesEnd();
    show(40);
    Changes c = changes();
    changePicture(c, 0x1E13, 30);
    changePictures(c, 0x1E13, 2, 3);
    changePictures(c, 0x1E13, 6, 7);
    changePicture(c, 0x1E13, 3);
}

void Opening::closeEyes() {
    otherPage();
    u16 upper = 0x1E00, lower = 0x5E60;            // black closes in from above and below, two lines a frame
    for (int i = 0; i < 52; i++) {
        d.shortTimer = 1;
        fillPlanes(upper, 0, 2 * Line);
        fillPlanes(lower, 0, 2 * Line);
        upper += 2 * Line;
        lower -= 2 * Line;
        frameEnds();
    }
    show(20);
    for (u8 colour : {5, 0}) {                     // the slit that is left lights up from the middle and goes out
        for (int i = 0; i < 5; i++) {
            d.shortTimer = 1;
            fillColour(u16(0x3E70 - i * 16), colour, 16);
            fillColour(0x3EC0, colour, 16);
            frameEnds();
        }
    }
}

void Opening::redFlash() {
    d.timer = 120;
    load(Second, 27);
    memcpy(d.at(ColoursA), segment(d.picture), 2 * PaletteSize);         // ColoursB as well
    unpackFrom(d.picture, 2 * PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(15);
    unpackPlanes(d.frames, d.blockB);
    pictureOnPage(d.blockB, 0x1E13);
    timerEnds();
    fadeOut();
    fadesEnd();
    pictureOnPage(d.blockB, 0x1E13);
    setPalette(ColoursA);
    fadeIn(40);
    fadesEnd();
    memset(d.at(Colours), 15, PaletteSize);
    show(40);
    blendTo(ColoursB, 8);
    Changes c = changes();
    for (u8 frames : {6, 5, 4, 3}) changePicture(c, 0x1E13, frames);
    changePictures(c, 0x1E13, 2, 7);
    blendTo(Colours, 4);                           // white
    for (u8 frames : {4, 6, 8, 10}) changePicture(c, 0x1E13, frames);
    blendEnds();
    d.timer = 120;
    load(Second, 29);
    timerEnds();
    takePalette();
    unpackPicture(d.blockB);
    pictureOnPage(0x1E13);
    showOtherPage();
    timerEnds();
    blendTo(Colours, 3);
    blendEnds();
    d.timer = 300;
    picture(Second, 30, d.blockB);
    pictureOnPage(0x1E13);
    timerEnds();
    changeOver();
    d.timer = 300;
    picture(Second, 51, d.blockD);
    otherPage();
    clearPage();
    drawFullPages(d.picture);
    timerEnds();
    closeEyes();
    dark();
    setPalette(Colours);
    coloursSent();
    otherPage();
    showOtherPage();
    show(30);
    fadeIn();
    fadesEnd();
}

void Opening::drawBattle(u16 block) { drawStraight(block, 0x3F7, 0x1F53, 0x1FB8); }

void Opening::battle() {
    picture(Second, 31, d.blockB);
    pictureOnPage(0x1E13);
    musicAt(0x2520);
    changeOver();
    d.timer = 300;
    load(Second, 32);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(16);
    timerEnds();
    fadeOut();
    unpackPlanes(d.frames, d.blockD);
    fadesEnd();
    clearBoth();
    otherPage();
    drawBattle(d.blockD);
    otherPage();
    drawBattle(d.blockD);
    setPalette(Colours);
    fadeIn();
    fadesEnd();
    d.timer = 240;
    picture(Second, 33, d.blockB);
    timerEnds();
    Changes c = changes();
    changePictures(c, 0x1F53, 4, 10);
    fadeOut();
    changePictures(c, 0x1F53, 4, 6);
    fadesEnd();
    pictureOnPage(0x1E13);
    setPalette(Colours);
    showOtherPage();
    start(FadesIn);
    fadesEnd();
}

void Opening::afterBattle() {
    d.timer = 300;
    load(Second, 34);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(4);
    unpackPlanes(d.frames, d.picture);
    pictureOnPage(0x1E13);
    otherPage();
    timerEnds();
    fadeOut();
    fadesEnd();
    setPalette(Colours);
    clearPage();
    drawPicture(0x1E13);
    d.timer = 60;
    fadeIn();
    fadesEnd();
    timerEnds();
    Changes c = changes();
    changePictures(c, 0x1E13, 3, 3);
    changePicture(c, 0x1E13, 8);
}

void Opening::twoFaces() {
    d.timer = 120;
    load(Second, 35);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    unpackMore();
    load(Second, 36);
    unpackPlanes(d.frames, d.blockB);
    unpack(d.blockD, 0);
    unpackMore(3);
    timerEnds();
    auto face = [&](u16 block, int words, int lines) {
        const u8 *from = segment(block);
        for (auto p : Screen::Planes) { putRows(p, 0x1F53, from, words, lines, words * 2); from += words * 2 * lines; }
    };
    otherPage();
    clearPage();
    face(d.blockB, 21, 203);
    flip(Colours);
    d.timer = 8;
    otherPage();
    clearPage();
    face(d.blockB, 21, 203);
    face(d.blockD, 16, 168);
    timerEnds();
    flip();
}

void Opening::changeOnePlane(Changes &c, u8 frames) {
    d.shortTimer = frames;
    otherPage();
    applyChanges(c, Screen::Blue, 0x1F53);
    frameEnds();
    flip();
}
void Opening::whiteFlash() {
    d.timer = 24;
    unpackFrom(d.picture, 0);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(15);
    timerEnds();
    dark();
    d.coloursChanged++;
    coloursSent();
    clearBoth();
    for (int page = 0; page < 2; page++) { otherPage(); screen.put(Screen::Blue, 0x1F53, segment(d.frames), 0x3F20); }
    for (int i = 0; i < 16; i++) {                 // everything red
        u8 *const c = d.at(u16(ColoursA + i * 3));
        c[0] = c[2] = 0;
        c[1] = 15;
    }
    bright();
    memset(d.at(Colours), 0, 3);                   // black and white
    memset(d.at(Colours + 3), 15, 3);
    setPalette(Colours);
    Changes c = changes();
    for (int i = 0; i < 3; i++) changeOnePlane(c, 2);
    for (int flash = 0; flash < 3; flash++) {
        setPalette(ColoursA);
        show(8);
        setPalette(Colours);
        for (int i = 0; i < 4; i++) changeOnePlane(c, 2);
    }
    fadeOut(20);
}

void Opening::sideways() {
    load(Second, 37);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(5);
    unpackPlanes(d.frames, d.picture);
    pictureOnPage(0x1E12);
    timerEnds();
    fadeOut(8);
    fadesEnd();
    setPalette(Colours);
    pictureOnPage(0x1E12);
    fadeIn(8);
    fadesEnd();
    d.timer = 60;
    timerEnds();
    Changes c = changes();
    changePictures(c, 0x1E12, 8, 4);
    changePicture(c, 0x1E12, 16);
    d.timer = 120;
    picture(Second, 53, d.blockD);
    timerEnds();
    fadeOut();
    fadesEnd();
    setPalette(Colours);
    cover(1, 0, 25, 10);
    clearBoth();
    drawFullPages(d.picture);
    otherPage();
    drawFullPages(d.picture);
    otherPage();
    fillRows(40, 0, 20, 400);
    scroll(10, 0x1900);
    f.left = 31;
    f.turn = 20;
    f.special = Slide;
    d.fadeStep = 8;
    start(FadesIn | SpecialRuns);
    done(FadesIn | SpecialRuns);
    musicAt(0x2FAC);
    coverNothing();
    cover(1, 0x78, 25, 10);
    drawFullPages(d.picture);
    fillRows(0, 0, 20, 400);
    f.left = 30;
    f.turn = 10;
    d.fadeStep = 8;
    start(FadesOut | SpecialRuns);
    done(FadesIn | SpecialRuns);
    noScroll();
    coverNothing();
}

// ---- a picture in front of another one that goes up faster

namespace deep {
// where the front picture is, for the even and the odd page: now and the time before; as line in memory and on the screen
constexpr u16 EvenFrom = 0x69A8, EvenFromLast = 0x69AA, OddFrom = 0x69AC, OddFromLast = 0x69AE,
    EvenAt = 0x69B0, EvenAtLast = 0x69B2, OddAt = 0x69B4, OddAtLast = 0x69B6;
constexpr int Words = 17, Lines = 194;
}
void Opening::drawCentre(const u8 *from) { putRows(Screen::Blue, f.rollPlace, from, deep::Words, deep::Lines, deep::Words * 2); }
void Opening::drawTunnel() {
    screen.pen(0);
    drawCentre(segment(d.stage));                  // its outline, black
    const u8 *from = segment(d.blockB);
    for (auto p : Screen::Planes) {
        const u8 plane = u8(1 << p);
        screen.pen(plane, plane);
        drawCentre(from);
        from += deep::Words * 2 * deep::Lines;
    }
    screen.penMode(Screen::PenOff);
}
void Opening::copyTunnel() {                       // the back picture where the front one was
    u16 block = d.frames;
    for (auto p : Screen::Planes) {
        putRows(p, f.rollPlaceBefore, segment(block) + f.skyLineBefore, deep::Words, deep::Lines, Line);
        block += 0x3CA;
    }
}
void Opening::tunnel() {
    load(Second, 39);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockD, 0);
    unpack(d.blockC, 0);
    unpack(d.stage, 0);
    unpackPlanes(d.blockD, d.frames);
    unpackPlanes(d.blockC, d.blockB);
    fadeOut();
    fadesEnd();
    coverNothing();
    window(0x486, 12, 22);
    clearBoth();
    drawStraight(d.frames, 0x3CA, 0x22B0, 0x1E50);
    otherPage();
    drawStraight(d.frames, 0x3CA, 0x22B1, 0x1E50);
    otherPage();
    f.left = 0;
    scroll(50, 0x1900);
    f.scrollAt = 49;
    f.special = SlideOnce;
    d.word(deep::EvenFrom) = d.word(deep::EvenFromLast) = 0x8D;
    d.word(deep::EvenAt) = d.word(deep::EvenAtLast) = 0x233D;
    d.word(deep::OddFrom) = d.word(deep::OddFromLast) = 0x8B;
    d.word(deep::OddAt) = d.word(deep::OddAtLast) = 0x233C;
    auto places = [&](bool odd) {                  // where it goes on this page, and where it was on the other
        f.skyLine = d.word(odd ? deep::OddFrom : deep::EvenFrom);
        f.rollPlace = d.word(odd ? deep::OddAt : deep::EvenAt);
        f.skyLineBefore = d.word(odd ? deep::EvenFromLast : deep::OddFromLast);
        f.rollPlaceBefore = d.word(odd ? deep::EvenAtLast : deep::OddAtLast);
    };
    auto next = [&](u16 field) { d.word(u16(field + 2)) = d.word(field); d.word(field) -= 4; };
    places(false);
    drawTunnel();
    d.word(deep::EvenFrom) -= 4;
    d.word(deep::EvenAt) -= 4;
    d.shortTimer = 4;
    bright();
    setPalette(Colours);
    otherPage();
    for (int i = 0; i < 40; i++) {
        f.left = f.left ^ 1;
        const bool odd = f.left & 1;
        places(odd);
        drawTunnel();
        frameEnds();
        d.shortTimer = 4;
        flipAndScroll();
        otherPage();
        copyTunnel();
        next(odd ? deep::OddFrom : deep::EvenFrom);
        next(odd ? deep::OddAt : deep::EvenAt);
    }
}

// ---- pictures that flicker because the two pages differ

void Opening::threeWindows() {
    fadeOut();
    d.timer = 120;
    auto loadThree = [&](u8 number) {
        load(Second, number);
        takePalette();
        unpackFrom(d.picture, PaletteSize);
        unpack(d.frames, 0);
        unpack(d.blockA, 0);
        unpack(d.blockB, 0);
        unpackPlanes(d.frames, d.picture);
    };
    loadThree(40);
    timerEnds();
    fadesEnd();
    coverNothing();
    clearBoth();
    cover(1, 0x820, 10, 16);
    noScroll();
    drawPicture(0xA2C);
    unpackPlanes(d.blockA, d.picture);
    drawPicture(0x4104);
    otherPage();
    drawPicture(0x4104);
    unpackPlanes(d.blockB, d.picture);
    drawPicture(0xA2C);
    startSpecial(Flicker);
    bright();
    setPalette(Colours);
    d.timer = 180;
    timerEnds();
    coverNothing();
    d.timer = 180;
    loadThree(41);
    timerEnds();
    memset(d.at(ColoursA), 15, PaletteSize);
    blendTo(ColoursA, 30);
    blendEnds();
    stop(SpecialRuns);
    d.timer = 180;
    pageZero();
    clearBoth();
    otherPage();
    drawPicture(0x502);
    otherPage();
    drawPicture(0x502);
    blendTo(Colours, 16);
    show(4);
    blendEnds();
    cover(1, 0x23C, 20, 14);
    unpackPlanes(d.blockA, d.picture);
    drawPicture(0x11AE);
    unpackPlanes(d.blockB, d.picture);
    otherPage();
    drawPicture(0x11AE);
    otherPage();
    timerEnds();
    startSpecial(Flicker);
    show(1);
    coverNothing();
    d.timer = 180;
    picture(Second, 42, d.blockB);
    timerEnds();
    blendTo(ColoursA, 30);
    blendEnds();
    stop(SpecialRuns);
    pageZero();
    pictureOnPage(0x1A4F);
    showOtherPage();
    blendTo(Colours, 2);
    blendEnds();
}

// ---- the picture falls out of the screen, and another one rises

void Opening::longFall() {
    d.timer = 240;
    load(Second, 43);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(2);
    load(Second, 93);
    unpackFrom(d.picture, 0);
    unpackMore(7);
    timerEnds();
    blendEnds();
    unpackPlanes(d.frames, d.blockD);
    fadeOut();
    fadesEnd();
    clearBoth();
    drawPicture(d.blockD, 0, 0x1A53);
    otherPage();
    drawPicture(d.blockD, 0, 0x1A53);
    otherPage();
    bright();
    setPalette(Colours);
    d.timer = 60;
    load(Second, 52);
    takePalette();
    timerEnds();
    d.timer = 240;
    Changes c = changes();
    changePictures(c, 0x1A53, 3, 4);
    changePictures(c, 0x1A53, 6, 5);
    otherPage();
    copyPage(d.blockB);
    otherPage();
    unpackPicture(d.blockD);
    timerEnds();
    f.special = PictureFalls;
    fadeOut(8);
    u16 at = 0x7D00;
    for (int i = 0; i < 40; i++, at -= 0x320) {    // what comes in from above is black; the plane goes on at its start
        otherPage();
        const int here = std::min(0x640, 0x8000 - at);
        fillPlanes(at, 0, here);
        fillPlanes(0, 0, 0x640 - here);
        frameEnds();
        d.shortTimer = 1;
        flipAndScroll();
    }
    noScroll();
    coverNothing();
    cover(1, 0, 1, 40);
    setPalette(Colours);
    f.special = PictureRises;
    fadeIn(16);
    otherPage();
    flipAndScroll();
    at = 0;
    for (int i = 0; i < 50; i++, at += 0x280) {
        otherPage();
        u16 block = d.picture;
        for (auto p : Screen::Planes) { screen.put(p, at, segment(block) + at, 0x500); block += FullPlane; }
        frameEnds();
        d.shortTimer = 1;
        flipAndScroll();
    }
    coverNothing();
    noScroll();
}

void Opening::quietPicture() {
    d.timer = 420;
    picture(Second, 44, d.blockB);
    pictureOnPage(0x1781);
    musicAt(0x3948);
    changeOver();
}

void Opening::joinedHalves() {
    d.timer = 420;
    picture(Second, 45, d.blockB);
    timerEnds();
    fadeOut();
    fadesEnd();
    clearBoth();
    setPalette(Colours);
    scroll(4000, 0x12C0);
    drawBlock(d.picture, 0x44C, 0x2260, 0x3E92, 22, 200);
    otherPage();
    drawBlock(d.picture, 0x44C, 0x2260, 0x3E92, 22, 200);
    otherPage();
    fadeIn();
    fadesEnd();
    f.special = DownByLine;
    rollDown(22, 0x44C, 0x2260, 0x3E92, 101, 4);
}

// ---- the end

// The picture opens from the middle to both sides.
void Opening::lastPicture() {
    d.timer = 360;
    picture(Second, 50, d.blockD);
    otherPage();
    clearPage();
    drawFullPages(d.picture);
    timerEnds();
    fadeOut();
    fadesEnd();
    showOtherPage();
    setPalette(Colours);
    fadeIn();
    otherPage();
    clearPage();
    u16 block = d.picture;                         // the same ten bytes further left
    for (auto p : Screen::Planes) { screen.put(p, 0, segment(block) + 10, 0x7CF0); block += FullPlane; }
    fillRows(0x4C, 0, 2, 400);
    fadesEnd();
    load(Second, 47);
    takePalette();
    memset(d.at(ColoursA), 0, 15 * 3);
    memcpy(d.at(ColoursA + 15 * 3), d.at(Colours + 15 * 3), 3);
    unpackFrom(d.picture, PaletteSize);
    unpack(d.blockB, 0);
    load(Second, 97);
    unpackFrom(d.picture, 0);
    unpack(d.blockD, 0);
    unpackPlanes(d.blockB, d.picture, FullPlane);  // upper and lower half of each plane
    unpackPlanes(d.blockD, u16(d.picture + FullPlane / 2), FullPlane);
    coverNothing();
    cover(1, 0x98, 25, 2);
    musicAt(0x41B8);
    f.special = Sideways;
    blendTo(Colours, 8);
    for (int i = 0; i < 6; i++) { frameEnds(); d.shortTimer = 1; start(SpecialRuns); }
    d.timer = 40;
    timerEnds();
    blendEnds();
    f.scrollAt = 0;
    f.scrollLines = 0x1900;
    flipAndScroll();
    coverNothing();
    f.scrollAt = 0;
    d.timer = 120;
    otherPage();
    copyPage(d.blockD);
    otherPage();
    timerEnds();
    for (int i = 0; i < 40; i++) {
        otherPage();
        block = d.picture;
        for (auto p : Screen::Planes) {
            for (int column : {39 - i, 39 + i})
                for (int row = 0; row < 400; row++) {
                    const u16 at = u16(column + row * Line);
                    screen.put(p, at, segment(block) + at, 2);
                }
            block += FullPlane;
        }
        frameEnds();
        d.shortTimer = 2;
        flip();
    }
}

// White runs over the picture from below, slanting, then the last picture rolls up.
void Opening::downfall() {
    load(Second, 48);
    memset(segment(d.blockD), 0, 0xFA00);
    unpackFrom(d.picture, 0);
    unpack(d.blockD, 0x2800);
    picture(Second, 49, d.blockB);
    otherPage();
    clearPage();
    drawFullPages(d.picture);
    otherPage();
    musicAt(0x4398);
    screen.pen(15);
    const u8 *const strokes = segment(d.blockD);
    for (u16 from = 0x64F0; from > 0x64F0 - 70 * 0x140; from -= 0x140) {
        for (int column = 0; column < 80; column++)
            for (int row = 0; row < 4; row++) {
                const u16 at = u16(from + column * (Line + 1) + row * Line);
                screen.write(Screen::Blue, at, strokes[at]);
            }
        frameEnds();
        d.shortTimer = 1;
    }
    screen.penMode(Screen::PenOff);
    blendTo(ColoursA, 4);
    blendEnds();
    memset(d.at(ColoursA), 15, PaletteSize);
    blendTo(ColoursA, 8);
    blendEnds();
    f.special = UpByLine;
    showOtherPage();
    otherPage();
    blendTo(Colours);
    for (int i = 0; i < 48; i++) { frameEnds(); d.shortTimer = 1; start(SpecialRuns); }
    blendEnds();
}
}
