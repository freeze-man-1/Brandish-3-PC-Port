// Whole screens and larger windows: signs, talk, switches, map, sheet of a thing, boxes, shop.
#include "layers.h"
#include "painter.h"
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    FrameAt = 0x7EB6, SwitchText = 0x7FBA, SpeedDigits = 0x82C8,
    NoSaving = 0x7F2F, TalkSpeeds = 0x7F79, GameSpeeds = 0x7F8D, RouteTexts = 0x7F58,
    SignLines = 0x7D1E, SignRecord = 0x1F68,
};
}

// ---- a sign on the wall: 1 to 4 lines on a picture

void Painter::sign(u8 picture, u16 text) {
    // All the lines, a zero behind each, out of the map program.
    u16 to = at::TextsAt, lines = 0;
    do {
        while ((b(to++) = code(text++))) {}
        lines++;
    } while (code(text));
    hidePointer();
    const u16 onePage = console.onePageOnly;
    console.onePageOnly = 0xFFFF;
    Registers r = forCall(picture);
    host->call(SignRecord, r);                 // from the disk
    constexpr u16 Place = 0x2096;
    keep(Place, 18, 120);
    putPlanes(w(at::PictureSegment), 0, Place);
    const u16 where = u16(SignLines + (lines - 1) * 4);
    u16 line = u16(w(where) - 4), next = at::TextsAt;
    course.textColour = 0;
    for (; lines; lines--, line += w(where + 2)) next = print(next, line).next;
    course.textColour = 7;
    showPointer();
    Pointer p;
    do {
        host->wait(Wait::SignRead);
        p = readPointer();
    } while (p.still() || !p.pressed());
    hidePointer();
    bringBack();
    console.onePageOnly = onePage;
    showPointer();
}

// Somebody ahead is spoken to. He turns to the hero, if he is one who does, and back afterwards.
void Painter::talkTo(u16 record) {
    constexpr u16 Text = 0xAF00;
    state::Creature &who = creatureAt(record);
    u8 &talk = reinterpret_cast<u8 *>(&who.drop)[0], &turns = reinterpret_cast<u8 *>(&who.drop)[1];
    constexpr u8 TurnsToHero = 0x80;
    const u16 before = stack;
    hidePointer();
    if (turns & TurnsToHero) {
        turns |= who.facing;
        who.facing = (creatures[0].facing + 2) & 3;
    }
    stack = u16(before - 16);
    frameBelow(2);
    clearMessage();
    loadTalk(talk);
    stack = u16(before - 16 - 2);
    openTalk(record);
    talkInWindow(Text);
    stack = u16(before - 16);
    Pointer p;
    do {
        host->wait(Wait::TalkOver);
        p = readPointer();
    } while (p.still() || !p.pressed());
    if (turns & TurnsToHero) {
        who.facing = turns & 3;
        turns = TurnsToHero;
    }
    frameBelow(2);
    clearMessage();
    showPointer();
    stack = before;
}
// All that one creature says: texts, a zero behind each and another one at the end, for the code segment.
void Painter::loadTalk(u8 number) {
    enum : u16 { Text = 0xAF00, Load = 4 };
    const u8 disk = floor.disk;
    archive(at::ArchiveOfMaps, disk);
    w(at::MemberTexts + 4) = word('0', u8(disk + '0'));
    service(Load, w(at::PictureSegment), at::ArchiveOfMaps, at::MemberTexts, 0, 0);
    const u8 *const texts = segment(w(at::PictureSegment));
    u16 from = word(texts[number * 2], texts[number * 2 + 1]), to = Text;
    do while ((code(to++) = texts[from++])) {} while (texts[from]);
}

