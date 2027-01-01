// Shop, healer and prize exchange: a shopkeeper on the left, goods on the right, the hero's things below. See parlours.h; the card
// game, the reels and the maps are in games.cpp. What is bought, sold, mended and healed is decided by the rules (rules/shop.cpp).
#include "parlours.h"
#include "services.h"
#include "layers.h"
#include <cstdlib>
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    BoxSize = 0x30,
    WideNumber = at::DigitsEnd + 1,
    ShopAreas = 0x6DB4,
};
// What the map gives to the shop, copied from its code: portrait, name, talk, number of the texts, modes, goods.
enum Text : u16 { Lines = 0xF500, Cures = 0xF520, MedalLine = 0xF560, MedalName = 0xF562, GoldText = 0x7592, ModeTexts = 0x7B38, AskSell = 0x7524, AskBuy = 0x7538, AskPrize = 0x7561, PrizePrice = 0x844E };
enum Original : u16 { Talk = 0x41E6, OpenStore = 0xC800, CloseStore = 0xC887, TidyStore = 0xC8CB, Sell = 0xD0F6, Buy = 0xD14B, Sharpen = 0xD200, Hammer = 0xD2A0, Engrave = 0xD339, Deposit = 0xD3B7, Withdraw = 0xD3FB, Reclaim = 0xD475 };
constexpr u16 ModeLines = 0xCBE4;              // in the shop's program: what he says to each mode
constexpr u16 TalkPlace = 0x4398, NamePlace = 0x01E2, ShelfTop = 0x0C82, RowStep = 0x0A00;
constexpr u8 None = 0xFF, Endless = 0x7F, NoAnswer = 2, FirstBox = 0x61, LastBox = 0x68;
constexpr u32 FullPurse = 9999999;
enum Mode : u8 { Trade, StoreHere, StoreThere, Weapons, Armour, Runes };
enum GoOn : u16 { ShopBegins = 0xCA4B, ShopDone = 0xC7C5, HealerBegins = 0xC926, HealerDone = 0xC79F, ExchangeBegins = 0xC929, ExchangeDone = 0xC7A2, Silence = 0xC9F0, Poison = 0xCA6F, Blindness = 0xCAFA, Heal = 0xCB85, HealerAgain = 0xC92B };
}

// ---- what is said

void Parlour::blank(Blank kind) {
    p.onBothPages([&] {
        p.hidePointer();
        p.pen(0);
        const bool wide = kind == Blank::Wide;
        for (int i = 0; i < 0x68; i++) p.s.fill(Screen::Blue, u16((wide ? TalkPlace - 2 : TalkPlace) + i * Screen::Line), 0xFF, wide ? 36 : 32);
        p.penDone();
        if (kind != Blank::Short) p.clearMessage();
        p.course.messageLine = p.course.messageColumn = 0;
        p.course.messageScroll = 0;
        p.console.messageStays = 0;
        p.showPointer();
    });
}
void Parlour::lines(u8 line, Blank kind) {
    u16 text = p.w(u16(Lines + line * 2));
    u8 left = p.b(text++);
    if (p.course.messageOver) blank(kind);
    for (u16 place = TalkPlace; left; left--, place += 0x780) text = p.print(text, place).next;
    p.console.messageFrames = 0xB4;
    p.course.messageOver = 1;
}
void Parlour::quiet() { blank(Blank::Usual); }
void Parlour::say(u8 line) { lines(line, Blank::Usual); }
void Parlour::healerQuiet() { blank(Blank::Wide); }
void Parlour::healerSays(u8 line) { lines(line, Blank::Wide); }
void Parlour::exchangeQuiet() { blank(Blank::Short); }
void Parlour::exchangeSays(u8 line) { lines(line, Blank::Short); }

void Parlour::purse() {
    p.paper(0x7344, 10);
    p.b(WideNumber)++;
    const u16 shade = p.course.smallShade;
    p.course.smallShade = 0x000F;
    p.printSmall(GoldText, 0x7484);
    p.course.smallShade = shade;
    p.b(WideNumber)--;
}

// ---- opening and closing

