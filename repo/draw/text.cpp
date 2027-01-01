// Printing. Texts are Shift-JIS with codes: 18h-1Fh colour 0-7, '@' + letter an argument out of the words behind the text:
//   @o base of the following addresses, @s text, @S text through a pointer, @d byte, @u word, @U word through a pointer,
//   @l 24 bit number, @z byte with two zeros before it, @f @g byte and word with a dash for nothing; a digit before the letter: so many places.
#include "painter.h"
#include <cstring>

namespace draw {
constexpr u16 LongestText = 0xC80;

// ---- characters

void Painter::wideGlyph(u16 jis) {
    const u8 *const left = s.character(jis), *const right = left + Screen::WideHalf;
    for (int i = 0; i < 16; i++) {
        const u16 dots = word(right[i], left[i]), twice = u16(dots << 1);
        // Kana and kanji get bolder, but a gap of one dot stays open.
        const u16 bold = jis < 0x3021 ? twice : u16(twice & (u16(~((twice << 1) & dots)) >> 1 | 0x8000));
        own.glyph[i][0] = high(dots | bold);
        own.glyph[i][1] = low(dots | bold);
    }
}

void Painter::narrowGlyph(u16 jis) {
    const bool half = jis >= 0x2921 && jis <= 0x2B7E;
    const u8 *const left = s.character(jis), *const right = left + Screen::WideHalf;
    for (int i = 0; i < 16; i++) {
        u8 line = left[i];
        if (!half) {
            const u16 dots = word(right[i], left[i]);
            line = 0;
            for (int d = 0; d < 8; d++) line |= u8(((dots >> (2 * d)) & 3 ? 1 : 0) << d);        // two dots side by side become one
        }
        own.glyph[i][0] = own.glyph[i][1] = line;
    }
}

void Painter::printWide(u16 place) {
    onBothPages([&] {
        pen(course.textColour);
        for (int i = 0; i < 16; i++) s.put(Screen::Blue, u16(place + i * Screen::Line), own.glyph[i], 2);
        penDone();
    });
}
void Painter::printHalf(u16 place) {
    onBothPages([&] {
        pen(course.textColour);
        for (int i = 0; i < 16; i++) s.write(Screen::Blue, u16(place + i * Screen::Line), own.glyph[i][0]);
        penDone();
    });
}

u16 Painter::jisOf(u16 shiftJis) {
    u8 row = u8(high(shiftJis) - 0x71), cell = low(shiftJis);
    if (row >= 0x2F) row -= 0x40;
    row = u8(row * 2 + 1);
    if (cell >= 0x80) cell--;
    cell -= 0x1F;
    if (cell >= 0x7F) { cell -= 0x5E; row++; }
    return word(cell, row);
}

// ---- small characters: two pictures of 10 lines each, the figure and its shade

u8 Painter::smallIndex(u8 c) {
    if (c >= '0' && c <= '9') return u8(c - '0');
    if (c >= 'A' && c <= 'Z') return u8(c - 'A' + 10);
    if (c >= 'a' && c <= 'z') return u8(c - 'a' + 10);
    if (c >= '!' && c < '0') return u8(c + 4);
    return 0x24;
}
void Painter::smallCharacter(u8 c, u16 place) {
    const u16 dots = u16(at::SmallFont + smallIndex(c) * 20);
    onBothPages([&] {
        pen(high(course.smallInk), low(course.smallInk));
        for (int i = 0; i < 10; i++) s.write(Screen::Blue, u16(place + i * Screen::Line), b(u16(dots + i)));
        pen(high(course.smallShade), low(course.smallShade));
        for (int i = 0; i < 10; i++) s.write(Screen::Blue, u16(place + i * Screen::Line), b(u16(dots + 10 + i)));
        penDone();
    });
}

// ---- numbers: up to 24 bits as 8 characters at DS:82B2, blanks in front

void Painter::decimals(u32 value) {
    u32 bcd = 0;
    for (int i = 0; i < 8; i++, value /= 10) bcd |= value % 10 << (4 * i);
    for (int i = 0; i < 4; i++) data_[at::Bcd + i] = u8(bcd >> (24 - 8 * i));
    char blank = ' ', last = ' ';
    for (int i = 0; i < 8; i++) {
        const u8 digit = bcd >> (28 - 4 * i) & 15;
        if (digit) blank = '0';
        data_[at::Digits + i] = u8(last = char(digit + blank));
    }
    // Nothing at all is a nought or a dash, unless the byte behind the terminator is set (nobody does that).
    if (!data_[at::DigitsEnd + 1] && last == ' ') data_[at::DigitsEnd - 1] = course.dashes ? '-' : '0';
}

// ---- texts

void Painter::copyFromCode(u16 text) {
    for (u16 to = 0xF300;; text++, to++) if (!(b(to) = code(text))) return;
}

namespace {
// Interrupts are allowed afterwards as they were before.
struct Undisturbed {
    Screen &s;
    const bool held = s.held();
    explicit Undisturbed(Screen &screen) : s(screen) {}
    ~Undisturbed() { if (held) s.hold(); else s.release(); }
};

// One text on its way: reads the characters and the arguments behind it.
struct Reader {
    Painter &p;
    u16 text, arguments, base = 0;
    bool over = false;