// The window for talk grows in five steps.
void Painter::openTalk(u16 record) {
    hidePointer();
    stack -= 2;
    frameOfGame();
    const u16 onePage = console.onePageOnly;
    console.onePageOnly = 0xFFFF;
    course.pictureHeld = 1;
    console.counter = 2;
    stack -= 4;
    frameOfGame();
    stack += 6;
    for (u16 side = 0x130; side >= 0xB0; side -= 0x20) {
        window({side, 0x40, u16(0x27F - side), 0xAF});
        if (side == 0xB0) {
            window({0x100, 0x20, 0x17F, 0x2F});
            print(creatureAt(record).unknown2C, 0x0A21);
        }
        host->until(Wait::Counter, [&] { return !console.counter; });
        flipShown();
        if (side == 0xB0) break;
        console.counter = 2;
        flipDrawn();
    }
    own.forgetView();
    course.pictureHeld = 0;
    console.onePageOnly = onePage;
    showPointer();
}

// ---- the switches of the game

void Painter::statusFrames() {
    constexpr u16 Down = 0x9F0, Up = 0x9F1;
    hidePointer();
    closeCover(4);
    coverView(0x100);
    window({0xC8, 0x26, 0x1B8, 0x3A});
    for (u16 top = 0x46; top <= 0xE6; top += 0x20) window({0xC8, top, 0x1B8, u16(top + 0x14)});
    window({0xC8, 0x106, 0x138, 0x11A});
    window({0x148, 0x106, 0x1B8, 0x11A});
    window({0x148, 0x126, 0x1B8, 0x13A});
    window({0xC8, 0x126, 0x138, 0x13A});
    u16 text = FrameAt;
    for (int i = 0; i < 11; i++) text = print(u16(text + 2), w(text)).next;
    for (const u16 place : {u16(0x34AA), u16(0x3EAA), u16(0x48AA)}) tile(Down, place);
    for (const u16 place : {u16(0x34B4), u16(0x3EB4), u16(0x48B4)}) tile(Up, place);
    switches();
    pointerSpeed();
    talkSpeed();
    gameSpeed();
    if (course.areaNumber == 0x18 || course.saved) {
        course.textColour = 1;                 // saving is not possible here, or done
        print(NoSaving, w(NoSaving - 2));
        course.textColour = 7;
    }
    choosePointer(0);
    openCover(4);
    showPointer();
}
// Two words side by side, the chosen one white.
void Painter::switches() {
    hidePointer();
    auto pair = [&](bool first, u16 place) {
        b(SwitchText) = first ? 0x1F : 0x19;
        b(SwitchText + 7) = first ? 0x19 : 0x1F;
        print(SwitchText, place);
    };
    pair(self.options & 1, 0x20AA);
    pair(b(at::MusicWanted), 0x2AAA);
    course.textColour = 7;
    showPointer();
}
void Painter::pointerSpeed() {
    hidePointer();
    onBothPages([&] { blockOfWords(0x34AE, 2, 16, 0, 0x0F); });
    const u8 speed = b(at::PointerPace);
    b(SpeedDigits + 1) = u8(speed / 10 + 0x4F);
    b(SpeedDigits + 3) = u8(speed % 10 + 0x4F);
    print(SpeedDigits, 0x34AE);
    showPointer();
}
void Painter::talkSpeed() {
    hidePointer();
    onBothPages([&] { blockOfWords(0x3EAE, 2, 16, 0, 0x0F); });
    print(u16(TalkSpeeds + (high(self.options) >> 2 & 3) * 5), 0x3EAE);
    showPointer();
}
void Painter::gameSpeed() {                    // one of five bits is set
    hidePointer();
    onBothPages([&] { blockOfWords(0x48AC, 4, 16, 0, 0x0F); });
    const u8 speeds = high(u16(self.options << 3)) & 0x1F;
    u16 text = GameSpeeds;
    for (int i = 0; i < 5 && !(speeds >> i & 1); i++) text += 9;
    print(text, 0x48AC);
    showPointer();
}
void Painter::routeSwitches() {
    hidePointer();
    u16 text = RouteTexts;
    for (int i = 1; i <= 3; i++) {
        course.textColour = self.options >> i & 1 ? 7 : 1;
        text = print(u16(text + 2), w(text)).next;
    }
    course.textColour = 7;
    showPointer();
}

