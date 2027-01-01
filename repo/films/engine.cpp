#include "engine.h"
#include <cstdlib>

namespace films {

Engine::Poll Engine::poll() {
    machine.idle();
    const u16 x = d.pointerX, y = d.pointerY;
    const u8 place = d.regions[(y >> 3) * Line + (x >> 3)], now = d.buttons;
    const u8 buttons = u8(d.buttonsBefore << 2 | now);
    d.buttonsBefore = now;
    d.polled = u16(place | buttons << 8);
    d.polledX = x;
    d.polledY = y;
    return {place, buttons};
}

// ---- pages and colours

void Engine::otherPage() { d.drawnPage ^= 1; screen.drawPage(d.drawnPage); }
void Engine::showOtherPage() { d.shownPage ^= 1; screen.showPage(d.shownPage); }

void Engine::setPalette(u16 colours) {
    memmove(d.palette, d.at(colours), PaletteSize);
    d.coloursChanged++;
}

void Engine::sendColours() {
    const u8 brightness = d.brightness & d.brightness2;
    const u8 *c = d.palette;
    for (u8 n = 0; n < 16; n++, c += 3) {
        if (d.eightColours) {                      // a screen that knows only on and off: blue counts once, red twice, green four times
            const u8 sum = u8(c[0] + c[1] * 2 + c[2] * 4);
            const u8 bits = sum ? u8(u8(u8(sum + 15) * brightness >> 8) / 15) : 0;
            auto part = [&](int bit) { return u8(bits >> bit & 1 ? 15 : 0); };
            screen.colour(n, part(0), part(1), part(2));
        } else if (brightness == 0xFF) {
            screen.colour(n, c[0] & 15, c[1] & 15, c[2] & 15);
        } else {
            auto part = [&](u8 v) { return u8(((v & 15) + 1) * brightness >> 8); };
            screen.colour(n, part(c[0]), part(c[1]), part(c[2]));
        }
    }
}

void Engine::fadeOutNow() {
    for (;;) {
        d.shortTimer = 1;
        if (d.brightness < d.fadeStep) break;
        d.brightness -= d.fadeStep;
        frameEnds();
    }
    d.brightness = 0;
}
void Engine::fadeInNow() {
    for (;;) {
        d.shortTimer = 1;
        if (d.brightness + d.fadeStep > 0xFF) break;
        d.brightness += d.fadeStep;
        frameEnds();
    }
    d.brightness = 0xFF;
    d.coloursChanged++;
}

// From the colours of now to others: the difference is kept, and less and less of it is added.
void Engine::beginBlend(u16 colours) {
    d.blendTo = colours;
    for (int i = 0; i < PaletteSize; i++) d.paletteDifference[i] = u8(d.palette[i] - d.at(colours)[i]);
    d.blend = 0xFF;
}
void Engine::blendColours() {
    const u8 *const to = d.at(d.blendTo);
    for (int i = 0; i < PaletteSize; i++) {
        const int difference = std::int8_t(d.paletteDifference[i]);
        const u8 part = u8(u8(std::abs(difference) + 1) * d.blend >> 8);
        d.palette[i] = u8(to[i] + (difference < 0 ? -part : part));
    }
}

void Engine::addEffect(u8 importance, u8 number) {
    if (d.effectsOff == 1 || importance < d.effect.low) return;
    d.effect = u16(importance | number << 8);
}

u16 Engine::random() {
    Word &seed = d.word(places.random);
    const u16 old = seed;
    const u16 mixed = u16(u16(old << 2 | old >> 14) ^ old);
    seed = u16(old * 2 + (mixed & 1));
    return seed;
}

// ---- drawing

void Engine::putRows(Screen::Plane p, u16 at, const u8 *from, int words, int rows, int fromLine) {
    for (; rows--; at += Line, from += fromLine) screen.put(p, at, from, words * 2);
}
void Engine::getRows(Screen::Plane p, u16 at, u8 *to, int words, int rows) {
    for (; rows--; at += Line, to += words * 2) screen.get(p, at, to, words * 2);
}

void Engine::copyPage(u16 buffer) {
    u8 *const block = segment(buffer);
    for (auto p : Screen::Planes) {
        otherPage();
        screen.get(p, 0, block, 0x7D00);
        otherPage();
        screen.put(p, 0, block, 0x7D00);
    }
}

// ---- text

u16 Engine::jisOf(u8 first, u8 second) {
    u8 row = u8(first - 0x71), column = second;
    if (row >= 0x2F) row -= 0x40;
    row = u8(row * 2 + 1);
    if (column >= 0x80) column--;
    column -= 0x1F;
    if (column >= 0x7F) { column -= 0x5E; row++; }
    return u16(row << 8 | column);
}

// Kanji and kana are made bolder where that does not close a gap, the narrow letters everywhere.
void Engine::fetchCharacter(u16 jis) {
    u8 *to = d.at(places.dots);
    const u8 *const left = screen.character(jis), *const right = left + Screen::WideHalf;
    for (u8 line = 0; line < 16; line++) {
        const u16 dots = u16(left[line] << 8 | right[line]), shifted = u16(dots << 1);
        const u16 open = u16(u16(~(u16(shifted << 1) & dots)) >> 1 | 0x8000);       // no dot two places further
        const u16 bold = u16(dots | (jis >= 0x3021 ? shifted & open : shifted));
        *to++ = u8(bold >> 8);
        *to++ = u8(bold);
    }
}

void Engine::drawWide(u16 at) {
    onBothPages([&] {
        screen.pen(d.byte(places.colour));
        for (int line = 0; line < 16; line++) screen.put(Screen::Blue, u16(at + line * Line), d.at(u16(places.dots + line * 2)), 2);
        screen.penMode(Screen::PenOff);
    });
}
void Engine::drawNarrow(u16 at) {
    onBothPages([&] {
        screen.pen(d.byte(places.colour));
        for (int line = 0; line < 16; line++) screen.write(Screen::Blue, u16(at + line * Line), d.byte(u16(places.dots + line * 2)));
        screen.penMode(Screen::PenOff);
    });
}

void Engine::toDecimal(u32 number, u8 *packed, int bytes) {
    for (int i = bytes; i--; number /= 100) packed[i] = u8(number % 10 | number / 10 % 10 << 4);
}
// Blanks in place of zeros at the front.
void Engine::spellDigits(const u8 *packed, int bytes, u8 *to) {
    u8 nothing = ' ';
    for (int i = 0; i < bytes * 2; i++) {
        const u8 digit = i & 1 ? packed[i / 2] & 15 : packed[i / 2] >> 4;
        if (digit) nothing = '0';
        *to++ = u8(nothing + digit);
    }
}
void Engine::lastDigit(u8 *end) {
    if (!d.byte(places.wholeNumber) && end[-1] == ' ') end[-1] = d.byte(places.dash) ? '-' : '0';
}
void Engine::toDigits(u32 number) {
    toDecimal(number, d.at(places.decimal), 4);
    spellDigits(d.at(places.decimal), 4, d.at(places.digits));
    lastDigit(d.at(places.digits) + 8);
}
void Engine::printNumber(u16 at, u32 number, int width) {
    if (!width) for (u32 limit = 10; width++, width < 5 && number >= limit; limit *= 10) {}
    else if (width < 3) number &= 0xFF;
    toDigits(number);
    print(u16(places.digits + 8 - width), at);
}
void Engine::printPadded(u16 at, u8 number, int width) {
    toDigits(number);
    const u16 text = u16(places.digits + 8 - width);
    for (int i = 0; i < 3; i++) if (d.byte(u16(text + i)) == ' ') d.byte(u16(text + i)) = '0';
    print(text, at);
}

// A string ends with 0; behind it are the addresses of the values for its formats: '@', the width, one letter.
u16 Engine::print(u16 text, u16 at) {
    u16 argument = text;
    int left = 0xC80;
    while (left-- && d.byte(argument++)) {}
    if (left < 0) { d.word(places.end) = at; return argument; }
    hidePointer();
    if (machine.printed(places.routine, text, at, argument)) { showPointer(); d.word(places.end) = at; return argument; }
    u16 from = text, offset = 0;
    bool ended = false;
    auto next = [&] { const u8 c = d.byte(from); from++; if (!c) ended = true; return c; };
    auto place = [&] { const u16 a = u16(offset + d.word(argument)); argument += 2; return a; };
    auto number = [&](u32 value, int width) { printNumber(at, value, width); at = d.word(places.end); };
    for (;;) {
        u8 c = next();
        if (ended) break;
        if (c < 0x20) {                            // colours; everything else is the end
            if (c < 0x18) break;
            d.byte(places.colour) = u8(c - 0x18);
            continue;
        }
        if (c == '@') {
            int width = 5;
            for (;;) {
                c = next();
                if (ended || c < '0' || c > places.widest) break;
                width = c - '0';
            }
            if (ended) break;
            u8 &dash = d.byte(places.dash);
            switch (c) {
            case 'u': number(d.word(place()), width); continue;
            case 'd': number(d.byte(place()), width); continue;
            case 'f': dash = 1; number(d.byte(place()), width); dash = 0; continue;
            case 'g': dash = 1; number(d.word(place()), width); dash = 0; continue;
            case 'U': number(d.word(d.word(place())), width); continue;
            case 's': print(place(), at); at = d.word(places.end); continue;
            case 'S': print(d.word(place()), at); at = d.word(places.end); continue;
            case 'z': printPadded(at, d.byte(place()), width); at = d.word(places.end); continue;
            case 'o': offset = d.word(d.word(argument)); argument += 2; continue;
            }
            if (c == 'l' && places.longNumbers) {
                const u16 a = place();
                toDigits(d.word(a) | d.byte(u16(a + 2)) << 16);
                print(u16(places.digits + 8 - width), at);
                at = d.word(places.end);
                continue;
            }
        }
        if (isWide(c)) {
            const u8 second = next();
            if (ended) break;
            const u16 jis = jisOf(c, second);
            fetchCharacter(jis);
            if (narrowInWide(jis)) drawNarrow(at++);
            else { drawWide(at); at += 2; }
        } else {
            fetchCharacter(narrowCode(c));
            drawNarrow(at++);
        }
    }
    showPointer();
    d.word(places.end) = at;
    return argument;
}

// ---- each frame

void Engine::countDown() {
    --d.frame;
    d.console.count();
}
// A key counts for one frame longer than it is held, or a short press would be lost.
void Engine::readKeys() {
    for (int i = 0; i < 16; i += 2) {
        const u16 now = d.word(u16(0x313E + i));
        d.word(u16(0x5968 + i)) = u16(now | d.word(u16(0x314E + i)));
        d.word(u16(0x314E + i)) = now;
    }
}

void Engine::markRegions(u16 list) {
    for (;; list += 6) {
        const u8 lines = d.byte(list), width = d.byte(u16(list + 1));
        if (!d.word(list)) return;
        const u8 top = d.byte(u16(list + 2)), left = d.byte(u16(list + 3)), value = d.byte(u16(list + 4));
        for (int line = 0; line < lines; line++) memset(d.regions + (top + line) * Line + left, value, width);
    }
}

void Engine::restoreInterrupt() {
    u8 *const vectors = machine.memory();
    memcpy(vectors + 0x28, d.at(0x3069), 4);
}
}
