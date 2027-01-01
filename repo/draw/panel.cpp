// The panel on the right: gauges, numbers, the things carried, and the buttons with pictures.
#include "painter.h"
#include <cstring>

namespace draw {
constexpr u16 Unknown = 0xFFFF;

// The pointer may stay on the screen while something is drawn far away from it.
template <class Draw> static void drawAwayFromPointer(Painter &p, bool near, Draw draw) {
    if (!near) p.console.pointerLeft = 1;
    p.hidePointer();
    draw();
    p.showPointer();
    p.console.pointerLeft = 0;
}
static bool pointerAtGauges(Painter &p) { return p.console.shownX < 0x88 && p.console.shownY < 0xE0; }
static bool pointerAtTarget(Painter &p) { return p.console.shownX >= 0x1F0 && p.console.shownY >= 0x158; }

// ---- gauges: 7 words wide, 5 lines high, the second line in another shade

static void alarmColours(Painter &p) {         // while healing, or stronger by a spell
    p.course.smallInk = 0x020F;
    p.panel.ink = 0x030F;
    p.panel.empty = 0x020F;
    p.panel.inkEdge = 0x060F;
    p.panel.emptyEdge = 0x030F;
}

void Painter::gauge(u8 part, u8 whole, u16 place) {
    constexpr int Bytes = 14, Dots = Bytes * 8 - 1;
    auto line = [&](int i) { return u16(place + i * Screen::Line); };
    auto choose = [&](u16 look) { pen(high(look), low(look)); };
    if (!part || !whole || part == whole) {    // one colour is enough
        const bool full = part && whole;
        const u16 middle = full ? panel.ink : panel.empty, edge = full ? panel.inkEdge : panel.emptyEdge;
        onBothPages([&] {
            auto lines = [&](u16 look, int from, int to) { choose(look); for (int i = from; i < to; i++) s.fill(Screen::Blue, line(i), 0xFF, Bytes); };
            lines(middle, 0, 1);
            lines(edge, 1, 2);
            lines(middle, 2, 5);
            s.penMode(Screen::PenOff);
        });
    } else {
        // Far more than full does not fit into the division: the resident services answer such a fault with 255.
        const int share = part * Dots / whole, dots = (share > 0xFF ? 0xFF : share) + 1;
        u8 full[Bytes], rest[Bytes];
        memset(full, 0, Bytes);
        memset(full, 0xFF, dots / 8 < Bytes ? dots / 8 : Bytes);      // more than full (life above its highest) looks full
        if (dots & 7 && dots / 8 < Bytes) full[dots / 8] = u8(0xFF00 >> (dots & 7));
        for (int i = 0; i < Bytes; i++) rest[i] = u8(~full[i]);
        onBothPages([&] {
            auto lines = [&](u16 look, const u8 *pattern, int from, int to) { choose(look); for (int i = from; i < to; i++) s.put(Screen::Blue, line(i), pattern, Bytes); };
            lines(panel.ink, full, 0, 1);
            lines(panel.inkEdge, full, 1, 2);
            lines(panel.ink, full, 2, 5);
            lines(panel.empty, rest, 0, 1);
            lines(panel.emptyEdge, rest, 1, 2);
            lines(panel.empty, rest, 2, 5);
            s.penMode(Screen::PenOff);
        });
    }
    penDone();
}

// White figures with a black shade on the grey of the panel, up to the first control character.
void Painter::number(u16 text, u16 place) {
    for (u8 c; (c = b(text)) >= 0x20; text++, place++) {
        const u16 dots = u16(at::SmallFont + u8((c == ' ' ? 0x54 : c) - '0') * 20);
        onBothPages([&] {
            for (const auto plane : Screen::Planes)
                for (int i = 0; i < 10; i++) {
                    const u8 figure = b(u16(dots + i)), shade = b(u16(dots + 10 + i));
                    s.write(plane, u16(place + i * Screen::Line), u8((plane == Screen::Bright ? ~figure : figure) & ~shade));
                }
        });
    }
}

static void fillOne(Painter &p, u16 place, int bytes, int lines, u8 bright) {
    p.s.hold();
    p.s.penMode(Screen::PenAll);
    for (const u8 dots : {u8(0), u8(0), u8(0), bright}) p.s.penTile(dots);
    for (int i = 0; i < lines; i++) p.s.fill(Screen::Blue, u16(place + i * Screen::Line), 0xFF, bytes);
    p.penDone();
}
static void fillAll(Painter &p, u16 place, int bytes, int lines, u8 bright) { p.onBothPages([&] { fillOne(p, place, bytes, lines, bright); }); }
void Painter::clearSmall(u16 place) { fillAll(*this, place, 3, 12, 0xFF); }
void Painter::paper(u16 place, int bytes) { fillAll(*this, place, bytes, 16, 0xAA); }
void Painter::paperHere(u16 place, int bytes) { fillOne(*this, place, bytes, 16, 0xAA); }
void Painter::clearTarget() { paper(0x7200, 14); }

// Two values that belong together (life, magic): now and at most. Nothing is drawn twice.
void Painter::gaugeOfTwo(u16 now, u16 most, u16 &seenNow, u16 &seenMost, u16 place) {
    if (now != seenNow || most != seenMost)
        drawAwayFromPointer(*this, pointerAtGauges(*this), [&] {
            if (now != seenNow) {
                seenNow = now;
                decimals(now);
                number(at::DigitsEnd - 3, place);
            }
            if (most != seenMost) {
                seenMost = most;
                decimals(most);
                number(at::DigitsEnd - 3, u16(place + 4));
            }
            while (now > 0xFF || most > 0xFF) { now >>= 1; most >>= 1; }
            gauge(low(now), low(most), u16(place + 0x459));
        });
    course.smallInk = 0x070F;
    panel.usualColours();
}
// One value (low byte) and its hundredths (high byte).
void Painter::gaugeOfOne(u16 value, u8 whole, u16 &seen, u16 place) {
    if (value != seen)
        drawAwayFromPointer(*this, pointerAtGauges(*this), [&] {
            if (low(value) != low(seen)) {
                seen = word(low(value), high(seen));
                decimals(low(value));
                if ((course.smallInk >> 8) == 7) number(at::DigitsEnd - 3, place);
                else {
                    clearSmall(place);
                    printSmall(at::DigitsEnd - 3, place);
                }
            }
            if (high(value) != high(seen)) {
                seen = value;
                gauge(high(value), whole, u16(place + 0x455));
            }
        });
    course.smallInk = 0x070F;
    panel.usualColours();
}

void Painter::drawLife() {
    const bool healing = self.owed.life;
    const u8 look = healing ? 0 : 0x40;
    if (look != panel.lifeLook) {
        panel.lifeLook = look;
        panel.life |= 0xFF00;                  // draw it again
    }
    if (healing) alarmColours(*this);
    else panel.ink = 0x060F;
    gaugeOfTwo(creatures[0].life, creatures[0].lifeMax, panel.life, panel.mostLife, 0x379);
}
void Painter::drawMagic() {
    panel.ink = 0x060F;
    gaugeOfTwo(creatures[0].magic, creatures[0].magicMax, panel.magic, panel.mostMagic, 0xCD9);
}
void Painter::drawStrength() {
    const bool stronger = self.powerTime;
    const u8 look = stronger ? 0 : 0x40;
    if (look != panel.strengthLook) {
        panel.strengthLook = look;
        panel.strength = Unknown;
    }
    if (stronger) alarmColours(*this);
    else panel.ink = 0x050F;
    gaugeOfOne(creatures[0].power(), u8(code(0xD70E) - 1), panel.strength, 0x168D);
}
void Painter::drawIntellect() {
    panel.ink = 0x050F;
    gaugeOfOne(word(creatures[0].intellect, creatures[0].intellectPart), u8(code(0xD70F) - 1), panel.intellect, 0x1F9D);
}
void Painter::drawResist() {
    panel.ink = 0x050F;
    gaugeOfOne(word(creatures[0].resist, creatures[0].resistPart), u8(code(0xD710) - 1), panel.resist, 0x28FD);
}
void Painter::drawLevel() {
    panel.ink = 0x050F;
    gaugeOfOne(word(creatures[0].level, creatures[0].levelPart), 99, panel.level, 0x325D);
}
void Painter::allGauges() { drawLife(); drawMagic(); drawStrength(); drawIntellect(); drawResist(); drawLevel(); }

// Name and life of the creature that was hit last, for a while. Long lives have a gauge for each hundred, in other colours.
void Painter::drawTarget() {
    constexpr u16 Name = 0x7B01;     // the text prints the name of the creature noted there
    const u16 frames = u16(panel.targetFrames - 1);
    if (!(frames & 0x8000)) {
        panel.targetFrames = frames;
        if (!frames) return forgetTarget();
        if (!pointerAtTarget(*this)) console.pointerLeft = 1;
        const u16 who = panel.nextTarget;
        if (who != Unknown) {
            if (who != panel.target) {
                const u16 before = course.looker;
                panel.target = who;
                course.looker = who;
                hidePointer();
                clearTarget();
                print(Name, 0x7200);
                showPointer();
                course.looker = before;
            }
            const state::Creature &one = creatureAt(who);
            u16 now = one.life, most = one.lifeMax;
            if (now != panel.targetLife || most != panel.targetMost) {
                panel.targetLife = now;
                panel.targetMost = most;
                const bool hidden = one.mode & 2;       // nothing is told about its life
                u16 colours = 0x8175;
                if (!hidden && most > 100)     // the gauge is that of the hundred which its life is in
                    for (int hundreds = 0;; hundreds++) {
                        if (now <= 100) { most = 100; break; }
                        colours += 4;
                        if (hundreds == 2) break;
                        most -= 100;
                        now -= 100;
                        if (most <= 100) break;
                    }
                panel.empty = w(colours);
                panel.emptyEdge = w(u16(colours + 2));
                panel.ink = w(u16(colours + 4));
                panel.inkEdge = w(u16(colours + 6));
                while (now > 0xFF || most > 0xFF) { now >>= 1; most >>= 1; }
                hidePointer();
                gauge(hidden ? 0 : low(now), low(most), 0x77F0);
                panel.usualColours();
            }
        }
    }
    showPointer();
    console.pointerLeft = 0;
}

void Painter::forgetTarget() {
    panel.nextTarget = panel.target = panel.targetLife = panel.targetMost = Unknown;
    panel.targetFrames = 0;
    drawAwayFromPointer(*this, pointerAtTarget(*this), [&] {
        clearTarget();
        gauge(0, 10, 0x77F0);
    });
}

// ---- the things carried: hands, body, magic and rings above, the bag below. Only what has changed is drawn

void Painter::inventory() {
    hidePointer();
    u16 slot = at::LeftHand, *seen = panel.things;
    auto rows = [&](int count, u16 place, u16 down) {
        for (; count; count--, place += down)
            for (int column = 0; column < 3; column++, slot += 4, seen += 2) {
                panel.countInk = namedPair(slot + 2) & 0x10 ? 0x020F : 0x010F;
                if (namedPair(slot) == seen[0] && namedPair(slot + 2) == seen[1]) continue;
                seen[0] = namedPair(slot);
                seen[1] = namedPair(slot + 2);
                const u16 at = u16(place + column * 5);
                emptySlot(at, 7);
                if (namedPair(slot) != Unknown) item(slot, named(slot) & 0x7F, named(slot + 1), at);
            }
    };
    rows(2, 0x4F0, 0xD20);
    slot = at::Bag;
    rows(5, 0x2020, 0xC80);
    showPointer();
}

void Painter::emptySlot(u16 place, u8 colour) {
    onBothPages([&] {
        pen(colour);
        for (int i = 0; i < 32; i++) s.fill(Screen::Blue, u16(place + i * Screen::Line), 0xFF, 4);
        penDone();
    });
}

void Painter::item(u16 slot, u8 number, u8 uses, u16 place) {
    const u16 entry = u16(at::Items + number * 16);
    itemPicture(u16(b(entry + 1) + 0x120), place);
    const u8 grade = named(slot + 2) & 0x0F;
    if (b(entry + 3) > 8 && grade) {           // armour: + and its grade
        const u16 shade = panel.countShade;
        const u16 ink = high(shade) ? 0x010F : 0x070F;
        bigDigit(10, u16(place - 0x230), ink, shade);
        bigDigit(grade, u16(place - 0x22F), ink, shade);
    }
    if (uses != 0x7F && b(entry + 2) < 0xFE) count(uses, place);
    panel.countInk = 0x010F;
}

// Four tiles.
void Painter::itemPicture(u16 shape, u16 place) {
    const u8 *const tiles = segment(w(at::ShapeSegment)) + 0x400C + u16(shape << 5);
    auto tileAt = [&](int i) { return word(tiles[i], tiles[i + 1]); };
    solidTile(tileAt(0), place);
    solidTile(tileAt(8), u16(place + 2));
    solidTile(tileAt(2), u16(place + 0x500));
    solidTile(tileAt(10), u16(place + 0x502));
}

void Painter::count(u8 value, u16 place) {
    const u16 ink = panel.countInk, shade = panel.countShade;
    const u8 rest = value % 100;
    place += 0x501;
    if (value >= 100) bigDigit(value / 100, place, ink, shade);
    // With three figures the original forgets to cut off the last one before it draws the tens: a wrong picture then.
    if (value >= 100) bigDigit(u16(rest / 10 | (rest % 10) << 8), u16(place + 1), ink, shade);
    else if (rest >= 10) bigDigit(rest / 10, u16(place + 1), ink, shade);
    bigDigit(rest % 10, u16(place + 2), ink, shade);
}

void Painter::bigDigit(u16 digit, u16 place, u16 ink, u16 shade) {
    onBothPages([&] {
        u16 dots = u16(at::BigDigits + u16(digit << 5));
        for (const u16 look : {ink, shade}) {
            pen(high(look), low(look));
            for (int i = 0; i < 16; i++) s.write(Screen::Blue, u16(place + i * Screen::Line), b(dots++));
        }
        penDone();
    });
}

void Painter::solidTile(u16 tile, u16 place, u16 step) {
    onBothPages([&] {
        const u8 *const dots = tileDots(tile);
        s.hold();
        s.penMode(Screen::PenDots);
        for (int i = 0; i < 32; i++) {
            u8 white = 0xFF;
            for (int plane = 0; plane < 4; plane++) {
                s.penTile(dots[i + plane * 32]);
                white &= dots[i + plane * 32];
            }
            s.write(Screen::Blue, u16(place + i / 2 * (step + 2) + i % 2), u8(~white));
        }
        penDone();
    });
}

void Painter::tile(u16 number, u16 place, u16 step) {
    const u8 *dots = tileDots(number);
    for (const auto plane : Screen::Planes)
        for (int i = 0; i < 16; i++, dots += 2) s.put(plane, u16(place + i * (step + 2)), dots, 2);
}
void Painter::tileOnBoth(u16 number, u16 place, u16 step) { onBothPages([&] { tile(number, place, step); }); }

// ---- pictures of 2 x 2 tiles: poisoned, silenced, blind on the left, the three buttons on the right

void Painter::modePicture(u16 &seen, u16 first, u16 place, bool near) {
    if (seen == first) { console.pointerLeft = 0; return; }
    seen = first;
    drawAwayFromPointer(*this, near, [&] {
        tileOnBoth(first, place);
        tileOnBoth(u16(first + 1), u16(place + 2));
        tileOnBoth(u16(first + 2), u16(place + 0x500));
        tileOnBoth(u16(first + 3), u16(place + 0x502));
    });
}
void Painter::modes() {
    u16 *seen = own.modes;
    auto picture = [&](u16 first, u16 place, bool near) { modePicture(*seen++, first, place, near); };
    auto near = [&](bool atStates) {           // asked anew each time: the pointer may have gone in the meantime
        const u16 x = console.shownX, y = console.shownY;
        return atStates ? x < 0x88 && y <= 0xE0 && y >= 0xB0 : x >= 0x1E0 && y > 0x128;
    };
    const u8 state = creatures[0].condition, button = panel.button;
    picture(state & 0x40 ? 0x9B8 : 0x99C, 0x3C02, near(true));
    picture(state & 0x20 ? 0x9BC : 0x99C, 0x3C07, near(true));
    picture(state & 0x10 ? 0x9C0 : 0x99C, 0x3C0C, near(true));
    picture(button == 0 ? 0x9A4 : 0x9A0, 0x61C0, near(false));
    picture(button == 1 ? 0x9AC : 0x9A8, 0x61C5, near(false));
    picture(button == 2 ? 0x9B4 : 0x9B0, 0x61CA, near(false));
}

void Painter::bar(u16 place, u8 colour, u8 planes) {
    pen(colour, planes);
    for (int i = 0; i < 16; i++) s.write(Screen::Blue, u16(place + i * Screen::Line), 0xFF);
    penDone();
}
}