// ---- the whole map

void Painter::mapScreen() {
    coverView(0x100);
    window({0xBF, 0x17, 0x1C0, 0x28});
    window({0xBF, 0x47, 0x1C0, 0x148});
    // The name of the place is in small letters; here it is printed in wide ones.
    u16 from = at::saved::FloorName, to = at::TextsAt;
    for (;; to += 2) {
        const u8 c = named(from++);
        if (c == ' ') w(to) = 0x4081;
        else if (c >= '0') { const u16 letter = u16(0x824F + c - '0'); b(to) = high(letter); b(to + 1) = low(letter); }
        else break;
    }
    w(to) = 0;
    print(at::TextsAt, 0x079A);
    own.forgetMaps();
    wholeMap();
    B3_WHOLE_MAP(true);
}
void Painter::markScreen() {                   // 16 marks to choose from
    window({0xBF, 0x2F, 0x1C0, 0x40});
    u16 left = 0xC1;
    auto field = [&](u8 colour) { block({left, 0x31, u16(left + 13), 0x3E}, colour); };
    auto inside = [&](u8 colour) { block({u16(left + 4), 0x35, u16(left + 9), 0x3A}, colour); };
    for (u8 i = 0; i < 9; i++, left += 0x10) field(i);
    left -= 0x10;
    inside(2);
    left += 0x10;
    for (u8 i = 1; i < 8; i++, left += 0x10) {
        field(i);
        inside(0);
    }
}

// ---- the sheet of a thing: picture, values, what it is worth, three lines about it

u16 Painter::defenceOf(u8 item, u8 grade) {
    const u16 entry = u16(at::Items + item * 16);
    if (grade && b(entry + 3) > 8) {
        if (item > 0x3B) return b(u16(at::BetterArmour + grade));
        if (((grade & 0x0F) - 1) & 0xFF) return b(u16(at::BetterArmour + item));
    }
    const u8 value = b(entry + 5);
    return u16(value >= 0x8C ? 0xFF00 | value : value);
}
u32 Painter::priceOf(u8 item, u8 grade) {
    const u16 entry = u16(at::Items + item * 16);
    if (grade && b(entry + 3) > 8) {
        if (item == 0x54) return w(u16(at::GradePrices + grade * 2));
        if (item <= 0x3B && ((grade & 0x0F) - 1) & 0xFF) return w(u16(at::GradePrices + item * 2));
    }
    return w(entry + 8) | u32(b(entry + 10)) << 16;
}
// The price for so many uses. The original multiplies in two steps, 32 bits come out.
static u32 priceOfUses(u32 each, u8 uses) { return each * uses; }

