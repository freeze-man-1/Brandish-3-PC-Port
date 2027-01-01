#include "film.h"

namespace films {

static constexpr TextPlaces filmText = {0x89C0, 0x640E, 0x6426, 0x6424, 0x6434, 0x643D, 0x643E, 0x656A, Machine::Text::FilmLine, '8', true};

Film::Film(Machine &m) : Engine(m, filmText), f(d.base) {}

// ---- background work: the frame interrupt

void Film::frame() {
    const u8 running = f.running;
    if (running & FilmData::FadeOut) {
        if (d.brightness < d.fadeStep) { d.brightness = 0; stop(FilmData::FadeOut); }
        else d.brightness -= d.fadeStep;
    }
    if (running & FilmData::FadeIn) {
        if (d.brightness + d.fadeStep > 0xFF) { d.brightness = 0xFF; stop(FilmData::FadeIn); }
        else d.brightness += d.fadeStep;
    }
    if (running & FilmData::Blend) {
        if (d.blend < d.fadeStep) { memmove(d.palette, d.at(d.blendTo), PaletteSize); stop(FilmData::Blend); }
        else { d.blend -= d.fadeStep; blendColours(); }
        d.coloursChanged++;
    }
    if (running & FilmData::Special) specialEffect();
    if (running & FilmData::Flip) {
        stop(FilmData::Flip);
        showOtherPage();
        if (f.flipPalette) setPalette(f.flipPalette);
    }
    if ((d.brightness & d.brightness2) != 0xFF || d.coloursChanged) { sendColours(); d.coloursChanged = 0; }
    countDown();
    if (!f.byte(0x645E) && !u16(++f.word(0x646F))) ++f.word(0x6471);
    readKeys();
}

// ---- pages

void Film::flip(u16 colours) { f.flipPalette = colours; start(FilmData::Flip); done(FilmData::Flip); }
void Film::flipAndScroll() { f.flipPalette = 0; start(FilmData::Flip | FilmData::Special); done(FilmData::Flip | FilmData::Special); }
void Film::pageZero() {
    d.drawnPage = d.shownPage = 0;
    screen.drawPage(0);
    screen.showPage(0);
}

// The picture begins at `at` and goes on at the top of the memory when the lines are used up.
void Film::sendScroll(u16 at) {
    const Screen::Strip strips[] = {{at, u16(f.scrollLines >> 4)}, {0, u16((0x1900 - f.scrollLines) >> 4)}};
    screen.scroll(strips, 2);
}
void Film::sendStrips() {
    Screen::Strip strips[3];
    for (int i = 0; i < 3; i++) strips[i] = {f.strips[i].start, f.strips[i].lines};
    screen.scroll(strips, 3);
}

// ---- pictures

void Film::load(Archive archive, u8 number) {
    const u16 archiveName = 0x3321, name = archive == Archive::Ending ? 0x6400 : 0x63F3;
    d.byte(archiveName) = u8(archive);
    d.byte(archiveName + 7) = u8('0' + u8(archive));
    d.byte(name + 4) = u8('0' + number / 10);
    d.byte(name + 5) = u8('0' + number % 10);
    service(Service::LoadUnpacked, {.ax = d.picture, .cx = 0, .dx = archiveName, .si = name, .di = 0});
}
void Film::takePalette(u16 to) { memcpy(d.at(to), segment(d.picture), PaletteSize); }
void Film::takePalette() { takePalette(FilmData::Palette); }

void Film::unpackPlanes(u16 from, u16 to) {
    unpackFrom(from, 0);
    unpack(to, 0);
    unpackMore(3);
}
void Film::unpackPlanes(u16 from, u16 to, u16 apart) {
    unpackFrom(from, 0);
    for (int i = 0; i < 4; i++, to += apart) unpack(to, 0);
}
void Film::unpackPicture(u16 from, u16 offset, u16 over, u16 to) {
    unpackFrom(from, offset);
    unpack(over, 0);
    unpackPlanes(over, to);
}
void Film::picture(Archive archive, u8 number, u16 over) {
    load(archive, number);
    takePalette();
    unpackPicture(over);
}

void Film::drawPicture(u16 block, u16 offset, u16 at) {
    const u8 *from = segment(block) + offset;
    const int words = from[0] | from[1] << 8, lines = from[2] | from[3] << 8;
    from += 4;
    for (auto p : Screen::Planes) {
        putRows(p, at, from, words, lines, words * 2);
        from += words * 2 * lines;
    }
}
void Film::drawFullPages(u16 block) {
    for (auto p : Screen::Planes) { screen.put(p, 0, segment(block), 0x7D00); block += 0x7D0; }
}

void Film::changeOver(u8 step) {
    fadeOut(step);
    fadesEnd();
    showOtherPage();
    setPalette(FilmData::Palette);
    fadeIn(step);
    fadesEnd();
}
void Film::drawBlock(u16 block, u16 planeApart, u16 from, u16 at, int words, int lines) {
    for (auto p : Screen::Planes) { putRows(p, at, segment(block) + from, words, lines, words * 2); block += planeApart; }
}
void Film::drawStraight(u16 block, u16 planeApart, u16 at, int words) {
    for (auto p : Screen::Planes) { screen.put(p, at, segment(block), words * 2); block += planeApart; }
}
void Film::rollDown(int words, u16 planeApart, u16 from, u16 at, int steps, u8 frames) {
    while (steps--) {
        otherPage();
        drawBlock(d.picture, planeApart, from, at, words, 4);
        from -= words * 4;
        at -= Line * 2;
        frameEnds();
        d.shortTimer = frames;
        flipAndScroll();
    }
    noScroll();
}

// Length, then numbers of bytes: below 80h that many stay as they are, above as many follow that are new.
void Film::applyChanges(Changes &c, Screen::Plane p, u16 at) {
    const u8 *const from = segment(c.segment);
    u16 i = c.offset;
    const u16 end = u16(i + (from[i] | from[u16(i + 1)] << 8));
    i += 2;
    while (i < end) {
        u8 count = from[i++];
        if (count & 0x80) {
            count &= 0x7F;
            screen.put(p, at, from + i, count);
            i += count;
        }
        at += count;
    }
    c.segment = u16(c.segment + (i >> 4));
    c.offset = i & 15;
}
void Film::changePicture(Changes &c, u16 at, u8 frames) {
    d.shortTimer = frames;
    otherPage();
    for (auto p : Screen::Planes) applyChanges(c, p, at);
    frameEnds();
    flip();
}

// ---- text layer

void Film::coverNothing() {
    for (u16 cell = 0; cell < 2000; cell++) screen.text(cell, 0);
    for (u16 cell = 0; cell < 2000; cell++) screen.textAttribute(cell, 0xE1);
}
// `character`: 0 blank, 1 a full black cell, or a JIS code, which takes two cells.
void Film::cover(u16 character, u16 at, u16 rows, u16 pairs) {
    u16 left = character ? 0x87 : 0, right = left;
    if (character > 1) {
        left = u16((character >> 8) - 0x20) | u16(character << 8);
        right = left | 0x80;
    }
    for (; rows--; at += 0xA0) {
        u16 cell = at / 2;
        for (int i = 0; i < pairs; i++) {
            for (u16 c : {left, right}) { screen.textAttribute(cell, 1); screen.text(cell++, c); }
        }
    }
}

// ---- music

void Film::play(u8 song, u8 loop) {
    if (song == 0xFF) return;
    const u16 name = 0x3321;
    d.byte(name) = loop;
    d.byte(name + 7) = u8('0' + loop);
    service(Service::PlaySong, {.ax = u16(song | ('0' + loop) << 8), .dx = name});
}
void Film::fadeMusic(u8 speed) {
    d.fadeMusicSpeed = speed;
    if (!(d.musicState & 1)) d.fadeMusicNow = 0xFF;
}

void Film::click() {
    while (poll().buttons & WasHeld) {}
    while (!(poll().buttons & AnyButton)) {}
}

void Film::stopFilm() {
    machine.maySkip = false;
    waitWhile([&] { return (d.keys[0] & 1) != 0; });       // or the same Esc would answer the next question
    stop(0xFF);
    dark();
    sendColours();
    screen.penMode(Screen::PenOff);
    pageZero();
    noScroll();
    clearBoth();
    coverNothing();
}

// ---- words

constexpr u16 WordsPlace = 0x5F63, WordsLine = 20;     // the first line begins here; so many lines of dots each

void Film::narrate(u16 text) {
    coverNothing();
    cover(1, 0xF00, 1, 40);
    u16 at = WordsPlace;
    f.wordsAt = at;
    f.wordsLines = 0;
    f.wordsAtOnce = 0;
    auto next = [&] { return code(text++); };
    for (;;) {
        u8 c;
        if (!machine.letter(text, c, at)) c = next();
        if (c >= 0x20) {
            const bool wide = isWide(c);
            const u16 jis = wide ? jisOf(c, next()) : narrowCode(c);
            const bool whole = wide && !narrowInWide(jis);
            fetchCharacter(jis);
            f.wordsAtOnce ? narrationAtOnce(at, whole) : narrationAppears(at, whole);
            at += whole ? 2 : 1;
            continue;
        }
        switch (c) {
        case 0x0D:
            ++f.wordsLines;
            f.wordsAt += WordsLine * Line;
            at = f.wordsAt;
            break;
        case 3:
            nextPageOfWords();
            f.wordsLines = 0;
            f.wordsAt = at = WordsPlace;
            break;
        case 8: show(next()); break;
        case 4: f.wordsAtOnce ^= 1; break;
        default: coverNothing(); return;
        }
    }
}
void Film::narrationAtOnce(u16 at, bool wide) {
    screen.pen(d.byte(places.colour));
    for (int line = 0; line < 16; line++) screen.put(Screen::Blue, u16(at + line * Line), d.at(u16(places.dots + line * 2)), wide ? 2 : 1);
    screen.penMode(Screen::PenOff);
}
// One more column of dots with each frame.
void Film::narrationAppears(u16 at, bool wide) {
    const int columns = wide ? 16 : 8;
    for (int shown = 1;; shown++) {
        const u16 mask = u16(0xFFFF0000u >> shown);
        d.shortTimer = 1;
        screen.pen(d.byte(places.colour));
        for (int line = 0; line < 16; line++) {
            const u8 *const from = d.at(u16(places.dots + line * 2));
            const u8 dots[2] = {u8(from[0] & mask >> 8), u8(from[1] & mask)};
            screen.put(Screen::Blue, u16(at + line * Line), dots, columns / 8);
        }
        screen.penMode(Screen::PenOff);
        if (shown == columns) return;
        frameEnds();
    }
}
// The old words roll up and away below the picture: the screen is made of three strips meanwhile.
void Film::nextPageOfWords() {
    const u16 lines = u16(f.wordsLines * WordsLine);
    f.strips[0].start = 0;
    f.strips[0].lines = 305;
    f.strips[1].start = 0x2FA8;
    f.strips[1].lines = lines;
    f.strips[2].start = 0x3E80;
    f.strips[2].lines = u16(95 - lines);
    startSpecial(WordsRoll);
    done(FilmData::Special);
    clearWords();
    startSpecial(StopScroll);
    done(FilmData::Special);
}
void Film::clearWords() {
    for (int line = 0; line < f.wordsLines * WordsLine; line++) fillPlanes(u16(WordsPlace + line * Line), 0, 42);
}

// A line of the rolling text into the picture block; narrow characters only take room there.
void Film::rollLine(u16 &text, u16 at, u16 &width) {
    if (machine.rolled(text, at, width)) return;
    const u16 first = at;
    for (;;) {
        const u8 c = d.byte(text++);
        if (c < 0x20) break;
        if (isWide(c)) {
            const u16 jis = jisOf(c, d.byte(text++));
            if (!narrowInWide(jis)) { fetchCharacter(jis); placeCharacter(at++); }
        }
        at++;
    }
    width = u16(at - first);
}
void Film::placeCharacter(u16 at) {
    for (int line = 0; line < 16; line++) memcpy(segment(d.picture) + u16(at + line * Line), d.at(u16(places.dots + line * 2)), 2);
}

void Film::wordsAppear() {
    for (int page = 0; page < 2; page++) {
        const u8 *from = d.at(FilmData::WordsBlock);
        u16 at = f.wordsPlace;
        screen.pen(15);
        for (int line = 0; line < 16; line++, at += Line - 38) {
            const u8 dots = d.byte(u16(FilmData::WordsPatterns + f.wordsStep * 16 + line));
            for (int i = 0; i < 38; i++) screen.write(Screen::Blue, at++, *from++ & dots);
        }
        screen.penMode(Screen::PenOff);
        otherPage();
    }
}

// ---- special effects, each called once a frame while the flag is set

bool Film::nextGlow(u16 phases) {
    if (!(--f.glowWait & 0x8000)) return false;
    f.glowWait = f.glowPace;
    const u16 next = u16(f.glowAt + 1);
    f.glowAt = next < phases ? next : u16(0);
    return true;
}
// One colour that goes round, sent at once.
void Film::glowOneColour(u16 table, u16 phases, u8 colour) {
    if (!nextGlow(phases)) return;
    const u8 *const c = d.at(u16(table + f.glowAt * 4));
    memcpy(d.palette + colour * 3, c, 3);
    screen.colour(colour, c[0], c[1], c[2]);
}

void Film::scrollEndless(int step) {
    sendScroll(f.scrollAt);
    const int at = f.scrollAt - step * Line / 2;
    f.scrollAt = u16(at < 0 ? 0x3E58 : at);
}
void Film::moveBeyond(int step, int lines, u16 wrap) {
    sendScroll(f.scrollAt);
    const int at = f.scrollAt - step;
    f.scrollAt = u16(at < 0 ? wrap : at);
    const u16 sum = u16(f.scrollLines + lines);
    f.scrollLines = sum > 0x1900 ? u16(sum - 0x1900) : sum;
}

void Film::specialEffect() {
    const bool once = [&] {                        // true: it wants to be asked for anew each time
        switch (f.special) {
        case Torches: glowOneColour(0x69C0, 4, 2); return false;
        case Clouds: glowOneColour(0x6A11, 2, 6); return false;
        case Candles:
            if (nextGlow(4)) { memmove(d.palette + 8 * 3, d.at(u16(0x6A19 + f.glowAt * 24)), 24); d.coloursChanged++; }
            return false;
        case Wings:
            if (!(--f.wingWait & 0x8000)) return false;
            f.wingWait = f.wingPace;
            f.wingAt = u16(f.wingAt + 1 < 16 ? f.wingAt + 1 : 0);
            memmove(d.palette + 14 * 3, d.at(u16(0x6922 + f.wingAt * 8)), 8);
            d.coloursChanged++;
            return false;
        case SkyAndStars:
            if (f.skySteps) {
                f.skySteps--;
                if (f.left) {
                    --f.left;
                    scrollEndless(1);
                    const u16 lines = u16(f.scrollLines + 0x10);
                    f.scrollLines = lines <= 0x1900 ? lines : u16(0x10);
                }
            }
            if (d.blendTo) {                       // two colours of the sky, until the list ends
                if (!(--f.glowWait & 0x8000)) return false;
                f.glowWait = f.glowPace;
                u16 at = d.blendTo;
                for (u8 colour : {13, 15}) { const u8 *const c = d.at(at); screen.colour(colour, c[0], c[1], c[2]); at += 4; }
                d.blendTo = d.byte(at) == 0xFF ? u16(0) : at;
            }
            return false;
        case PictureUp:
            if (d.shortTimer) return false;
            if (f.left) {
                --f.left;
                d.shortTimer = 3;
                sendScroll(f.scrollAt);
                f.scrollAt -= Line / 2;
            } else if (!(f.scrollMode & 1)) {
                stop(FilmData::Special);
                if (f.scrollMode & 2) return false;
                dark();
                d.coloursChanged++;
                sendScroll(0);
                showOtherPage();
            }
            return false;
        case Slide:
            if (!f.left) return true;
            --f.left;
            if (f.left == f.turn) showOtherPage();
            sendScroll(f.scrollAt);
            ++f.scrollAt;
            return false;
        case SlideOnce:
            if (!(f.left & 1)) { sendScroll(f.scrollAt); --f.scrollAt; }
            return true;
        case Flicker:
            f.blinkCount = (f.blinkCount + 1) & 3;
            if (!f.blinkCount) showOtherPage();
            return false;
        case PictureFalls: moveBeyond(0x190, 0xA0, 0x3CF0); return true;
        case PictureRises: {
            sendScroll(f.scrollAt);
            const u16 at = u16(f.scrollAt + 0x140);
            f.scrollAt = at < 0x3E80 ? at : u16(0);
            f.scrollLines = f.scrollLines >= 0x80 ? u16(f.scrollLines - 0x80) : u16(0x1900);
            return true;
        }
        case DownByLine: case DownByLine2: moveBeyond(Line / 2, 0x10, 0x3E58); return true;
        case Sideways: sendScroll(f.scrollAt); ++f.scrollAt; return true;
        case UpByLine:
            sendScroll(f.scrollAt);
            f.scrollAt += Line / 2;
            f.scrollLines = f.scrollLines >= 0x10 ? u16(f.scrollLines - 0x10) : u16(0x1900);
            return true;
        case WordsAppear: wordsAppear(); return ++f.wordsStep >= 16;
        case WordsRoll:
            if (!f.stripsLeft) return true;
            f.strips[1].start += Line / 2;
            --f.strips[1].lines;
            ++f.strips[2].lines;
            sendStrips();
            return false;
        case StopScroll: { const Screen::Strip all = {0, 400}; screen.scroll(&all, 1); return true; }
        }
        return false;
    }();
    if (once) stop(FilmData::Special);
}
}
