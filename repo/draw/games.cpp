// The card game, the three reels, the map of the area and the two test pages. See parlours.h. Pictures, tables, chances and texts are
// the programs' own data and are read where they lie in memory.
#include <algorithm>
#include <iterator>
#include "parlours.h"
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    MedalNumber = 0x7599, SmallNumber = 0x759F,
};
constexpr u8 None = 0xFF;
constexpr u32 FullPurse = 9999999;
}

// ---- pieces both games use

void Parlour::tiles(u16 first, u16 place, int count) { for (int i = 0; i < count; i++) p.solidTile(u16(first + i), u16(place + i * 2)); }
void Parlour::pause(u16 frames) {
    p.console.frameTimer = frames;
    p.host->until(Wait::FramesOver, [&] { return !p.console.frameTimer; });
}
void Parlour::click() { p.waitForClick(); }

// The picture is made of cells of 16 x 16 dots; only those that have changed are drawn, on the page that is not seen.
void Parlour::showCells(u16 place, int columns, int rows) {
    p.s.hold();
    p.console.hurried = 1;
    p.flipDrawn();
    p.s.release();
    const int shown = Scratch::shown(p.console.pageDrawn);
    u16 *cell = p.own.cells;
    for (int i = 0; i < columns; i++) {
        for (int k = 0; k < rows; k++, cell++) {
            const u16 number = *cell;
            if (number >= 0x100 && number == cell[shown]) continue;
            cell[shown] = number;
            p.tile(number, u16(place + i * 2 + k * 0x500));
        }
    }
}
void Parlour::swapPages() {
    p.console.pointerLeft = 1;
    p.drawPointerOnNext();
    p.flipShown();
    p.flipDrawn();
    p.erasePointer();
    p.flipDrawn();
    p.pointerMoved();
    p.console.hurried = 0;
    p.console.flipping = p.console.pointerLeft = 0;
}

// ---- cards. A card is its suit times 16 and its rank; 3F the joker; +40h while its back is up; FF no card

namespace cards {
enum Data : u16 { Shown = 0xD395, ShownHigh = 0xD397, Hand = 0xD399, Fifth = 0xD39D, Result = 0xD3B9, Jokers = 0xD3BD, OneSuit = 0xD3BF, InARow = 0xD3C1, MostAlike = 0xD3C3, OthersAlike = 0xD3C5, Pays = 0xD3C7, Deck = 0xD3DB, Taken = 0xD410 };
enum GoOn : u16 { Begin = 0xC9D7, Done = 0xC73B };
constexpr u8 Back = 0x40, Joker = 0x3F;
constexpr u16 Felt = 0x191, Keep = 0x170, KeepPressed = 0x174, StopPressed = 0x17C, KeepPlace = 0x48A4, StopPlace = 0x48AE;
}

void Parlour::cardsOpen(const Registers &r) {
    takeRecord(r.si, 8);
    loadTexts(p.shop.record.texts);
    p.panel.button = 0;
    p.shop.mode = p.shop.marked = None;
    p.course.gameNumber = p.shop.record.modes;
    p.course.smallShade = 0x010F;
    p.course.landLoaded = None;
    p.w(at::MemberShapes + 5) = 0x335A;
    p.service(4, p.w(at::FrameSegment), at::ArchiveMain, at::MemberShapes, 0, 0);
    table();
    const u16 before = p.stack;
    p.pushAll(r);
    p.goOnWith(cards::Begin, cards::Done, nullptr, u16(before - p.pushed));
}
void Parlour::table() {
    p.hidePointer();
    p.choosePointer(0);
    p.closeCover(1);
    p.clearMessage();
    tiles(0x158, 0x70BF, 8);
    tiles(0x168, 0x75BF, 8);
    medalPurse();
    felt(cards::Felt);
    p.talkPicture(0x8219, p.shop.record.portrait);
    for (int page = 0; page < 2; page++) {
        p.putPlanes(p.w(at::PictureSegment), 0, 0x514);
        p.flipDrawn();
    }
    p.newColours(at::SceneColours);
    p.showPointer();
    p.openCover(1);
    std::fill(p.own.cells + Scratch::FieldCells, std::end(p.own.cells), cards::Felt);
}
void Parlour::cardsClose() {
    p.hidePointer();
    tiles(0x150, 0x70BF, 8);
    tiles(0x160, 0x75BF, 8);
    p.panel.button = 0;
    p.clearMessage();
    p.closeCover(1);
    p.land(p.floor.land, p.floor.disk);
    p.own.forgetView();
    p.frameBelow(2);
    p.openCover(1);
    p.showPointer();
}
void Parlour::felt(u16 tile) {
    p.onBothPages([&] {
        const u8 *dots = p.tileDots(tile);
        u8 line[40];
        for (const auto plane : Screen::Planes)
            for (int i = 0; i < 16; i++, dots += 2) {
                for (int k = 0; k < 40; k++) line[k] = dots[k & 1];
                for (int k = 0; k < 11; k++) p.s.put(plane, u16(0x3214 + (i + k * 16) * Screen::Line), line, sizeof line);
            }
    });
}
void Parlour::medalPurse() {
    p.paper(0x7345, 9);
    const u16 shade = p.course.smallShade;
    p.course.smallShade = 0x000F;
    p.printSmall(MedalNumber, 0x7485);
    p.course.smallShade = shade;
}
void Parlour::bet() {
    p.hidePointer();
    p.onBothPages([&] { p.block({0x1B0, 0x128, 0x1CF, 0x137}, 0); });
    const u16 shade = p.course.smallShade;
    p.course.smallShade = 0x000F;
    p.printSmall(SmallNumber, 0x5DA7);
    p.course.smallShade = shade;
    p.showPointer();
}
void Parlour::button(u16 first, u16 place) {
    p.hidePointer();
    tiles(first, place);
    p.showPointer();
}
void Parlour::cardWindow() {
    p.hidePointer();
    p.window({0xB0, 0xD0, 0x1CF, 0x141});
    p.showPointer();
}
void Parlour::sayCards(u8 line) { lines(line, Blank::Usual); }
void Parlour::cardMessage(u8 line) {
    p.hidePointer();
    p.message(p.w(u16(0xF500 + line * 2)));
    p.showPointer();
}