void Painter::itemSheet() {
    hidePointer();
    stack -= 16 + 2;
    frameOfGame();
    stack += 16 + 2;
    const u16 onePage = console.onePageOnly;
    console.onePageOnly = 0xFFFF;
    flipDrawn();
    w(at::MemberTexts + 4) = 0x3030;
    Registers r = forCall(w(at::PictureSegment));  // the texts about things
    r.dx = at::ArchiveMain;
    r.si = at::MemberTexts;
    r.cx = 0;
    r.di = 0;
    r.bx = 4;
    host->call(Host::Service, r);
    itemSheetText();
    flipShown();
    showPointer();
    Pointer p;
    do {
        host->wait(Wait::SheetRead);
        p = readPointer();
    } while (p.still() || !p.pressed());
    hidePointer();
    flipShown();
    bringBack();
    flipDrawn();
    console.onePageOnly = onePage;
    clearMessage();
    showPointer();
}
void Painter::itemSheetText() {
    enum : u16 { Grade = 0x7A12, Worth = 0x7A58, Kind = 0x84BC, Uses = 0x84BE, WorthLow = 0x84C0, WorthHigh = 0x84C2 };
    constexpr u16 Down = 0x8C0;
    keep(0x1198, 16, 240);
    titledWindow({0xC8, 0x38, 0x1B7, 0x127}, 0x7897);
    b(Grade) = b(Grade + 1) = ' ';
    const u16 entry = course.sheetItem, slot = course.sheetSlot;
    const u8 category = b(entry + 3);
    w(Kind) = category <= 8 ? 0x7AB1 : category <= 12 ? 0x7AB6 : category == 13 ? 0x7ABB : category == 14 ? 0x7AC0 : category == 17 ? 0x7ACF
        : category == 15 ? 0x7AC5 : category == 18 ? 0x7ACA : category == 19 ? 0x7AD4 : 0x7AD9;
    course.shownLeft = b(entry + 4) < 0x8C ? b(entry + 4) : 0;
    const u8 grade = named(slot + 2) & 0x0F;
    course.shownRight = grade;
    if (grade && category > 8) w(Grade) = word('L', u8('0' + grade));
    const u8 item = named(slot);
    course.shownDefence = defenceOf(item, named(slot + 2));
    const u32 each = priceOf(item, named(slot + 2));
    const u8 uses = named(slot + 1);
    w(Uses) = 0;
    u32 worth = 0;
    if (uses != 0x7F) {
        w(Uses) = uses;
        worth = priceOfUses(each, uses);
    }
    worth = (worth >> 2) + (worth >> 1);       // a shop pays three quarters
    w(WorthLow) = u16(worth);
    w(WorthHigh) = u16(worth >> 16);
    w(Worth) = worth ? 0x3740 : 0x4020;        // the number, or: nothing
    w(Worth + 2) = worth ? 0x306C : 0x6737;

    // The texts stand one behind the other.
    u16 place = 0x2AA0;
    u16 text = print(0x7A0D, 0x1E1E).next;
    auto next = [&] { text = print(text, place).next; place += Down; };
    next();
    if (b(entry) & 2) text = 0x7A3D;
    next();
    text = 0x7A50;
    next();
    if (category > 13) {                       // three lines from the disk
        const u8 *const texts = segment(w(at::PictureSegment)), number = b(entry + 1);
        u16 from = word(texts[number * 2], texts[number * 2 + 1]), to = 0xF300;
        for (int i = 0; i < 3; i++) while ((b(to++) = texts[from++])) {}
        text = 0xF300;
        place += 0xF0 - 2;
        for (int i = 0; i < 3; i++, place += 0x640) text = print(text, place).next;
        return;
    }
    if (category <= 8 && grade) text = 0x7A72;
    next();
    text = 0x7A8B;
    if (course.shownDefence & 0x8000) {
        text = 0x7A9E;
        course.shownDefence = u16(-course.shownDefence);
    }
    next();
}

// ---- what the hero is made of: the page behind the third button

