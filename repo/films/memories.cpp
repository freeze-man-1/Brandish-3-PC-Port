#include "memories.h"
#include <cstdlib>

namespace films {

namespace {
constexpr int Seen = 22, Shown = 20;               // tiles of 16x16 dots: what is put together, what gets on the screen
constexpr u16 Wide = 28;                           // and what is laid out before the quarter steps are cut off
constexpr u16 Layout = 0x8AA0, View = 0x96E0, Combined = 0xA238, Opacity = 0xA638;
constexpr u16 Black = 0x100;
constexpr u8 Whole = 0, Holes = 1, Nothing = 0x80; // opacity of a tile
}

// ---- places

Step Memories::ahead(int direction) const { const u8 *s = d.at(u16(0x628E + (direction & 3) * 2)); return {std::int8_t(s[0]), std::int8_t(s[1])}; }
Step Memories::aslant(int direction) const { const u8 *s = d.at(u16(0x628E + (direction & 7) * 2)); return {std::int8_t(s[0]), std::int8_t(s[1])}; }
u8 Memories::height(Spot p) const { return u8(d.byte(u16(0x1C02 + (p.x >> 2) * 32 + (p.y >> 2))) >> 2); }

// ---- the stage: tiles of the map, the actors' pictures, who stands where, the script

void Memories::numberTiles(u16 at, u16 count, u16 first) {
    for (u8 *p = segment(at); count--; p += 2) { const u16 n = u16((p[0] | p[1] << 8) + first); p[0] = u8(n); p[1] = u8(n >> 8); }
}
// Colour 15 is the one that lets through. Has a tile none of it, some, or only that?
void Memories::countTransparent(u16 first, u16 count) {
    for (u16 n = first; n < first + count; n++) {
        const u8 *const p = tile(n);
        u8 all = 0xFF, any = 0;
        for (int i = 0; i < 32; i++) { const u8 hole = p[i] & p[i + 32] & p[i + 64] & p[i + 96]; all &= hole; any |= hole; }
        d.byte(u16(Opacity + n)) = !any ? Whole : all == 0xFF ? Nothing : Holes;
    }
}

void Memories::loadTiles(u8 number, u8 archive) {
    if (number == d.byte(0x6497)) return;
    const u16 archiveName = 0x3321, name = 0x63A5;
    d.byte(archiveName) = archive;
    d.byte(archiveName + 7) = u8('0' + archive);
    d.byte(name + 6) = u8('0' + number / 10);
    d.byte(name + 7) = u8('0' + number % 10);
    service(Service::LoadFile, {.ax = d.frames, .cx = 0, .dx = archiveName, .si = name, .di = 0});
    unpack(d.stage, 0);
    unpack(DataSegment, 0xB0B8);                   // tiles that move: water
    memmove(d.at(0x8A40), segment(d.packed.segment) + d.packed.offset, PaletteSize);
    numberTiles(d.stage, 0x2000, 0x100);
    for (u16 i = 0; i < 0x800; i++) d.word(u16(0xB0B8 + i * 2)) += 0x100;
    countTransparent(0x100, 0x180);
    d.byte(0x6497) = number;
    // the first bytes are no tiles but tell from which height on nobody can walk or fly, and so on
    u8 *const head = segment(d.stage);
    auto take = [&](int at, int less) { const u8 v = u8(head[at] - less); head[at] = less ? 1 : 0xFF; return v; };
    d.byte(0x649A) = take(0, 0);
    d.byte(0x649B) = take(1, 1);
    d.word(0x6498) = u16(0x100 + take(2, 0));
    d.byte(0x654A) = take(4, 0);
    d.byte(0x654B) = take(5, 1);
    d.byte(0x654C) = take(6, 0);
    d.byte(0x654D) = take(7, 1);
}

void Memories::loadActors(u8 number, u8 archive) {
    if (number == d.byte(0x6496)) return;
    const u16 archiveName = 0x3321, name = 0x63B2;
    d.byte(archiveName) = archive;
    d.byte(archiveName + 7) = u8('0' + archive);
    d.byte(name + 5) = u8('0' + number / 10);
    d.byte(name + 6) = u8('0' + number % 10);
    service(Service::LoadFile, {.ax = d.blockB, .cx = 0, .dx = archiveName, .si = name, .di = 0});
    const u8 *const count = segment(d.packed.segment) + d.packed.offset;
    d.word(0x648D) = u16((count[0] << 8 | count[1]) << 1);
    d.packed.offset += 2;
    unpack(d.stage, 0x4C00);
    const u16 words = d.word(0x648D);
    numberTiles(u16(d.stage + 0x4C0), words, 0x400);
    countTransparent(0x400, words / 2);
    if (words > 0x800) d.byte(0x6494) = 0xFF;
    if (words > 0x400) d.byte(0x6495) = 0xFF;
    d.byte(0x6496) = number;
}

void Memories::loadHero(u8 number, u8 hero) {
    const u16 which = u16(number | hero << 8);
    if (d.word(0x6492) == which) return;
    const u16 archiveName = 0x3318, name = 0x63B2;
    d.byte(archiveName) = 0;
    d.byte(archiveName + 7) = u8(hero == 10 ? 'A' : '0' + hero);
    d.byte(name + 5) = u8('A' + hero);
    d.byte(name + 6) = u8('0' + number);
    service(Service::LoadFile, {.ax = d.blockA, .cx = 0, .dx = archiveName, .si = name, .di = 0});
    unpack(d.stage, 0x4000);
    numberTiles(u16(d.stage + 0x400), 0x600, 0x280);
    countTransparent(0x280, 0x180);
    d.word(0x6492) = which;
}

void Memories::loadLetters() {
    const u16 name = 0x63B2;
    d.byte(name + 5) = 'Z';
    d.byte(name + 6) = '1';
    service(Service::LoadFile, {.ax = d.blockE, .cx = 0, .dx = 0x330F, .si = name, .di = 0});
    unpack(d.stage, 0x7400);
    numberTiles(u16(d.stage + 0x740), 0x600, 0x880);
    countTransparent(0x880, 0x180);
}

// Memories are brown: the colours of the map by their brightness.
void Memories::warmColours(u16 from) {
    u8 *to = d.at(FilmData::Palette);
    for (int i = 0; i < 15; i++, from += 3) {
        const int grey = u8(d.byte(from) + d.byte(u16(from + 1)) + d.byte(u16(from + 2))) / 3;
        for (int part = 0; part < 3; part++) *to++ = u8(d.byte(u16(0x76E0 + grey * 3 + part)) * 0xFF >> 8);
    }
    for (int part = 0; part < 3; part++) *to++ = 15;
}

void Memories::prepare(u16 stage) {
    d.word(places.random) = 0x7F28;                // so the memories are the same each time
    d.byte(0x6458) = 0;
    for (int i = 0; i < 47; i++) actor(u16(0xC00 + i * sizeof(Actor))).flags |= Actor::Free;
    memset(d.at(0x9AA8), 0xFF, 0x3C8 * 2);
    loadTiles(d.byte(stage), 7);
    loadActors(d.byte(u16(stage + 1)), 7);
    d.byte(0x6483) = d.byte(u16(stage + 2));
    loadHero(d.byte(u16(stage + 2)), d.hero);
    d.byte(0x76D3) = d.byte(u16(stage + 3));
    d.word(0x76CC) = d.word(u16(stage + 4));       // the rule of this stage
    d.word(0x76CA) = d.word(u16(stage + 6));       // where the view is on the screen
    d.word(0x7744) = d.word(u16(stage + 8));       // its words
    d.byte(0x7746) = 0;
    for (u16 p = d.word(u16(stage + 10)); d.byte(p) != 0xFF; p += 10) {
        const u16 at = u16(Hero + std::int8_t(d.byte(p)) * int(sizeof(Actor)));
        const u8 *const list = d.at(u16(p + 1));
        Actor &a = actor(at);
        a.kind = list[0];
        a.picture = list[1];
        a.facing = list[2];
        a.program = list[3];
        a.pace = a.wait = list[4];
        a.flags = list[5];
        a.state = list[6];
        a.place = a.target = {u8(list[8] << 2), u8(list[7] << 2)};
        a.action = 0;
        if (at != Hero) a.pose = a.pose2_ = a.more_[0] = a.more_[1] = 0;
    }
    memcpy(d.at(0xC486), &code(d.word(u16(stage + 12))), 0x400);
    warmColours(0x8A40);
}

void Memories::moveWater() {
    if (!(--d.word(0x6550) & 0x8000)) return;
    d.word(0x6550) = d.word(0x2118);
    d.word(0x654E) = (d.word(0x654E) + 1) & 3;
    for (u16 i = 0; i < 4; i++) {
        const u8 square = d.byte(u16(0x654A + i));
        if (square != 0xFF) memcpy(segment(d.stage) + square * 256, d.at(u16(0xB0B8 + i * 1024 + d.word(0x654E) * 256)), 256);
    }
}

// ---- the script: ten steps a second. A step: numbers of actors and what they are to do, until 80h

void Memories::play(u16 script) {
    u8 &pause = d.byte(0xC483);
    pause = 1;
    while (d.byte(script) != 0xFF || pause != 1) {
        d.shortTimer = 6;
        actAll();
        script = scriptStep(script);
        titleStep();
        d.byte(0x6442)++;
        moveWater();
        stageRule();
        drawView();
        frameEnds();
    }
}

u16 Memories::scriptStep(u16 script) {
    u8 &pause = d.byte(0xC483);
    if (pause != 1) pause--;
    else {
        Actor *who = nullptr;
        for (u8 c; (c = d.byte(script++)) != 0x80;) {
            if (std::int8_t(c) < 0x20) who = &actor(u16(Hero + c * sizeof(Actor)));
            else command(u8(c - 0x20), script, who);
        }
    }
    walkActors();
    return script;
}

void Memories::command(u8 what, u16 &script, Actor *&who) {
    auto byte = [&] { return d.byte(script++); };
    auto word = [&] { const u16 v = d.word(script); script += 2; return v; };
    auto move = [&](u8 direction) { who->moving |= 1; who->direction = direction; who->steps = byte(); };
    switch (what) {
    case 0: move(0); break;
    case 1: move(0xFF); break;
    case 2: move(1); break;
    case 3: move(2); break;
    case 4: who->facing = (who->facing - 1) & 3; break;
    case 5: who->facing = (who->facing + 1) & 3; break;
    case 6: who->picture = byte(); break;
    case 7: { const u16 p = word(); who->place = who->target = {u8(p), u8(p >> 8)}; break; }
    case 8: who->flags |= Actor::Free; break;
    case 9: who->flags &= u8(~Actor::Free); break;
    case 10: d.shortTimer = byte(); break;
    case 11: d.byte(0xC483) = byte(); break;
    case 17: fadeMusic(byte()); break;
    case 18: { const u8 number = byte(); addEffect(byte(), number); break; }
    case 19: who->facing = byte(); break;
    case 28: sceneFunction(word(), *who); break;
    case 31: who->program = byte(); break;
    case 32: who->look |= Actor::WasHit; break;
    case 33: who->look |= Actor::Lit; break;
    case 34: who->flags = byte(); break;
    case 35: who->state = byte(); break;
    case 36: who->look = byte(); break;
    case 37: for (u8 count = byte(), direction = byte(); count; count--) step(*who, direction); break;
    case 38: who->action = byte(); break;
    case 39: who->wait = byte(); break;
    }
}

void Memories::walkActors() {
    for (int i = 31; i >= 0; i--) {
        Actor &a = actor(u16(Hero + i * sizeof(Actor)));
        if (!(a.moving & 1)) continue;
        if (&a == &hero()) step(a, a.direction);
        else if (a.wait-- == 0 || a.wait >= 0x80) {
            a.wait = a.pace;
            const bool changes = a.flags & 1;
            if (a.flags & 2 && !changes) a.picture ^= 1;
            else if (a.flags & 2) a.picture = (a.picture + 1) & 3;
            step(a, a.direction);
        }
        if (--a.steps == 0) a.moving &= 0xFE;
    }
    if (d.word(0xC484)) d.byte(0xBD8) = 0x3F;
}

// Words appear in the course of a stage: how long to wait, or a line of text.
void Memories::titleStep() {
    u8 &pause = d.byte(0x7746);
    Word &at = d.word(0x7744);
    if (pause == 0xFF) return;
    if (pause) { pause--; return; }
    switch (d.byte(at)) {
    case 0:
        pause = d.byte(u16(at + 1));
        at += 2;
        break;
    case 1:
        d.byte(0x7740) = d.byte(u16(at + 1));
        f.wordsPlace = d.word(u16(at + 2));
        prepareWords(d.word(u16(at + 4)));
        f.wordsStep = 0;
        start(FilmData::Special);
        at += 6;
        break;
    default: pause = 0xFF;
    }
}
void Memories::prepareWords(u16 text) {
    if (machine.subtitled(text)) return;
    constexpr int Width = 38;
    memset(d.at(FilmData::WordsBlock), 0, 0x500);
    u16 at = FilmData::WordsBlock;
    for (u8 c; (c = d.byte(text++)) >= 0x20;) {
        const bool pair = isWide(c);
        const u16 jis = pair ? jisOf(c, d.byte(text++)) : narrowCode(c);
        const int bytes = pair && !narrowInWide(jis) ? 2 : 1;
        fetchCharacter(jis);
        for (int line = 0; line < 16; line++) memcpy(d.at(u16(at + line * Width)), d.at(u16(places.dots + line * 2)), size_t(bytes));
        at += u16(bytes);
    }
}

// ---- the view: squares of the map, turned so that the hero looks up, walls over floors, actors in between.
// All lists of tiles go down the screen first, then to the right: a "row" here is a column there.

u16 Memories::groundTiles(Spot square) const {
    if (square.y > 0x1F || square.x > 0x1F) return d.word(0x211B);
    const u8 ground = d.byte(u16(0x1C02 + square.x * 32 + square.y));
    const u8 kind = ground & 0xFC, turned = u8(ground - view()) & 3;       // some look different from each side
    return u16((kind | turned) << 6);
}

void Memories::composeGround(Spot at) {
    if (const u8 shakes = d.byte(0x645D)) {
        const u8 *const by = d.at(u16(0x64D4 + (shakes & 3) * 2));
        at = {u8(at.y + by[0]), u8(at.x + by[1])};
    }
    // for each side: the first square, steps to the next column and row, the sign of the quarters, the corner of the view
    const u8 *const side = d.at(u16(0x64E8 + view() * 16));
    Spot square = {u8((at.y >> 2) + side[1]), u8((at.x >> 2) + side[0])};
    const Spot corner = {u8(at.y + side[9]), u8(at.x + side[8])};
    d.byte(0x64B6) = corner.y;
    d.byte(0x64B7) = corner.x;
    const u8 *const stage = segment(d.stage);
    u8 *const floor = d.at(Layout), *const walls = floor + Wide * Wide * 2;
    for (int row = 0; row < 7; row++) {
        Spot s = square;
        for (int column = 0; column < 8; column++) {
            // each square has four rows of eight tiles: left half for the walls (they stand over the square to the left), right half floor
            const u8 *const tiles = stage + groundTiles(s);
            for (int line = 0; line < 4; line++) {
                const int here = ((row * 4 + line) * Wide + column * 4) * 2;
                if (column) memcpy(walls + here - 8, tiles + line * 16, 8);
                if (column < 7) memcpy(floor + here, tiles + line * 16 + 8, 8);
            }
            s = {u8(s.y + side[3]), u8(s.x + side[2])};
        }
        square = {u8(square.y + side[5]), u8(square.x + side[4])};
    }
    int across = std::abs(std::int8_t((at.x & 3) + side[6])), down = std::abs(std::int8_t((at.y & 3) + side[7]));
    if (view() & 1) std::swap(across, down);
    cut_ = u16((across * Wide + down) * 2);        // the quarters of a square that do not show
    const u16 limit = d.word(0x6498);
    for (int row = 0; row < Seen; row++)
        for (int column = 0; column < Seen; column++) {
            const u16 from = u16(Layout + cut_ + (row * Wide + column) * 2);
            const u16 below = d.word(from), above = d.word(u16(from + Wide * Wide * 2));
            d.word(u16(View + (row * Seen + column) * 2)) = above < limit ? above : below;
        }
}

// What cannot be reached from the hero's place without going through dark tiles is black. The filling goes line by
// line; the tiles met get a mark in their highest bit.
void Memories::findVisible() {
    const std::int16_t open = std::int16_t(u16(d.word(0x6498)));
    auto cell = [&](int i) -> Word & { return d.word(u16(View + i * 2)); };
    auto isOpen = [&](int i) { return std::int16_t(u16(cell(i))) >= open; };
    auto mark = [&](int i) { d.byte(u16(View + i * 2 + 1)) |= 0x80; };
    struct Run { int first, after, length, rest; };                      // rest: cells still to be looked at when it began
    int rowStart = (Seen / 2) * Seen, rowEnd = rowStart + Seen;
    auto find = [&](int i, int count, Run &r) {
        r = {i, i, 0, count};
        while (!isOpen(i)) { mark(i); if (--r.rest == 0) return false; i++; }
        r.first = i;
        do {
            r.length++;
            mark(i++);
            if (i >= rowEnd) { r.after = i; return true; }
        } while (isOpen(i));
        mark(i);
        r.after = i;
        return true;
    };
    auto toTheLeft = [&](int &i) {
        int n = 0;
        for (i--; i >= rowStart; i--) { const bool more = isOpen(i); mark(i); if (!more) break; n++; }
        i++;
        return n;
    };
    struct Task { int length, at, direction; };
    std::vector<Task> tasks;
    Run run;
    int at = 258, tries = 4;
    while (!(isOpen(at) && find(at, 1, run))) { if (--tries == 0) break; at--; }
    if (tries) {
        at = run.first;
        const int left = toTheLeft(at);
        tasks.push_back({run.length + left, at, Seen});
        Task t = {run.length + left, at, -Seen};
        for (;;) {
            t.at += t.direction;
            bool turnBack = false;
            if (t.at >= 0 && t.at < Seen * Seen) {
                rowStart = t.at / Seen * Seen;
                rowEnd = rowStart + Seen;
                if (find(t.at, t.length, run)) {
                    int first = run.first, more = 0;
                    if (run.rest == t.length) more = toTheLeft(first);
                    tasks.push_back({run.length + more, first, t.direction});
                    if (more >= 2) tasks.push_back({more - 1, first, -t.direction});
                    for (;;) {
                        const int beyond = run.length - run.rest + 1;
                        if (beyond >= 0 && beyond < 3) break;
                        if (beyond >= 3) {         // it reaches further than the line before: back there as well
                            const int skip = run.rest + 1;
                            t = {run.length - skip, run.first + skip, -t.direction};
                            turnBack = true;
                            break;
                        }
                        const int next = run.after + 1;
                        if (next >= rowEnd || !find(next, run.rest - run.length - 1, run)) break;
                        tasks.push_back({run.length, run.first, t.direction});
                    }
                }
            }
            if (turnBack) continue;
            if (tasks.empty()) break;
            t = tasks.back();
            tasks.pop_back();
        }
    }
    for (int i = 0; i < Seen * Seen; i++) cell(i) = cell(i) & 0x8000 ? u16(cell(i) & 0x7FFF) : Black;
}

bool Memories::visible(Spot p) const {
    const u8 *const by = d.at(u16(0x64E0 + view() * 2));
    int x = std::int8_t(u8(by[1] + p.x)), y = std::int8_t(u8(by[0] + p.y));
    if (x < 0) x = 0x7F;
    if (y < 0) y = 0x7F;
    x -= std::int8_t(d.byte(0x64B7));
    y -= std::int8_t(d.byte(0x64B6));
    return x >= 0 && std::int8_t(x) < 0x18 && y >= 0 && std::int8_t(y) < 0x18;
}

// One tile over another gives a new one, which is kept until the picture is done: the same pair comes often.
u16 Memories::combine(u16 below, u16 above) {
    const u8 effect = d.byte(0x64BA);
    Word &made = d.word(0x64B8);
    if (below >= 0x100 && below < d.word(0x6498)) return below;
    const u8 opacity = d.byte(u16(Opacity + above));
    if (opacity & 0x80) return below;
    if (opacity == Whole && !effect) return above;
    if (made >= 0x100) return below;
    const u16 number = made;
    u8 *const to = tile(number);
    const u8 *const a = tile(above);
    if (opacity == Whole && effect == 3) {
        d.word(u16(Combined + number * 2)) = 0xFFFF;
        ++made;
        memcpy(to, a, 32);
        memset(to + 32, 0xFF, 64);
        memcpy(to + 96, a + 96, 32);
        return number;
    }
    const u16 what = u16(effect << 13 | above);
    for (u16 i = 0; i < made; i++) if (d.word(u16(Combined + i * 2)) == below && d.word(u16(Combined + 0x200 + i * 2)) == what) return i;
    d.word(u16(Combined + number * 2)) = below;
    d.word(u16(Combined + 0x200 + number * 2)) = what;
    ++made;
    const u8 *const b = tile(below);
    for (int i = 0; i < 32; i++) {
        const u8 hole = a[i] & a[i + 32] & a[i + 64] & a[i + 96], solid = u8(~hole);
        for (int p = 0; p < 4; p++) {
            u8 dots = a[i + p * 32] & solid;
            if (effect >= 3) dots = p == 1 || p == 2 ? solid : p == 0 && effect == 4 ? u8(~a[i] & solid) : dots;      // struck: nearly white
            to[i + p * 32] = u8((b[i + p * 32] & hole) | dots);
        }
    }
    return number;
}

void Memories::drawActorPicture(Actor &a, u16 picture, Spot at) {
    const u8 *const side = d.at(u16(0x6528 + view() * 8));
    d.word(0x6548) = d.word(u16(0x652C + view() * 8));
    if (!(a.flags & Actor::Small)) at = {u8(at.y + side[6]), u8(at.x + side[7])};
    const std::int16_t column = std::int16_t(u16(d.word(u16(0x652A + view() * 8)))), row = std::int16_t(u16(d.word(0x6548)));
    u16 line = u16(picture * 32 + d.word(u16(0x6528 + view() * 8)));
    for (int y = 0; y < 4; y++, line += u16(row), at.x++) {
        u16 from = line;
        Spot s = at;
        for (int x = 0; x < 4; x++, from += u16(column), s.y++) {
            u8 down = u8(s.x - d.byte(0x64B7)), across = u8(s.y - d.byte(0x64B6));
            if (down >= 20 || across >= 20) continue;
            switch (view() & 3) {
            case 1: { const u8 k = across; across = u8(19 - down); down = k; break; }
            case 2: down = u8(19 - down); across = u8(19 - across); break;
            case 3: { const u8 k = down; down = u8(19 - across); across = k; break; }
            }
            Word &cell = d.word(u16(View + ((down + 1) * Seen + across + 1) * 2));
            const u8 *const t = segment(d.stage) + u16(from + 0x4000);
            cell = combine(cell, u16(t[0] | t[1] << 8));
        }
    }
}

u16 Memories::pictureOf(const Actor &a) const {
    if (!a.kind) return a.picture;
    return u16(u8(a.picture + a.kind) * 4 | ((a.facing - view()) & 3));
}
void Memories::drawActor(Actor &a, u16 picture, Spot at) {
    const u8 struck = a.look & (Actor::WasHit | Actor::Lit);
    if (struck) d.byte(0x64BA) = a.look & Actor::Lit ? 4 : 3;
    if (visible(at)) drawActorPicture(a, picture, at);
    if (struck) {
        d.byte(0x64BA) = 0;
        a.look &= u8(~(Actor::WasHit | Actor::Lit));
    }
}

void Memories::drawActors() {
    auto placeOf = [&](const Actor &a) {           // half way between two squares
        if (!(a.look & Actor::Between)) return a.place;
        const u8 *const by = d.at(u16(0x64CC + a.facing * 2));
        return Spot{u8(a.place.y + by[0]), u8(a.place.x + by[1])};
    };
    auto number = [&](int i) -> Actor & { return actor(u16(Hero + i * sizeof(Actor))); };
    for (int i = 0; i < 32; i++) {
        Actor &a = number(i);
        if (!(a.flags & Actor::Free) && a.state & Actor::OnFloor) drawActor(a, pictureOf(a), placeOf(a));
    }
    // the farthest first
    const u8 *const order = d.at(u16(0x64BC + view() * 4));
    const u8 end = order[1];
    const u16 key = u16(order[2] | order[3] << 8);
    for (;;) {
        u8 farthest = order[0];
        Actor *next = nullptr;
        for (int i = 0; i < 32; i++) {
            Actor &a = number(i);
            if (a.flags & Actor::Free || a.state & (Actor::Drawn | Actor::OnFloor)) continue;
            const u8 at = *(reinterpret_cast<const u8 *>(&a) + key);
            if (end ? at > farthest : at < farthest) continue;
            if (at == farthest && a.state & Actor::InFront) continue;
            farthest = at;
            next = &a;
        }
        if (farthest == end || !next) break;
        next->state |= Actor::Drawn;
        if (next->kind & 0x80) continue;
        drawActor(*next, pictureOf(*next), placeOf(*next));
    }
    for (int i = 0; i < 32; i++) number(i).state &= u8(~Actor::Drawn);
    for (int i = 0; i < 16; i++) {
        Actor &a = actor(u16(Effects + i * sizeof(Actor)));
        if (!(a.flags & Actor::Free)) drawActor(a, pictureOf(a), a.place);
    }
}

void Memories::drawView() {
    d.word(0x64B8) = 0;
    const Spot at = hero().place;
    composeGround(at);
    findVisible();
    drawActors();
    // the walls once more over the actors
    const u16 walls = u16(Layout + Wide * Wide * 2 + cut_);
    for (int row = 0; row < Seen; row++)
        for (int column = 0; column < Seen; column++) {
            Word &cell = d.word(u16(View + (row * Seen + column) * 2));
            cell = combine(cell, d.word(u16(walls + (row * Wide + column) * 2)));
        }
    d.pointerFrozen = 1;
    otherPage();
    // only tiles that are others than on this page before; those just put together are always sent
    const u16 before = d.drawnPage ? 0x790 : 0x3C8;
    for (int column = 0; column < Shown; column++)
        for (int row = 0; row < Shown; row++) {
            const u16 cell = u16(View + ((column + 1) * Seen + row + 1) * 2);
            const u16 n = d.word(cell);
            Word &last = d.word(u16(cell + before));
            if (n >= 0x100 && last == n) continue;
            last = n;
            const u16 place = u16(d.word(0x76CA) + column * 2 + row * 16 * Line);
            const u8 *from = tile(n);
            for (auto p : Screen::Planes) { putRows(p, place, from, 1, 16, 2); from += 32; }
        }
    const u16 now = d.frame;
    waitWhile([&] { return d.frame == now; });
    showOtherPage();
    d.pointerFrozen = 0;
}

// ---- how actors move

// Four of these take an actor from one square to the next. `direction` counts from where it looks.
void Memories::step(Actor &a, int direction) {
    Step s;
    if (a.phase()) {
        a.action = u8((a.action & 0xFC) | ((a.phase() + 1) & 3));
        s = ahead(a.action >> 6);
    } else {
        const int way = (direction + a.facing) & 3;
        s = ahead(way);
        a.action = u8(((a.action & 0x3C) | way << 6) + 1);
        a.target = a.place + s * 4;
    }
    a.place = a.place + s;
    if (!a.phase()) a.target = a.place;
    if (&a != &hero()) return;
    d.byte(0x645A) = 1;
    d.byte(0x645B) = 0;
    a.picture = (a.picture + 1) & 3;
}
// The same if nothing is in the way.
void Memories::tryStep(Actor &a, int direction) {
    if (!a.phase() && (actorAt(a, a.facing + direction) || shut(a.place + ahead(a.facing + direction) * 4, walkLimit()))) return;
    step(a, direction);
}

Actor *Memories::actorAt(const Actor &self, int direction) const {
    const Spot p = self.place + ahead(direction) * 4;
    if (!inside(p)) return nullptr;
    for (int i = 0; i < 32; i++) {
        Actor &a = actor(u16(Hero + i * sizeof(Actor)));
        if (&a != &self && !(a.flags & (Actor::Free | Actor::NotThere)) && a.target == p) return &a;
    }
    return nullptr;
}
Actor *Memories::touching(const Actor &self) const {
    for (int i = 0; i < 32; i++) {
        Actor &a = actor(u16(Hero + i * sizeof(Actor)));
        if (&a == &self || a.flags & (Actor::Free | Actor::NotThere) || (a.target != self.place && a.place != self.place)) continue;
        return &a == &hero() && a.doing() == 5 ? nullptr : &a;
    }
    return nullptr;
}
bool Memories::heroIsPrey() const { return !d.byte(0x812) && !d.byte(0x6458) && hero().doing() != 5; }
// Behind 8, left 4, ahead 2, right 1.
u8 Memories::preyAround(const Actor &a) const {
    const Actor *const friends = &actor(Companions);
    u8 around = 0;
    for (int i = 0; i < 4; i++) {
        const Spot p = a.place + ahead(a.facing - 2 + i) * 4;
        bool prey;
        if (p == hero().place) prey = heroIsPrey();
        else prey = (!(friends[0].flags & Actor::Free) && friends[0].place == p) || (!(friends[1].flags & Actor::Free) && friends[1].place == p);
        around = u8(around << 1 | prey);
    }
    return around;
}
Actor *Memories::preyAhead(const Actor &a) const {
    const Spot p = a.place + ahead(a.facing) * 4;
    if (hero().place == p || hero().target == p) return heroIsPrey() ? &hero() : nullptr;
    for (int i = 0; i < 2; i++) {
        Actor &c = actor(u16(Companions + i * sizeof(Actor)));
        if (!(c.flags & Actor::Free) && (c.place == p || c.target == p)) return &c;
    }
    return nullptr;
}
// Some kinds of ground stop those that walk of their own will.
bool Memories::canWalk(const Actor &a, int direction) const {
    const Spot p = a.place + ahead(direction) * 4;
    if (actorAt(a, direction) || shut(p, walkLimit())) return false;
    const u8 h = height(p);
    return !(h == 1 || h == 2 || (h >= 4 && h <= 6) || (!(a.state & 0x10) && (h == 7 || h == 8)));
}
void Memories::turnAtRandom(Actor &a) { a.facing = u8(a.facing + (random() & 2) - 1) & 3; }
void Memories::turnTo(Actor &a, u8 around) {
    around &= 5;
    const int by = around == 1 ? 1 : around == 4 ? -1 : u8(random()) > 0x7F ? 1 : -1;
    a.facing = u8(a.facing + by) & 3;
}
// Straight on, sometimes to the side at a corner, but never twice without a step.
Memories::Walk Memories::wander(Actor &a) {
    if (!(a.state & Actor::HasTurned)) {
        u8 open = 0;
        for (int i = 0; i < 4; i++) open = u8(open << 1 | canWalk(a, a.facing - 2 + i));
        if (!open) { a.facing = towardsHero(a); return Walk::Turned; }
        open &= 7;
        if (!open) { turnAtRandom(a); return Walk::Turned; }
        a.state |= Actor::HasTurned;
        const bool straight = open == 2 || (open != 1 && open != 4 && open & 2 && random() < 0xB32F);
        if (!straight) { turnTo(a, open); return Walk::TurnedAtCorner; }
    }
    a.state &= u8(~Actor::HasTurned);
    tryStep(a, 0);
    return Walk::Moved;
}
u8 Memories::towardsHero(const Actor &a) const {
    const std::int8_t across = std::int8_t(a.place.x - hero().place.x), down = std::int8_t(a.place.y - hero().place.y);
    if (u8(std::abs(across)) >= u8(std::abs(down))) return across < 0 ? 1 : 3;
    return down < 0 ? 2 : 0;
}
bool Memories::seesHero(const Actor &a) const {
    const Spot from = a.place, to = hero().target;
    if (from == to || (from.x != to.x && from.y != to.y)) return false;
    const int by = from.x != to.x ? (from.x < to.x ? 32 : -32) : from.y < to.y ? 1 : -1;
    auto cell = [](Spot p) { return u16((p.x >> 2) * 32 + (p.y >> 2)); };
    const u8 limit = u8(flyLimit() * 4);
    for (u16 at = cell(from);;) {
        at = u16(at + by);
        if (at == cell(to)) return true;
        if (d.byte(u16(0x1C02 + at)) >= limit) return false;
    }
}
void Memories::hit(const Actor &attacker, Actor &victim) {
    if (victim.traits & 0x80) return;
    d.byte(0x6555) = u8(attacker.facing - victim.facing) & 3;
    if (&victim == &hero() || !(victim.flags & Actor::Unreal)) victim.look |= Actor::WasHit;
}

Actor &Memories::newEffect(u16 model) {
    int i = 0;
    while (i < 16 && !(actor(u16(Effects + i * sizeof(Actor))).flags & Actor::Free)) i++;
    Actor &e = actor(u16(Effects + (i < 16 ? i : 0) * sizeof(Actor)));
    e = actor(model);
    return e;
}
Actor *Memories::newCompanion(u16 model) {
    for (int i = 0; i < 2; i++) {
        Actor &c = actor(u16(Companions + i * sizeof(Actor)));
        if (c.flags & Actor::Free) { c = actor(model); return &c; }
    }
    return nullptr;
}
}
