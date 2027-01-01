// The endings: what became of each hero, five memories of the way, a page of numbers.
#include "endings.h"
#include "program.h"

namespace films {

namespace {
constexpr u16 Colours = FilmData::Palette, White = FilmData::PaletteA;
constexpr auto Pictures = Archive::Ending;
constexpr u16 PictureAt = 0x1913, HalfPlane = 0x3E8;
}

void Endings::play(u8 hero) {
    switch (hero) {
    case 0xFF: break;
    case 0: ares(); break;
    case 1: second(); break;
    case 2: third(); break;
    case 3: fourth(); break;
    default: others(hero);
    }
}

void Endings::onlyNumbers(u8 hero) {
    fadeMusic(4);
    musicEnds();
    Film::play(47, 7);
    if (hero == 0xFF) return;
    d.word(0xBFE) = u16(0x3405 + hero * 16);
    statistics(u8(hero + 80), hero < 4 ? 0x667 : 0x25AE, false);
    click();
}

// ---- parts that all have

void Endings::farewell() {
    memset(d.at(White), 15, PaletteSize);
    bright();
    setPalette(White);
    d.timer = 90;
    picture(Pictures, 23, d.blockB);
    clearBoth();
    drawPicture(0x1F61);
    timerEnds();
    f.special = Candles;
    f.glowPace = 10;
    f.glowAt = 0;
    f.glowWait = 0;
    blendTo(Colours, 2);
    blendEnds();
    start(FilmData::Special);
    d.timer = 240;
    picture(Pictures, 0, d.blockB);
    otherPage();
    clearPage();
    drawBlock(d.picture, HalfPlane, 0x1F40, 0x3E94, 20, 200);
    timerEnds();
    d.fadeStep = 8;
    stop(FilmData::Special);
    fadeOutNow();
    otherPage();
    clearPage();
    drawBlock(d.picture, HalfPlane, 0x1F40, 0x3E94, 20, 200);
    setPalette(Colours);
    scroll(4000, 0x12C0);
    fadeIn(8);
    fadesEnd();
    f.special = DownByLine2;
    rollDown(20, HalfPlane, 0x1F40, 0x3E94, 101, 4);
}

void Endings::showNow() {
    takePalette();
    unpackPicture(d.blockB);
    pictureOnPage(PictureAt);
    setPalette(Colours);
    showOtherPage();
    start(FilmData::FadeIn);
    fadesEnd();
}
void Endings::tell(u8 number, u16 before, u16 after, u16 text) {
    d.timer = before;
    picture(Pictures, number, d.blockB);
    pictureOnPage(PictureAt);
    timerEnds();
    changeOver();
    d.timer = after;
    timerEnds();
    narrate(text);
}
// The one after the memories comes with the last song.
void Endings::lastPicture(u8 number, u16 after, u16 text) {
    d.timer = 420;
    load(Pictures, number);
    musicEnds();
    timerEnds();
    d.timer = 60;
    takePalette();
    unpackPicture(d.blockB);
    fadeOut();
    fadesEnd();
    wordsBelow = true;
    pictureOnPage(PictureAt);
    timerEnds();
    setPalette(Colours);
    showOtherPage();
    Film::play(47, 7);
    start(FilmData::FadeIn);
    fadesEnd();
    if (after) { d.timer = after; timerEnds(); }
    narrate(text);
}

void Endings::memory() {
    Memories::play(0xC486);
    fadesEnd();
    wordsBelow = false;                            // so it can be shown larger
    picture(Pictures, bookPage(), d.blockB);       // the page of the book about it
    pictureOnPage(PictureAt);
    setPalette(Colours);
    showOtherPage();
    start(FilmData::FadeIn);
}
void Endings::memories(u16 first, const MemoryAt (&later)[4]) {
    loadLetters();
    makeLetters();
    f.special = WordsAppear;
    prepare(first);
    fadeMusic(4);
    fadeOut();
    fadesEnd();
    clearBoth();
    musicEnds();
    Film::play(42, 7);
    setPalette(Colours);
    fadeIn();
    memory();
    for (const MemoryAt &m : later) {
        prepare(m.stage);
        musicAt(m.clock);
        fadeOut();
        fadesEnd();
        clearBoth();
        setPalette(Colours);
        fadeIn();
        memory();
    }
}
void Endings::makeLetters() {
    const u8 set = d.byte(0x6491) = 99;
    d.byte(memory::MemberMap + 3) = u8('0' + set / 10);
    d.byte(memory::MemberMap + 4) = u8('0' + set % 10);
    d.byte(memory::ArchiveOfPictures) = 7;
    d.byte(0x3328) = '7';
    service(Service::LoadFile, {.ax = DataSegment, .cx = 0x1800, .dx = 0x3321, .si = 0x33B4, .di = 0xC00});
}

void Endings::pageOfBook(u8 number, u16 at, bool second) {
    d.timer = 600;
    load(Pictures, number);
    takePalette();
    if (second) {                                  // it lies behind the first one
        unpackFrom(d.picture, PaletteSize);
        unpack(d.blockB, 0);
        unpackPicture(d.packed.segment, d.packed.offset, d.blockB, d.picture);
    } else {
        unpackPicture(d.blockB);
    }
    pictureOnPage(at);
    timerEnds();
    d.fadeStep = 4;
    fadeOutNow();
    showOtherPage();
    setPalette(Colours);
    fadeInNow();
}

// One more picture for those who hold a certain key.
void Endings::secret(u8 number) {
    if (!(d.keys[14] & 1)) return;
    load(Pictures, number);
    takePalette();
    unpackPicture(d.blockD);
    otherPage();
    clearPage();
    drawFullPages(d.picture);
    fadeOutNow();
    showOtherPage();
    setPalette(Colours);
    fadeInNow();
    click();
}

// ---- the first hero

void Endings::ares() {
    Film::play(56, 7);
    farewell();
    farewellToGirl();
    sheRunsAfter();
    memories(0x7C34, {{0x930, 0x7D1B}, {0x1320, 0x7DB2}, {0x1AA0, 0x7E17}, {0x2260, 0x7FA6}});
    ship();
    pageOfBook(24, 0x3218, false);
    statistics(80, 0x667);
    click();
    secret(30);
}

void Endings::farewellToGirl() {
    d.timer = 360;
    load(Pictures, 1);
    timerEnds();
    fadeOut();
    fadesEnd();
    showNow();
    d.timer = 60;
    timerEnds();
    narrate(0x949C);
    tell(2, 360, 60, 0x9557);
}

void Endings::drawShip(u16 from) { drawBlock(d.picture, HalfPlane, from, 0x1F54, 20, 180); }
void Endings::sheRunsAfter() {                     // a tall picture slides down in a window
    d.timer = 120;
    picture(Pictures, 3, d.blockB);
    timerEnds();
    fadeOut();
    fadesEnd();
    clearPage();
    bright();
    setPalette(Colours);
    d.timer = 120;
    timerEnds();
    narrate(0x9602);
    d.timer = 180;
    otherPage();
    clearPage();
    u16 from = 0x2260;
    drawShip(from);
    narrate(0x9602);
    timerEnds();
    flip();
    otherPage();
    clearPage();
    narrate(0x9602);
    otherPage();
    d.timer = 120;
    timerEnds();
    for (int i = 0; i < 220; i++, from -= 40) {
        otherPage();
        drawShip(from);
        frameEnds();
        d.shortTimer = 4;
        flip();
    }
    d.timer = 60;
    timerEnds();
    narrate(0x9627);
}

void Endings::ship() {
    d.timer = 420;
    load(Pictures, 4);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(9);
    timerEnds();
    d.timer = 60;
    fadeOut();
    fadesEnd();
    unpackPlanes(d.frames, d.picture);
    clearBoth();
    drawPicture(PictureAt);
    otherPage();
    drawPicture(PictureAt);
    otherPage();
    timerEnds();
    setPalette(Colours);
    Film::play(47, 7);
    start(FilmData::FadeIn);
    fadesEnd();
    auto moves = [&] {
        Changes c = changes();
        changePictures(c, PictureAt, 4, 8);
        changePicture(c, PictureAt, 7);
    };
    auto samePages = [&] { otherPage(); copyPage(d.picture); otherPage(); };
    d.timer = 30;
    timerEnds();
    moves();
    d.timer = 30;
    timerEnds();
    samePages();
    moves();
    narrate(0x981C);
    samePages();
    moves();
}

// ---- the second one

void Endings::second() {
    Film::play(53, 7);
    farewell();
    d.timer = 300;
    load(Pictures, 5);
    timerEnds();
    fadeOut();
    fadesEnd();
    showNow();
    d.timer = 60;
    timerEnds();
    narrate(0xA513);
    tell(6, 120, 60, 0xA5A5);
    d.timer = 120;
    picture(Pictures, 7, d.blockB);
    pictureOnPage(PictureAt);
    otherPage();
    timerEnds();
    changeOverTurned();
    d.timer = 60;
    timerEnds();
    narrate(0xA6D5);
    tell(8, 240, 60, 0xA71B);
    memories(0x7C42, {{0x7D0, 0x7D29}, {0x1062, 0x7DC0}, {0x1881, 0x7E25}, {0x1FCE, 0x7FB4}});
    lastPicture(9, 60, 0xA909);
    pageOfBook(24, 0x320C, true);
    statistics(81, 0x667);
    click();
}
// The original changes the page once too often here and back again.
void Endings::changeOverTurned() {
    fadeOut();
    fadesEnd();
    setPalette(Colours);
    showOtherPage();
    otherPage();
    start(FilmData::FadeIn);
    fadesEnd();
}

// ---- the third one

void Endings::third() {
    Film::play(55, 7);
    farewell();
    towers();
    tell(11, 480, 120, 0xBA9D);
    tell(12, 300, 120, 0xBAFE);
    coverNothing();
    memories(0x7C50, {{0x8C9, 0x7D37}, {0x10C1, 0x7DCE}, {0x18DB, 0x7E33}, {0x2117, 0x7FC2}});
    lastPicture(13, 120, 0xBC91);
    pageOfBook(24, 0x320C, true);
    statistics(82, 0x667);
    click();
}
void Endings::towers() {
    d.timer = 480;
    load(Pictures, 10);
    timerEnds();
    fadeOut();
    fadesEnd();
    takePalette();
    unpackPicture(d.blockB);
    clearBoth();
    bright();
    setPalette(Colours);
    scroll(8000, 0xC80);
    f.special = DownByLine2;
    rollDown(20, HalfPlane, 0x3E80, 0x7D14, 201, 4);
}

// ---- the fourth one

void Endings::fourth() {
    Film::play(54, 7);
    farewell();
    d.timer = 300;
    load(Pictures, 14);
    timerEnds();
    fadeOut();
    fadesEnd();
    showNow();
    d.timer = 120;
    timerEnds();
    narrate(0xD033);

    d.timer = 180;
    load(Pictures, 15);
    takePalette();
    unpackFrom(d.picture, PaletteSize);
    unpack(d.frames, 0);
    rememberChanges();
    unpackMore(5);
    unpackPlanes(d.frames, d.picture);
    pictureOnPage(PictureAt);
    timerEnds();
    fadeOut();
    fadesEnd();
    pictureOnPage(PictureAt);
    setPalette(Colours);
    start(FilmData::FadeIn);
    fadesEnd();
    d.timer = 30;
    timerEnds();
    narrate(0xD0FD);
    d.timer = 30;
    timerEnds();
    Changes c = changes();
    changePicture(c, PictureAt, 40);
    changePictures(c, PictureAt, 8, 4);
    d.timer = 30;
    timerEnds();
    narrate(0xD159);

    halvesPart();
    memories(0x7C5E, {{0x96A, 0x7D45}, {0x1223, 0x7DDC}, {0x1A29, 0x7E41}, {0x227E, 0x7FD0}});
    lastPicture(17, 0, 0xD23C);
    pageOfBook(24, 0x3218, false);
    statistics(83, 0x667);
    click();
    secret(31);
}

// The picture opens from its middle, up and down, later all of it rolls by.
void Endings::halvesPart() {
    d.timer = 2;
    picture(Pictures, 16, d.blockB);
    timerEnds();
    fadeOut();
    fadesEnd();
    clearBoth();
    bright();
    setPalette(Colours);
    Word &upper = d.word(0x690E), &upperAt = d.word(0x6910), &lower = d.word(0x6912), &lowerAt = d.word(0x6914);
    upper = lower = 0x2E90;
    upperAt = lowerAt = 0x3DF4;
    for (int i = 0; i < 50; i++) {
        otherPage();
        drawBlock(d.picture, HalfPlane, upper, upperAt, 20, 4);
        drawBlock(d.picture, HalfPlane, lower, lowerAt, 20, 4);
        upper -= 80;
        upperAt -= 2 * Line;
        lower += 80;
        lowerAt += 2 * Line;
        frameEnds();
        d.shortTimer = 2;
        flip();
    }
    d.timer = 120;
    timerEnds();
    narrate(0xD17C);
    d.timer = 60;
    timerEnds();
    f.special = DownByLine2;
    auto middle = [&] { otherPage(); clearPage(); drawBlock(d.picture, HalfPlane, 0x1F40, 0x3E94, 20, 200); };
    middle();
    f.scrollAt = 4000;
    f.scrollLines = 0x12C0;
    flipAndScroll();
    middle();
    otherPage();
    scroll(4000, 0x12C0);
    rollDown(20, HalfPlane, 0x1F40, 0x3E94, 101, 2);
    onBothPages([&] { fillPlanes(0x7D00, 0, 0x300); });
    d.timer = 60;
    timerEnds();
    u16 top = 0x14, bottom = 0x7CC4;               // and black closes it
    for (int i = 0; i < 100; i++) {
        fillPlanes(top, 0, 40);
        fillPlanes(bottom, 0, 40);
        frameEnds();
        d.shortTimer = 1;
        top += Line;
        bottom -= Line;
    }
    narrate(0xD1D6);
}

// ---- all others: only the memories

void Endings::others(u8 hero) {
    memories(0x7C6C, {{0x8C0, 0x7D53}, {0x1160, 0x7DEA}, {0x1940, 0x7E4F}, {0x2200, 0x7FDE}});
    musicEnds();
    d.timer = 180;
    timerEnds();
    Film::play(47, 7);
    d.word(0xBFE) = u16(0x3405 + hero * 16);       // the hero's name
    statistics(u8(hero + 80), 0x25AE);
    click();
}

// ---- the page of numbers

void Endings::statistics(u8 number, u16 at, bool waits) {
    picture(Pictures, number, d.blockB);
    if (waits) click();
    d.fadeStep = 4;
    fadeOutNow();
    setPalette(Colours);
    clearBoth();
    drawPicture(at);
    countUp();
    const u16 name = u16(0xE988 + d.hero * 2);
    printPage(u16(code(name) | code(u16(name + 1)) << 8), 0x5A22);
    fadeInNow();
}

namespace numbers {
constexpr u16 Hours = 0xF100, Minutes = 0xF104, Whole = 0xF108, Hundredths = 0xF10A, Items = 0xF10C, Stored = 0xF110, Total = 0xF114;
constexpr u32 Most = 1000000000;
}

// What a thing brings in a shop, one and a half times.
u32 Endings::worth(u16 item) {
    const u16 what = d.word(item);
    if (what == 0xFFFF) return 0;
    const u16 entry = u16(0x81BA + (what & 0x7F) * 16);
    u32 price = d.word(u16(entry + 8)) | d.byte(u16(entry + 10)) << 16;
    if (d.byte(u16(entry + 2)) != 0xFF) {          // sold by the piece
        const u8 pieces = u8(what >> 8) == 0x7F ? 1 : u8(what >> 8);
        price *= pieces;
        d.word(0x6447) = u16(price);
        d.word(0x6449) = u16(price >> 16);
    }
    const u32 half = (price + 1) >> 1;
    return half + (half >> 1);
}
void Endings::countUp() {
    auto put = [&](u16 at, u32 v) { d.word(at) = u16(v); d.word(u16(at + 2)) = u16(v >> 16); };
    auto get = [&](u16 at) { return u32(d.word(at)) | u32(d.word(u16(at + 2))) << 16; };
    const u32 minutes = get(0x954) / 3300;         // it is counted in frames
    d.word(numbers::Hours) = u16(minutes / 60);
    d.word(numbers::Minutes) = u16(minutes % 60);
    auto sum = [&](u16 to, u16 from, int count) {
        put(to, 0);
        for (; count--; from += 4) { const u64 all = u64(get(to)) + worth(from); put(to, all >> 32 ? 0xFFFFFFFF : u32(all)); }
    };
    sum(numbers::Items, 0x840, 69);
    sum(numbers::Stored, 0xB37, d.byte(0xB36));
    const u64 all = u64(get(0x96E)) + get(numbers::Items) + get(numbers::Stored);
    put(numbers::Total, all > numbers::Most ? numbers::Most : u32(all));
    u32 seen = 0, squares = 0;                     // how much of the maps the hero has walked over
    for (u16 list = 0xE2C7; code(list) != 0x63; list++) { seen += d.word(u16(0xA76 + code(list) * 2)); squares += 1024; }
    const u16 share = u16(u16(seen) * 10000u / squares);
    d.word(numbers::Whole) = share / 100;
    d.word(numbers::Hundredths) = share % 100;
    d.byte(places.colour) = 7;
    printPage(0xE0FE, 0xA06);
}

// Like print(), but the text lies in the program; 1 begins a new line, and there are longer numbers.
void Endings::printPage(u16 text, u16 at) {
    u16 argument = text, line = at;
    while (code(argument++)) {}
    if (machine.printed(Machine::Text::Page, text, at, argument)) return;
    bool ended = false;
    auto next = [&] { const u8 c = code(text++); if (!c) ended = true; return c; };
    auto place = [&] { const u16 a = u16(code(argument) | code(u16(argument + 1)) << 8); argument += 2; return a; };
    auto after = [&] { at = d.word(places.end); };
    for (;;) {
        u8 c = next();
        if (ended) return;
        if (c == 1) { line += 16 * Line; at = line; continue; }
        if (c < 0x20) {
            if (c < 0x18) return;
            d.byte(places.colour) = u8(c - 0x18);
            continue;
        }
        if (c == '@') {
            int width = 5;
            while ((c = next()) >= '0' && c <= '9') width = c - '0';
            if (ended) return;
            switch (c) {
            case 'u': printNumber(at, d.word(place()), width); after(); continue;
            case 'd': printNumber(at, d.byte(place()), width); after(); continue;
            case 'S': print(d.word(place()), at); after(); continue;
            case 'z': printPadded(at, d.byte(place()), width); after(); continue;
            case 'l': {
                const u16 a = place(), packed = 0xF150, digits = 0xF178;
                d.byte(packed + 5) = 0;
                toDecimal(d.word(a) | u32(d.word(u16(a + 2))) << 16, d.at(packed), 5);
                spellDigits(d.at(packed), 5, d.at(digits));
                lastDigit(d.at(digits + 10));
                d.byte(digits + 10) = 0;
                print(u16(digits + 10 - width), at);
                after();
                continue;
            }
            }
        }
        if (isWide(c)) {
            const u16 jis = jisOf(c, next());
            if (ended) return;
            fetchCharacter(jis);
            if (narrowInWide(jis)) drawNarrow(at++);
            else { drawWide(at); at += 2; }
        } else {
            fetchCharacter(narrowCode(c));
            drawNarrow(at++);
        }
    }
}
}
