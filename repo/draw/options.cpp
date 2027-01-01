// The player's own screens: options, marks on the map, pause, saving and loading while playing; and the two loops in which the
// game waits for the next frame and for the pointer.
#include "painter.h"
#include <cstdlib>
#include <cstring>

namespace draw {
namespace {
enum Text : u16 {
    AskLoad = 0x75D4, AskSave = 0x75ED, AskMenu = 0x75A6, AskEnd = 0x7606, Loading = 0x7621, Saving = 0x7634, NoLoading = 0x7647, NoSaving = 0x7668, SavingDone = 0x7691, AskMarks = 0x77C6,
    SavedAt = 0x7F2D, SavedText = 0x7F2F, PauseTitle = 0x7FC9, PauseLines = 0x7FD0,
};
// Where the original goes on after a piece of C++. Nothing of ours is pending while the player takes his time, so that the game can be saved.
enum GoOn : u16 {
    OptionsAgain = 0x5811, OptionsLeft = 0x55DB, RouteChosen = 0x58E9, PlanRoute = 0xA418, ChooseMarks = 0x5C57, CarryThing = 0x83AA, RouteWindowDone = 0x7038,
    MarksAgain = 0x5C87,
};
enum Original : u16 { Explore = 0x76E8, Play = 0x15C8, EndProgram = 0x1432, ShapesOfAreas = 0x7015 };
constexpr u16 OuterStack = 0x7FE;
constexpr u8 NoSavingMap = 0x18, MarkerKinds = 0x10, MapArea = 0x24, MapSwitch = 0x25;
}

void Painter::waitCounter(u8 frames) {
    console.counter = frames;
    host->until(Wait::Counter, [&] { return !console.counter; });
}
void Painter::waitFrame(Wait place) {
    const u16 now = console.frameCounter;
    host->until(place, [&] { return console.frameCounter != now; });
}
void Painter::fadeOut() {
    for (;;) {
        console.counter = 1;
        if (console.brightness < console.fadeStep) break;
        console.brightness -= console.fadeStep;
        host->until(Wait::Counter, [&] { return !console.counter; });
    }
    console.brightness = 0;
}

// ---- the loops

void Painter::dropMessage() {
    if (!course.messageOver || console.messageFrames) return;
    course.messageOver = 0;
    clearMessage();
}
bool Painter::pauseOfLoop() {
    if (console.frameTimer) return false;
    if (console.messageStays || course.messageBlink) blinkMessage(course.messageBlink ^= 1);
    return true;
}
// The pointer takes the shape of what a click would do.
bool Painter::playersInput(Pointer &p) {
    p = readPointer();
    const u8 a = p.area, mode = panel.button;
    u8 shape = 0;
    if (a == 0x12 || a == 0x13) shape = 0x10;                  // a marker for the map
    else if (a >= 0x80) shape = mode == 1 ? 1 : mode == 2 ? 0x0D : 0;
    else if (a >= 0x0A && a <= 0x14) {
        if (a == 0x0B && mode) shape = mode;
        else if (a == 0x0D && course.aheadCreature) shape = 0x0E;
        else {
            p.x = u16(a - 0x0A);               // so the original has it
            shape = code(u16(ShapesOfAreas + p.x));
        }
    }
    const u8 markers = shape == 0x10;
    if (course.markerMode == markers) choosePointer(shape);
    else {
        hidePointer();
        if (markers) {
            choosePointer(shape);
            course.markerMode = 1;
            showMarkers();
        } else {
            course.markerMode = 0;
            choosePointer(shape);
            hideMarkers();
            printSmall(at::saved::FloorName, 0x4A63);
        }
        showPointer();
    }
    if (course.dodge && a == 0x0D && p.buttons == 3) course.dodge = 0xFFFF;
    return p.pressed() || console.frameTimer <= 2;
}

// ---- options

// All registers on the original's stack, in the order in which it takes them from there again.
void Painter::pushAll(const Registers &r) {
    const u16 all[] = {r.ax, r.cx, r.dx, r.bx, stack, r.bp, r.si, r.di};
    for (const u16 v : all) push(v);
}
void Painter::optionScreen(const Registers &r) {
    if (course.plate.stage) return;
    for (int i = 0; i < 6; i++) if (course.doors.square[i]) return;
    hidePointer();
    slideButton(0);
    course.windowOpen = 1;
    course.saved = 0;
    setArea(at::OptionAreas);
    statusFrames();
    showPointer();
    const u16 before = stack;
    pushAll(r);
    goOnWith(OptionsAgain, OptionsLeft, nullptr, u16(before - pushed));
}
void Painter::optionScreenDone() {
    hidePointer();
    setArea(at::GameAreas);
    closeCover(4);
    frameBelow(2);
    openCover(4);
    course.windowOpen = 0;
    slideButton(1);
    showPointer();
}
// One look at the pointer. true: again
bool Painter::options(const Registers &r) {
    if (b(at::Keys) & 1 || b(at::KeysEscape) & 0x10) return false;
    const Pointer p = readPointer();
    pointerOverMap(p.area == MapArea || p.area == MapSwitch, true);
    if (p.buttons & 1) return option(p, r);
    if (p.still() || !(p.buttons & 2)) return true;
    if (p.area == MapArea) chooseMarker();
    else if (p.area != MapSwitch) return false;
    else setMarker(markOfSmallMap());
    return true;
}
void Painter::setMarker(u8 marker) {
    marker &= 0x7F;
    if (marker >= MarkerKinds) return;
    self.marker = marker;
    markerPointer(marker);
}
// A click. false: the screen closes.
bool Painter::option(const Pointer &p, Registers r) {
    const bool held = p.buttons & 4;
    enum : u16 { StepBits = 0x03E0 };
    switch (p.area) {
    case 7: case 8:                            // pace of the pointer: goes on while the button is held, slower at first
        if (b(at::PointerPace) == (p.area == 8 ? 0x40 : 4) || (held && console.counter)) return true;
        b(at::PointerPace) += p.area == 8 ? 1 : -1;
        pointerSpeed();
        console.counter = held ? 3 : 0x18;
        return true;
    case MapSwitch: markSmallMap(); return true;
    }
    if (held) return true;
    u16 set = self.options;
    switch (p.area) {
    case 1: goOnWith(PlanRoute, RouteChosen);
    case 2: goOnWith(ChooseMarks, OptionsAgain);
    case 3: self.options = set | 1; switches(); break;
    case 4: self.options = set & 0xFFFE; switches(); break;
    case 5: case 6:
        b(at::MusicWanted) = p.area == 5;
        if (p.area == 6) {
            fadeMusic(6);
            switches();
            host->until(Wait::MusicGone, [&] { return b(at::MusicState) & 1; });
            music(b(at::MusicNow), 0);
        } else {
            music(b(at::MusicNow), 0);
            switches();
        }
        break;
    case 9: case 0x0A:                         // pace of talk: two bits
        self.options = word(low(set), u8((high(set) & 0xF3) | ((high(set) + (p.area == 9 ? 0x0C : 4)) & 0x0C)));
        talkSpeed();
        break;
    case 0x0B:                                 // pace of the game: one of five bits, round and round
        self.options = u16((set & ~StepBits) | (set & 0x20 ? 0x200 : (set & StepBits) >> 1));
        gameSpeed();
        break;
    case 0x0C:
        self.options = u16((set & ~StepBits) | (set & 0x200 ? 0x20 : (set & StepBits) << 1));
        gameSpeed();
        break;
    case 0x20:
        if (course.areaNumber == NoSavingMap || question(AskSave) == 2) break;
        hidePointer();
        saveGame();
        memset(segment(w(at::BufferSegment)) + 0x0AF6, 0, 0x40);              // the original's, without effect: the copy of the hero comes over it
        saveHero();
        course.textColour = 1;
        print(SavedText, w(SavedAt));
        course.textColour = 7;
        showPointer();
        break;
    case 0x21: if (question(AskLoad) != 2) loadChosen(); break;
    case 0x22: if (course.saved == 1 || question(AskEnd) != 2) endGame(1); break;
    case 0x23: if (question(AskMenu) != 2) endGame(0); break;
    case MapArea: chooseMarker(); break;
    case 0x26: return false;
    default:
        if (p.area < 0x80) break;
        r.ax = word(p.area, p.buttons);
        r.bx = p.x;
        r.cx = p.y;
        items.hand.box = 0xFF;                   // no box is open
        goOnWith(CarryThing, OptionsAgain, &r);
    }
    return true;
}
void Painter::playLoaded() {
    course.scene = 0xFF;
    host->leave(Play, OuterStack);
    std::abort();                              // never reached
}
void Painter::loadChosen() {
    hidePointer();
    closeCover(4);
    setArea(at::GameAreas);
    heroOffMap();
    slideButton(1);
    console.counter = 0x32;
    b(at::StateFrom) = b(at::SlotInUse);
    b(at::StateTo) = 0;
    copyHero();
    b(at::QuickSlot) = 0;
    loadGame();
    host->until(Wait::Counter, [&] { return !console.counter; });
    course.windowOpen = 0;                     // the original forgets it here: the clock of the game stood still until the next window closed
    playLoaded();
}
// The program ends, the one that called it learns why: 0 to the menu, 1 for good.
void Painter::endGame(u8 reason) {
    u8 *const resident = segment(word(code(0), code(1)));
    code(0x0A) = resident[0x0A] = reason;
    code(0x0B) = resident[0x0B] = 0;
    hidePointer();
    fadeMusic(4);
    if (course.saved != 1) {
        saveGame();
        saveHero();
    }
    course.overlayOn = course.tinted = 0;
    console.fadeStep = 8;
    fadeOut();
    host->until(Wait::GameFaded, [&] { return b(at::MusicState) & 1; });
    console.cycleOff = 1;
    clearText(0);
    clear();
    host->leave(EndProgram, stack);
    std::abort();
}

// ---- marks on the maps

void Painter::overMarks(u8 a) { pointerOverMap(a == 0x12 || a == 0x13 || a == 1 || a == 2, a >= 0x12 || (a != 1 && a != 2)); }
void Painter::chooseMarks(const Registers &r) {
    hidePointer();
    closeCover(4);
    mapScreen();
    markScreen();
    course.markerShown = course.markerShownBig = 0xFF;
    bigMarker();
    openCover(4);
    setArea(at::MapAreas);
    message(AskMarks);
    showPointer();
    pushAll(r);
    host->leave(MarksAgain, u16(stack - pushed));
}
// One look. 1 the markers, 2 the whole map, 12h the marker chosen, 13h the small map. false: done
bool Painter::marksLook() {
    const auto chosen = [&](u8 marker) {
        marker &= 0x7F;
        if (marker >= MarkerKinds) return;
        setMarker(marker);
        this->marker();
        bigMarker();
    };
    const Pointer p = readPointer();
    overMarks(p.area);
    const bool left = p.buttons & 1;
    if (!left && (p.still() || !(p.buttons & 2))) return true;
    if (left && p.area == 2) markWholeMap();
    else if (left && p.area == 0x13) { markSmallMap(); wholeMap(); }
    else if (left && p.buttons & 4) return true;
    else if (p.area == 1) {
        self.marker = u8(u16(p.x - 0xC0) >> 4);
        markerPointer(self.marker);
        marker();
        bigMarker();
    } else if (p.area == 0x12) { chooseMarker(); bigMarker(); }
    else if (left) return true;
    else if (p.area == 2) chosen(markOfWholeMap());
    else if (p.area == 0x13) chosen(markOfSmallMap());
    else {
        setArea(at::OptionAreas);
        clearMessage();
        course.markerShown = 0xFF;
        statusFrames();
        return false;
    }
    return true;
}

// ---- buttons beside the view

void Painter::routeWindow() {
    course.windowOpen = 1;
    slideButton(0);
    choosePointer(0);
    Registers r = forCall(0);
    r.si = at::Creatures;
    host->call(Explore, r);
    goOnWith(PlanRoute, RouteWindowDone);
}
void Painter::routeChosen(bool givenUp) {      // from the options: with a way they close
    if (!givenUp) return;
    hidePointer();
    setArea(at::OptionAreas);
    statusFrames();
    showPointer();
}
void Painter::routeWindowDone() {
    closeCover(4);
    frameBelow(2);
    openCover(4);
    setArea(at::GameAreas);
    slideButton(1);
    course.windowOpen = 0;
}
void Painter::saveWindow() {
    if (course.areaNumber == NoSavingMap) return message(NoSaving);
    course.windowOpen = 1;
    slideButton(4);
    message(Saving);
    const u16 x = console.readX, y = console.readY;
    console.readX = 0x1BC;
    console.readY = 0x3C;
    const u8 answer = question(AskSave);
    console.readX = x;
    console.readY = y;
    if (answer == 1) {
        b(at::QuickSlot) = 0;
        storeMap();
        storeHero();
        message(SavingDone);
        setArea(at::GameAreas);
    } else clearMessage();
    slideButton(5);
    course.windowOpen = 0;
}
void Painter::loadWindow() {
    if (course.areaNumber == NoSavingMap) return message(NoLoading);
    course.windowOpen = 1;
    slideButton(2);
    message(Loading);
    const u16 x = console.readX, y = console.readY;
    console.readX = 0xF4;
    console.readY = 0x3C;
    const u8 answer = question(AskLoad);
    console.readX = x;
    console.readY = y;
    if (answer != 1) {
        clearMessage();
        slideButton(3);
        course.windowOpen = 0;
        return;
    }
    hidePointer();
    closeCover(4);
    setArea(at::GameAreas);
    heroOffMap();
    console.counter = 0x32;
    b(at::QuickSlot) = 0;
    loadGame();
    host->until(Wait::Counter, [&] { return !console.counter; });
    course.windowOpen = 0;
    slideButton(3);
    playLoaded();
}
// The screen goes dark; the text layer shows a title and ten words in one line.
void Painter::pauseWindow() {
    course.windowOpen = 1;
    fadeMusic(0x10);
    clearText(0);
    console.brightness = 0;
    console.coloursChanged++;
    waitFrame(Wait::PauseShown);
    printText(PauseTitle, 0, 0);
    u16 text = PauseLines;
    for (const u16 start : {0x0418, 0x2A18})
        for (int i = 0; i < 5; i++) {
            const u8 column = u8(high(start) + i * 7);
            text = printText(text, low(start), column);
            textAttributes(low(start), column, 6, 0xE5);
        }
}
void Painter::pauseWindowDone() {              // the key is down again
    music(b(at::MusicNow), 0);
    clearText(0);
    console.brightness = 0xFF;
    console.coloursChanged++;
    waitFrame(Wait::PauseOver);
    course.windowOpen = 0;
}
}