// The dealer greets; the rules if they are wanted; the first five cards.
bool Parlour::cardsBegin() {
    enum : u16 { CardAreas = 0x70CA, AskRules = 0x7576 };
    p.setArea(CardAreas);
    cardWindow();
    const auto farewell = [&](u8 line) {
        sayCards(line);
        click();
        p.setArea(at::GameAreas);
        return false;
    };
    if (!u16(p.story.medals)) return farewell(0x23);
    sayCards(0x1E);
    const u16 x = p.console.readX, y = p.console.readY;
    p.console.readX = 0x150;
    p.console.readY = 0x164;
    const u8 answer = p.question(AskRules);
    p.console.readX = x;
    p.console.readY = y;
    if (answer == 1)
        for (u8 line = 0x1F; line <= 0x22; line++) { sayCards(line); click(); }
    p.hidePointer();
    felt(cards::Felt);
    tiles(0x1C8, 0x57B4);
    tiles(0x1D8, 0x5CB4);
    tiles(0x1E8, 0x61B4);
    tiles(cards::Keep, cards::KeepPlace);
    tiles(0x178, cards::StopPlace);
    bet();
    p.showPointer();
    deal();
    return true;
}
void Parlour::deal() {
    p.clearMessage();
    const u16 frames = p.console.frameCounter;
    for (int i = (low(frames) ^ high(frames)) | 4; i; i--) p.random();
    for (int i = 0; i < 16; i++) cw(u16(cards::Hand + i * 2)) = 0xFFFF;
    cw(cards::Shown) = 0;
    cw(cards::ShownHigh) = 0;
    shuffle();
    cw(cards::Shown) = 5;
    for (u16 i = 0; i < 5; i++) {
        u8 &card = p.code(u16(cards::Hand + i));
        if (card != None) continue;
        const u8 next = nextCard();
        p.console.frameTimer = 3;
        card = next | cards::Back;
        showCards();
        p.host->until(Wait::FramesOver, [&] { return !p.console.frameTimer; });
    }
    cardMessage(0x16);
    u16 most = p.shop.record.modes;
    if (p.story.medals < most) most = u16(p.story.medals);
    if (p.course.gameNumber == most) return;
    p.course.gameNumber = most;
    bet();
}
void Parlour::shuffle() {
    constexpr u8 Cards = 53;
    constexpr int Swaps = 1000;
    cw(cards::Taken) = 0;
    u8 *const deck = &p.code(cards::Deck);
    for (u8 suit = 0; suit < 4; suit++) for (u8 i = 0; i < 13; i++) deck[suit * 13 + i] = u8(suit * 16 + i);
    deck[Cards - 1] = cards::Joker;
    const auto any = [&] { return high(u16(low(p.random()) * Cards)); };
    for (int i = 0; i < Swaps; i++) {
        const u8 a = any(), b = any(), card = deck[b];
        deck[b] = deck[a];
        deck[a] = card;
    }
}
u8 Parlour::nextCard() {
    const u16 taken = cw(cards::Taken);
    cw(cards::Taken) = u16(taken + 1);
    return p.code(u16(cards::Deck + taken));
}
Parlour::Next Parlour::betLook() {
    p.random();
    const Painter::Pointer m = p.readPointer();
    if (m.buttons != 1) return Again;
    if (m.area == 6) {
        button(cards::StopPressed, cards::StopPlace);
        p.setArea(at::GameAreas);
        return Over;
    }
    if (m.area != 5) return Again;
    p.sound(0x1D04);
    p.console.frameTimer = 0x14;
    button(cards::KeepPressed, cards::KeepPlace);
    const u32 left = (p.story.medals) - p.course.gameNumber;
    p.story.medals = left;
    p.hidePointer();
    medalPurse();
    p.showPointer();
    exchangeCards();
    const u8 rank = u8(rankCards());
    cardMessage(rank ? rank : 0x17);
    button(cards::Keep, cards::KeepPlace);
    return Choose;
}
Parlour::Next Parlour::chooseLook() {
    p.random();
    const Painter::Pointer m = p.readPointer();
    if (m.buttons != 1) return Again;
    if (m.area == 1) {                         // a card is turned round: it will be exchanged
        p.console.frameTimer = 10;
        p.code(u16(cards::Hand + u8(u16(m.x - 0xB0) / 0x30))) ^= cards::Back;
        p.sound(0x1D04);
        showCards();
        p.host->until(Wait::FramesOver, [&] { return !p.console.frameTimer; });
        button(cards::Keep, cards::KeepPlace);
        return Again;
    }
    if (m.area != 5) return Again;
    p.sound(0x1D04);
    button(cards::KeepPressed, cards::KeepPlace);
    bool some = false;
    for (u16 i = 0; i < cw(cards::Shown); i++) {
        u8 &card = p.code(u16(cards::Hand + i));
        if (card & cards::Back) { card = None; some = true; }
    }
    if (some) exchangeCards();
    if (const u16 rank = rankCards(); !rank) cardMessage(0x15);
    else {
        cardMessage(u8(rank + 10));
        if (rank > 1) {
            addMedals(cw(u16(cards::Pays + (rank - 1) * 2)) * u32(p.course.gameNumber));
            p.sound(0x1F04);
            p.hidePointer();
            medalPurse();
            p.showPointer();
        }
    }
    click();
    p.sound(0x1D04);
    button(cards::Keep, cards::KeepPlace);
    if (p.story.medals) { deal(); return Bet; }
    cardWindow();
    sayCards(0x24);
    click();
    p.setArea(at::GameAreas);
    return Over;
}
// New ones for those given away, all are turned up, then the hand is put together, sorted and laid out again.
void Parlour::exchangeCards() {
    using namespace cards;
    const auto show = [&](u16 frames, u16 count) {
        p.console.frameTimer = frames;
        cw(Shown) = count;
        showCards();
    };
    const auto wait = [&] { p.host->until(Wait::FramesOver, [&] { return !p.console.frameTimer; }); };
    cw(Shown) = 5;
    for (u16 i = 0; i < 5; i++) {
        u8 &card = p.code(u16(Hand + i));
        if (card == None) {
            const u8 next = nextCard();
            p.console.frameTimer = 6;
            card = next | Back;
            showCards();
            wait();
        } else if (!(card & Back)) continue;
        p.console.frameTimer = 3;
        card &= u8(~Back);
        showCards();
        wait();
    }
    show(2, 6); wait();
    show(2, 10); wait();
    const u8 first = p.code(Hand);
    p.console.frameTimer = 4;
    p.code(Hand) = p.code(Fifth);
    cw(Shown) = 1;
    showCards();
    p.code(Hand) = first;
    wait();
    p.console.frameTimer = 2;
    cw(Shown) = 5;
    sortCards(false);
    sortCards(true);
    cw(Shown) = 10;
    showCards();
    wait();
    show(2, 6); wait();
    cw(Shown) = 5;
    showCards();
}
void Parlour::sortCards(bool byRank) {
    u8 *const hand = &p.code(cards::Hand);
    for (int n = cw(cards::Shown) - 1; n > 0; n--)
        for (int i = 0; i < n; i++)
            if (byRank ? (hand[i] & 15) >= (hand[i + 1] & 15) : hand[i] >= hand[i + 1]) { const u8 card = hand[i]; hand[i] = hand[i + 1]; hand[i + 1] = card; }
}
// What the hand is worth: 0 nothing, 1 one pair ... 10 the highest.
u16 Parlour::rankCards() {
    using namespace cards;
    const u8 *const hand = &p.code(Hand);
    const auto rank = [&](int i) { return u8(hand[i] & 15); };
    cw(Jokers) = p.code(Fifth) == Joker;
    const u16 jokers = cw(Jokers);
    sortCards(false);
    bool oneSuit = true;
    for (int i = 1; i <= 4 - jokers; i++) oneSuit = oneSuit && !((hand[i] ^ hand[0]) & 0x30);
    cw(OneSuit) = oneSuit;
    sortCards(true);

    // In a row: a gap of one may be filled by the joker; the lowest rank also stands above the highest.
    const auto inARow = [&] {
        u8 next = u8(rank(0) + 1), spare = u8(jokers), wraps = 1;
        for (int left = 4, i = 1; left; left--) {
            const u8 now = rank(i);
            if (now != next) {
                if (now == 15 || now == u8(next + 1)) {
                    if (now != 15) next++;
                    if (--spare) return false;
                    continue;
                }
                if (--wraps || next != 1) return false;
                const u8 gap = u8(now - next);
                next = now;
                if (gap == 9) { if (--spare) return false; continue; }
                if (gap != 8) return false;
            }
            i++;
            if (++next == 13) next = 0;
        }
        return true;
    }();
    cw(InARow) = inARow;

    u8 run = 0, most = 0, others = 0;          // cards of the same rank as the one before
    const auto over = [&] { if (run) { others = most; most = run; run = 0; } };
    for (int i = 1; i <= 4 - jokers; i++) if (rank(i) == rank(i - 1)) run++; else over();
    over();
    if (most < others) { const u8 v = most; most = others; others = v; }
    most = u8(most + jokers);
    cw(MostAlike) = most;
    cw(OthersAlike) = others;
    sortCards(false);

    u8 result;
    if (oneSuit && inARow) {
        u8 spare = u8(jokers);
        result = 10;
        for (const u8 wanted : {0, 9, 10, 11, 12}) {
            bool there = false;
            for (int i = 0; i < 5; i++) there = there || rank(i) == wanted;
            if (!there && --spare) { result = 8; break; }
        }
    } else if (oneSuit) result = 5;
    else if (inARow) result = 4;
    else if (!most) result = 0;
    else if (most == 4) result = 9;
    else if (most == 3) result = 7;
    else if (most == 2) result = others ? 6 : 3;
    else result = others ? 2 : 1;
    cw(Result) = result;
    sortCards(true);
    return result;
}
void Parlour::oneCard(u8 card, u16 *cell) {     // 4 x 3 cells
    if (card == None) return;
    const auto put = [&](const u16 (&parts)[12]) { for (int i = 0; i < 12; i++) cell[i / 3 + i % 3 * 20] = parts[i]; };
    const u8 suit = card >> 4, rank = card & 15;
    if (suit & 4) return put({0x186, 0x187, 0x188, 0x196, 0x197, 0x198, 0x196, 0x197, 0x198, 0x1A6, 0x1A7, 0x1A8});
    if (rank == 15) return put({0x10D, 0x10E, 0x10F, 0x11D, 0x11E, 0x11F, 0x12D, 0x12E, 0x12F, 0x13D, 0x13E, 0x13F});
    const u16 corner = u16(0x100 + rank + (suit & 1 ? 0x20 : 0)), sign = u16(0x140 + suit * 4);
    put({corner, 0x184, 0x185, sign, u16(sign + 1), 0x195, 0x193, u16(sign + 2), u16(sign + 3), 0x1A3, 0x1A4, u16(corner + 0x10)});
}
void Parlour::layCards() {
    std::fill_n(p.own.cells, Scratch::FieldCells, cards::Felt);
    const u16 count = cw(cards::Shown), step = count <= 5 ? 60 : count <= 7 ? 40 : 20;
    for (u16 i = 0; i < count; i++) oneCard(p.code(u16(cards::Hand + i)), p.own.cells + 35 + i * step);
}
void Parlour::showCards() {
    layCards();
    showCells(0x514, 20, 20);
    swapPages();
}