void Painter::heroSheetText() {
    constexpr u16 Down = 0x690;
    const auto half = [](u16 v) { return u16(v + (v >> 1)); };
    const state::Creature &looker = creatureAt(course.looker);
    const u16 strength = looker.strength;
    const auto blow = [&](u16 hand, u16 adds) {
        u16 v = strength;
        if (named(hand) == 0xFF) v = half(v >> 1);         // the bare hand: three quarters
        if (self.powerTime) v = half(v);
        return u16(v + adds);
    };
    course.shownRight = blow(at::RightHand, self.bonusRight);
    course.shownLeft = blow(at::LeftHand, self.bonusLeft);
    u16 guard = u16(looker.defence + self.defenceBonus);
    if (guard & 0x8000) guard = 0;
    if (self.guardTime) guard = half(guard);
    course.shownDefence = guard;

    print(0x78A9, 0x192C);
    u16 place = 0x191C, text = print(0x78B8, place).next;
    place += 0xF1;
    const auto next = [&] { place += Down; text = print(text, place).next; };
    for (int i = 0; i < 3; i++) next();
    // two that can be less than nothing: sign and number apart
    const auto change = [&](u16 &value, u16 none, u16 some, u16 sign) {
        const u16 v = value;
        b(sign) = v & 0x8000 ? '-' : '+';
        if (v & 0x8000) value = u16(-v);
        text = v ? some : none;
        next();
        value = v;
    };
    change(self.magicBonus, 0x791E, 0x79BB, 0x79D3);
    change(self.resistBonus, 0x793D, 0x79E4, 0x79FC);
    text = 0x795C;
    next();
    next();
    b(at::WideDigits)++;
    next();
    b(at::WideDigits)--;
    next();
}
void Painter::heroSheet() {
    const u16 onePage = console.onePageOnly;
    console.onePageOnly = 0xFFFF;
    coverView(0x0100);
    titledWindow({0xC0, 0x30, 0x1BF, 0x12F}, 0x7888);
    heroSheetText();
    console.onePageOnly = onePage;
}
void Painter::heroPage(const Registers &r, u16 look) {
    hidePointer();
    course.windowOpen = 1;
    slideButton(4);
    closeCover(3);
    flipDrawn();
    heroSheet();
    flipShown();
    setArea(at::OptionAreas);
    openCover(3);
    showPointer();
    pushAll(r);
    host->leave(look, u16(stack - pushed));
}
// One look; the place where the original goes on.
u16 Painter::heroPageLook(Registers r, u16 look, u16 afterCarrying, u16 done) {
    constexpr u8 Close = 0x27, Things = 0x80, NoThing = 0xA1;
    if (!(b(at::Keys) & 1) && !(b(at::KeysEscape) & 0x10)) {
        const Pointer p = readPointer();
        if (p.still()) return look;
        if (p.buttons & 1) {
            if (p.area != Close) {
                if (p.area == NoThing || p.area < Things) return look;
                items.hand.box = 0xFF;            // no box is open
                r.ax = word(p.area, p.buttons);
                r.bx = p.x;
                r.cx = p.y;
                r.carry = Registers::AnyArguments;
                goOnWith(0x83AA, afterCarrying, &r);
            }
        } else if (!(p.buttons & 2)) return look;
    }
    hidePointer();
    setArea(at::GameAreas);
    closeCover(3);
    frameBelow(2);
    openCover(3);
    slideButton(5);
    course.windowOpen = 0;
    showPointer();
    return done;
}

// ---- things in a box: 2 columns of 6

void Painter::boxContents() {
    if (items.hand.box == 0xFF) return;
    u16 slot = items.hand.boxAt, *seen = items.boxSeen;
    for (int column = 0; column < 2; column++)
        for (int i = 0; i < 6; i++, slot += 4, seen += 2) {
            const Box box{u16(0xA8 + column * 0xA0), u16(0x28 + i * 0x30), u16(0xA8 + column * 0xA0 + 0x8F), u16(0x28 + i * 0x30 + 0x1F)};
            const u16 place = u16(0x0C95 + column * 0x14 + i * 0xF00);
            panel.countInk = namedPair(slot + 2) & 0x10 ? 0x020F : 0x070F;
            if (seen[0] == 0xFFFE) window(box);
            if (namedPair(slot + 2) == seen[1] && namedPair(slot) == seen[0]) continue;
            seen[1] = namedPair(slot + 2);
            seen[0] = namedPair(slot);
            onBothPages([&] { block(box, 0); });
            if (namedPair(slot) == 0xFFFF) continue;
            const u8 number = named(slot) & 0x7F;
            panel.countShade = 0x000F;
            item(slot, number, named(slot + 1), place);
            panel.countShade = 0x070F;
            w(at::MarkedName + 3) = w(u16(at::Items + number * 16 + 0x0E));
            print(at::MarkedName, u16(place + 0x2D4));
        }
    panel.countInk = 0x010F;
}

// ---- a shop: 10 things one below the other

