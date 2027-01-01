#include "front.h"
#include "../draw/scratch.h"
#include "../draw/layers.h"
#include <cstring>
#include <initializer_list>

namespace resident {
namespace {
enum : u16 {
    DemoStill = 0x645E, DemoJobs = 0x6687, DemoColours = 0x6688, DemoTime = 0x646F,
};
constexpr u16 Line = 80, NoPlace = 0xFFFF;
constexpr u8 Light = 0xFF;
constexpr int Rows = 16, Colours = 16;
}

// ---- pointer

void Front::resetPointer() { console_.pointerHidden = 0; }
void Front::showPointer() { if (!console_.pointerLeft && console_.pointerHidden) console_.pointerHidden++; }
void Front::hidePointer() {
    if (console_.pointerLeft) return;
    console_.pointerHidden--;
    erasePointer();
}

u8 Front::zoneAt(Position p) const { return b(u16(at::Areas + (p.y >> 3) * Line + (p.x >> 3))); }

PointerState Front::readPointer() {
    const Position p{console_.pointerX, console_.pointerY};
    const u8 zone = B3_COVERED(p.x, p.y) ? 0 : zoneAt(p), now = console_.buttons, buttons = u8(u8(console_.buttonsBefore << 2 | console_.buttonsBefore >> 6) | now);
    console_.buttonsBefore = now;
    console_.readArea = u16(zone | buttons << 8);
    console_.readX = p.x;
    console_.readY = p.y;
    return {zone, buttons, p};
}

void Front::pointerLimits(u16 left, u16 top, u16 right, u16 bottom) {
    const u16 limits[] = {left, top, right, bottom};
    memcpy(console_.pointerLimits, limits, sizeof limits);
    movePointer({console_.pointerX, console_.pointerY});
}
Position Front::movePointer(Position p) {
    const auto within = [this](u16 v, int limit) {
        const auto low = std::int16_t(console_.pointerLimits[limit]), high = std::int16_t(console_.pointerLimits[limit + 2]), s = std::int16_t(v);
        return u16(s < low ? low : s > high ? high : s);
    };
    p = {within(p.x, 0), within(p.y, 1)};
    console_.pointerX = p.x;
    console_.pointerY = p.y;
    return p;
}

void Front::zones(u16 list) {
    for (; w(list); list += 6) {
        const u8 height = b(list), width = b(list + 1), value = b(list + 4);
        u16 to = u16(at::Areas + b(list + 2) * Line + b(list + 3));
        for (int y = height ? height : 0x10000; y--; to += Line) memset(d_ + to, value, width);
    }
}

bool Front::pointerShape(u8 shape) {
    if (shape == console_.pointerShape) return false;
    console_.pointerShape = shape;
    if (program_ == Program::Main && shape >= 0x10) { markerShape(markerDirections()); return true; }
    hidePointer();
    draw::scratch().pointer.blackAndWhite(d_ + at::PointerPictures + shape * 64);
    showPointer();
    return false;
}

void Front::markerShape(u8 directions) {
    hidePointer();
    for (int plane = 0; plane < 3; plane++) {
        const u16 at = u16(at::MarkerPicture + 32 * (plane + 1));
        const bool lit = directions >> plane & 1;
        const auto dots = [&](u16 place, u8 bits) { b(at + place) = lit ? b(at + place) | bits : b(at + place) & u8(~bits); };
        dots(2, 0x60);
        dots(4, 0x60);
        dots(10, 0x06);
        dots(29, 0x04);
        u16 line = 7;                                   // a slanted stroke over the lower half
        for (int y = 0; y < 8; y++) {
            const u16 place = u16(at + 12 + y * 2);
            w(place, lit ? w(place) | line : w(place) & u16(~line));
            line = u16(line >> 1 | line << 15);
        }
    }
    draw::scratch().pointer.coloured(d_ + at::MarkerPicture);
    frameMarkerChoice();
    showPointer();
}

void Front::draw(u16 &drawnX, u16 &drawnY, u16 &place, u8 *under) {
    B3_WRITES_POINTER;
    if (console_.pointerHidden) return;
    const u16 x = console_.pointerX, y = console_.pointerY;
    drawnX = x;
    drawnY = y;
    const u16 at = u16((y * Line + (x >> 3)) & ~1);
    place = at;
    const u8 *const shape = draw::scratch().pointer.shape[x & 15];
    const auto word = [](const u8 *p) { return u16(p[0] | p[1] << 8); };
    for (int plane = 0; plane < 4; plane++)
        for (int line = 0; line < Rows; line++)
            for (int half = 0; half < 2; half++) {
                const u16 offset = u16(at + line * Line + half * 2);
                const int i = line * 4 + half * 2;
                const u16 before = dots(plane, offset);
                under[plane * 64 + i] = u8(before); under[plane * 64 + i + 1] = u8(before >> 8);
                u16 now = before & u16(~word(shape + i));
                if (plane < 3) now |= word(shape + (plane + 1) * 64 + i);
                dots(plane, offset, now);
            }
}
void Front::drawPointer() { draw(console_.shownX, console_.shownY, console_.pointerUnder, draw::scratch().pointer.under); }
void Front::drawPointerHiddenPage() { draw(console_.nextX, console_.nextY, console_.nextPointerUnder, draw::scratch().pointer.nextUnder); }

void Front::erasePointer() {
    B3_WRITES_POINTER;
    const u16 at = console_.pointerUnder;
    if (at == NoPlace) return;
    const u8 *under = draw::scratch().pointer.under;
    for (int plane = 0; plane < 4; plane++)
        for (int line = 0; line < Rows; line++)
            for (int half = 0; half < 2; half++, under += 2)
                dots(plane, u16(at + line * Line + half * 2), u16(under[0] | under[1] << 8));
    console_.pointerUnder = NoPlace;
    console_.shownX = NoPlace;
    console_.shownY = NoPlace;
}

void Front::swapPointer() {
    console_.shownX = console_.nextX;
    console_.shownY = console_.nextY;
    console_.pointerUnder = console_.nextPointerUnder;
    draw::PointerDots &p = draw::scratch().pointer;
    memcpy(p.under, p.nextUnder, sizeof p.under);
}

// The picture of the marker's directions in the panel: lines above and below, white for the present ones.
void Front::frameMarkerChoice() {
    constexpr u16 Row = 0x4A12, Height = 11 * Line;
    const u8 chosen = markerDirections(), before = course_.markerShown;
    if (course_.markerMode != 1) return;
    course_.markerShown = chosen;
    if (before == chosen) return;
    const auto line = [this](u16 at, bool white) {      // seven dots
        for (int plane = 0; plane < 4; plane++) {
            const u16 pair = at & 0xFFFE, there = dots(plane, pair), seven = at & 1 ? 0xFE00 : 0x00FE;
            dots(plane, pair, u16(white ? there | seven : there & u16(~seven)));
        }
    };
    for (int page = 0; page < 2; page++) {
        flipWritePage();
        for (u16 y : {u16(0), Height}) if (before < 16) line(u16(Row + before + y), false);
        for (u16 y : {u16(0), Height}) line(u16(Row + chosen + y), true);
    }
}

// ---- palette

void Front::sendPalette() {
    const u8 bright = console_.light();
    for (int c = 0; c < Colours; c++) {
        const u8 *const colour = console_.allColours + c * 3;
        if (b(at::Digital)) {                                 // screens without colours: eight steps, each lamp on or off
            const u8 sum = u8(colour[0] + colour[1] * 2 + colour[2] * 4);
            const u8 level = sum ? u8((u8(sum + 15) * bright >> 8) / 15) : 0;
            screen_.colour(u8(c), level & 1 ? 15 : 0, level & 2 ? 15 : 0, level & 4 ? 15 : 0);
            continue;
        }
        const auto part = [&](int i) { const u8 v = colour[i] & 15; return bright == Light ? v : u8((v + 1) * bright >> 8); };
        screen_.colour(u8(c), part(0), part(1), part(2));
    }
}

void Front::setPalette(u16 colours) {
    memmove(console_.allColours, d_ + colours, 48);
    console_.coloursChanged++;
}

bool Front::fadeOutStep() {
    console_.counter = 1;
    if (console_.brightness < console_.fadeStep) { console_.brightness = 0; return false; }
    console_.brightness -= console_.fadeStep;
    return true;
}
bool Front::fadeInStep() {
    console_.counter = 1;
    if (console_.brightness + console_.fadeStep > Light) { console_.brightness = Light; console_.coloursChanged++; return false; }
    console_.brightness += console_.fadeStep;
    return true;
}

void Front::beginCrossFade(u16 colours) {
    console_.fadeTo = colours;
    for (int i = 0; i < 48; i++) console_.colourSteps[i] = u8(console_.allColours[i] - b(colours + i));
    console_.crossFade = Light;
}
bool Front::crossFadeStep() {
    console_.counter = 1;
    if (console_.crossFade < console_.fadeStep) {
        memmove(console_.allColours, d_ + console_.fadeTo, 48);
        console_.coloursChanged++;
        return false;
    }
    console_.crossFade -= console_.fadeStep;
    blend();
    console_.coloursChanged++;
    return true;
}
void Front::blend() {
    const u8 part = console_.crossFade;
    for (int i = 0; i < 48; i++) {
        const u8 step = console_.colourSteps[i];
        const u8 change = step & 0x80 ? u8(-(u8(u8(-step) + 1) * part >> 8)) : u8((step + 1) * part >> 8);
        console_.allColours[i] = u8(change + b(u16(console_.fadeTo + i)));
    }
}

// ---- pages

void Front::flipWritePage() {
    const u8 page = console_.pageDrawn ^= 1;
    for (int i = program_ == Program::Demo ? 1 : 4; i--;) screen_.drawPage(page);
}
void Front::flipShownPage() { screen_.showPage(console_.pageShown ^= 1); }

// ---- sound requests

void Front::playSound(u8 rank, u8 number) {
    if (b(at::SoundOff) == 1 || rank < b(at::SoundWanted)) return;
    b(at::SoundWanted) = rank;
    b(at::SoundWanted + 1) = number;
}
void Front::fadeMusic(u8 speed) {
    b(at::FadeSpeed) = speed;
    if (program_ == Program::Uty) { if (!b(at::MusicState)) b(at::FadeRequest) = 1; }
    else if (!(b(at::MusicState) & 1)) b(at::FadeRequest) = 0xFF;
}

// ---- with each picture

void Front::keysOfFrame() {                             // a key counts as pressed for at least one frame, however short it was
    for (u16 i = 0; i < 16; i++) {
        const u8 now = b(at::KeysNow + i);
        b(at::Keys + i) = now | b(at::KeysBefore + i);
        b(at::KeysBefore + i) = now;
    }
}

bool Front::filmRuns() const { return program_ == Program::Main && course_.tinted; }

void Front::paletteOfFrame() {
    const auto whole = [this] { return console_.light() == Light; };
    if (!(console_.frameCounter & 1) && !console_.cycleOff) {             // every second frame one colour glows a step further
        const u8 place = console_.cyclePlace = (console_.cyclePlace + 2) & 0x1F;
        const u8 colour = program_ == Program::Uty ? 8 : 15;
        u8 *const part = console_.allColours + colour * 3;
        memcpy(part + 1, d_ + at::CycleColours + place, 2);
        if (whole()) {
            screen_.colour(colour, part[0], part[1], part[2]);
            return;
        }
    } else if (whole() && !console_.coloursChanged) return;
    sendPalette();
    console_.coloursChanged = 0;
}

void Front::frame() {
    if (!console_.flipping && !console_.pointerLeft && (console_.pointerX != console_.shownX || console_.pointerY != console_.shownY)) {
        const bool other = program_ == Program::Main && console_.hurried;
        if (other) flipWritePage();
        erasePointer();
        drawPointer();
        if (other) flipWritePage();
    }
    console_.frameCounter--;
    paletteOfFrame();
    console_.count();
    if (program_ == Program::Main && !course_.windowOpen) course_.playTime++;
    keysOfFrame();
}

void Front::demoFrame(void (*scene)(void *), void *argument) {
    enum : u8 { FadeOut = 1, FadeIn = 2, Cross = 4, Scene = 8, Picture = 16 };
    const u8 jobs = b(DemoJobs);
    const auto done = [this](u8 job) { b(DemoJobs) &= u8(~job); };
    const u8 wait = console_.counter;                            // the steps are meant for programs that wait; here nobody does
    if (jobs & FadeOut && !fadeOutStep()) done(FadeOut);
    if (jobs & FadeIn) { const u8 changed = console_.coloursChanged; if (!fadeInStep()) { done(FadeIn); console_.coloursChanged = changed; } }
    if (jobs & Cross && !crossFadeStep()) done(Cross);
    console_.counter = wait;
    if (jobs & Scene) scene(argument);
    if (jobs & Picture) {
        done(Picture);
        flipShownPage();
        if (w(DemoColours)) setPalette(w(DemoColours));
    }
    if (console_.light() != Light || console_.coloursChanged) { sendPalette(); console_.coloursChanged = 0; }
    console_.frameCounter--;
    console_.count();
    if (!b(DemoStill)) { w(DemoTime, w(DemoTime) + 1); if (!w(DemoTime)) w(DemoTime + 2, w(DemoTime + 2) + 1); }
    keysOfFrame();
}

void Front::frameBetweenPrograms() {
    console_.count();
    keysOfFrame();
}

void Front::keyboard(const u8 (&down)[16]) { memcpy(d_ + at::KeysNow, down, sizeof down); }

void Front::pointer(Position p) { movePointer(p); }
void Front::buttons(u8 now) {
    console_.buttons = now;
    console_.buttonsBefore &= now;
}
}