// ---- three reels. The interrupt turns them as far as their places say

namespace reels {
enum : u8 { Speed = 0x02, First = 0x04, Second = 0x06, Third = 0x08, SeenPlaces = 0x0A, State = 0x10 };       // notes of the map; three places each
enum Data : u16 { SeenMedals = 0xD04A, SeenWin = 0xD04E, Win = 0xD050, FreeGames = 0xD051, GamesLeft = 0xD052, Coins = 0xD053, Worth = 0xD054, WorthInAll = 0xD059, Order = 0xD05A, OrderLength = 0x23, Areas = 0xD0EC,
    LampPlaces = 0xD0C4, LampPicturesA = 0xD0D8, LampPicturesB = 0xD0E2, NoMedals = 0xD124, FreeTexts = 0xD161 };
constexpr u8 Special = 0x80;
constexpr u16 LeverUp = 0xDA34, LeverDown = 0xDC38, StopReady = 0xDE3C, StopPressed = 0xDF40, LeverPlace = 0x4B1A;
constexpr u16 StopPlaces[] = {0x4B20, 0x4B26, 0x4B2C};
}

void Parlour::reelsOpen() {
    p.closeCover(3);
    constexpr u16 Member = 0x8219;
    p.w(Member + 6) = 0x3530;
    p.b(at::ArchiveOfPictures) = p.floor.disk;
    p.b(at::ArchiveOfPictures + 7) = u8(p.floor.disk + '0');
    p.service(4, p.w(at::PictureSegment), at::ArchiveOfPictures, Member, 0, 0x8000);
    p.note(reels::Speed) = 10;
    for (u8 i = 0; i < 6; i += 2) { p.note(u8(reels::First + i)) = 0; p.note(u8(reels::SeenPlaces + i)) = 0xFFFF; }
    p.floor.notes[reels::State] = 0;
    p.hidePointer();
    p.darken(0x000F);
    p.putPlanes(p.w(at::PictureSegment), 0, 0x514);
    reelCounters();
    memcpy(p.data() + at::SceneColours, p.segment(p.w(at::PictureSegment)) + 0xC804, 0x30);
    p.newColours(at::SceneColours);
    drawReels();
    p.course.scene = 1;
    p.course.tinted = 1;
    p.floor.notes[reels::State] |= 1;
    p.waitFrame(Wait::ReelsShown);
    p.showPointer();
    p.openCover(3);
    for (u16 i = 0; i < 0x78; i++) p.b(u16(at::TextsAt + i)) = p.code(u16(reels::Areas + i));
    p.setArea(at::TextsAt);
}
void Parlour::reelsClose() {
    p.course.scene = None;
    p.course.tinted = 0;
    p.panel.button = 0;
    p.closeCover(3);
    p.course.landLoaded = p.course.shapesB = p.course.shapesC = None;
    const u8 disk = p.floor.disk;
    p.land(p.floor.land, disk);
    if (p.floor.creatures[1] != None) p.creaturesB(p.floor.creatures[1], disk);
    if (p.floor.creatures[2] != None) p.creaturesC(p.floor.creatures[2], disk);
    p.frameBelow(2);
    p.openCover(3);
    p.setArea(at::GameAreas);
}
// Three strips of pictures in memory, in the order of each reel; each stands there three times, one below the other.
void Parlour::drawReels() {
    const u8 *const pictures = p.segment(p.w(at::PictureSegment));
    u8 *const strips = p.segment(p.w(at::SegmentC));
    for (u16 reel = 0; reel < 3; reel++)
        for (u16 i = 0; i < reels::OrderLength; i++) {
            const u16 from = u16(static_cast<signed char>(p.code(u16(reels::Order + reel * reels::OrderLength + i))) * 0x80 + 0xC834), to = u16(reel * 0x3480 + i * 0x80);
            for (u16 part = 0; part < 3; part++)
                for (u16 k = 0; k < 0x80; k++) strips[u16(to + part * 0x1180 + k)] = pictures[u16(from + part * 0x600 + k)];
        }
}
void Parlour::light(u16 picture, u16 place) {
    p.hidePointer();
    p.putPlanes(p.w(at::PictureSegment), picture, place);
    p.showPointer();
}
void Parlour::tick() {                         // to the next step of the reels
    p.host->until(Wait::Walking, [&] { return !p.console.walkCounter; });
    p.console.walkCounter = 1;
}
void Parlour::reelCounters() {
    p.hidePointer();
    const u16 ink = p.course.smallInk, medalsNow = u16(p.story.medals), medalsHigh = u16(p.story.medals >> 16);
    if (cw(reels::SeenMedals + 2) != medalsHigh || cw(reels::SeenMedals) != medalsNow) {
        cw(reels::SeenMedals) = medalsNow;
        cw(reels::SeenMedals + 2) = medalsHigh;
        p.blockOfWords(0x5B1E, 4, 10, 1, 0x0F);
        p.printSmall(MedalNumber, 0x5B1E);
        p.course.smallInk = 0x070F;
    }
    const int win = static_cast<signed char>(p.code(reels::Win));
    if (cw(reels::SeenWin) != u16(win)) {
        cw(reels::SeenWin) = u16(win);
        if (win < 0) p.course.smallInk = 0x020F;
        p.course.gameNumber = u16(win < 0 ? -win : win);
        p.blockOfWords(0x4225, 2, 10, 1, 0x0F);
        p.printSmall(SmallNumber, 0x4226);
    }
    p.course.smallInk = ink;
    p.showPointer();
}
void Parlour::lamps(u8 which) {                // one bit for each of the five lines; 80h: dark
    for (u8 i = 0; i < 5; i++) if (which >> i & 1) lamp(i, which & 0x80);
}
void Parlour::lamp(u8 number, bool dark) {
    p.hidePointer();
    const auto entry = [&](u16 table) { return u16(cw(u16(table + number * 2))); };
    const u16 off = dark ? 0x84 : 0;
    p.putPlanes(p.w(at::PictureSegment), u16(entry(reels::LampPicturesA) + off), entry(reels::LampPlaces));
    p.putPlanes(p.w(at::PictureSegment), u16(entry(reels::LampPicturesB) + off), entry(reels::LampPlaces + 10));
    p.showPointer();
}
void Parlour::blinkText(u16 text, u8 frame) {
    p.hidePointer();
    p.messageFromCode(text);
    p.console.walkCounter = 0x78;
    bool on = false;
    do {
        p.host->until(Wait::TextBlinks, [&] { return u8(p.console.frameCounter) != frame; });
        frame = u8(p.console.frameCounter);
        p.blinkMessage(on = !on);
    } while (p.console.walkCounter);
    p.blinkMessage(false);
    p.clearMessage();
    p.showPointer();
}
void Parlour::freeGames() {                    // how many are left
    p.course.gameNumber = p.code(reels::GamesLeft);
    p.blockOfWords(0x1B14, 1, 10, 1, 0x0F);
    p.printSmall(SmallNumber, 0x1B13);
}
void Parlour::reelsReady() {
    p.code(reels::Coins) = 0;
    if (!p.code(reels::FreeGames)) return;
    p.hidePointer();
    if (p.code(reels::GamesLeft)) {
        freeGames();
        p.showPointer();
        p.code(reels::GamesLeft)--;
        return;
    }
    u8 *const buffer = p.segment(p.w(at::BufferSegment));
    memcpy(buffer, buffer + 0x4000, 0x4000);
    p.bringBack();
    p.showPointer();
    p.code(reels::FreeGames) = 0;
    p.floor.notes[reels::State] &= 0xFD;
    p.w(at::SoundWanted) = 0x1E00;
    p.console.walkCounter = 0xB4;
    p.host->until(Wait::Walking, [&] { return !p.console.walkCounter; });
    memset(p.console.allColours, 0, 3);
}
Parlour::Next Parlour::reelsLook(u8 frame) {
    const Painter::Pointer m = p.readPointer();
    const u8 a = !m.still() && m.buttons & 1 ? m.area : 0;
    u8 &coins = p.code(reels::Coins);
    if (a == 1) {
        const u32 v = (p.story.medals) + coins;
        p.story.medals = v;
        return Over;
    }
    if (a == 2) {
        if (static_cast<short>(u16(p.story.medals)) <= 0) { blinkText(reels::NoMedals, frame); return Again; }
        p.w(at::SoundWanted) = 0x0700;
        p.story.medals = (p.story.medals & 0xFFFF0000) | u16(p.story.medals - 1);
        coins++;
        reelCounters();
        if (coins != 3) {
            if (coins == 1) light(reels::LeverUp, reels::LeverPlace);
            lamps(coins == 1 ? 0x01 : 0x06);
            return Again;
        }
        lamps(0x18);
        p.console.walkCounter = 8;
        p.host->until(Wait::Walking, [&] { return !p.console.walkCounter; });
    } else if (a != 3 || !coins) return Again;
    spin();
    judge();
    p.showPointer();
    return Bet;
}
void Parlour::spin() {
    using namespace reels;
    const auto turn = [&](u16 first, u16 second, u16 third) {
        p.note(First) += u16(-first);
        p.note(Second) += u16(-second);
        p.note(Third) += u16(-third);
    };
    p.hidePointer();
    light(LeverDown, LeverPlace);
    p.w(at::SoundWanted) = 0x1100;
    p.console.frameTimer = 0x3C;
    for (u16 speed = 1;;) {                    // faster and faster
        tick();
        turn(speed >> 1, speed >> 1, speed >> 1);
        if (++speed < 0x15) continue;
        speed = 0x14;
        if (!p.console.frameTimer) break;
    }
    for (const u16 place : StopPlaces) light(StopReady, place);

    // Each stops at a click, or by itself after a while: on to the next picture, slower and slower, and a little back.
    for (int reel = 0; reel < 3; reel++) {
        const u8 at = u8(First + reel * 2);
        const auto step = [&](u16 way) {
            tick();
            const u16 speed = p.note(Speed);
            turn(reel == 0 ? way : 0, reel == 1 ? way : reel < 1 ? speed : 0, reel == 2 ? way : speed);
        };
        for (int left = reel ? 480 : 600;;) {
            step(u16(p.note(Speed) + (reel == 2)));
            if (!--left) break;
            const Painter::Pointer m = p.readPointer();
            if (!m.still() && m.buttons & 1) break;
        }
        p.w(at::SoundWanted) = 0x2A00;
        light(StopPressed, StopPlaces[reel]);
        while ((p.note(at) & 0x1F) > 13) step(p.note(Speed));
        u16 way = u16((p.note(at) & 0x1F) + 0x20), speed = 9;
        for (; way > speed; speed--) { way = u16(way - speed); step(speed); }
        step(u16(way + 2));
        step(0xFFFF);
        step(0xFFFF);
    }
}
u8 Parlour::lineWorth(u8 a, u8 b, u8 c) {      // FE and FF: free games
    for (u8 *v : {&a, &b, &c}) if (*v > 8) *v -= 4;
    if (p.code(reels::FreeGames)) return a == b || a == c || b == c ? 15 : 0;
    static constexpr u8 Three[] = {0xFF, 0xFE, 15, 15, 12, 12, 10, 10};
    if (a == b && a == c) return a < 8 ? Three[a] : 6;
    if (a != b) return a == 8 ? 2 : 0;
    return a == 8 ? 4 : !a && c == 6 ? 0xF1 : 0;           // the last one costs fifteen
}
// What each line is worth, and all together; 80h: free games.
void Parlour::countLines() {
    using namespace reels;
    const auto picture = [&](int reel, int row) { return p.code(u16(Order + reel * OrderLength + ((p.note(u8(First + reel * 2)) & 0x3FF) >> 5) + row)); };
    u8 &all = p.code(WorthInAll);
    all = 0;
    for (u16 i = 0; i < 5; i++) p.code(u16(Worth + i)) = 0;
    static constexpr u8 Rows[5][3] = {{1, 1, 1}, {0, 0, 0}, {2, 2, 2}, {0, 1, 2}, {2, 1, 0}};
    const u8 coins = p.code(Coins);
    for (u16 i = 0; i < (coins == 1 ? 1 : coins == 2 ? 3 : 5); i++) {
        const u8 worth = lineWorth(picture(0, Rows[i][0]), picture(1, Rows[i][1]), picture(2, Rows[i][2]));
        if (worth >= 0xFE) {
            all = Special;
            p.code(GamesLeft) = worth == 0xFF ? 30 : 15;
            break;
        }
        p.code(u16(Worth + i)) = worth;
        all += worth;
    }
}
void Parlour::judge() {
    using namespace reels;
    lamps(0x9F);
    countLines();
    const u8 all = p.code(WorthInAll);
    if (all == Special) {
        constexpr u16 Place = 0x0AB8;
        p.keep(Place, 16, 64);
        u8 *const buffer = p.segment(p.w(at::BufferSegment));
        memcpy(buffer + 0x4000, buffer, 0x4000);
        p.blockOfWords(Place, 16, 64, 1, 0x0F);
        struct Line { u16 text, place; };
        for (const Line l : {Line{0xD161, 0x0ABA}, {0xD17F, 0x0FB9}, {0xD19F, 0x14B9}, {0xD1BF, 0x19B8}}) {
            p.copyFromCode(l.text);
            p.print(at::TextsAt, l.place);
        }
        freeGames();
        p.code(FreeGames) = 1;
        p.floor.notes[State] |= 2;
        p.w(at::SoundWanted) = 0x2600;
        return;
    }
    u8 won = 0;
    for (u16 i = 0; i < 5; i++) won |= u8((p.code(u16(Worth + i)) != 0) << i);
    pause(10);
    if (!won) { p.w(at::SoundWanted) = 0x2400; return; }
    p.w(at::SoundWanted) = 0x1500;
    lamps(won);
    signed char left = static_cast<signed char>(all);
    p.code(Win) = all;
    reelCounters();
    p.console.frameTimer = 0x78;
    do {                                       // the lamps blink, the medals come one by one
        p.console.walkCounter = 9;
        lamps(won ^= 0x80);
        if (p.console.frameTimer <= 0x3C && left) {
            if (left > 0) { left--; addMedals(1); }
            else {
                left++;
                const u32 have = p.story.medals, now = have ? have - 1 : 0;
                p.story.medals = now;
            }
            p.code(Win) = u8(left);
            reelCounters();
            p.w(at::SoundWanted) = 0x1F00;
        }
        p.host->until(Wait::Walking, [&] { return !p.console.walkCounter; });
    } while (left || p.console.frameTimer);
    lamps(won | 0x80);
}

