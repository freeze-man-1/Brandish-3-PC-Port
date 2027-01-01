// Frames, boxes, windows, and parts of the screen put aside and brought back.
#include "painter.h"
#include <utility>
#include <cstring>

namespace draw {

// ---- lines and boxes. A dot is found by its byte and a mask that wanders to the right

namespace {
struct Dot {
    u16 at;
    u8 mask;
    Dot(u16 x, u16 y) : at(u16(y * Screen::Line + x / 8)), mask(u8(0x80 >> (x & 7))) {}
    Dot(u16 place, u8 first) : at(place), mask(first) {}
    void right() {
        const bool over = mask & 1;
        mask = u8(mask >> 1 | mask << 7);
        at += over;
    }
};
void sort(u16 &a, u16 &b) { if (b < a) std::swap(a, b); }

void frameFrom(Screen &s, Dot d, u16 width, u16 height) {
    const u16 down = u16(height * Screen::Line);
    Dot top = d;
    for (u16 i = 0; i <= width; i++, top.right()) {
        s.write(Screen::Blue, top.at, top.mask);
        s.write(Screen::Blue, u16(top.at + down), top.mask);
    }
    // The right side: whole bytes first, then the rest of the dots.
    Dot right{u16(d.at + width / 8), d.mask};
    for (int i = width & 7; i > 0; i--) right.right();
    for (u16 i = 0; i <= height; i++) {
        s.write(Screen::Blue, u16(d.at + i * Screen::Line), d.mask);
        s.write(Screen::Blue, u16(right.at + i * Screen::Line), right.mask);
    }
}
}

void Painter::frame(Box box, u8 colour, u8 planes) {
    sort(box.left, box.right);
    sort(box.top, box.bottom);
    pen(colour, planes);
    frameFrom(s, Dot(box.left, box.top), u16(box.right - box.left), u16(box.bottom - box.top));
    penDone();
}
void Painter::frameSized(u16 place, u16 firstDot, u16 width, u16 height, u8 colour, u8 planes) {
    pen(colour, planes);
    frameFrom(s, Dot(place, low(firstDot)), width, height);
    penDone();
}

void Painter::block(Box box, u8 colour, u8 planes) {
    pen(colour, planes);
    if (console.pointerHidden) s.release();     // nothing to fear from a pointer that is not there
    sort(box.left, box.right);
    sort(box.top, box.bottom);
    const Dot first(box.left, box.top);
    const u16 dots = u16(box.right - box.left + 1);
    for (u16 line = 0; line != u16(box.bottom - box.top + 1); line++) {
        Dot d{u16(first.at + line * Screen::Line), first.mask};
        u16 left = dots;
        while (left) {                         // dots up to the end of a byte
            s.write(Screen::Blue, d.at, d.mask);
            left--;
            const bool full = d.mask & 1;
            d.right();
            if (full) break;
        }
        if (!left) continue;
        if (left / 8) s.fill(Screen::Blue, d.at, 0xFF, left / 8);
        d.at += left / 8;
        for (left &= 7; left; left--) {
            s.write(Screen::Blue, d.at, d.mask);
            d.mask = u8(d.mask >> 1 | d.mask << 7);
        }
    }
    penDone();
}

// Bresenham's line, always from left to right.
void Painter::line(Box l, u8 colour, u8 planes) {
    pen(colour, planes);
    if (l.right < l.left) { std::swap(l.left, l.right); std::swap(l.top, l.bottom); }
    const u16 across = u16(l.right - l.left);
    u16 down = u16(l.bottom - l.top);
    const bool up = down & 0x8000;
    if (up) down = u16(-down);
    const u16 step = up ? u16(-Screen::Line) : u16(Screen::Line);
    Dot d(l.left, l.top);
    const bool flat = across >= down;
    const u16 most = flat ? across : down, least = flat ? down : across;
    u16 rest = most >> 1;
    for (u16 i = u16(most + 1); i; i--) {
        s.write(Screen::Blue, d.at, d.mask);
        if (flat) d.right(); else d.at += step;
        const bool turn = rest < least;
        rest -= least;
        if (!turn) continue;
        rest += most;
        if (flat) d.at += step; else d.right();
    }
    penDone();
}

void Painter::blockOfWords(u16 place, u16 words, u16 lines, u8 colour, u8 planes) {
    hidePointer();
    pen(colour, planes);
    for (u16 i = 0; i < lines; i++) s.fill(Screen::Blue, u16(place + i * Screen::Line), 0xFF, words * 2);
    penDone();
    showPointer();
}

// ---- windows

void Painter::window(Box box) {
    block(box, 0);
    for (const u8 colour : {u8(1), u8(5)}) {
        box = {u16(box.left - 1), u16(box.top - 1), u16(box.right + 1), u16(box.bottom + 1)};
        frame(box, colour);
    }
}

void Painter::titledWindow(Box box, u16 title) {
    block(box, 0);
    box = {u16(box.left + 1), u16(box.top + 2), u16(box.right - 2), u16(box.bottom - 1)};
    frame(box, 5);
    box = {u16(box.left + 1), u16(box.top - 1), u16(box.right + 1), u16(box.bottom - 1)};
    frame(box, 7);
    box = {u16(box.left + 2), u16(box.top + 3), u16(box.right - 3), u16(box.top + 3 + 0x11)};
    block(box, 1);
    box.bottom--;
    frame(box, 5);
    box = {u16(box.left + 1), box.bottom, u16(box.right - 1), box.bottom};
    line(box, 0);
    // the title in the middle of its bar
    const u16 middle = u16((box.left >> 3) + u16((box.top - 0x0C) * Screen::Line) + (u16(box.right - box.left) >> 4));
    u16 length = 0;
    while (length < 0x50 && b(u16(title + length))) length++;
    if (length == 0x50) length--;              // no end found: the search stands one further
    printSmall(title, u16(middle - (length >> 1)));
}

// ---- parts of the screen: place, lines, words, then the four planes of each line

void Painter::keep(u16 place, u16 words, u16 lines) {
    u8 *to = segment(w(at::BufferSegment));
    const u16 head[] = {place, lines, words};
    for (const u16 v : head) { *to++ = low(v); *to++ = high(v); }
    for (; lines; lines--, place += Screen::Line)
        for (const auto plane : Screen::Planes) {
            s.get(plane, place, to, words * 2);
            to += words * 2;
        }
}
void Painter::putPicture(u16 number, u16 from, u16 place, u16 words, u16 lines) {
    for (; lines; lines--, place += Screen::Line)
        for (const auto plane : Screen::Planes) {
            s.put(plane, place, segment(number) + from, words * 2);
            from += u16(words * 2);
        }
}
void Painter::bringBack() {
    const u16 buffer = w(at::BufferSegment);
    const u8 *const head = segment(buffer);
    putPicture(buffer, 6, word(head[0], head[1]), word(head[4], head[5]), word(head[2], head[3]));
}
void Painter::putPlanes(u16 number, u16 from, u16 place) {
    const u8 *p = segment(number) + from;
    const u16 words = word(p[0], p[1]), lines = word(p[2], p[3]);
    p += 4;
    for (const auto plane : Screen::Planes)
        for (u16 i = 0; i < lines; i++, p += words * 2) s.put(plane, u16(place + i * Screen::Line), p, words * 2);
}

// The buttons beside the message window move by one line: 2 x 3 of them, up and down.
void Painter::slideButton(u8 button) {
    constexpr u16 Buttons = 0x7D2E;            // from, blank line, to, width in words
    const u16 entry = u16(Buttons + button * 8), words = w(entry + 6);
    hidePointer();
    keep(w(entry), words, 11);
    onBothPages([&] { blockOfWords(w(entry + 2), words, 1, 0, 0x0F); });
    const u16 buffer = w(at::BufferSegment);
    for (int page = 0; page < 2; page++) {
        putPicture(buffer, 6, w(entry + 4), words, 11);
        flipDrawn();
    }
    showPointer();
}

// ---- message window: two lines of 40 characters

void Painter::clearMessagePage() {
    hidePointer();
    pen(0);
    for (int i = 0; i < 32; i++) s.fill(Screen::Blue, u16(0x7094 + i * Screen::Line), 0xFF, 40);
    penDone();
    course.messageLine = course.messageColumn = 0;
    course.messageScroll = 0;
    console.messageStays = 0;
    showPointer();
}
void Painter::clearMessage() { onBothPages([&] { clearMessagePage(); }); }

void Painter::scrollMessage() {
    onBothPages([&] {
        u8 line[40];
        for (int i = 0; i < 16; i++)
            for (const auto plane : Screen::Planes) {
                s.get(plane, u16(0x7594 + i * Screen::Line), line, sizeof line);
                s.put(plane, u16(0x7094 + i * Screen::Line), line, sizeof line);
            }
        pen(0);
        for (int i = 0; i < 16; i++) s.fill(Screen::Blue, u16(0x7594 + i * Screen::Line), 0xFF, 40);
        penDone();
    });
}
}