    u8 next() {
        const u8 c = p.named(text++);
        if (!c) over = true;
        return c;
    }
    u16 argument() { const u16 v = p.namedWord(arguments); arguments += 2; return v; }
    u16 address() { return u16(base + argument()); }
    u32 longAt(u16 a) { return p.namedWord(a) | u32(p.named(u16(a + 2))) << 16; }
};
int places(u16 v) { return v < 10 ? 1 : v < 100 ? 2 : v < 1000 ? 3 : v < 10000 ? 4 : 5; }
bool isWide(u8 c) { return (c >= 0x80 && c < 0xA0) || c >= 0xE0; }
bool halfWidth(u16 jis) { return jis >= 0x2921 && jis <= 0x2B7E; }
u16 halfWidthOf(u8 c) { return u16(0x2900 + c + (c >= 0x7F ? 0x80 : 0)); }

// Where the arguments begin; false if there is no end to the text.
bool findEnd(Painter &p, u16 text, u16 &behind) {
    behind = text;
    for (int i = 0; i < LongestText; i++) if (!p.named(behind++)) return true;
    return false;
}
}

Painter::Printed Painter::print(u16 text, u16 place) {
    Reader r{*this, text, 0};
    if (!findEnd(*this, text, r.arguments)) return {u16(course.textEnd = place), r.arguments};
    const Undisturbed keep(s);
    hidePointer();
    if (translation && translation->print(false, text, place, r.arguments)) {
        showPointer();
        course.textEnd = place;
        return {place, r.arguments};
    }
    auto number = [&](u16 value, u8 width) {
        if (width && width < 3) decimals(low(value));
        else decimals(value);
        place = print(u16(at::DigitsEnd - (width ? width : places(value))), place).end;
    };
    auto dashed = [&](u16 value, u8 width) { course.dashes = 1; number(value, width); course.dashes = 0; };

    while (!r.over) {
        u8 c = r.next();
        if (r.over) break;
        if (c < 0x20) {
            if (c < 0x18) break;
            course.textColour = u8(c - 0x18);
            continue;
        }
        if (c == '@') {
            u8 width = 5;
            bool done = true;
            for (;;) {
                c = r.next();
                if (r.over || c < '0' || c > '8') break;
                width = u8(c - '0');
            }
            if (r.over) break;
            switch (c) {
            case 'u': number(namedWord(r.address()), width); break;
            case 'd': number(named(r.address()), width); break;
            case 'f': dashed(named(r.address()), width); break;
            case 'g': dashed(namedWord(r.address()), width); break;
            case 'U': number(namedWord(namedWord(r.address())), width); break;
            case 's': place = print(r.address(), place).end; break;
            case 'S': place = print(namedWord(r.address()), place).end; break;
            case 'o': r.base = namedWord(r.argument()); break;
            case 'l': decimals(r.longAt(r.address())); place = print(u16(at::DigitsEnd - width), place).end; break;
            case 'z': {
                decimals(named(r.address()));
                const u16 digits = u16(at::DigitsEnd - width);
                for (int i = 0; i < 3; i++) if (b(u16(digits + i)) == ' ') b(u16(digits + i)) = '0';
                place = print(digits, place).end;
                break;
            }
            default: done = false;             // no code: an ordinary character
            }
            if (done) continue;
        }
        u16 jis;
        if (isWide(c)) {
            const u8 second = r.next();
            if (r.over) break;
            jis = jisOf(word(second, c));
            if (!halfWidth(jis)) {
                wideGlyph(jis);
                printWide(place);
                place += 2;
                continue;
            }
        } else jis = halfWidthOf(c);
        wideGlyph(jis);
        printHalf(place);
        place++;
    }
    showPointer();
    course.textEnd = place;
    return {place, r.arguments};
}

Painter::Printed Painter::printSmall(u16 text, u16 place) {
    Reader r{*this, text, 0};
    if (!findEnd(*this, text, r.arguments)) return {u16(course.textEnd = place), r.arguments};
    const Undisturbed keep(s);
    hidePointer();
    auto number = [&](u16 value, u8 width) {
        if (width < 3) decimals(low(value));
        else decimals(value);
        place = printSmall(u16(at::DigitsEnd - width), place).end;
    };
    while (!r.over) {
        u8 c = r.next();
        if (r.over) break;
        if (c < 0x20) {
            if (c < 0x18) break;
            course.smallInk = word(low(course.smallInk), u8(c - 0x18));
            continue;
        }
        if (c == '@') {
            u8 width = 5;
            bool done = true;
            for (;;) {
                c = r.next();
                if (r.over || c < '1' || c > '8') break;
                width = u8(c - '0');
            }
            if (r.over) break;
            switch (c) {
            case 'u': number(namedWord(r.address()), width); break;
            case 'd': number(named(r.address()), width); break;
            case 'U': number(namedWord(namedWord(r.address())), width); break;
            case 's': place = printSmall(r.address(), place).end; break;
            case 'S': place = printSmall(namedWord(r.address()), place).end; break;
            case 'o': r.base = namedWord(r.argument()); break;
            case 'l': decimals(r.longAt(r.address())); place = printSmall(u16(at::DigitsEnd - width), place).end; break;
            default: done = false;
            }
            if (done) continue;
        }
        smallCharacter(c, place);
        place++;
    }
    showPointer();
    course.textEnd = place;
    return {place, r.arguments};
}

Painter::Printed Painter::printNarrow(u16 text, u16 place) {
    Reader r{*this, text, 0};
    if (!findEnd(*this, text, r.arguments)) return {u16(course.textEnd = place), r.arguments};
    const Undisturbed keep(s);
    hidePointer();
    if (translation && translation->print(true, text, place, r.arguments)) {
        showPointer();
        course.textEnd = place;
        return {place, r.arguments};
    }
    while (!r.over) {
        u8 c = r.next();
        if (r.over) break;
        if (c < 0x20) {
            if (c < 0x18) break;
            course.textColour = u8(c - 0x18);
            continue;
        }
        if (c == '@') {
            u8 width = 5;
            bool done = true;
            for (;;) {
                c = r.next();
                if (r.over || c < '0' || c > '8') break;
                width = u8(c - '0');
            }
            if (r.over) break;
            if (c == 'u') {
                const u16 value = namedWord(r.address());
                if (width && width < 3) decimals(low(value));
                else decimals(value);
                const int shown = width ? width : value < 10 ? 2 : value < 100 ? 3 : value < 1000 ? 4 : 5;
                place = printNarrow(u16(at::DigitsEnd - shown), place).end;
            } else if (c == 'l') {
                decimals(r.longAt(r.address()));
                place = printNarrow(u16(at::DigitsEnd - width), place).end;
            } else done = false;
            if (done) continue;
        }
        u16 jis;
        if (isWide(c)) {
            const u8 second = r.next();
            if (r.over) break;
            jis = jisOf(word(second, c));
        } else jis = halfWidthOf(c);
        narrowGlyph(jis);
        printHalf(place);
        place++;
    }
    showPointer();
    course.textEnd = place;
    return {place, r.arguments};
}
}