// ---- the map of the area: parts of it for each map that has been visited; the marks on it tell what is there

namespace area {
enum Data : u16 { HeroCell = 0xCB78, Left = 0xCB7A, MostLeft = 0xCB7C, Second = 0xCB7E, Parts = 0xCB7F, Lists = 0xCC7F, Squares = 0xCFB9, Names = 0xD031 };
enum : u16 { Tiles = 0x400, SecondLayer = 0x800, HeroTile = 0x41F, FirstButton = 0x4E5, SecondButton = 0x50D, ButtonPlace = 0x61B0 };
constexpr u16 Maps = 60;
}

void Parlour::areaOpens() {
    p.hidePointer();
    p.closeCover(1);
    p.course.tintedBefore = p.course.tinted;
    p.course.tinted = 0;
    for (int page = 0; page < 2; page++) { p.darken(0x000F); p.flipDrawn(); }
    p.console.onePageOnly = 0xFFFF;
    p.course.shapesA = p.course.shapesB = None;
    p.w(at::MemberShapes + 5) = 0x325A;
    p.service(4, p.w(at::SegmentB), at::ArchiveMain, at::MemberShapes, 0, 0);
    const u16 buffer = p.w(at::BufferSegment);
    p.w(at::UnpackSegment) = buffer;
    p.w(at::UnpackAt) = 0;
    p.service(6, buffer, 0, 0, 0, 0);
    p.service(6, buffer, 0, 0, 0, 0);
    memcpy(p.data() + at::SceneColours, p.segment(p.w(at::PackedSegment)) + p.w(at::PackedAt), 0x30);
    p.tileKinds(area::Tiles, 0x200);
    p.newColours(at::SceneColours);
    areaMarks();
    const u16 part = u16(p.course.areaNumber * 4);
    cw(area::Left) = p.code(u16(area::Parts + part));
    u8 &most = p.self.areaSeen;
    if (const u8 here = p.code(u16(area::Parts + 1 + part)); here > most) most = here;
    cw(area::MostLeft) = most;
    cw(area::HeroCell) = u16(cw(u16(area::Parts + 2 + part)));
    showArea();
    areaFrame();
    p.openCover(1);
    p.showPointer();
}
// The second layer has the marks: three cells below each other for each map visited, and single ones.
void Parlour::areaMarks() {
    const u16 marks = u16(p.w(at::BufferSegment));
    u8 *const cells = p.segment(marks) + area::SecondLayer;
    for (int i = 0; i < 0x400; i++) { cells[i * 2] = 0xFF; cells[i * 2 + 1] = 0; }
    for (u16 map = 0; map < area::Maps; map++) {
        if (!p.story.visited[map] && map != p.course.areaNumber) continue;
        u8 &most = p.self.areaSeen;
        if (const u8 part = p.code(u16(area::Parts + 1 + map * 4)); part >= most) most = part;
        u16 list = cw(u16(area::Lists + map * 2));
        const auto next = [&] { return p.code(list++); };
        bool first = true;
        for (u8 column = next(); !(column & 0x80); column = next(), first = false) {
            const u16 cell = u16((column * 16 + static_cast<signed char>(next())) * 2);
            for (u16 i = 0; i < (first ? 3 : 1); i++) cells[u16(cell + i * 0x20)] = next();
        }
    }
}
void Parlour::showArea() {
    const bool second = p.code(area::Second);
    const u16 left = cw(area::Left), hero = cw(area::HeroCell);
    const u8 *const from = p.segment(p.w(at::BufferSegment)) + u16(left << 5);
    for (int i = 0; i < 0x140; i++) {
        u16 tile = u16(word(from[i * 2], from[i * 2 + 1]) + area::Tiles);
        const u16 mark = word(from[area::SecondLayer + i * 2], from[area::SecondLayer + i * 2 + 1]);
        if (second && mark != 0xFF) tile = p.merge(tile, u16(mark + area::Tiles));
        p.own.cells[i] = tile;
    }
    if (const u16 column = u16(high(hero) - left); high(hero) >= left && column < 20) {
        u16 &cell = p.own.cells[column * 16 + low(hero)];
        cell = p.merge(cell, area::HeroTile);
    }
    p.course.newTiles = 0;
    showCells(0x0F14, 20, 16);
    tiles(second ? area::SecondButton : area::FirstButton, area::ButtonPlace, 2);
    if (p.console.pointerHidden) {
        if (!p.course.pictureHeld) p.flipShown();
        p.console.hurried = 0;
        return;
    }
    p.waitFrame(Wait::AreaShown);
    swapPages();
}
void Parlour::areaFrame() {
    p.console.onePageOnly = 0;
    tiles(0x40C, 0x61A4);
    tiles(area::FirstButton, area::ButtonPlace, 2);
    p.console.onePageOnly = 0xFFFF;
}
bool Parlour::areaLook() {
    const Painter::Pointer m = p.readPointer();
    if (m.still()) return true;
    if (!(m.buttons & 2)) {
        if (!(m.buttons & 1)) return true;
        if (m.y >= 0x130) areaScroll(m.x, m.y);
        else areaClick(m.x >> 4, m.y >> 4);
        return true;
    }
    p.hidePointer();
    p.closeCover(1);
    p.console.onePageOnly = 0;
    p.clearMessage();
    p.course.tinted = p.course.tintedBefore;
    p.newColours(at::MapColours);
    const u8 disk = p.floor.disk;
    if (p.floor.creatures[0] != None) p.creaturesA(p.floor.creatures[0], disk);
    if (p.floor.creatures[1] != None) p.creaturesB(p.floor.creatures[1], disk);
    p.darken(0x000F);
    p.frameBelow(2);
    p.openCover(1);
    p.showPointer();
    return false;
}
void Parlour::areaClick(u16 x, u16 y) {        // the name of a map, if he knows it
    if (x < 10 || x >= 30 || y < 3 || y >= 21) return;
    const u16 square = word(u8(x - 10 + cw(area::Left)), u8(y - 3));
    for (u16 i = 0; i < area::Maps; i++) {
        if (cw(u16(area::Squares + i * 2)) != square) continue;
        if (square != cw(u16(area::Squares + p.course.areaNumber * 2)) && !p.story.visited[i]) return;
        p.console.onePageOnly = 0;
        p.messageFromCode(u16(area::Names + i * 16));
        p.console.onePageOnly = 0xFFFF;
        return;
    }
}
void Parlour::areaScroll(u16 x, u16 y) {       // goes on while the button is held
    const auto click = [&] {
        if (y < 0x138 || y > 0x148 || x < 0xA0) return;
        const u16 field = u16(x - 0xA0) >> 4, now = cw(area::Left), most = cw(area::MostLeft);
        u16 left = now;
        if (field == 14 || field == 15) { p.code(area::Second) ^= 1; return showArea(); }
        if (field == 8 || field == 9) left = now ? u16(now - 1) : u16(0);
        else if (field == 10 || field == 11) left = now + 1 > most ? most : u16(now + 1);
        if (left == now) return;
        cw(area::Left) = left;
        showArea();
    };
    p.console.counter = 0x14;
    click();
    for (Wait place = Wait::AreaHeld;; place = Wait::AreaGoesOn) {
        do {
            p.host->wait(place);
            const Painter::Pointer m = p.readPointer();
            x = m.x;
            y = m.y;
            if (place == Wait::AreaHeld ? !m.buttons : !(m.buttons & 1)) return;
        } while (p.console.counter);
        p.console.counter = 3;
        click();
    }
}