void Parlour::loadTexts(u8 number) {
    p.w(at::MemberTexts + 4) = word(u8('0' + number / 10), u8('0' + number % 10));
    p.service(4, u16((p.data() - p.segment(0)) >> 4), at::ArchiveMain, at::MemberTexts, at::TextsAt, 0);
}
void Parlour::takeRecord(u16 record, u16 bytes) {
    constexpr u16 Head = state::Shop::RecordBytes;
    p.shop.take(&p.code(record));
    for (u16 i = Head; i < bytes; i++) p.named(u16(at::saved::Goods + i - Head)) = p.code(u16(record + i));
}

void Parlour::openRoom(u8 firstLine, void (Parlour::*contents)(), Blank kind) {
    B3_ROOM(true);
    p.setArea(ShopAreas);
    p.course.tintedBefore = p.course.tinted;
    p.course.tinted = 0;
    p.console.fadeStep = 8;
    p.fadeOut();
    p.hidePointer();
    p.picture(0x0B, 0);
    p.copyPages();
    p.talkPicture(at::MemberPortraits, p.shop.record.portrait);
    p.copyFromCode(p.shop.record.name);
    p.print(at::TextsAt, 0x0A20);
    p.nothingShown();
    arrows(0);
    (this->*contents)();
    p.choosePointer(0);
    p.showPointer();
    lines(firstLine, kind);
    p.newColours(at::SceneColours);
    p.console.fadeStep = 8;
    p.fadeIn();
}
void Parlour::roomAround() {                   // the shopkeeper and what the hero has
    p.putPicture(p.w(at::PictureSegment), 0, 0x1420, 8, 128);
    p.panel.forgetThings();
    p.inventory();
    purse();
}
void Parlour::shopOpens(const Registers &r) {
    B3_ROOM_KIND(Shop);
    loadTexts(p.code(u16(r.si + 5)));
    for (auto &t : p.items.shelves.goods) t.clear();
    work(OpenStore, 0, 0, p.shop.number);
    work(TidyStore, 0, 0);
    p.shop.listHere = at::saved::StoredHere;
    p.shop.listThere = at::saved::StoredThere;
    takeRecord(r.si, u16(p.code(u16(r.si + 7)) * 4 + 8));
    p.shop.record.goods = u8(B3_STOCKED(r.si, reinterpret_cast<u8 *>(p.items.shelves.goods), int(p.shop.record.goods)));
    p.shop.count = p.shop.record.goods;
    p.shop.list = at::saved::Goods;
    p.shop.talked = p.panel.button = p.shop.mode = 0;
    p.shop.firstShown = 0;
    p.shop.marked = None;
    p.course.smallShade = 0x010F;
    p.shop.musicOutside = p.b(at::MusicNow);
    const u8 music = p.shop.music;
    p.shop.music = 3;
    p.music(music, 0);
    openRoom(0, &Parlour::shopContents, Blank::Usual);
    const u16 before = p.stack;
    p.pushAll(r);
    p.goOnWith(ShopBegins, ShopDone, nullptr, u16(before - p.pushed));
}
void Parlour::shopContents() {
    forgetShelf();
    p.shelf();
    roomAround();
}
void Parlour::shopCloses() {
    p.fadeMusic(8);
    p.console.fadeStep = 8;
    p.fadeOut();
    p.newColours(at::MapColours);
    p.panel.button = 0;
    work(CloseStore, 0, 0, p.shop.number);
    closeRoom();
}
void Parlour::closeRoom() {
    below(2, &Painter::drawAll);
    p.clearMessage();
    p.music(p.shop.musicOutside, 0);
    p.course.tinted = p.course.tintedBefore;
    p.course.tintedBefore = 0;
    p.setArea(at::GameAreas);
}
void Parlour::healerOpens(const Registers &r) {
    B3_ROOM_KIND(Healer);
    loadTexts(p.code(u16(r.si + 5)));
    for (auto &t : p.items.shelves.goods) t.clear();
    takeRecord(r.si, 8);
    p.shop.count = p.shop.record.goods;
    p.shop.list = at::saved::Goods;
    p.shop.talked = p.panel.button = 0;
    p.shop.mode = p.shop.marked = None;
    p.course.smallShade = 0x010F;
    p.shop.musicOutside = p.b(at::MusicNow);
    p.music(p.shop.music, 0);
    openRoom(0, &Parlour::healerContents, Blank::Wide);
    const u16 before = p.stack;
    p.pushAll(r);
    p.goOnWith(HealerBegins, HealerDone, nullptr, u16(before - p.pushed));
}
void Parlour::healerContents() {
    u16 place = 0x0F02;
    for (u8 i = 0; i < p.shop.count; i++, place += RowStep) p.print(p.w(u16(Cures + i * 2)), place);
    roomAround();
}
void Parlour::healerCloses() {
    p.fadeMusic(8);
    p.console.fadeStep = 8;
    p.fadeOut();
    p.newColours(at::MapColours);
    p.panel.button = 0;
    closeRoom();
}
void Parlour::exchangeOpens(const Registers &r) {
    B3_ROOM_KIND(Prizes);
    loadTexts(p.code(u16(r.si + 5)));
    for (auto &t : p.items.shelves.goods) t.clear();
    takeRecord(r.si, u16(p.code(u16(r.si + 7)) * 4 + 8));
    p.shop.count = p.shop.record.goods;
    p.shop.list = at::saved::Goods;
    p.shop.talked = p.panel.button = 0;
    p.shop.mode = p.shop.marked = None;
    p.shop.firstShown = 0;
    p.course.smallShade = 0x010F;
    openRoom(0x28, &Parlour::exchangeContents, Blank::Short);
    const u16 before = p.stack;
    p.pushAll(r);
    p.goOnWith(ExchangeBegins, ExchangeDone, nullptr, u16(before - p.pushed));
}
void Parlour::exchangeContents() {
    forgetShelf();
    p.itemPicture(0x189, ShelfTop);
    p.print(p.w(MedalName), 0x0F06);
    exchangeShelf();
    roomAround();
    medals();
}
void Parlour::exchangeCloses() {
    p.console.fadeStep = 8;
    p.fadeOut();
    p.newColours(at::MapColours);
    p.course.tinted = p.course.tintedBefore;
    p.panel.button = 0;
    below(2, &Painter::drawAll);
    p.frameBelow(2);
    p.frameBelow(2);
    p.clearMessage();
    p.setArea(at::GameAreas);
    p.console.fadeStep = 8;
    p.fadeIn();
}

