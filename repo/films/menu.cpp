#include "menu.h"
#include "../rules/team.h"
#include "../draw/scratch.h"
#include <initializer_list>

namespace films {

static constexpr TextPlaces menuText = {0x8308, 0x6EAC, 0x6EC2, 0x6EC0, 0x6EC6, 0x6ECF, 0x6ED0, 0x6EC4, Machine::Text::MenuLine, '5', false};
static constexpr u16 FrameInterrupt = 0x10B2, Colours = 0x8328, StateAt = 0x800;

Menu::Menu(Machine &m) : Engine(m, menuText) {}
Program *makeMenu(Machine &m) { return new Menu(m); }

// ---- each frame

void Menu::frame() {
    if (!d.pointerFrozen && !d.pointerFixed && (d.pointerX != d.pointerDrawnX || d.pointerY != d.pointerDrawnY)) {
        erasePointer();
        drawPointer();
    }
    const u8 brightness = d.brightness & d.brightness2;
    const bool full = brightness == 0xFF;
    const bool glows = !(u16(d.frame - 1) & 1) && !d.glowOff;            // one colour goes round, with every second frame
    if (glows) {
        d.glowPhase = (d.glowPhase + 2) & 0x1F;
        memcpy(d.palette + 8 * 3 + 1, d.at(u16(memory::CycleColours + d.glowPhase)), 2);
        if (full) { const u8 *const c = d.palette + 8 * 3; screen.colour(8, c[0], c[1], c[2]); }
    }
    if (!full || (!glows && d.coloursChanged)) { sendColours(); d.coloursChanged = 0; }
    countDown();
    readKeys();
}

// ---- the pointer


void Menu::showPointer() { if (!d.pointerFixed && d.pointerHidden) ++d.pointerHidden; }
void Menu::hidePointer() { if (!d.pointerFixed) { --d.pointerHidden; erasePointer(); } }

void Menu::erasePointer() {
    if (d.pointerUnder == 0xFFFF) return;
    const u8 *from = draw::scratch().pointer.under;
    for (auto p : Screen::Planes) { putRows(p, d.pointerUnder, from, 2, 16, 4); from += 64; }
    d.pointerUnder = d.pointerDrawnX = d.pointerDrawnY = 0xFFFF;
}
void Menu::drawPointer() {
    if (d.pointerHidden) return;
    const u16 x = d.pointerX, y = d.pointerY, at = u16(y * Line + (x >> 3)) & 0xFFFE;
    d.pointerDrawnX = x;
    d.pointerDrawnY = y;
    d.pointerUnder = at;
    u8 *back = draw::scratch().pointer.under;
    for (auto p : Screen::Planes) { getRows(p, at, back, 2, 16); back += 64; }
    const u8 *dots = draw::scratch().pointer.shape[x & 15];
    auto part = [&](u8 colour, u8 planes) { screen.pen(colour, planes); putRows(Screen::Blue, at, dots, 2, 16, 4); dots += 64; };
    part(0, 15);
    for (auto p : {Screen::Blue, Screen::Red, Screen::Green}) part(15, u8(1 << p));
    screen.penMode(Screen::PenOff);
}
void Menu::setShape(u8 shape) {
    if (shape == d.pointerShape) return;
    d.pointerShape = shape;
    hidePointer();
    draw::scratch().pointer.blackAndWhite(d.at(u16(memory::PointerPictures + shape * 64)));
    showPointer();
}
void Menu::setPointer(int x, int y) {
    auto within = [](int v, std::int16_t least, std::int16_t most) { return u16(v < least ? least : v > most ? most : v); };
    d.pointerX = within(x, std::int16_t(u16(d.pointerLeft)), std::int16_t(u16(d.pointerRight)));
    d.pointerY = within(y, std::int16_t(u16(d.pointerTop)), std::int16_t(u16(d.pointerBottom)));
}

// ---- entries

void Menu::printList(u16 list) {
    d.onePage = 1;
    for (; d.word(list) != 0xFFFF; list += 2) {
        const u16 at = d.word(list);
        d.byte(places.colour) = entryColour(at) & 0x3F;
        print(u16(at + 3), d.word(at));
    }
    d.byte(0x6F01) = 0;
    d.onePage = 0;
}

namespace choice { constexpr u16 List = 0x6EFF, Chosen = 0x6F01; }

void Menu::printEntry(u8 number, u8 colour) {
    if (!number || number > 0x80) return;
    const u16 at = entry(d.word(choice::List), number - 1);
    if (entryColour(at) & Off) return;
    d.onePage = 1;
    d.byte(places.colour) = colour ? colour : u8(entryColour(at) & 0x7F);
    print(u16(at + 3), d.word(at));
    d.onePage = 0;
}
u8 Menu::choose(u16 list) {
    d.word(choice::List) = list;
    u8 &chosen = d.byte(choice::Chosen);
    u8 result;
    for (;;) {
        const Poll now = poll();
        if (chosen != now.place) {
            printEntry(now.place, Highlight);
            const u8 before = chosen;
            chosen = now.place;
            printEntry(before, 0);
        }
        if (now.buttons & WasHeld) continue;
        if (now.buttons & RightButton) { result = Cancelled; break; }
        if (!(now.buttons & LeftButton) || !chosen || chosen > 0x80) continue;
        if (entryColour(entry(list, chosen - 1)) & Off) continue;
        result = chosen;
        break;
    }
    d.byte(places.colour) = White;
    return result;
}

// ---- drawing

void Menu::fillBox(u8 colour, int left, int top, int right, int bottom) {
    if (right < left) std::swap(left, right);
    if (bottom < top) std::swap(top, bottom);
    screen.pen(colour);
    const int first = left >> 3, last = right >> 3;
    const u8 from = u8(0xFF >> (left & 7)), to = u8(0xFF00 >> ((right & 7) + 1));
    for (int y = top; y <= bottom; y++) {
        const u16 at = u16(y * Line);
        for (int i = first; i <= last; i++) {
            const u8 dots = u8((i == first ? from : 0xFF) & (i == last ? to : 0xFF));
            screen.write(Screen::Blue, u16(at + i), dots);
        }
    }
    screen.penMode(Screen::PenOff);
}
void Menu::lineInColour(u8 colour, int x, int y, int toX, int toY) {
    screen.pen(colour);
    straight(x, y, toX, toY, [&](int px, int py) { screen.write(Screen::Blue, u16(py * Line + (px >> 3)), u8(0x80 >> (px & 7))); });
    screen.penMode(Screen::PenOff);
}
// Black, with an edge two dots wide that looks carved in.
void Menu::panel(int left, int top, int right, int bottom) {
    fillBox(0, left, top, right, bottom);
    lineInColour(14, left - 1, top - 1, left - 1, bottom + 1);
    lineInColour(14, right + 1, bottom + 1, left - 1, bottom + 1);
    lineInColour(13, left - 2, top - 2, left - 2, bottom + 2);
    lineInColour(13, right + 1, bottom + 2, left - 2, bottom + 2);
    lineInColour(9, left, top - 1, right + 1, top - 1);
    lineInColour(9, right + 1, bottom, right + 1, top - 1);
    lineInColour(10, left - 1, top - 2, right + 2, top - 2);
    lineInColour(10, right + 2, bottom, right + 2, top - 1);
}
void Menu::clearRowsHidden(u16 at, int words, int rows) { hidePointer(); fillRows(at, 0, words, rows); showPointer(); }
void Menu::clearMessage() { clearRowsHidden(0x6900, 40, 65); }           // the place for messages below the panel
void Menu::clearScreen() { onBothPages([&] { hidePointer(); fillPlanes(0, 0, 0x7D00); showPointer(); }); }

// A part of the screen in memory: line by line, each with its four planes.
void Menu::saveArea(u16 at, int rows, int words) {
    u8 *to = segment(d.picture);
    for (int v : {int(at), rows, words}) { *to++ = u8(v); *to++ = u8(v >> 8); }
    for (; rows--; at += Line) for (auto p : Screen::Planes) { screen.get(p, at, to, words * 2); to += words * 2; }
}
void Menu::drawArea(u16 offset, u16 at, int rows, int words) {
    const u8 *from = segment(d.picture) + offset;
    for (; rows--; at += Line) for (auto p : Screen::Planes) { screen.put(p, at, from, words * 2); from += words * 2; }
}

void Menu::blendNow(u16 colours) {
    beginBlend(colours);
    for (;;) {
        d.shortTimer = 1;
        if (d.blend < d.fadeStep) break;
        d.blend -= d.fadeStep;
        blendColours();
        d.coloursChanged++;
        frameEnds();
    }
    memmove(d.palette, d.at(d.blendTo), PaletteSize);
    d.coloursChanged++;
}

// Pictures 2 to 5 are those of the heroes; each has an archive of its own.
void Menu::loadPicture(u8 number, u8 archive, u16 block, u16 offset) {
    const u16 name = 0x6E60;
    u16 archiveName = 0x330F;
    if (number >= 2 && number <= 5) {
        archiveName = 0x3318;
        number -= 2;
        d.byte(archiveName) = archive;
        d.byte(archiveName + 7) = u8('0' + number % 10);
        d.byte(name + 5) = u8('0' + number / 10);
        d.byte(name + 6) = u8('2' + number % 10);
    } else {
        d.byte(archiveName) = archive;
        d.byte(name + 5) = u8('0' + number / 10);
        d.byte(name + 6) = u8('0' + number % 10);
    }
    service(Service::LoadFile, {.ax = block, .cx = 0, .dx = archiveName, .si = name, .di = offset});
}
void Menu::drawPictureFile(u8 number, u8 archive, u16 at) {
    loadPicture(number, archive, d.blockB, 0);
    memcpy(d.at(Colours), segment(d.packed.segment) + d.packed.offset, PaletteSize);
    drawPacked(d.blockB, at);
}
// On the page that is not drawn on. Every plane is packed for itself, the first one tells the size.
void Menu::drawPacked(u16 block, u16 at) {
    Word &placeAt = d.word(0x8302), &lines = d.word(0x8304), &words = d.word(0x8306);
    placeAt = at;
    otherPage();
    unpackFrom(block, 0);
    for (auto p : Screen::Planes) {
        unpack(d.picture, 0);
        const u8 *from = segment(d.picture);
        if (p == Screen::Blue) { words = u16(from[0] | from[1] << 8); lines = u16(from[2] | from[3] << 8); from += 4; }
        putRows(p, placeAt, from, words, lines, words * 2);
    }
    otherPage();
}

void Menu::song(u8 number) {
    quiet = 1;
    service(Service::PlaySong, {.ax = number, .dx = 0x330F});
    quiet = 0;
}
void Menu::fadeMusic(u8 speed) { d.fadeMusicSpeed = speed; if (!d.musicState) d.fadeMusicNow = 1; }

// ---- the program

void Menu::prepare(const Registers &start) {
    const u16 resident = start.cx;
    setWord(0x04, start.ax);
    setWord(0x02, start.bx);
    setWord(0x00, resident);
    setWord(0x0A, start.dx);
    setWord(0x0C, 0x40);
    setWord(0x0E, resident);
    setWord(0x10, 0x40);
    setWord(0x12, start.bx);
    u8 *const vector = machine.memory() + 0x28;
    memcpy(d.at(0x3069), vector, 4);
    const u8 own[] = {u8(FrameInterrupt), u8(FrameInterrupt >> 8), u8(CodeSegment), u8(CodeSegment >> 8)};
    memcpy(vector, own, 4);
    machine.pictureOn();
    d.drawnPage = d.shownPage = 0;
    screen.drawPage(0);
    screen.showPage(0);
    clearScreen();
    setShape(0);
}

void Menu::setNext(NextProgram next) {
    const u16 program = u16(next);
    setWord(0x0A, program);
    u8 *const wanted = segment(u16(code(0) | code(1) << 8)) + 0x0A;
    wanted[0] = u8(program);
    wanted[1] = u8(program >> 8);
}

void Menu::run(const Registers &start) {
    prepare(start);
    machine.findDrives();                          // one for the player's own files, one for the game's: as the game names them
    ownDirectory();
    otherDrive = 1;
    otherKind = u8(driveKind + 1);
    memset(d.at(0x3223), otherDrive, 8);
    d.byte(memory::DriveOfMasterDisk) = drive;
    d.byte(0x31FF) = 1;                            // no disk cache
    d.word(memory::FileSizeHigh) = 0;
    d.word(memory::FileSize) = u16(d.word(memory::SettingsSize));
    quiet = 1;
    service(Service::ReadFile, {.ax = DataSegment, .cx = d.word(memory::SettingsSize), .dx = memory::FileOfSettings, .di = memory::Settings});
    quiet = 0;
    d.word(memory::MusicAt) = 0x83C4;                       // where songs go
    d.word(memory::MusicWords) = 0x1000;
    service(Service::LoadSoundDriver, {.ax = d.soundDriver});
    d.byte(0x70C0) = entryColour(entry(0x7042, 7)) = NotChosen;       // the menu's pages for a disk cache and for copies of disks: there are none any more
    const u16 wanted = u16(code(0x0A) | code(0x0B) << 8);
    if (wanted != 4 && wanted != 1) return leave();
    setNext(NextProgram::End);
    mainMenu();
}

void Menu::mainScreen() {
    copyPage(d.picture);
    for (int left : {0xA7, 0x147}) for (int top : {0x6F, 0x8F, 0xAF, 0xCF}) panel(left, top, left + 0x90, top + 0x11);
    entryColour(entry(0x7042, 1)) = d.hero == NoHero ? NotChosen : White;
    printList(0x7042);
    markRegions(0x7006);
    d.glowOff = 0;
}
void Menu::backToMain() {
    fadeAway();
    hidePointer();
    mainScreen();
    showPointer();
    comeBack();
}

void Menu::mainMenu() {
    for (int hero = 1; hero < rules::team::Heroes; hero++) memcpy(rules::team::same[hero], d.at(d.word(u16(0x8240 + hero * 2))), sizeof rules::team::same[hero]);
    rules::team::sameKnown = true;
    loadState(d.saveFile);
    drawPictureFile(1, 0, 0);
    mainScreen();
    d.brightness = 0;
    blendNow(Colours);
    song(1);
    setShape(0);
    setPointer(320, 240);
    d.pointerHidden = 0;
    d.glowOff = 0;
    d.fadeStep = 8;
    fadeInNow();
    for (bool leaves = false; !leaves;) {
        switch (choose(0x7042)) {
        case 1: setNext(NextProgram::Opening); leaves = true; break;
        case 2: setNext(NextProgram::Game); leaves = true; break;
        case 3: chooseHero(); backToMain(); break;
        case 4: setNext(NextProgram::End); leaves = true; break;
        case 5: displaySettings(); backToMain(); break;
        case 6: soundSettings(); backToMain(); break;
        }
    }
    fadeMusic(8);
    d.fadeStep = 8;
    fadeOutNow();
    hidePointer();
    d.word(memory::FileSizeHigh) = 0;
    d.word(memory::FileSize) = u16(d.word(memory::SettingsSize));
    service(Service::WriteFile, {.ax = DataSegment, .cx = d.word(memory::SettingsSize), .dx = memory::FileOfSettings, .di = memory::Settings});
    leave();
}
void Menu::leave() {
    service(Service::StopSound);
    restoreInterrupt();
    service(Service::Run, {.ax = u16(code(0x0A) | code(0x0B) << 8)});
}

// ---- heroes: a portrait and a page about each

namespace heroes {
constexpr u16 Shown = 0x6F02, Page = 0x6E9E, List = 0x7242, Names = 0x3405;
constexpr u16 PortraitAt = 0x2B4, TextAt = 0x16A7;
constexpr int Portrait = 18, Text = 19;            // words across
}

void Menu::takeHero(u8 hero) {
    d.hero = hero;
    d.word(0xBFE) = u16(heroes::Names + hero * 16);
}
// The state of a new game for the hero goes to the user disk.
void Menu::heroChosen() {
    d.byte(memory::StateFrom) = d.byte(memory::StateTo) = d.saveFile;
    prepareMaps();
    saveState(d.saveFile);
    const u8 user = d.byte(heroes::Page);
    d.byte(0x6F0C) = user;
    d.byte(0x6F0A) = d.byte(u16(0x3222 + user));
    d.byte(0x6F0D) = 0;
    d.byte(0x6F0B) = d.byte(memory::DriveOfDisk);
    toUserDisk();
}

void Menu::chooseHero() {
    auto takeAndBack = [&](u8 colour) { for (int n : {0, 1}) entryColour(entry(heroes::List, n)) = colour; };
    takeAndBack(0x8F);
    u8 &page = d.byte(heroes::Page), &shown = d.byte(heroes::Shown);
    page = 0;
    fadeMusic(6);
    u8 hero = d.hero;
    if (hero > 10) { hero = 0; takeAndBack(White); page = 5; }
    shown = hero;
    fadeAway();
    d.glowOff = 1;
    hidePointer();
    bool done = false;
    if (d.hero >= 4) {                             // who has one of the others, or holds the right keys, sees them all
        const bool keys = d.keys[2] == 4 && d.keys[3] == 0x21 && d.keys[4] == 0x10 && d.keys[5] == 0x80;
        if (keys || d.hero <= 10) { chooseAnyHero(); done = true; }
    }
    if (!done) {
        markRegions(0x7224);
        clearScreen();
        for (u8 i = 0; i < 4; i++) loadPicture(u8(20 + i), 0, u16(d.frames + i * 0x100), 0);
        drawPictureFile(6, 0, 0x24);
        copyPage(d.picture);
        blendNow(Colours);
        printList(heroes::List);
        musicEnds();
        song(4);
        comeBack();
        drawPictureFile(u8(shown + 2), page, 0);
        biography();
        for (bool open = true; open;) {
            showPointer();
            u8 what;
            do what = choose(heroes::List); while (what != Cancelled && (!what || what > 3));
            hidePointer();
            switch (what) {
            case 1:
                button(0);
                shown = (shown + 1) & 3;
                drawPictureFile(u8(shown + 2), page, 0);
                textOut();
                portraitOut();
                onBothPages([&] { fillBox(0, 0x138, 0x40, 0x267, 0x12F); });
                onBothPages([&] { fillBox(0, 0x1A0, 8, 0x1FF, 0x27); });
                biography();
                button(1);
                break;
            case 2:
                button(2);
                takeHero(shown);
                heroChosen();
                open = false;
                break;
            default:
                button(4);
                open = false;
            }
        }
    }
    fadeMusic(6);
    drawPictureFile(1, 0, 0);
    fadeAway();
    d.brightness = 0;
    blendNow(Colours);
    showPointer();
    musicEnds();
    song(1);
    d.byte(memory::ArchiveOfHeroes) = 0;
}

void Menu::chooseAnyHero() {
    copyPage(d.picture);
    panel(0xA7, 0x6F, 0x1D7, 0x80);
    panel(0xA7, 0x8F, 0x137, 0xF0);
    panel(0x147, 0x8F, 0x1D7, 0xF0);
    if (d.hero < 0x80) {
        const u16 box = u16(0x813B + d.hero * 8);
        fillBox(8, d.word(box), d.word(u16(box + 2)), d.word(u16(box + 4)), d.word(u16(box + 6)));
        for (int n = 1; n < 12; n++) entryColour(entry(0x7FCB, n)) = NotChosen;
        entryColour(entry(0x7FCB, d.hero + 1)) = White;
    }
    printList(0x7FCB);
    showPointer();
    d.glowOff = 0;
    musicEnds();
    song(4);
    comeBack();
    markRegions(0x7F77);
    u8 what;
    do what = choose(0x7FCB); while (what != Cancelled && what <= 1);
    if (what != Cancelled && what != 13) {
        takeHero(u8(what - 2));
        addEffect(5, 0x15);
        d.byte(heroes::Page) = 5;
        heroChosen();
    }
    hidePointer();
}

// The three buttons below: each has a picture for up and for down on the panel.
void Menu::button(int number) {
    hidePointer();
    const u16 record = u16(0x7F47 + number * 8);
    const u16 from = d.word(record), old = d.word(u16(record + 2)), at = d.word(u16(record + 4)), words = d.word(u16(record + 6));
    saveArea(from, 28, words);
    onBothPages([&] { clearRowsHidden(old, words, 1); });
    onBothPages([&] { drawArea(6, at, 28, words); });
    showPointer();
}

// The page is put together on the hidden page and comes over in stripes.
void Menu::biography() {
    otherPage();
    drawPacked(u16(d.frames + d.byte(heroes::Shown) * 0x100), heroes::PortraitAt);
    otherPage();
    blendNow(Colours);
    otherPage();
    d.onePage = 1;
    d.byte(places.colour) = White;
    u16 text = d.word(u16(0x783C + d.byte(heroes::Shown) * 2)), at = heroes::TextAt;
    do { text = print(text, at); at += 16 * Line; } while (d.byte(text));
    otherPage();
    d.onePage = 0;
    portraitIn();
    textIn();
}

// Two waves of eight lines each, one from below and one from above, each block in four steps of ever more dots.
namespace wave {
constexpr u16 Masks = 0x7F1B, MasksEnd = 0x7F3B;   // eight lines each; the last ones let everything through
constexpr u16 UpAt = 0x7F3B, UpStep = 0x7F3D, UpFrom = 0x7F3F, DownAt = 0x7F41, DownStep = 0x7F43, DownFrom = 0x7F45;
constexpr int Block = 8 * Line, Saved = 8 * 4 * heroes::Portrait * 2;    // eight lines on the screen and in memory
}
void Menu::maskedRows(u16 &from, u16 at, u16 masks) {
    const u8 *const block = segment(d.picture);
    for (int line = 0; line < 8; line++, at += Line) {
        const u8 mask = d.byte(u16(masks + line));
        for (auto p : Screen::Planes)
            for (int i = 0; i < heroes::Portrait * 2; i++) screen.write(p, u16(at + i), block[from++] & mask);
    }
}
void Menu::portraitIn() {
    otherPage();
    saveArea(0, 400, heroes::Portrait);
    otherPage();
    Word &upAt = d.word(wave::UpAt), &upStep = d.word(wave::UpStep), &upFrom = d.word(wave::UpFrom);
    Word &downAt = d.word(wave::DownAt), &downStep = d.word(wave::DownStep), &downFrom = d.word(wave::DownFrom);
    upFrom = 0x6C06; upAt = 0x3C00; upStep = 3;
    downFrom = 0x7086; downAt = 0x3E80; downStep = 3;
    do {
        d.shortTimer = 1;
        // Above the top it goes on for the last steps, in memory that is not seen.
        u16 from = upFrom, at = upAt, masks = u16(wave::Masks + upStep * 8);
        do {
            maskedRows(from, at, masks);
            at += wave::Block;
            masks -= 8;
        } while (masks >= wave::Masks && at <= 0x3C00);
        if (upAt == 0xFD80) --upStep;
        else { upAt -= wave::Block; upFrom -= wave::Saved; }
        from = downFrom, at = downAt, masks = u16(wave::Masks + downStep * 8);
        do {
            maskedRows(from, at, masks);
            at -= wave::Block;
            from -= 2 * wave::Saved;
            masks -= 8;
        } while (masks >= wave::Masks && at >= 0x3E80);
        if (downAt == 0x7D00) --downStep;
        else { downAt += wave::Block; downFrom += wave::Saved; }
        frameEnds();
    } while (upStep != 0xFFFF);
}
void Menu::portraitOut() {
    Word &downAt = d.word(wave::UpAt), &downStep = d.word(wave::UpStep), &upAt = d.word(wave::DownAt), &upStep = d.word(wave::DownStep);
    downAt = 0;
    downStep = 3;
    upAt = 0x7A80;
    upStep = 3;
    auto darken = [&](u16 at, u16 masks) {
        for (int line = 0; line < 8; line++) screen.fill(Screen::Blue, u16(at + line * Line), d.byte(u16(masks + line)), heroes::Portrait * 2);
    };
    do {
        d.shortTimer = 1;
        screen.pen(0);
        u16 at = downAt, masks = u16(wave::Masks + downStep * 8);
        do { darken(at, masks); at += wave::Block; masks += 8; } while (at != 0x3E80 && masks < wave::MasksEnd);
        screen.penMode(Screen::PenOff);
        if (downStep) --downStep; else downAt += wave::Block;
        screen.pen(0);
        at = upAt, masks = u16(wave::Masks + upStep * 8);
        do { darken(at, masks); at -= wave::Block; masks += 8; } while (at != 0x3C00 && masks < wave::MasksEnd);
        screen.penMode(Screen::PenOff);
        if (upStep) --upStep; else upAt -= wave::Block;
        frameEnds();
    } while (downAt != 0x3E80);
}

// The text line by line: of every sixteen lines two more with each frame.
void Menu::textIn() {
    constexpr u16 Place = heroes::TextAt - 8 * Line;
    otherPage();
    saveArea(Place, 256, heroes::Text);
    otherPage();
    constexpr int Row = 4 * heroes::Text * 2;
    for (int step = 0; step < 8; step++) {
        d.shortTimer = 1;
        for (int block = 0; block < 15; block++) {
            const int line = block * 16 + step * 2;
            drawArea(u16(6 + line * Row), u16(Place + line * Line), 2, heroes::Text);
        }
        frameEnds();
    }
}
void Menu::textOut() {
    constexpr u16 Place = heroes::TextAt - 8 * Line;
    for (int step = 0; step < 8; step++) {
        d.shortTimer = 1;
        for (int block = 0; block < 15; block++) fillRows(u16(Place + (block * 16 + step * 2) * Line), 0, heroes::Text, 2);
        frameEnds();
    }
}

// ---- settings: the choice made is marked by a grey bar

void Menu::displaySettings() {
    fadeAway();
    hidePointer();
    copyPage(d.picture);
    panel(0xF7, 0x6F, 0x188, 0x80);
    panel(0xEF, 0x8F, 0x190, 0xC8);
    showDisplay();
    showPointer();
    comeBack();
    markRegions(0x70E2);
    for (;;) {
        const u8 what = choose(0x70FA);
        if (what == Cancelled) return;
        if (what <= 1) continue;
        const u8 eight = what != 2;
        if (eight ? d.eightColours == 1 : d.eightColours == 0) continue;
        d.eightColours = eight;
        showDisplay();
        d.coloursChanged++;
    }
}
void Menu::showDisplay() {
    hidePointer();
    fillBox(0, 0x100, 0x98, 0x17F, 0xBF);
    const int top = d.eightColours ? 0xB0 : 0x98;
    fillBox(8, 0x100, top, 0x17F, top + 15);
    printList(0x70FA);
    showPointer();
}

void Menu::soundSettings() {
    // 0: only the beeper is there, 1: one sound board, else both kinds
    const u8 found = d.byte(memory::SoundChip);
    for (int n = 1; n <= 3; n++) entryColour(entry(0x715E, n)) = White;
    if (found == 0 || found > 0x80) entryColour(entry(0x715E, 2)) = NotChosen;
    if (found <= 1 || found > 0x80) entryColour(entry(0x715E, 3)) = NotChosen;
    fadeAway();
    hidePointer();
    copyPage(d.picture);
    panel(0xDF, 0x6F, 0x1A0, 0x80);
    panel(0xF7, 0x8F, 0x188, 0xE0);
    showSound();
    showPointer();
    comeBack();
    markRegions(0x713A);
    for (;;) {
        const u8 what = choose(0x715E);
        if (what == Cancelled) return;
        if (what < 2 || what > 5 || d.soundDriver == what - 2) continue;
        d.soundDriver = u8(what - 2);
        changeSound();
        showSound();
    }
}
void Menu::changeSound() {
    fadeMusic(8);
    musicEnds();
    service(Service::StopSound);
    service(Service::LoadSoundDriver, {.ax = d.soundDriver});
    d.byte(memory::MusicNow) = 0xFF;
    song(1);
}
void Menu::showSound() {
    hidePointer();
    fillBox(0, 0x108, 0x98, 0x177, 0xD7);
    const u8 n = d.soundDriver;
    const int top = 0x98 + 16 * (n > 0x80 ? 0 : n > 3 ? 3 : n);
    fillBox(8, 0x108, top, 0x177, top + 15);
    printList(0x715E);
    showPointer();
}
}