void Painter::shelf() {
    u16 slot = u16(shop.firstShown * 4 + shop.list), *seen = shop.shelf, place = 0x0C82;
    for (int i = 0; i < 10; i++, slot += 4, seen += 2, place += 0xA00) {
        if (namedPair(slot) == seen[0] && namedPair(slot + 2) == seen[1]) continue;
        clearShelfItem(place);
        if (namedPair(slot) != 0xFFFF) shelfItem(slot, named(slot), place);
        seen[0] = namedPair(slot);
        seen[1] = namedPair(slot + 2);
    }
}
void Painter::clearShelfItem(u16 place) {
    pen(0);
    for (int i = 0; i < 32; i++) s.fill(Screen::Blue, u16(place + i * Screen::Line), 0xFF, 14);
    penDone();
}
void Painter::shelfItem(u16 slot, u8 thing, u16 place) {
    enum : u8 { Selling, Storing, Sending };
    thing &= 0x7F;
    panel.countInk = namedPair(slot + 2) & 0x10 ? 0x020F : 0x070F;
    panel.countShade = 0x000F;
    emptySlot(place, 0);
    item(slot, thing, named(slot + 1), place);
    panel.countShade = 0x070F;
    course.smallInk = 0x070F;
    course.smallShade = 0x000F;
    u32 price = priceOf(named(slot), named(slot + 2));
    if (b(u16(at::Items + thing * 16 + 2)) != 0xFF) price = priceOfUses(price, named(slot + 1));
    if (shop.mode == Storing) price = 10;
    if (shop.mode == Sending) price = 200;
    course.price = price;
    b(at::DigitsEnd + 1) = 1;
    printSmall(at::ShelfText, u16(place + 0x3C5));
    b(at::DigitsEnd + 1) = 0;
}

// ---- somebody speaks: name, portrait and a window for the talk instead of the view

void Painter::portrait(u8 number, u16 name) {
    shop.record.texts = number;
    course.tintedBefore = course.tinted;
    course.tinted = 0;
    constexpr u16 Name = 0xD4A4;
    for (u16 i = 0; i < 18; i++) b(u16(Name + i)) = code(u16(name + i));
    course.smallShade = 0x010F;
    Registers r = forCall(number);
    host->call(0x1F62, r);                     // from the disk
    coverView(0x9EF);
    B3_SPEAKER(1);
    window({0x100, 0x20, 0x17F, 0x2F});
    window({0xD8, 0x40, 0x1A7, 0xBF});
    window({0xB0, 0xD0, 0x1CF, 0x141});
    print(Name, 0x0A20);
    newColours(0x9450);
    putPicture(w(at::PictureSegment), 0, 0x141B, 13, 128);
    choosePointer(0);
    openCover(2);
    showPointer();
}
void Painter::endPortrait() {
    hidePointer();
    closeCover(2);
    B3_SPEAKER(2);
    setArea(0x6CC2);
    clearMessage();
    newColours(0x94B0);
    course.smallShade = 0x000F;
    stack -= 16 + 2;
    frameOfGame();
    stack += 16 + 2;
    course.tinted = course.tintedBefore;
    openCover(2);
    B3_SPEAKER(0);
    showPointer();
}

// ---- pictures from the disk: {words, lines}, then one plane after the other, each packed by itself; 16 colours behind them

void Painter::picture(u8 number, u16 place) {
    enum : u16 { Record = 0x818A, Place = 0x942A, Lines = 0x942C, Words = 0x942E };
    w(Place) = place;
    w(Record + 5) = word(u8('0' + number / 10), u8('0' + number % 10));
    Registers r = forCall(w(at::PictureSegment));
    r.bx = 4;                                  // load and unpack
    r.dx = at::ArchiveMain;
    r.si = Record;
    host->call(Host::Service, r);
    memcpy(data_ + at::SceneColours, segment(w(at::PackedSegment)) + w(at::PackedAt), 0x30);
    flipDrawn();
    w(at::PackedSegment) = w(at::PictureSegment);
    w(at::PackedAt) = 0;
    for (const auto plane : Screen::Planes) {
        const u16 buffer = w(at::BufferSegment);
        w(at::UnpackSegment) = buffer;
        w(at::UnpackSegment + 2) = 0;
        r = forCall(buffer);
        r.bx = 6;                              // unpack the next piece
        host->call(Host::Service, r);
        const u8 *from = segment(buffer);
        if (plane == Screen::Blue) {
            w(Words) = word(from[0], from[1]);
            w(Lines) = word(from[2], from[3]);
            from += 4;
        }
        for (u16 i = 0; i < w(Lines); i++, from += w(Words) * 2) s.put(plane, u16(w(Place) + i * Screen::Line), from, w(Words) * 2);
    }
    flipDrawn();
}