// ---- the panel between shopkeeper and goods

void Parlour::forgetShelf() { p.shop.forgetShelf(); }
void Parlour::arrows(u8 held) {                // bit 6 up, bit 7 down
    const u16 up = held & 0x40 ? 0x9E0 : 0x9E6, down = held & 0x80 ? 0x9E3 : 0x9E9;
    for (u16 i = 0; i < 3; i++) p.tile(u16(up + i), u16(0x7582 + i * 2));
    for (u16 i = 0; i < 3; i++) p.tile(u16(down + i), u16(0x758A + i * 2));
    buttons();
}
void Parlour::buttons() {
    static constexpr u16 Places[] = {0x169A, 0x231A, 0x2F9A, 0x16B2, 0x2332, 0x2FB2};
    u16 *seen = p.own.modes;
    for (u8 i = 0; i < 6; i++) {
        p.modePicture(*seen++, p.shop.record.modes >> i & 1 ? u16(0x9C8 + i * 4) : u16(0x9C4), Places[i], true);
        if (p.shop.mode == i) aroundButton(Places[i]);
    }
    const auto mode = [&](u16 picture, u16 place) {
        p.modePicture(*seen++, picture, place, p.console.shownX >= 0x1E0 && p.console.shownY > 0x128);
    };
    mode(p.panel.button == 1 ? 0x9AC : 0x9A8, 0x61C5);
    mode(0x9A0, 0x61C0);
    mode(0x9B0, 0x61CA);
}
void Parlour::aroundButton(u16 place) {
    p.hidePointer();
    const u16 left = u16(place % Screen::Line * 8), top = u16(place / Screen::Line);
    p.frame({left, top, u16(left + 31), u16(top + 31)}, 2);
    p.frame({u16(left + 1), u16(top + 1), u16(left + 30), u16(top + 30)}, 3);
    p.showPointer();
}
void Parlour::magnifier() {
    p.choosePointer(p.panel.button ^= 1);
    buttons();
}