// ---- pages for tests

namespace test {
enum Data : u16 { StoryText = 0xC76C, MusicText = 0xC81A };
enum : u16 { Digits = 0x82C2 };
enum GoOn : u16 { Story = 0xC721, Music = 0xC7D2 };
}

void Parlour::gridCell(u16 text, u16 place) {
    p.w(test::Digits) = text;
    p.print(test::Digits, place);
    p.frameSized(u16(place - 0x50), 0x80, 16, 16, 7, 0x0F);
}
void Parlour::storyGrid() {
    p.darken(0x000F);
    p.course.textColour = 5;
    for (u16 row = 0; row < 16; row++)
        for (u16 i = 0; i < 16; i++) gridCell(word(' ', u8('0' + (p.namedPair(u16(at::StoryNotes + row * 2)) >> i & 1))), u16(0x0F18 + row * 0x500 + i * 2));
    p.course.textColour = 7;
}
void Parlour::musicGrid() {
    p.darken(0x000F);
    p.course.textColour = 5;
    for (u16 row = 0; row < 6; row++)
        for (u16 i = 0; i < 16; i++) { const u8 n = u8(row * 16 + i); gridCell(word(u8('0' + n / 10), u8('0' + n % 10)), u16(0x2818 + row * 0x500 + i * 2)); }
    p.course.textColour = 7;
}
u16 Parlour::testOpens(u8 page) {
    if (page > 1) return 0;
    if (!page) {
        // The page takes some calls out of MAIN, so that the game leaves the music alone.
        for (const u16 at : {0x13A9, 0x13AA, 0x13AB, 0xACA2, 0xAD06, 0xADA3, 0xADC4}) p.code(at) = 0x90;
        p.console.onePageOnly = 1;
        p.b(at::Quiet) = 1;
        p.hidePointer();
        musicGrid();
        p.messageFromCode(test::MusicText);
        p.showPointer();
        return test::Music;
    }
    p.console.onePageOnly = 1;
    p.hidePointer();
    storyGrid();
    p.showPointer();
    p.messageFromCode(test::StoryText);
    return test::Story;
}
bool Parlour::storyLook() {
    const Painter::Pointer m = p.readPointer();
    if (m.still() || !m.pressed()) return true;
    if (m.buttons & 2) {
        p.console.onePageOnly = 0;
        p.statusFrames();
        p.clearMessage();
        return false;
    }
    const u16 x = u16(m.x - 0xC0) >> 4, y = u16(m.y - 0x30) >> 4;
    if (x > 15 || y > 15) return true;
    u8 mask;
    u16 place;
    p.flag(u16(y * 16 + x), mask, place);
    p.b(place) ^= mask;
    p.hidePointer();
    storyGrid();
    p.showPointer();
    return true;
}
bool Parlour::musicLook() {
    const Painter::Pointer m = p.readPointer();
    if (m.still() || !m.pressed()) return true;
    if (m.buttons & 2) {
        p.console.onePageOnly = 0;
        p.b(at::Quiet) = 0;
        p.statusFrames();
        p.clearMessage();
        return false;
    }
    const u16 x = u16(m.x - 0xC0) >> 4, y = u16(m.y - 0x80) >> 4;
    if (x <= 15 && y <= 5) p.music(u8(y * 16 + x), 0);
    return true;
}
}
