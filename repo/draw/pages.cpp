// Pages, pointer, colours.
#include "painter.h"
#include "layers.h"
#include <cstring>

namespace draw {
constexpr u16 Nowhere = 0xFFFF;
constexpr int PointerLines = PointerDots::Lines, PointerBytes = PointerDots::Bytes;

// ---- the drawing chip

void Painter::pen(u8 colour, u8 planes) {
    s.hold();
    s.pen(colour, planes);
}
void Painter::penDone() {
    s.penMode(Screen::PenOff);
    s.release();
}

// ---- pages

void Painter::flipDrawn() {
    const bool wasHeld = s.held();
    s.hold();
    console.pageDrawn ^= 1;
    for (int i = 0; i < 4; i++) s.drawPage(console.pageDrawn);      // the original says it four times
    if (!wasHeld) s.release();
}
void Painter::flipShown() {
    console.pageShown ^= 1;
    s.showPage(console.pageShown);
}

void Painter::clearPage() {
    hidePointer();
    pen(0);
    s.fill(Screen::Blue, 0, 0xFF, 0x7D00);
    penDone();
    showPointer();
}
void Painter::clear() { onBothPages([&] { clearPage(); }); }

// Copies through the buffer, plane by plane.
void Painter::copyPages() {
    u8 *const buffer = segment(w(at::BufferSegment));
    for (const auto plane : Screen::Planes) {
        flipDrawn();
        s.get(plane, 0, buffer, 0x7D00);
        flipDrawn();
        s.put(plane, 0, buffer, 0x7D00);
    }
}

void Painter::clearText(u16 character) {
    for (u16 cell = 0; cell < 2000; cell++) s.text(cell, character);
    for (u16 cell = 0; cell < 2000; cell++) s.textAttribute(cell, 0xE1);
}

// ---- pointer. What it covers is kept, 4 bytes by 16 lines of each plane

void Painter::hidePointer() {
    if (console.pointerLeft) return;
    const bool wasHeld = s.held();
    s.hold();
    console.pointerHidden += 0xFFFF;
    erasePointer();
    if (!wasHeld) s.release();
}
void Painter::showPointer() {
    if (!console.pointerLeft && console.pointerHidden) console.pointerHidden += 1;
}

static void pointerAt(Painter &p, u16 &shownX, u16 &shownY, u16 &under, u8 *keep) {
    Screen &s = p.s;
    if (p.console.pointerHidden) return;
    const bool wasHeld = s.held();
    s.hold();
    const u16 x = p.console.pointerX, y = p.console.pointerY;
    shownX = x;
    shownY = y;
    const u16 place = u16(y * Screen::Line + x / 8) & 0xFFFE;
    under = place;

    for (const auto plane : Screen::Planes)
        for (int i = 0; i < PointerLines; i++, keep += PointerBytes) s.get(plane, u16(place + i * Screen::Line), keep, PointerBytes);

    B3_WRITES_AS(Nowhere);
    const u8 *shape = p.own.pointer.shape[x & 15];
    auto put = [&] { for (int i = 0; i < PointerLines; i++, shape += PointerBytes) s.put(Screen::Blue, u16(place + i * Screen::Line), shape, PointerBytes); };
    s.pen(0);                                  // the mask, black
    put();
    for (int i = 0; i < 4; i++) s.penTile(0xFF);
    for (const u8 onlyPlane : {u8(0x0E), u8(0x0D), u8(0x0B)}) {
        s.penMode(Screen::PenDots | onlyPlane);
        put();
    }
    s.penMode(Screen::PenOff);
    if (!wasHeld) s.release();
}
void Painter::drawPointer() { pointerAt(*this, console.shownX, console.shownY, console.pointerUnder, own.pointer.under); }
void Painter::drawPointerOnNext() { pointerAt(*this, console.nextX, console.nextY, console.nextPointerUnder, own.pointer.nextUnder); }

void Painter::erasePointer() {
    const u16 place = console.pointerUnder;
    if (place == Nowhere) return;
    B3_WRITES_AS(Nowhere);
    const u8 *kept = own.pointer.under;
    for (const auto plane : Screen::Planes)
        for (int i = 0; i < PointerLines; i++, kept += PointerBytes) s.put(plane, u16(place + i * Screen::Line), kept, PointerBytes);
    console.pointerUnder = console.shownX = console.shownY = Nowhere;
}
void Painter::pointerMoved() {
    console.shownX = console.nextX;
    console.shownY = console.nextY;
    console.pointerUnder = console.nextPointerUnder;
    memcpy(own.pointer.under, own.pointer.nextUnder, sizeof own.pointer.under);
    s.release();
}

// ---- its shape

void Painter::choosePointer(u8 shape) {
    if (shape == console.pointerShape) return;
    console.pointerShape = shape;
    if (shape >= 0x10) return markerPointer(self.marker);
    hidePointer();
    own.pointer.blackAndWhite(data_ + at::PointerPictures + shape * 0x40);
    showPointer();
}

// The marker for the map is a square in its own colour with a tick.
void Painter::markerPointer(u8 marker) {
    hidePointer();
    for (int plane = 0; plane < 3; plane++) {
        const u16 dots = u16(at::MarkerDots + plane * 0x20);
        const bool on = marker >> plane & 1;
        b(dots + 2) &= 0x9F;
        b(dots + 4) &= 0x9F;
        b(dots + 0x0A) &= 0xF9;
        b(dots + 0x1D) &= 0xFB;
        u16 square = 0xFFF8, inside = 7;
        for (u16 i = 0x0C; i < 0x1C; i += 2) {
            w(dots + i) = w(dots + i) & square;
            square = u16(square >> 1 | square << 15);
        }
        if (!on) continue;
        b(dots + 2) |= 0x60;
        b(dots + 4) |= 0x60;
        b(dots + 0x0A) |= 6;
        b(dots + 0x1D) |= 4;
        for (u16 i = 0x0C; i < 0x1C; i += 2) {
            w(dots + i) = w(dots + i) | inside;
            inside = u16(inside >> 1 | inside << 15);
        }
    }
    own.pointer.coloured(data_ + at::MarkerPicture);
    this->marker();
    showPointer();
}

// ---- what lies under the pointer: a map of 80 x 50 fields of 8 x 8 dots. The list: lines, columns, left, top, number; 0 ends it
void Painter::setArea(u16 list) {
    for (; w(list); list += 6) {
        const u8 lines = b(list), columns = b(list + 1), left = b(list + 3), top = b(list + 2);
        u16 to = u16(0x49C8 + top * Screen::Line + left);
        u16 more = lines;
        do {
            for (int i = 0; i < columns; i++) b(u16(to + i)) = b(list + 4);
            to += Screen::Line;
        } while (--more);
    }
}

// ---- colours: 16 of blue, red, green, each 0 to 15, made darker by the brightness

void Painter::sendColours() {
    const u8 *part = console.allColours;
    const u8 bright = console.light();
    if (b(at::Digital)) {                      // for screens that show eight colours only: a part is on or off
        for (u8 i = 0; i < 16; i++, part += 3) {
            u8 mixed = u8(part[2] * 4 + part[1] * 2 + part[0]);
            if (mixed) mixed = u8((u8(mixed + 15) * bright >> 8) / 15);
            auto on = [&](int bit) { return u8(mixed >> bit & 1 ? 15 : 0); };
            s.colour(i, on(0), on(1), on(2));
        }
        return;
    }
    for (u8 i = 0; i < 16; i++, part += 3) {
        if (bright == 0xFF) s.colour(i, part[0] & 15, part[1] & 15, part[2] & 15);
        else {
            auto dark = [&](u8 v) { return u8(((v & 15) + 1) * bright >> 8); };
            s.colour(i, dark(part[0]), dark(part[1]), dark(part[2]));
        }
    }
}
void Painter::newColours(u16 list) {
    memmove(console.allColours, &named(list), 0x30);
    console.coloursChanged++;
}
}