// ---- the thing below the pointer

void Parlour::markRow(u8 row) {                // the same again takes it away
    constexpr int Bytes = 16;
    constexpr Screen::Plane Planes[] = {Screen::Blue, Screen::Red, Screen::Green};
    const u16 at = u16(0x0C81 + row * RowStep);
    const auto turn = [&](Screen::Plane plane, u16 place, u8 dots) { p.s.write(plane, place, u8(p.s.read(plane, place) ^ dots)); };
    p.hidePointer();
    for (const auto plane : Planes)
        for (int line = 0; line < 32; line++) {
            const u16 place = u16(at + line * Screen::Line);
            if (!line || line == 31) { for (int i = 0; i < Bytes; i++) turn(plane, u16(place + i), 0xFF); continue; }
            turn(plane, place, 0xA0);
            turn(plane, u16(place + Bytes - 1), 0x05);
        }
    p.showPointer();
}
bool Parlour::moveMark(u8 row, bool there) {   // true: another one, its name is to be printed
    const u8 before = p.shop.marked;
    if (there && row == before) return false;
    p.shop.marked = there ? row : None;
    if (before != None) {
        markRow(before);
        p.paperHere(NamePlace, 14);
    }
    if (there) markRow(row);
    return there;
}
void Parlour::nameOfThing(u16 slot) {
    p.w(at::MarkedName + 3) = p.w(u16(at::Items + (p.named(slot) & 0x7F) * 16 + 14));
    p.print(at::MarkedName, NamePlace);
}
void Parlour::markGoods(u8 area) {
    const u8 row = u8(area - 0x20), count = p.shop.count;
    const bool there = row <= 10 && row < count && row < u8(count - p.shop.firstShown);
    const u16 slot = u16(p.shop.list + u8(row + p.shop.firstShown) * 4);
    B3_SHELF(there ? slot : u16(0));
    if (moveMark(row, there)) nameOfThing(slot);
}
void Parlour::markPrize(u8 area) {
    const u8 row = u8(area - 0x20);
    B3_SHELF(row && row <= 10 && row <= p.shop.count ? u16(p.shop.list + u8(row - 1 + p.shop.firstShown) * 4) : u16(0));
    if (!moveMark(row, row <= 10 && row <= p.shop.count)) return;
    if (row) nameOfThing(u16(p.shop.list + u8(row - 1 + p.shop.firstShown) * 4));
    else p.print(p.w(MedalName), NamePlace);
}

// ---- the bag may show what is in one of the boxes

void Parlour::openBag(u8 box) {
    using Items = state::Items;
    state::Thing *const own = p.items.own;
    const u8 before = p.shop.openBox;
    p.shop.openBox = box;
    if (before >= 1 && before <= 4) {
        memcpy(own + Items::Boxes + (before - 1) * Items::InBox, own + Items::Bag + 3, BoxSize);
        if (box == before) box = 0;
    } else memcpy(p.shop.bag, own + Items::Bag, sizeof p.shop.bag);
    if (box) {
        memcpy(own + Items::Bag + 3, own + Items::Boxes + (box - 1) * Items::InBox, BoxSize);
        own[Items::Bag] = {u8(box + 0x64), 1, 0, 0};
        own[Items::Bag + 1].clear();
        own[Items::Bag + 2].clear();
    } else {
        memcpy(own + Items::Bag, p.shop.bag, sizeof p.shop.bag);
        p.shop.openBox = 0;
    }
    p.inventory();
}

// ---- the rest both have in common

