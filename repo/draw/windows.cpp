// Windows with running text: the message lines below the view, people talking, questions, lists to choose from.
#include <algorithm>
#include "layers.h"
#include "painter.h"
#include <cstring>

namespace draw {
namespace {
constexpr u8 MessageColumns = 38, TalkColumns = 32;
bool isWide(u8 c) { return (c >= 0x80 && c < 0xA0) || c >= 0xE0; }
bool isHalf(u16 jis) { return jis >= 0x2921 && jis <= 0x2B7E; }
u16 halfWidthOf(u8 c) { return u16(0x2900 + c + (c >= 0x7F ? 0x80 : 0)); }
}

Painter::Pointer Painter::readPointer() {
    const u16 x = console.pointerX, y = console.pointerY;
    const u8 area = B3_COVERED(x, y) ? u8(0) : b(u16(at::Areas + (y >> 3) * 80 + (x >> 3))), before = console.buttonsBefore, now = console.buttons;
    console.buttonsBefore = now;
    const u8 buttons = u8((before << 2 | before >> 6) | now);
    console.readArea = word(area, buttons);
    console.readX = x;
    console.readY = y;
    return {x, y, area, buttons};
}

void Painter::sound(u16 what) {                // the high byte is the sound, the low one its weight
    if (b(at::SoundOff) != 1 && low(what) >= b(at::SoundWanted)) w(at::SoundWanted) = what;
}

bool Painter::flag(u16 number, u8 &mask, u16 &place) {
    mask = u8(1 << (number & 7));
    place = u16(at::StoryNotes + (number >> 3));
    return named(place) & mask;
}

// ---- the message lines. Codes below 20h: 0, 1 end, 2 new line, 4 the colour before, 6 go on at another place, 7 a text inside,
// 13h 14h skip the next jump if a flag of the story is set or not, 15h clear and 16h set a flag, 17h call a routine, 18h-1Fh colour

void Painter::message(u16 text) {
    hidePointer();
    const u8 over = course.messageOver;
    course.messageOver = 1;
    if (over == 0xFF) clearMessage();          // the last message is finished
    auto place = [&] { return u16(0x7095 + course.messageLine * 0x500 + course.messageColumn); };
    auto ready = [&] {                         // the lines move up only when there is something to print
        const u8 scroll = course.messageScroll;
        course.messageScroll = 0;
        if (!scroll) return;
        scrollMessage();
        course.messageLine = 1;
    };
    for (;;) {
        u8 c;
        if (!translation || !translation->letter(Translation::Message, text, c, 0)) c = b(text++);
        if (c >= 0x20) {
            ready();
            const u16 at = place(), jis = isWide(c) ? jisOf(word(b(text++), c)) : halfWidthOf(c);
            wideGlyph(jis);
            if (isWide(c) && !isHalf(jis)) {
                printWide(at);
                course.messageColumn += 2;
            } else {
                if (!translation || !translation->drawn(Translation::Message, at, c)) printHalf(at);
                course.messageColumn++;
            }
            if (translation && translation->breaksLines(Translation::Message)) continue;
            if (course.messageColumn >= MessageColumns) messageLine();
            continue;
        }
        if (c >= 0x18) {
            course.lastColour = course.textColour;
            course.textColour = u8(c - 0x18);
            continue;
        }
        u8 mask;
        u16 flags;
        switch (c) {
        case 0x02: case 0x0D: messageLine(); break;
        case 0x03: break;
        case 0x04: course.textColour = course.lastColour; break;
        case 0x05: text += 2; break;
        case 0x06: text = w(text); break;
        case 0x07: {
            const u16 inner = w(text);
            text += 2;
            ready();
            const u16 at = place();
            course.messageColumn += u8(print(inner, at).end - at);
            break;
        }
        case 0x13: case 0x14: {
            const bool set = flag(w(text), mask, flags);
            text += 2;
            if (set == (c == 0x13)) text += 3;
            break;
        }
        case 0x15: flag(w(text), mask, flags); named(flags) &= u8(~mask); text += 2; break;
        case 0x16: flag(w(text), mask, flags); named(flags) |= mask; text += 2; break;
        case 0x17: {
            Registers r = forCall(c);
            r.si = text;
            host->call(w(text), r);
            text += 2;
            break;
        }
        case 0x00:
            if (course.messageColumn) messageLine();
            console.messageStays = 0x46;
            console.messageFrames = 350;
            course.messageOver = 0xFF;
            [[fallthrough]];
        default: return showPointer();
        }
    }
}
void Painter::messageFromCode(u16 text) {
    copyFromCode(text);
    message(0xF300);
}
void Painter::messageLine() {
    course.messageColumn = 0;
    if (++course.messageLine < 2) return;
    if (course.messageScroll) scrollMessage();
    else course.messageScroll = 0xFF;
}

// ---- people talking: four lines of 32 characters, letter by letter. The text lies in the code segment

u8 Painter::waitForPlayer() {                  // with a mark that turns
    constexpr u16 Mark = 0x9F2, Pressed = 0x9F5;
    const u16 place = u16(course.talkAt + 0x1B8F);
    u16 mark = Mark;
    for (;;) {
        host->wait(Wait::NextPage);
        const Pointer p = readPointer();
        if (!p.still() && p.pressed()) break;
        if (console.counter) continue;
        console.counter = 3;
        mark ^= 1;
        tile(mark, place);
    }
    tile(Pressed, place);
    Pointer p;
    do {
        host->wait(Wait::PageReleased);
        p = readPointer();
    } while (p.pressed());
    return p.buttons;
}

void Painter::clearTalk() {
    if (course.talkAt == 0x1698) onBothPages([&] { block({0xB0, 0x40, 0x1CF, 0xAF}, 0); });
    else onBothPages([&] { block({0xB0, 0xD8, 0x1CF, 0x13F}, 0); });
    course.talkLinesFree = 0;
    course.talkLine = course.talkColumn = 0;
    course.talkFull = 0;
}
void Painter::talkLine() {
    course.talkColumn = 0;
    if (++course.talkLine < 4) return;
    if (course.talkFull) scrollTalk();
    else course.talkFull = 0xFF;
}
void Painter::scrollTalk() {                   // one line up in two steps; the player says when four have been read
    if (!course.talkLinesFree) {
        while (waitForPlayer() & 0x0C) {}
        course.talkLinesFree = 4;
    }
    course.talkLinesFree--;
    constexpr int Lines = 76, Step = 12, Bytes = 36;
    const u16 place = u16(course.talkAt - 2);
    for (int half = 0; half < 2; half++) {
        u8 line[Bytes];
        for (int i = 0; i < Lines; i++)
            for (const auto plane : Screen::Planes) {
                s.get(plane, u16(place + (i + Step) * Screen::Line), line, Bytes);
                s.put(plane, u16(place + i * Screen::Line), line, Bytes);
            }
        pen(0);
        for (int i = Lines; i < Lines + Step; i++) s.fill(Screen::Blue, u16(place + i * Screen::Line), 0xFF, Bytes);
        penDone();
    }
}

// Characters that do not begin a line: they hang over its end.
static bool hangs(u16 shiftJis) {
    switch (shiftJis) {
    case 0x8141: case 0x8142: case 0x8143: case 0x8144: case 0x8168: case 0x8149: case 0x8148: case 0x816A: case 0x82C1: case 0x8362: return true;
    }
    return false;
}

void Painter::talk(u16 text) {
    console.letterPause = 0;
    hidePointer();
    host->until(Wait::Released, [&] { return !(readPointer().still()); });
    auto ready = [&] {
        const u8 full = course.talkFull;
        course.talkFull = 0;
        if (!full) return;
        scrollTalk();
        course.talkLine = 3;
    };
    auto place = [&] { return u16(course.talkAt + course.talkLine * 0x780 + course.talkColumn); };
    auto speaker = [&](u16 name) {             // name and the opening bracket
        const u8 colour = course.textColour;
        course.textColour = 3;
        print(name, u16(course.talkAt - 2));
        course.textColour = colour;
    };
    constexpr u16 Name = 0x841F, NameWithCode = 0x841D, Bracket = 0x7281;
    for (;;) {
        u8 c;
        if (!translation || !translation->letter(Translation::Talk, text, c, 0)) c = code(text++);
        if (c >= 0x20) {
            ready();
            const u16 at = place();
            // the next letter comes after a while, or at once while a button is held
            while (!readPointer().pressed() && console.letterPause) host->wait(Wait::Letter);
            static constexpr u8 Pauses[] = {4, 2, 1, 6};
            console.letterPause = Pauses[high(self.options) >> 2 & 3];

            const u16 jis = isWide(c) ? jisOf(word(code(text++), c)) : halfWidthOf(c);
            wideGlyph(jis);
            if (translation && translation->drawn(Translation::Talk, at, c)) { course.talkColumn++; continue; }
            pen(course.textColour);
            if (isWide(c) && !isHalf(jis)) {
                for (int i = 0; i < 16; i++) s.put(Screen::Blue, u16(at + i * Screen::Line), own.glyph[i], 2);
                course.talkColumn += 2;
            } else {
                for (int i = 0; i < 16; i++) s.write(Screen::Blue, u16(at + i * Screen::Line), own.glyph[i][0]);
                course.talkColumn++;
            }
            penDone();
            if (translation && translation->breaksLines(Translation::Talk)) continue;

            const u8 next = code(text);
            if (hangs(word(code(u16(text + 1)), next))) continue;
            if (next == 0x02 || next == 0x0D) {
                text++;
                if (course.talkColumn) talkLine();
            } else if (course.talkColumn >= TalkColumns) talkLine();
            continue;
        }
        if (c >= 0x18) {
            course.lastColour = course.textColour;
            course.textColour = u8(c - 0x18);
            continue;
        }
        const u16 operand = word(code(text), code(u16(text + 1)));
        u8 mask;
        u16 flags;
        switch (c) {
        case 0x02: case 0x0D: talkLine(); break;
        case 0x03: clearTalk(); break;
        case 0x04: course.textColour = course.lastColour; break;
        case 0x05: text += 2; break;
        case 0x06: text = operand; break;
        case 0x07: {
            text += 2;
            ready();
            const u16 at = place();
            copyFromCode(operand);
            course.talkColumn += u8(print(0xF300, at).end - at);
            break;
        }
        case 0x08:
            while (waitForPlayer() & 0x0C) {}
            course.talkLinesFree = 4;
            break;
        case 0x09: {                           // another text comes from the disk
            text += 2;
            loadTalk(u8(operand));
            break;
        }
        case 0x0A: {                           // the name of a creature, without the blanks around it
            clearTalk();
            talkLine();
            u16 from = creatureAt(u16(at::Creatures + code(text++) * at::CreatureSize)).unknown2C, left = 15;
            for (;;) {
                if (w(from) == 0x4081) { from += 2; left -= 2; }
                else if (b(from) == ' ') { from++; left--; }
                else break;
            }
            if (!left) break;
            for (u16 i = 0; i < left; i++) b(u16(Name + i)) = b(u16(from + i));
            u16 end = u16(Name + left - 3);
            for (;;) {
                if (w(end) == 0x4081) end -= 2;
                else if (b(u16(end + 1)) == ' ') end--;
                else break;
            }
            w(end + 2) = Bracket;
            b(end + 4) = 0;
            speaker(NameWithCode);
            break;
        }
        case 0x0B: {                           // a name out of the text itself
            clearTalk();
            talkLine();
            u16 to = Name;
            while (const u8 letter = code(text++)) {
                b(to++) = letter;
                if (isWide(letter)) b(to++) = code(text++);
            }
            w(to) = Bracket;
            b(to + 2) = 0;
            speaker(NameWithCode);
            break;
        }
        case 0x13: case 0x14: {
            const bool set = flag(operand, mask, flags);
            text += 2;
            if (set == (c == 0x13)) text += 3;
            break;
        }
        case 0x15: flag(operand, mask, flags); named(flags) &= u8(~mask); text += 2; break;
        case 0x16: flag(operand, mask, flags); named(flags) |= mask; text += 2; break;
        case 0x17: {
            Registers r = forCall(c);
            r.si = text;
            r.ds = codeSegment_;
            host->call(operand, r);
            text += 2;
            break;
        }
        case 0x00:
            course.talkLinesFree = 0;
            course.talkLine = course.talkColumn = 0;
            course.talkFull = 0;
            [[fallthrough]];
        default: return showPointer();
        }
    }
}

// ---- a question with two answers, near the pointer. texts: the question; the answers are always the same two words

u8 Painter::questionInTheMiddle(u16 text, u16 x, u16 y) {
    const u16 keptX = console.readX, keptY = console.readY;
    console.readX = x;
    console.readY = y;
    const u8 answer = question(text);
    console.readX = keptX;
    console.readY = keptY;
    return answer;
}
u8 Painter::question(u16 text) {
    constexpr u16 First = 0x7689, Second = 0x768D, Parts = 0x8016;
    hidePointer();
    auto within = [](int v, int most) { return u16(v < 0 ? 0 : v > most ? most : v); };
    const u16 x = within((console.readX & 0xFFF8) - 80, 520), y = within(console.readY - 42, 342);
    const u16 place = u16(y * Screen::Line + x / 8);
    const u8 colour = course.textColour;
    const u16 ink = course.smallInk, shade = course.smallShade, onePage = console.onePageOnly;
    course.textColour = 0;
    course.smallInk = 0x000F;
    course.smallShade = 0x070F;
    console.onePageOnly = 0xFFFF;
    keep(place, 8, 58);
    [[maybe_unused]] int left = 640, top = 400, right = 0, bottom = 0;
    for (u16 part = Parts; w(part); part += 12) {
        const u16 look = w(part);
        const Box box{u16(x + w(part + 4)), u16(y + w(part + 6)), u16(x + w(part + 8)), u16(y + w(part + 10))};
        left = std::min<int>(left, box.left), top = std::min<int>(top, box.top), right = std::max<int>(right, box.right), bottom = std::max<int>(bottom, box.bottom);
        const u8 kind = b(part + 2);
        if (!kind) line(box, high(look), low(look));
        else if (kind == 1) frame(box, high(look), low(look));
        else block(box, high(look), low(look));
    }
    const u16 firstAt = u16(place + 0x141 + 0x645), secondAt = u16(firstAt + 0x550);
    B3_POPUP(left, top, right + 1 - left, bottom + 1 - top, x + 4 + 0x38, y + 0x15 + 8);
    printNarrow(text, u16(place + 0x141));
    printSmall(First, firstAt);
    printSmall(Second, secondAt);
    if (console.pointerShape) choosePointer(0);
    showPointer();

    u8 marked = 0, answer = 0;
    auto mark = [&](u8 which) {                // the one below the pointer gets another colour
        for (const u8 one : {u8(1), u8(2)}) {
            if (!((which ^ marked) & one)) continue;
            marked ^= one;
            if (marked & one) course.smallInk = 0x020F;
            printSmall(one == 1 ? First : Second, one == 1 ? firstAt : secondAt);
            course.smallInk = 0x000F;
        }
    };
    while (!answer) {
        host->wait(Wait::Answer);
        const Pointer p = readPointer();
        const u16 right = u16(p.x - x - 4), down = u16(p.y - y - 0x15);
        const u8 there = right < 0x70 && down < 0x21 ? (down < 0x11 ? 1 : 2) : 0;
        mark(there);
        if (!p.still() && p.pressed()) answer = p.buttons & 1 ? there : 2;
    }
    if (answer == 1) sound(0x2D01);
    hidePointer();
    bringBack();
    B3_POPUP();
    console.onePageOnly = onePage;
    course.smallShade = shade;
    course.smallInk = ink;
    course.textColour = colour;
    choosePointer(console.pointerShape);
    showPointer();
    return answer;
}

// ---- lists: pointers to {place, colour, text}; FFFF ends them. Colours from 80h: cannot be chosen

void Painter::listOfTexts(u16 list) {
    console.onePageOnly = 1;
    for (; w(list) != 0xFFFF; list += 2) {
        const u16 entry = w(list);
        course.textColour = b(entry + 2) & 0x3F;
        print(u16(entry + 3), w(entry));
    }
    course.listNumber = 0;
    console.onePageOnly = 0;
}
void Painter::listEntry(u16 list, u8 number, bool chosen) {
    if (!number || number & 0x80) return;
    const u16 entry = w(u16(list + (number - 1) * 2));
    const u8 colour = b(entry + 2);
    if (colour & 0x80) return;
    console.onePageOnly = 1;
    course.textColour = chosen ? 2 : colour;
    print(u16(entry + 3), w(entry));
    console.onePageOnly = 0;
}

bool Painter::chooseFromList(u16 list, u8 &number) {
    course.listChosen = list;
    bool chosen = false;
    for (;;) {
        host->wait(Wait::ListAnswer);
        const Pointer p = readPointer();
        if (p.area != course.listNumber) {
            listEntry(list, p.area, true);
            const u8 before = course.listNumber;
            course.listNumber = p.area;
            listEntry(list, before, false);
        }
        if (p.still()) continue;
        if (p.buttons & 2) break;
        const u8 there = course.listNumber;
        if (!(p.buttons & 1) || !there || there > 0x80) continue;
        if (b(u16(w(u16(list + (there - 1) * 2)) + 2)) & 0x80) continue;
        chosen = true;
        break;
    }
    course.textColour = 7;
    number = course.listNumber;
    return chosen;
}

// ---- a line below the message that comes and goes: there is more to read
void Painter::blinkMessage(bool on) {
    const u16 y = console.shownY;
    if (y < 0x148 || y > 0x15B) console.pointerLeft = 1;
    hidePointer();
    onBothPages([&] {
        const u8 dots = on ? 0xFF : 0;
        for (const u16 line : {u16(0x6B94), u16(0x6C34), u16(0x6C84)}) s.fill(Screen::Blue, line, dots, 40);
        s.fill(Screen::Green, 0x6BE4, dots, 40);
    });
    showPointer();
    console.pointerLeft = 0;
}

void Painter::talkInWindow(u16 text) {
    const u16 onePage = console.onePageOnly, place = course.talkAt;
    console.onePageOnly = 0xFFFF;
    course.textColour = 7;
    course.talkAt = 0x1698;
    talk(text);
    course.talkAt = place;
    console.onePageOnly = onePage;
}

// ---- stories told over the view: each letter comes dot by dot, then a pause, longer behind a full stop

void Painter::narration(u16 text, u16 place) {
    copyFromCode(text);
    hidePointer();
    course.narrationAt = place;
    course.narrationDown = 0;
    console.letterPause = 0;
    for (text = 0xF300;;) {
        u8 c;
        const bool fed = translation && translation->letter(Translation::Narration, text, c, place);
        if (!fed) c = b(text++);
        if (!fed || c >= 0x20) host->until(Wait::Narration, [&] { return !console.letterPause; });      // a translation's codes come at once
        if (c == 0x0D) {
            if (course.narrationDown >= 0x640) scrollNarration(course.narrationAt);
            else course.narrationDown += 0x640;
            place = u16(course.narrationAt + course.narrationDown);
            continue;
        }
        if (c < 0x20) {
            if (c < 0x18) return showPointer();
            course.textColour = u8(c - 0x18);
            continue;
        }
        const u16 jis = isWide(c) ? jisOf(word(b(text++), c)) : halfWidthOf(c);
        if (!isWide(c) || isHalf(jis)) {
            console.letterPause = jis == 0x2920 ? 30 : 12;
            wideGlyph(jis);
            printHalf(place++);
            continue;
        }
        switch (jis) {
        case 0x2122: console.letterPause = 30; break;               // comma
        case 0x2126: console.letterPause = 28; break;               // dot in the middle
        case 0x2123: case 0x2129: case 0x2157: console.letterPause = 80; break;   // full stop, question mark, closing bracket
        default: console.letterPause = 12;
        }
        wideGlyph(jis);
        for (u16 seen = 0x8000;; seen |= seen >> 1) {
            console.counter = 1;
            pen(course.textColour);
            for (int i = 0; i < 16; i++) {
                const u8 dots[] = {u8(own.glyph[i][0] & high(seen)), u8(own.glyph[i][1] & low(seen))};
                s.put(Screen::Blue, u16(place + i * Screen::Line), dots, 2);
            }
            penDone();
            if (seen == 0xFFFF) break;
            host->until(Wait::Counter, [&] { return !console.counter; });
        }
        place += 2;
    }
}
void Painter::scrollNarration(u16 place) {
    for (int step = 0; step < 20; step++) {
        u8 line[40];
        for (int i = 0; i < 35; i++)
            for (const auto plane : Screen::Planes) {
                s.get(plane, u16(place + (i + 1) * Screen::Line), line, sizeof line);
                s.put(plane, u16(place + i * Screen::Line), line, sizeof line);
            }
        pen(0);
        s.fill(Screen::Blue, u16(place + 35 * Screen::Line), 0xFF, sizeof line);
        penDone();
    }
}
}