void Painter::nothingShown() { own.forgetModes(); }
void Painter::drawAll() {
    panel.forgetNumbers();
    own.forgetMaps();
    own.forgetView();
    panel.forgetThings();
    nothingShown();
    hidePointer();
    picture(10, 0);
    copyPages();
    setArea(0x6CC2);
    modes();
    allGauges();
    inventory();
    const u8 under = course.mapUnder;
    course.mapRedraw = 0xFFFF;
    Registers r = forCall(under);
    r.si = at::Creatures;
    host->call(0x76E8, r);                     // what the hero sees goes into his map
    course.mapUnder = under;
    hideMarkers();
    printSmall(at::saved::FloorName, 0x4A63);
    showPointer();
}

// ---- marks of the player's in the map

namespace {
u16 squareOnSmallMap(Painter &p) {
    const u8 across = u8(p.console.readX - 8), down = low(u16(p.console.readY - 0x100));
    return u16((across >> 3) * 32 + (down >> 3) + p.course.mapCorner);
}
u16 squareOnWholeMap(Painter &p) { return u16((u16(p.console.readX - 0xC0) & 0xFFF8) * 4 + (u16(p.console.readY - 0x48) >> 3)); }
}
bool Painter::mark(u16 square) {               // true: another one than before
    u8 &there = seen(square);
    const bool hero = course.mapRedraw == square;
    const u8 before = hero ? course.mapUnder : there, now = u8(self.marker | (before & 0x80));
    there = now;
    if (now == before) return false;
    if (hero) course.mapUnder = now;
    return true;
}
void Painter::markSmallMap() { if (mark(squareOnSmallMap(*this))) smallMap(); }
void Painter::markWholeMap() {
    if (!mark(squareOnWholeMap(*this))) return;
    hidePointer();
    wholeMap();
    smallMap();
    showPointer();
}
u8 Painter::markOfSmallMap() { return seen(squareOnSmallMap(*this)); }
u8 Painter::markOfWholeMap() { return seen(squareOnWholeMap(*this)); }
void Painter::chooseMarker() {
    const u16 y = console.readY;
    if ((console.readArea >> 8) & 4 || y < 0xEB || y > 0xFA) return;
    self.marker = u8(u16(console.readX - 0x10) >> 3);
    markerPointer(self.marker);
}
// The pointer changes over the map, and the row of marks comes instead of the name of the place.
void Painter::pointerOverMap(bool over, bool marks) {
    const u8 shape = over ? 0x10 : 0;
    if (console.pointerShape == shape) return;
    hidePointer();
    choosePointer(shape);
    if (marks && course.markerMode != over) {
        course.markerMode = over;
        if (over) showMarkers();
        else {
            hideMarkers();
            printSmall(at::saved::FloorName, 0x4A63);
        }
    }
    showPointer();
}

// ---- a thing carried by the pointer over a box: 32 x 32 dots, with what lies under it

void Painter::keepUnderThing(u16 x, u16 y) {
    items.hand.drawn = 1;
    keep(u16(y * Screen::Line + (x >> 3)), 2, 32);
}
void Painter::bringBackUnderThing() {
    if (!items.hand.drawn) return;
    items.hand.drawn = 0;
    bringBack();
}
void Painter::thingAt(u16 x, u16 y) {
    using s8 = std::int8_t;
    itemPicture(u16(0x120 + s8(b(u16(at::Items + low(items.hand.thing) * 16 + 1)))), u16(y * Screen::Line + (x >> 3)));
}
}