void Parlour::sheet(Wait place) {
    p.w(at::MemberTexts + 4) = 0x3030;
    p.service(4, p.w(at::PictureSegment), at::ArchiveMain, at::MemberTexts, 0, 0);
    p.hidePointer();
    p.itemSheetText();
    p.showPointer();
    Painter::Pointer m;
    do {
        p.host->wait(place);
        m = p.readPointer();
    } while (m.still() || !m.pressed());
    p.hidePointer();
    p.bringBack();
    p.showPointer();
}
void Parlour::talkAbout(Blank kind) {
    p.hidePointer();
    blank(kind);
    work(Talk, 0, 0, 0x34);
    p.waitForClick();
    p.shop.talked = 1;
    blank(kind);
    p.showPointer();
}
void Parlour::leaveRoom(u8 line, Blank kind, bool bag) {
    B3_ROOM(false);
    p.slideButton(6);
    if (bag) openBag(0);
    p.waitCounter(10);
    lines(line, kind);
    p.console.frameTimer = 0x1E;
    p.host->until(Wait::FramesOver, [&] { return !p.console.frameTimer; });
}
// Work of the rules: BX the thing, DI what is known of its kind, AL a number.
void Parlour::work(u16 routine, u16 slot, u16 type, u8 number) {
    Registers r = p.forCall(number);
    r.bx = slot;
    r.di = type;
    if (routine == Talk) r.si = p.shop.record.talk;
    p.host->call(routine, r);
}
u32 Parlour::fullPrice(u16 slot, u16 type) {
    const u32 each = p.priceOf(p.named(slot), p.named(u16(slot + 2)));
    return p.b(u16(type + 2)) == None ? each : each * p.named(u16(slot + 1));
}
void Parlour::setPrice(u32 v) { p.course.price = v; }
bool Parlour::agreed(u16 text, Blank kind) {
    const u8 answer = p.question(text);
    blank(kind);
    return answer != NoAnswer;
}
void Parlour::shopThing(u16 slot, u16 place) { p.shelfItem(slot, p.named(slot), place); }
// One step: what stays moves as a picture, one thing is new.
void Parlour::scroll(bool down, u16 top, u16 lines, u8 rows, void (Parlour::*thing)(u16, u16)) {
    const u8 first = p.shop.firstShown;
#ifdef B3_LAYERS
    const bool smooth = layers::smoothShelf, turned = layers::shelfWheel, held = p.console.readArea >> 8 & 4;
    if (smooth && !turned && held && p.console.counter) return;              // the button stays down: a pause after the first one
#endif
    if (down ? static_cast<signed char>(first + rows) >= static_cast<signed char>(p.shop.count) : !p.shop.firstShown) return;
#ifdef B3_LAYERS
    if (smooth && p.shop.marked != None) {     // the frame around a thing does not slide
        moveMark(0, false);
        p.waitCounter(1);
    }
#endif
    const u16 now = u16(p.shop.firstShown + (down ? 1 : -1));
    p.shop.firstShown = now;
    p.console.counter = 2;
    p.hidePointer();
    arrows(down ? 0x80 : 0x40);
    p.keep(down ? u16(top + RowStep) : top, 7, lines);
    p.putPicture(p.w(at::BufferSegment), 6, down ? top : u16(top + RowStep), 7, lines);
    const u16 slot = u16(p.shop.list + now * 4 + (down ? (rows - 1) * 4 : 0)), place = down ? u16(top + (rows - 1) * RowStep) : top;
    p.clearShelfItem(place);
    (this->*thing)(slot, place);
#ifdef B3_LAYERS
    if (smooth) {
        constexpr u8 Usual = 6, Quick = 3, Pause = 14;
        layers::slide = {top / Screen::Line, rows * layers::SlideStep, turned && std::abs(layers::shelfWheel) > 1 ? Quick : Usual, down, layers::slide.number + 1};
        p.console.counter = u8(layers::slide.frames);
        p.showPointer();                       // it stays
        p.host->until(Wait::Counter, [&] { return !p.console.counter; });
        p.hidePointer();
        arrows(0);
        p.showPointer();
        if (!turned && !held) p.console.counter = Pause;
        return;
    }
#endif
    p.host->until(Wait::Counter, [&] { return !p.console.counter; });
    arrows(0);
    p.showPointer();
}

#ifdef B3_LAYERS
bool Parlour::wheel(u16 top, u16 lines, u8 rows, void (Parlour::*thing)(u16, u16)) {
    if (!layers::shelfWheel) return false;
    const u16 before = p.shop.firstShown;
    scroll(layers::shelfWheel > 0, top, lines, rows, thing);
    if (p.shop.firstShown == before) layers::shelfWheel = 0;   // the end of it
    else layers::shelfWheel -= layers::shelfWheel > 0 ? 1 : layers::shelfWheel < 0 ? -1 : 0;
    return p.shop.firstShown != before;
}
#endif

// ---- the shop

bool Parlour::shopLook() {
    if (p.course.messageOver && !p.console.messageFrames) {
        p.course.messageOver = 0;
        quiet();
    }
    const Painter::Pointer m = p.readPointer();
    const u8 a = m.area;
#ifdef B3_LAYERS
    if (!m.pressed() && wheel(ShelfTop, 0x120, 10, &Parlour::shopThing)) return true;
#endif
    if (!(m.buttons & 1)) {
        if (!(m.buttons & 2)) markGoods(a);
        else if (!(m.buttons & 8)) magnifier();
        return true;
    }
    switch (a) {
    case 0x30: markGoods(a); scroll(false, ShelfTop, 0x120, 10, &Parlour::shopThing); return true;
    case 0x31: markGoods(a); scroll(true, ShelfTop, 0x120, 10, &Parlour::shopThing); return true;
    case 0x32: leaveRoom(1, Blank::Usual, true); return false;
    }
    if (m.buttons & 4 || !a) return true;
    if (a <= 0x2A) clickOnShelf(u8(a - 0x20));
    else if (a == 0x33) magnifier();
    else if (a == 0x34) talkAbout(Blank::Usual);
    else if (a <= 0x45) chooseMode(u8(a - 0x40));
    else if (a >= 0x80 && a != 0xA1) clickInBag(u8(a - 0x80));
    return true;
}
void Parlour::chooseMode(u8 mode) {
    if (!(p.shop.record.modes >> (mode & 7) & 1)) return;
    const u16 text = p.w(u16(ModeTexts + mode * 2));
    if (p.panel.button) return p.message(text);       // the magnifier: what is this for
    const u8 before = p.shop.mode;
    if (mode == before) return;
    p.hidePointer();
    p.sound(0x1D04);
    p.shop.mode = mode;
    p.own.modes[before] = 0xFFFF;
    buttons();
    const auto show = [&](u16 list, u8 count, bool fromTop) {
        if (fromTop) p.shop.firstShown = 0;
        p.shop.list = list;
        p.shop.count = count;
        forgetShelf();
        p.shelf();
    };
    if (mode == StoreHere) show(p.shop.listHere, p.shop.countHere, true);
    else if (mode == StoreThere) show(p.shop.listThere, p.shop.countThere, true);
    else if (before == StoreHere || before == StoreThere) show(at::saved::Goods, p.shop.record.goods, false);
    say(p.code(u16(ModeLines + mode)));
    p.message(text);
    p.showPointer();
}
void Parlour::clickInBag(u8 number) {
    Registers r = p.forCall(number);
    service::recordOfSlot(p, r);
    const u16 slot = r.bx, type = r.di;
    p.course.sheetSlot = slot;
    p.course.sheetItem = type;
    if (p.panel.button) { if (p.namedPair(slot) != 0xFFFF) sheet(Wait::ShopSheet); return; }
    if (p.namedPair(slot) == 0xFFFF) return;
    const u8 thing = p.named(slot), kind = p.b(u16(type + 3)), uses = p.named(u16(slot + 1));
    if (thing >= FirstBox && thing <= LastBox) return openBag(u8((thing - FirstBox) % 4 + 1));
    const bool noWork = p.b(type) & 0x20 || p.b(u16(type + 2)) == None || uses == Endless;
    enum Line : u8 { Offer = 3, NotThis = 7, StoreFull = 0x0C, NoWeapon = 0x13, NoArmour = 0x19, NoRunes = 0x1C, HasRunes = 0x1D };
    switch (p.shop.mode) {
    case Trade: {
        if (p.b(type) & 0x20) return say(NotThis);
        u32 value = p.priceOf(thing, p.named(u16(slot + 2)));
        if (p.b(u16(type + 2)) != None) value *= uses == Endless ? 1 : uses;
        const u32 half = (value + 1) >> 1;
        setPrice(half + (half >> 1));          // three quarters
        say(Offer);
        if (agreed(AskSell, Blank::Usual)) work(Sell, slot, type, number);
        return;
    }
    case StoreHere: return p.shop.countHere >= 10 ? say(StoreFull) : work(Deposit, slot, type);
    case Weapons: return noWork || !(kind <= 2 || kind == 7 || kind == 8) ? say(NoWeapon) : work(Sharpen, slot, type);
    case Armour: return noWork || kind != 4 ? say(NoArmour) : work(Hammer, slot, type);
    case Runes: return noWork || kind > 8 ? say(NoRunes) : p.named(u16(slot + 2)) & 0x10 ? say(HasRunes) : work(Engrave, slot, type);
    }
}
void Parlour::clickOnShelf(u8 row) {
    const u8 count = p.shop.count, first = p.shop.firstShown;
    if (row >= count || row >= u8(count - first)) return;
    const u16 slot = u16(p.shop.list + u8(row + first) * 4), type = u16(at::Items + p.named(slot) * 16);
    p.course.sheetSlot = slot;
    p.course.sheetItem = type;
    if (p.panel.button) return sheet(Wait::ShopSheet);
    switch (p.shop.mode) {
    case Trade:
        setPrice(fullPrice(slot, type));
        say(3);
        if (agreed(AskBuy, Blank::Usual)) work(Buy, slot, type);
        break;
    case StoreHere: work(Withdraw, slot, type); break;
    case StoreThere: work(Reclaim, slot, type); break;
    }
}

// ---- the healer: each of his four services is a rule

u16 Parlour::healerLook() {
    if (p.course.messageOver && !p.console.messageFrames) {
        p.course.messageOver = 0;
        healerQuiet();
    }
    const Painter::Pointer m = p.readPointer();
    const u8 a = m.area, row = u8(a - 0x20);
    if (!(m.buttons & 1)) {
        const bool there = row <= 10 && row < p.shop.count;
        if (moveMark(row, there)) p.print(p.w(u16(Cures + row * 2)), NamePlace);
        return HealerAgain;
    }
    if (a == 0x32) { leaveRoom(8, Blank::Wide, false); return 0; }
    if (m.buttons & 4 || !a) return HealerAgain;
    static constexpr u16 Services[] = {Silence, Poison, Blindness, Heal};
    if (a <= 0x2A) return row < p.shop.count && row < 4 ? Services[row] : u16(HealerAgain);
    if (a == 0x34) talkAbout(Blank::Wide);
    return HealerAgain;
}

// ---- medals, and what one gets for them

bool Parlour::exchangeLook() {
    if (p.course.messageOver && !p.console.messageFrames) {
        p.course.messageOver = 0;
        exchangeQuiet();
    }
    const Painter::Pointer m = p.readPointer();
    const u8 a = m.area;
    constexpr u16 Top = ShelfTop + RowStep;    // the medals themselves stay above
#ifdef B3_LAYERS
    if (!m.pressed() && wheel(Top, 0x100, 9, &Parlour::exchangeThing)) return true;
#endif
    if (!(m.buttons & 1)) {
        if (!(m.buttons & 2)) markPrize(a);
        else if (!(m.buttons & 8)) magnifier();
        return true;
    }
    switch (a) {
    case 0x30: markPrize(a); scroll(false, Top, 0x100, 9, &Parlour::exchangeThing); return true;
    case 0x31: markPrize(a); scroll(true, Top, 0x100, 9, &Parlour::exchangeThing); return true;
    case 0x32: leaveRoom(0x29, Blank::Short, true); return false;
    }
    if (m.buttons & 4 || !a) return true;
    if (a <= 0x2A) clickOnPrize(u8(a - 0x20));
    else if (a == 0x33) magnifier();
    else if (a == 0x34) talkAbout(Blank::Short);
    else if (a >= 0x80 && a != 0xA1) {
        Registers r = p.forCall(u8(a - 0x80));
        service::recordOfSlot(p, r);
        const bool look = p.panel.button;
        if (look) { p.course.sheetSlot = r.bx; p.course.sheetItem = r.di; }
        const u8 thing = p.named(r.bx);
        if (p.namedPair(r.bx) == 0xFFFF) return true;
        if (look) sheet(Wait::PrizeSheet);
        else if (thing >= FirstBox && thing <= LastBox) openBag(u8((thing - FirstBox) % 4 + 1));
    }
    return true;
}
void Parlour::exchangeShelf() {
    u16 slot = u16(p.shop.firstShown * 4 + p.shop.list), *seen = p.shop.shelf, place = ShelfTop + RowStep;
    for (int i = 0; i < 9; i++, slot += 4, seen += 2, place += RowStep) {
        if (p.namedPair(slot) == seen[0] && p.namedPair(u16(slot + 2)) == seen[1]) continue;
        p.clearShelfItem(place);
        if (p.namedPair(slot) != 0xFFFF) exchangeThing(slot, place);
        seen[0] = p.namedPair(slot);
        seen[1] = p.namedPair(u16(slot + 2));
    }
}
void Parlour::exchangeThing(u16 slot, u16 place) {
    const u8 thing = p.named(slot) & 0x7F;
    p.panel.countInk = p.named(u16(slot + 2)) & 0x10 ? 0x020F : 0x070F;
    p.panel.countShade = 0x000F;
    p.emptySlot(place, 0);
    p.item(slot, thing, p.named(u16(slot + 1)), place);
    p.panel.countShade = 0x070F;
    p.course.smallInk = 0x070F;
    p.course.smallShade = 0x000F;
    const u32 price = fullPrice(slot, u16(at::Items + thing * 16));
    setPrice(price ? price : 1);
    p.b(WideNumber) = 1;
    p.printSmall(PrizePrice, u16(place + 0x3C5));
    p.b(WideNumber) = 0;
}
void Parlour::medals() {
    p.clearMessage();
    p.print(p.w(MedalLine), 0x75A6);
}
void Parlour::addMedals(u32 more) {
    u32 v = p.story.medals;
    v += more;
    if (v > FullPurse) v = FullPurse;
    p.story.medals = v;
}
void Parlour::clickOnPrize(u8 row) {
    if (!row) return buyMedals();
    if (--row >= p.shop.count) return;
    const u16 slot = u16(p.shop.list + u8(row + p.shop.firstShown) * 4), type = u16(at::Items + (p.named(slot) & 0x7F) * 16);
    p.course.sheetSlot = slot;
    p.course.sheetItem = type;
    if (p.panel.button) return sheet(Wait::PrizeSheet);
    setPrice(fullPrice(slot, type));
    exchangeSays(0x2B);
    if (agreed(AskPrize, Blank::Short)) takePrize(slot);
}
void Parlour::buyMedals() {
    constexpr u16 Bundle = 100;
    p.panel.button = 0;
    p.choosePointer(0);
    buttons();
    exchangeSays(0x2A);
    if (!agreed(AskPrize, Blank::Short)) return;
    const u32 gold = p.story.gold;
    if (gold < Bundle) return exchangeSays(0x2F);
    p.story.gold = gold - Bundle;
    addMedals(Bundle);
    purse();
    medals();
}
void Parlour::takePrize(u16 slot) {
    const u32 have = p.story.medals, price = p.course.price;
    if (have < price) return exchangeSays(0x2D);
    u16 to = at::Bag;
    const u16 end = at::Bag + 15 * 4;
    if (p.shop.openBox) to = at::BagBoxes;
    while (to < end && p.namedPair(to) != 0xFFFF) to += 4;
    if (to >= end) return exchangeSays(0x2E);
    p.namedPair(to) = p.namedPair(slot);
    p.namedPair(u16(to + 2)) = p.namedPair(u16(slot + 2));
    p.story.medals = have - price;
    p.inventory();
    medals();
    exchangeSays(0x2C);
}
}
