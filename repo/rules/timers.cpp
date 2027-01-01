// What the maps do by themselves in every step of the game: clocks run out, floors come and go, water flows, the parts of
// large creatures follow their head. And what the ground does to the hero where the map's list has no event for his square.
#include "puzzles.h"

namespace rules {
namespace {
constexpr u8 Harmless = 0;
constexpr int Spells = 16;

Place ahead(const Event &e, Place p, u8 direction, int quarters) {
    const Place step = e.g.steps[direction & 3];
    return {u8(p.y + quarters * step.y), u8(p.x + quarters * step.x)};
}

// ---- missiles and traces

// All effects of one program get another one.
void changeEffects(Event &e, u8 from, u8 to) { for (Creature *c = e.g.effects; c < e.g.effects + Spells; c++) if (!(c->flags & Free) && c->program == from) c->program = to; }
struct Fire { int like, power, program, sound; };
Creature &shoot(Event &e, const Fire &s, u8 facing, Place from, bool byNobody = true) {
    Creature &c = newEffect(e.g, e.creature(s.like));
    c.facing = facing;
    c.place = c.target = from;
    c.setPower(e.number(s.power));
    c.picture = 0;
    c.program = e.small(s.program);
    if (byNobody) { c.traits &= ~(TeachesHero | IsMagic); e.sound(s.sound); }
    advance(e.g, c, 0);
    advance(e.g, c, 0);
    return c;
}
// A copy of something that flies stays behind it, or runs ahead, for a moment.
Creature &afterimage(Event &e, const Creature &like, Place at, u8 picture) {
    Creature &c = newEffect(e.g, like);
    c.place = at;
    c.picture = picture;
    c.program = Afterimage;
    c.wait = 1;
    return c;
}

// ---- creatures of several parts

void looksLike(Creature &part, const Creature &c) { part.state = c.state; part.picture = c.picture; part.facing = c.facing; }
void at(Creature &c, Place p) { c.place = c.target = p; }
// A second half beside the first, as many quarters of a square away as said; it goes when the first is gone.
void half(Event &e, int first, int second, u8 direction, int quarters) {
    const Creature &c = e.creature(first);
    Creature &d = e.creature(second);
    if (c.flags & Free) { d.flags |= Free; return; }
    looksLike(d, c);
    d.place = ahead(e, c.place, direction, quarters);
}
void leaveAll(Creature *c, int count) { while (count--) (c++)->flags |= Free; }

// ---- clocks

// A clock that starts anew at a value with bit 7 and counts on from it: true when it has come to the end.
bool strikes(Event &e, int clock, u8 end) {
    u8 &n = e.note(clock);
    if (n == 0xFF || !(n & 0x80) || ++n < end) return false;
    n = 0;
    return true;
}
bool heroOn(const Event &e, u16 square) { return u16(square << 2) == word(e.hero.place); }
void setSquare(Event &e, u16 square, int tile) { setGround(e.g, cellOfSquare(square), e.small(tile)); }
void setUnlessHero(Event &e, u16 square, int tile) { if (!heroOn(e, square)) setSquare(e, square & 0x3FFF, tile); }

// ---- the ground

u8 heroCell(const Event &e) { return e.g.ground[cellOf(e.hero.place)]; }
u8 heroHeight(const Event &e) { return heroCell(e) >> 2; }
bool charmed(const Event &e) { return e.g.charms[0].item == AgainstWind || e.g.charms[1].item == AgainstWind; }
void windUnlessCharmed(Event &e, u8 direction) { if (e.g.windOptions & 4 || !charmed(e)) knockHero(e.g, direction); }
}
// Hot or thorny ground: he is hurt, but shows it in every other step only.
void painful(Event &e, int damage, int steps, int sound) {
    if (e.g.dying) return;
    harm(e.g, e.hero, e.number(damage));
    u8 &n = e.note(steps);
    if (n & 1) e.hero.state &= ~(WasHit | HitHard);
    n++;
    if (e.g.sound.priority == Harmless) e.sound(sound);
}
namespace {
bool overPit(const Event &e, u8 height) { return !e.leaping() && !(e.hero.action & 3) && heroHeight(e) == height; }
void tumbles(Event &e) {
    e.hero.action = (e.hero.action & 0xC0) | Falling << 3 | 1;
    e.hero.wait = 0;
    e.hero.picture = FallingPicture;
    e.g.heroStep = 0;
}
void falls(Event &e, u16 harmed, u16 where, u16 map) { calmHero(e.g); tumbles(e); e.g.trap = {harmed, map, where}; e.over = true; }
bool isSpecial(u8 height) { return height >= 10 && height <= 15; }
// Things that lie where the floor opens come to another place.
template <class F> void thingsFall(Event &e, F opens, int west, int border, int east) {
    for (GroundItem *i = e.g.groundItems; i < e.g.groundItems + 32; i++) {
        const u16 square = word(i->place) >> 2;
        if (i->slot.item & 0x80 || !opens(heightOf(e.g, cellOfSquare(square)))) continue;
        i->place = place(e.number((square >> 8) < e.small(border) ? west : east));
    }
}
// An item lies there, or the hero himself stands on it: the square goes down, and up again afterwards.
bool weighed(Event &e, int bit, int where, int items, int item, int count, int notes, int up, int down, int sound) {
    const u16 spot = e.number(where);
    bool heavy = word(e.hero.place) == spot;
    const GroundItem *const i = e.chests(items);
    for (int n = 0; n < e.number(count); n++) heavy |= i[n].slot.item == e.small(item) && word(i[n].place) == spot;
    u8 &known = e.note(notes);
    if (heavy == bool(known & e.small(bit))) return heavy;
    known ^= e.small(bit);
    setGround(e.g, cellOfSquare(spot >> 2), e.small(heavy ? down : up));
    if (heavy) e.sound(sound);
    return heavy;
}
}
// Tiles whose pictures move: a table of colours for the pattern of the ground is filled from one of several pictures.
void patternFlows(Event &e, int runs, int phase, int phases, int size, int pictures, int table, int colours) {
    if (!e.note(runs)) return;
    u16 &n = e.wideNote(phase);
    n = (n + 1) & e.number(phases);
    const u8 *from = e.g.at(u16(e.number(pictures) + (n << e.small(size))));
    for (int row = 0; row < 4; row++) for (int column = 0; column < 4; column++) {
        const u16 value = *from++ | e.small(colours) << 8;
        for (int k = 0; k < 5; k++) for (int j = 0; j < 5; j++)
            *reinterpret_cast<u16 *>(e.g.memory + e.number(table) + row * 0x28 + column * 2 + k * 0xA0 + j * 8) = value;
    }
}
namespace {
// The hero's double comes on: the last fights begin again and again with it.
bool twinReturns(Event &e, int stage, int now, int next, int where, int facing, const int (&n)[21]) {
    Game &g = e.g;
    if (e.note(stage) != e.small(now)) return false;
    e.note(stage) = e.small(next);
    e.pointer(false);
    g.out->blankWindow(0);
    calmHero(g);
    placeHero(g, e.small(facing), place(e.number(where)));
    e.companionsLeave();
    e.goes(n[0]);
    e.goes(n[1]);
    Creature &c = e.creature(n[2]);
    c.flags &= ~Free;
    c.place = place(e.number(n[3]));
    c.target = place(e.number(n[4]));
    c.facing = e.small(n[5]);
    c.picture = e.small(n[6]);
    c.program = e.small(n[7]);
    c.wait = 0;
    g.out->drawFrame();
    e.stage(Stage::Unblank);
    e.play(n[8]);
    e.bank(0, n[9]);
    e.bank(1, n[10]);
    e.bank(2, n[11]);
    e.music(n[12]);
    e.end();
    e.over = true;
    return true;
}
// Fires where the pieces of the floor are missing; every one shoots in the direction its square points to.
void piecesShoot(Event &e, int clock, int again, int count, int first, int notes, int list, const Fire &shot) {
    u8 &n = e.note(clock);
    if (!(--n & 0x80)) return;
    n = e.small(again);
    for (int i = 0; i < e.number(count); i++) {
        if (!(&e.note(notes))[e.number(first) + i]) continue;
        const u16 square = (&e.wideNote(list))[i];
        const Place from = place(square << 2);
        shoot(e, shot, e.g.ground[cellOfSquare(square)] & 3, from, false);
        if (onScreen(e.g, from)) e.sound(shot.sound);
    }
}
}

// ---- the search alone

void searchOnly(Event &e) { e.search(0); }

// ---- map by map

void enter01(Event &e) {                      // each hero begins somewhere else, with something of his own
    switch (e.storyHero()) {
    case 0:
        e.note(0) = e.small(1);
        e.words({2, 3});
        patternFlows(e, 4, 5, 6, 7, 8, 9, 10);
        e.g.out->music(e.small(11));
        e.loadBank(1, 12);
        if (e.note(13) & e.small(14)) return;
        e.note(15) |= e.small(16);
        e.words({17, 18, 19, 20, 21, 22, 23, 24});
        e.note(25) = e.small(26);
        break;
    case 1:
        e.note(27) = e.small(28);
        e.words({29, 30});
        patternFlows(e, 31, 32, 33, 34, 35, 36, 37);
        e.g.out->music(e.small(38));
        e.loadBank(1, 39);
        if (e.note(40) & e.small(41)) return;
        e.note(42) |= e.small(43);
        e.words({44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55});
        e.note(56) = e.small(57);
        break;
    case 2:
        e.note(58) = e.small(59);
        e.g.out->music(e.small(60));
        e.loadBank(1, 61);
        e.loadBank(2, 62);
        if (e.note(63) & e.small(64)) return;
        e.note(65) |= e.small(66);
        e.words({67, 68, 69, 70});
        e.note(71) = e.small(72);
        break;
    default:
        e.note(73) = e.small(74);
        e.g.out->music(e.small(75));
        if (e.note(76) & e.small(77)) return;
        e.note(78) |= e.small(79);
        e.words({80, 81, 82, 83});
        e.notes({84, 85, 86, 87, 88, 89, 90, 91});
        e.words({92, 93, 94, 95});
    }
}
void timerPattern(Event &e) { patternFlows(e, 0, 1, 2, 3, 4, 5, 6); }

// A creature carries two others, one on each side.
void carries(Event &e, int who, int onTheRight, int onTheLeft) {
    Creature &c = e.creature(who), &right = e.creature(onTheRight), &left = e.creature(onTheLeft);
    if (c.flags & Free) { right.flags |= Free; left.flags |= Free; }
    else {
        for (Creature *part : {&right, &left}) {
            looksLike(*part, c);
            part->place = ahead(e, c.place, e.hero.facing + (part == &right ? -1 : 1), 3);
            part->flags &= ~Free;
        }
    }
}
void enter06(Event &e) { e.note(0) = e.small(1); carries(e, 2, 3, 4); }
void timer06(Event &e) {
    carries(e, 0, 1, 2);
    if (e.note(3)) e.note(3)--;
    if (e.note(4) <= 0x80 && e.runsOut(4)) { e.set(5, 6); e.set(7, 8); e.set(9, 8); }
    if (strikes(e, 10, e.small(11))) for (int square : {12, 13, 14}) e.set(square, 15);
}
void search06(Event &e) {
    if (e.search(0) != Event::Search::Nothing) return;
    if (e.leaping() || heroHeight(e) != e.small(1)) e.note(2) &= ~1;
    else painful(e, charmed(e) ? 3 : 4, 2, 5);
}
void timer07(Event &e) {
    const Creature &c = e.creature(0);
    Creature &second = e.creature(1);
    if (!(c.flags & Free)) second.flags &= ~Free;
    half(e, 0, 1, e.hero.facing, 4);
    // the traces of a blow: first where it was, then farther and farther ahead
    Creature *s = &e.creature(2);
    for (int n = e.number(3); n--; s++) {
        if (s->flags & Free || s->program != e.small(4) || s->wait < 2 || s->wait > 8) continue;
        const u8 w = s->wait;
        afterimage(e, *s, w < 5 ? s->place : ahead(e, s->place, e.hero.facing, 4 * (w - 4)), w == 2 ? 3 : w == 3 ? 2 : 1);
    }
    if (e.g.quakeTime) { e.g.quakeTime--; e.sound(5); }
}
void search07(Event &e) {
    if (e.search(0) != Event::Search::Nothing) return;
    if (e.leaping() || heroHeight(e) != e.small(1)) e.note(2) &= ~1;
    else painful(e, charmed(e) ? 3 : 4, 2, 5);
}
void timer09(Event &e) {                      // each part has the address of the next one
    const u8 stage = e.note(0);
    if (stage == 0xFF) return;
    const u8 facing = e.hero.facing;
    Creature *part = &e.creature(1);
    for (int i = e.number(2); i--; part++) {
        Creature &next = e.g.creatureAt(part->caster);
        if (part->flags & Free) { next.flags |= Free; continue; }
        at(next, stage > 1 ? ahead(e, part->place, facing, 2) : part->place);
        next.facing = part->facing;
        next.state = part->state;
        if (stage > 1 && part->caster >= e.number(3)) next.picture ^= 1;
    }
}
void timer10(Event &e) {
    changeEffects(e, u8(e.number(0)), e.number(0) >> 8);
    const Fire shot{1, 2, 3, 4};
    if (e.runsOut(5)) { shoot(e, shot, e.small(6), place(e.number(7))); e.note(5) = e.small(8); }
    if (e.runsOut(9)) { shoot(e, shot, e.small(10), place(e.number(11))); e.note(9) = e.small(12); }
}
void search10(Event &e) {
    if (e.search(0) != Event::Search::Nothing) return;
    const Place p = e.hero.place;
    if (e.note(1) && doing(e.hero) == Falling && (p.x >> 2) >= e.small(2) && (p.y >> 2) <= e.small(3) && !e.height(4)) e.set(4, 5);
}
void timer11(Event &e) {
    changeEffects(e, u8(e.number(0)), e.number(0) >> 8);
    const Fire shot{1, 2, 3, 4};
    if (e.note(5)) {
        if (!--e.note(5)) e.set(6, 7);
        else if (e.note(5) == e.small(8)) e.close(9);
    }
    if (e.runsOut(10)) { shoot(e, shot, 0, place(e.number(11))); e.set(12, 13); }
    if (e.runsOut(14)) { shoot(e, shot, 0, place(e.number(15))); e.set(16, 17); }
}
// The clouds far below move by themselves and against the hero's steps.
void clouds(Event &e, const int (&n)[12]) {
    Game &g = e.g;
    u8 &pace = e.note(n[0]);
    u16 &wind = e.wideNote(n[2]);
    if (++pace >= e.small(n[1])) {
        pace = 0;
        wind += e.number(n[3]);
        if (wind >= e.number(n[4])) wind = 0;
    }
    u8 across = g.hero.place.x, down = g.hero.place.y;
    switch (g.hero.facing) {
    case 0: break;
    case 1: std::swap(across, down); down = -down; break;
    case 2: across = -across; down = -down; break;
    default: std::swap(across, down); across = -across;
    }
    const u8 width = e.small(n[5]);
    const u16 rows = u8(across % width) + u8(down / width);
    const u16 offset = u16(rows * width + down % width + wind) % e.number(n[6]);
    const u8 *const first = &e.note(n[7]), *const end = &e.note(n[9]), *from = first + offset;
    u16 *to = &e.wideNote(n[8]);
    for (int i = 0; i <= e.number(n[11]); i++) {                    // one more than there are
        *to++ = *from++ | e.small(n[10]) << 8;
        if (from == end) from = first;
    }
}
void timer12(Event &e) { clouds(e, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}); }
void enter12(Event &e) {
    if (e.wideNote(0) == e.number(1) && (e.note(2) & e.small(3)) == e.small(4) && e.note(5) == e.small(6)) e.notes({7, 8, 9, 10, 11, 12});
    e.note(13) = e.small(14);
    e.words({15, 16});
    clouds(e, {17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28});
}
void timer15(Event &e) {
    Creature *const c = &e.creature(0);
    if (!(c->flags & Free)) {
        c[-1].state = c->state;
        for (int i = 1; i < 6; i++) looksLike(c[i], *c);
    }
    if (!e.g.asleep) return;
    e.sound(1);
    e.g.asleep = 0;
    e.stage(Stage::MapMessage, e.number(2));
    e.g.out->closeWindow(e.small(3));
}
void search15(Event &e) {                     // on thin ice he may stand five steps
    const auto s = e.search(0);
    u8 &steps = e.note(1);
    if (s != Event::Search::Between && overPit(e, e.small(2)) && doing(e.hero) != Falling) {
        falls(e, e.number(3), e.number(4), e.number(5));
        steps = 0;
        return;
    }
    if (s == Event::Search::Found) return;
    const u8 tile = heroCell(e);
    if (s == Event::Search::Between || e.leaping() || tile >> 2 != e.small(6)) { steps = 0; return; }
    if (doing(e.hero)) return;
    if (++steps < e.small(7)) return;
    knockHero(e.g, tile & 3);
    steps = 0;
}
void timer16(Event &e) {
    changeEffects(e, e.small(0), e.small(1));
    for (int i = 0; i < Spells; i++) {
        Creature &c = e.g.effects[i];
        if (!(c.flags & Free) && c.program == e.small(2)) monsterProgram(e.g, c, e.g.own.floor.monsters, 6);
    }
    if (e.runsOut(3)) e.set(4, 5);
}
void timer17(Event &e) {
    for (int i = 0; i < Spells; i++) {
        Creature &c = e.g.effects[i];
        if (!(c.flags & Free) && c.program == e.small(0)) monsterProgram(e.g, c, e.g.own.floor.monsters, 6);
    }
}
void timer21(Event &e) {
    Game &g = e.g;
    u16 &melting = e.wideNote(0);
    if (melting) {
        u8 &tile = g.ground[cellOf(place(melting))];
        if (tile >> 2 == e.small(1)) tile = e.small(2) | (tile & 3);
        else if (tile >> 2 == e.small(3)) tile = e.small(4) | (tile & 3);
        else melting = 0;
    }
    const Creature &c = e.creature(5);
    if (!(c.flags & Free) && c.picture == e.small(6)) {
        static constexpr struct { u8 quarters, picture; } Trace[] = {{0, 7}, {1, 7}, {4, 8}, {1, 9}};
        const auto t = Trace[c.action & 3];
        Creature &image = afterimage(e, c, ahead(e, c.place, e.hero.facing, t.quarters), t.picture);
        image.target = image.place;
    }
    if (strikes(e, 7, e.small(8))) for (int square : {9, 10, 11}) e.set(square, 12);
}
void timer27(Event &e) { if (e.runsOut(0)) { e.set(1, 2); e.set(3, 4); e.sound(5); } }
void search27(Event &e) {                     // the fuses burn on before
    Game &g = e.g;
    const u16 here = word(e.hero.place);
    u8 *const clocks = &e.note(0);
    u16 *const places = reinterpret_cast<u16 *>(clocks + 16);
    for (int i = 0; i < 16; i++) {
        u8 &n = clocks[i];
        if (!n || n > 0x80) continue;
        const u16 square = places[i] >> 2, at = square << 2;
        const u8 left = n - 1;
        if (!left) {
            if (places[i] == here) continue;
            places[i] = at;
            setSquare(e, square, 1);
        } else if (left == e.small(2) || left == e.small(3)) {
            places[i] = at;
            if (left == e.small(2)) {
                setSquare(e, square, 4);
                for (GroundItem *t = g.groundItems + 31; t >= g.groundItems; t--) if (!(t->slot.item & 0x80) && word(t->place) == at) t->place = place(e.number(5));
            } else setSquare(e, square, 6);
            if (at == here && !e.leaping()) {
                if (doing(e.hero) != Falling) {
                    if (g.asleep) { g.asleep = 0; g.out->flash(e.small(7)); g.out->closeWindow(e.small(8)); }
                    tumbles(e);
                }
                g.trap = {e.number(9), u16(e.small(10) | e.hero.facing << 8), here};
            }
        }
        n--;
    }
    e.search(11);
}
void timer28(Event &e) {
    u8 &n = e.note(0);
    if (n == 0xFF || !(n & 0x80) || ++n != e.small(1)) return;
    n = 0;
    for (int square : {2, 3, 4, 5}) e.set(square, 6);
    e.sound(7);
}
void search30(Event &e) {                     // the hole that throws him anywhere
    Game &g = e.g;
    if (e.search(0) != Event::Search::Nothing) return;
    const u8 h = heroHeight(e);
    if (h == Free1 || h == Plate1) {
        if (!e.walked()) return;
        setGround(g, e.cell, (h ^ 1) << 2);
        return e.sound(1);
    }
    if (h != e.small(2) || (e.hero.place.x >> 2) > e.small(3)) return;
    randomWord(g);
    if (e.leaping() || doing(e.hero) == Stepping) return;
    calmHero(g);
    u16 square;
    Trap t;
    do {                                      // but not into another hole
        const u8 x = randomBelow(g, e.small(4));
        square = u16((x << 8 | randomBelow(g, e.small(5))) + e.number(6));
    } while (g.out->mapTrap(e.hero, heightOf(g, cellOfSquare(square)), square, t));
    g.stairsFacing = g.frame & 3;
    g.stairsPlace = square << 2;
    g.heroStep = HeroDrops;
    e.hero.action = (e.hero.action & 0xC0) | Stepping << 3;
}
void search31(Event &e) {
    if (e.search(0) != Event::Search::Nothing || !e.walked()) return;
    const u8 tile = heroCell(e);
    if (tile >> 2 == e.small(1)) windUnlessCharmed(e, tile & 3);
}
void searchTwoWinds(Event &e) {
    if (e.search(0) != Event::Search::Nothing || !e.walked()) return;
    const u8 tile = heroCell(e);
    if (tile >> 2 == e.small(1) || tile >> 2 == e.small(2)) windUnlessCharmed(e, tile & 3);
}
void search32(Event &e) {                     // wind, and floors on which he slides on as he came
    if (e.search(0) != Event::Search::Nothing || !e.walked()) return;
    const u8 tile = heroCell(e), h = tile >> 2;
    if (h == e.small(1)) return windUnlessCharmed(e, tile & 3);
    if (e.runsOut(2)) return;
    if (h != e.small(3) && h != e.small(4) && h != e.small(5)) { e.note(2) = 0; return; }
    e.note(2) = e.hero.picture == e.small(6) ? e.small(7) : 1;
    if (!(e.g.windOptions & 4) && charmed(e)) return;
    knockHero(e.g, e.hero.action >> 6);
    if (!(e.hero.action & 3)) e.note(2) = 0;
}
void timer34(Event &e) {
    half(e, 0, 1, e.hero.facing, 4);
    if (e.note(2) != 0xFF && e.runsOut(3)) e.set(4, 5);
}
void timer35(Event &e) {
    changeEffects(e, u8(e.number(0)), e.number(0) >> 8);
    if (strikes(e, 1, e.small(2) + 1)) for (int square : {3, 4, 5, 6}) e.set(square, 7);
}
void timer36(Event &e) {
    half(e, 0, 1, e.creature(0).facing, 3);
    if (e.note(2) != 0xFF && e.runsOut(2)) { e.close(3); e.close(4); e.set(5, 6); }
}
void search36(Event &e) {
    if (e.search(0) != Event::Search::Nothing || e.leaping()) return;
    const u8 tile = heroCell(e);
    if (tile >> 2 == e.small(1)) knockHero(e.g, tile & 3);
}
// Three parts: one before the body, one on either side of it.
void wings(Event &e, int body, int sides, int left, int right, int when, int flash, int flashPicture) {
    const Creature &c = e.creature(body);
    Creature *const d = &e.creature(sides);
    if (c.flags & Free) return leaveAll(d, 3);
    const u8 pictures[] = {c.picture, (&e.note(left))[c.picture], (&e.note(right))[c.picture]};
    const u8 directions[] = {e.hero.facing, u8(c.facing + 1), u8(((c.facing + 1) & 3) - 2)};
    for (int i = 0; i < 3; i++) {
        looksLike(d[i], c);
        d[i].picture = pictures[i];
        d[i].place = ahead(e, c.place, directions[i], 1);
        d[i].target = c.target;
    }
    if (c.picture != e.small(when)) return;
    Creature &f = newEffect(e.g, e.creature(flash));
    f.kind = c.kind;
    f.picture = e.small(flashPicture);
    f.program = Afterimage;
    f.wait = 1;
    f.facing = c.facing;
    f.place = ahead(e, c.place, c.facing, 1);
    f.target = c.target;
}
void timer37(Event &e) {                      // three creatures with two wings each
    for (auto [body, sides] : {std::pair{0, 1}, {2, 3}, {4, 5}}) wings(e, body, sides, 6, 7, 8, 9, 10);
    if (e.note(11)) e.note(11)--;
}
void search37(Event &e) {
    if (e.search(0) != Event::Search::Nothing || !e.note(1)) return;
    e.note(1) = 0;
    bool any = false;
    for (int square : {2, 3, 4, 5, 6, 7}) any |= e.height(square) == e.small(8);
    e.set(9, any ? 10 : 11);
    e.set(12, any ? 10 : 11);
}
void timer39(Event &e) { if (e.note(0)) e.note(0)--; }
void timerEffects(Event &e) { changeEffects(e, u8(e.number(0)), e.number(0) >> 8); }
void timer44(Event &e) {
    changeEffects(e, u8(e.number(0)), e.number(0) >> 8);
    if (e.runsOut(1)) e.shut(2);
    if (e.runsOut(3)) e.shut(4);
    if (e.runsOut(5)) e.shut(6);
}
void timer45(Event &e) {
    flow(e, 0, 1, 2);
    u8 &fuse = e.note(3);
    if (fuse & 0x80 && fuse & 0x7F) {
        const u8 *const times = &e.note(4);
        const u8 now = fuse-- & 0x7F;
        for (int i = 0; i < e.number(5); i++) if (times[i] == now) { setSquare(e, (&e.wideNote(6))[i], 7); e.sound(8); break; }
    }
    // Four plates that come up again one by one, five levers that do the same. With all of them down at once a door opens.
    auto comesUp = [&](int marks, int bit, int clock, int square, int tile, int sound) {
        u8 &m = e.note(marks);
        if (!(m & e.small(bit)) || --e.note(clock)) return false;
        m &= ~e.small(bit);
        e.sound(sound);
        e.set(square, tile);
        return true;
    };
    if (e.note(9)) {
        if (e.note(9) == e.small(10) && e.closed(11)) e.open(11);
        bool any = comesUp(9, 12, 13, 14, 15, 16);
        any |= comesUp(9, 17, 18, 19, 15, 16);
        any |= comesUp(9, 20, 21, 22, 15, 16);
        any |= comesUp(9, 23, 24, 25, 15, 16);
        if (any) e.shut(26);
    }
    if (e.note(27) && e.note(27) != e.small(28)) {
        comesUp(27, 29, 30, 31, 32, 33);
        comesUp(27, 34, 35, 36, 32, 33);
        comesUp(27, 37, 38, 39, 32, 33);
        comesUp(27, 40, 41, 42, 32, 33);
        comesUp(27, 43, 44, 45, 32, 33);
    }
    if (!(e.note(46) & 0x80) && e.runsOut(46)) { e.open(47); e.note(46) = 0x80; }
    u8 &gate = e.note(48);
    if (gate && !(gate & 0x80)) {
        if (!--gate) { e.set(49, 50); gate = 0x80; }
        else if (gate == e.small(51)) e.open(52);
    }
    if (!(e.note(53) & 0x80) && e.runsOut(53)) e.set(54, 55);
}
void search45(Event &e) {
    Game &g = e.g;
    if (e.search(0) != Event::Search::Nothing) return;
    if (!e.leaping() && !(e.hero.action & 0x1F)) finishStep(g, e.hero);
    u16 here = e.spot;
    if (e.leaping()) e.note(1) &= ~1;
    else {
        const u8 h = heightOf(g, u16(cellOf(place(here))));
        for (int hot : {2, 3, 4, 5}) if (h == e.small(hot)) {
            const bool hurt = !g.dying && e.hero.life;
            painful(e, 6, 1, 7);
            if (hurt) here = e.hero.lifeMax >> 2;           // the original has lost his place by now
            break;
        }
    }
    // outside of the camp he falls asleep at times
    if (g.asleep) return;
    const u8 y = u8(here >> 2), x = here >> 10;
    const bool camp = y <= e.small(8) ? x >= e.small(9) && x <= e.small(10) : y <= e.small(11) && x >= e.small(12) && x <= e.small(13);
    if (camp || e.hero.action & 0x1F || g.dying || g.heroStep) return;
    if (lowRandom(g) > e.small(14)) return;
    g.asleep = 1;
    g.out->closeWindow(e.small(15));
}
void timer46(Event &e) {
    Game &g = e.g;
    u8 &stage = e.note(0);
    if (stage == e.small(1)) {
        stage = e.small(2);
        e.pointer(false);
        g.out->blankWindow(0);
        g.worldPause = e.small(3);
        calmHero(g);
        e.words({4, 5, 6, 7});
        e.note(8) = e.small(9);
        e.words({10, 11, 12, 13});
        e.note(14) = e.small(15);
        e.note(16) = e.small(17);
        e.companionsLeave();
        e.frame();
        e.stage(Stage::Unblank);
        e.words({18, 19});
        e.stage(Stage::Pause);
        e.speaker(20, 21);
        e.tells(22);
        e.click(); e.speakerLeaves();
        e.play(23);
        e.music(24);
        e.bank(0, 25);
        e.bank(1, 26);
        e.bank(2, 27);
        e.set(28, 29);
        e.end();
        e.over = true;
    } else if (stage == e.small(30)) {
        stage = e.small(31);
        e.set(32, 33);
        e.goes(34);
        e.over = true;
        e.stairs(35, 36, 37);
    } else flow(e, 38, 39, 40);
}
void search46(Event &e) {
    if (e.search(0) != Event::Search::Nothing) return;
    if (e.leaping()) { e.note(1) &= ~1; return; }
    const u8 h = heroHeight(e);
    for (int hot : {2, 3, 4, 5}) if (h == e.small(hot)) return painful(e, 6, 1, 7);
}
void search47(Event &e) {
    if (e.search(0) != Event::Search::Nothing) return;
    const u8 h = heroHeight(e);
    if (e.leaping()) e.note(1) &= ~1;
    else if (e.g.dying) return;
    else if (h == e.small(2)) painful(e, 3, 1, 4);
    else if (h == e.small(5)) painful(e, 6, 1, 4);
    else e.note(1) &= ~1;
}
void timer48(Event &e) {
    const Creature &c = e.creature(0);
    Creature *const d = &e.creature(1);
    if (c.flags & Free) leaveAll(d, 5);
    else {
        const u8 f = c.facing;
        const Place behind = ahead(e, c.place, f + 2, 4);
        const Place places[] = {ahead(e, c.place, f + 1, 4), ahead(e, c.place, f - 1, 4), behind, ahead(e, behind, f + 1, 4), ahead(e, behind, f - 1, 4)};
        for (int i = 0; i < 5; i++) { looksLike(d[i], c); d[i].place = places[i]; d[i].target = c.place; }
    }
    u8 &beat = e.note(2);                   // a lit square goes round
    if ((++beat & 7) < e.small(3)) return;
    beat = (beat + 8) & e.small(4);
    const u16 *const round = &e.wideNote(5);
    setUnlessHero(e, round[beat >> 3], 6);
    setSquare(e, round[((beat >> 3) - 1) & 3], 7);
}
void search48(Event &e) {
    Game &g = e.g;
    const auto s = e.search(0);
    if (s == Event::Search::Between) return;
    thingsFall(e, isSpecial, 1, 2, 3);
    if (s == Event::Search::Found) return;
    if (overPit(e, e.small(4)) && doing(e.hero) != Falling) return falls(e, e.number(5), word(e.hero.place), u16(e.small(6) | e.hero.facing << 8));
    const u8 h = heroHeight(e);
    if (e.leaping()) e.note(7) &= ~1;
    else if (g.dying) return;
    else if (h == e.small(8)) painful(e, 9, 7, 10);
    else if (h == e.small(11)) painful(e, 12, 7, 10);
    else e.note(7) &= ~1;
}

// ---- the last tower

void timer51(Event &e) {
    if (twinReturns(e, 0, 1, 2, 3, 4, {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17})) return;
    auto cannon = [&](int from, int facing, int clock) {
        u8 &n = e.note(clock);
        if (!(n & 0x80) || --n & 0x80) return;
        n = e.small(18);
        Creature &c = newEffect(e.g, e.creature(19));
        c.facing = e.small(facing);
        at(c, place(e.number(from)));
        c.kind = e.small(20);
        c.picture = 0;
        c.program = e.small(21);
        c.setPower(e.number(22));
        advance(e.g, c, 0);
        advance(e.g, c, 0);
        if (onScreen(e.g, place(e.number(from)))) e.sound(23);
    };
    cannon(24, 25, 26);
    cannon(27, 28, 29);
    cannon(30, 31, 32);
}
void timer52(Event &e) {
    if (twinReturns(e, 0, 1, 2, 3, 4, {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17})) return;
    piecesShoot(e, 18, 19, 20, 21, 22, 23, {24, 25, 26, 27});
}
void timer53(Event &e) {
    if (twinReturns(e, 0, 1, 2, 3, 4, {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17})) redraw(e, 18);
}
void search53(Event &e) {                     // holes in pairs: into one, out of the other
    const auto s = e.search(0);
    if (s == Event::Search::Found) return;
    if (s == Event::Search::Nothing && e.moved() && heroHeight(e) == e.small(1)) {
        const u16 *pair = &e.wideNote(2);
        for (int n = e.number(3); n--; pair += 2) {
            const int side = pair[0] == e.spot ? 0 : pair[1] == e.spot ? 1 : -1;
            if (side < 0) continue;
            drop(e.g, e.hero.facing, pair[side ^ 1]);
            break;
        }
    }
    redraw(e, 4);
}
void timer54(Event &e) {
    if (twinReturns(e, 0, 1, 2, 3, 4, {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17})) return;
    piecesShoot(e, 18, 19, 20, 21, 22, 23, {24, 25, 26, 27});
    if (weighed(e, 28, 29, 30, 31, 32, 33, 34, 35, 36)) { if (e.closed(37)) e.open(37); }
    else if (e.isOpen(38)) e.close(38);
    weighed(e, 39, 40, 30, 31, 32, 33, 34, 35, 36);
    weighed(e, 41, 42, 30, 31, 32, 33, 34, 35, 36);
    weighed(e, 43, 44, 30, 31, 32, 33, 34, 35, 36);
    if ((e.note(45) & e.small(46)) != e.small(47)) e.set(48, 49);
    else if (e.height(50) != e.small(51)) { e.sound(52); e.set(53, 54); }
}
void search54(Event &e) {
    if (e.search(0) != Event::Search::Nothing || !e.walked()) return;
    const u8 h = heroHeight(e), x = e.hero.place.x >> 2, y = e.hero.place.y >> 2;
    if ((h != Free1 && h != Plate1) || x < e.small(1) || x > e.small(2) || y < e.small(3) || y > e.small(4)) return;
    setGround(e.g, e.cell, (h ^ 1) << 2);
    e.sound(5);
    u8 &side = e.note(6);
    if (side > e.small(7)) return;
    side ^= 1;
    moveDoor(e.g, e.number(8), side + e.small(9));
    if (side + e.small(9) == Closes) pieces(e, 10, 11, 6, 12, 13, 14);
    else pieces(e, 15, 16, 6, 17, 18, 19);
}
void timer56(Event &e) {
    Game &g = e.g;
    if (e.note(0) != e.small(1)) {
        for (int head : {2, 3, 4}) {
            Creature *const c = &e.creature(head);
            if (!(c->flags & Free)) for (int i = 1; i < 4; i++) c[i].state = c->state;
        }
        return;
    }
    e.over = true;
    if (g.dying && g.revivalRing) return;
    e.note(0) = e.small(5);
    e.pointer(false);
    g.out->blankWindow(0);
    calmHero(g);
    e.companionsLeave();
    placeHero(g, e.small(6), place(e.number(7)));
    g.out->drawFrame();
    e.stage(Stage::Unblank);
    g.worldPause = e.small(8);
    g.out->waitFrame();
    e.talk(9, 10);
    g.worldPause = e.small(11);
    g.out->waitFrame();
    const u8 *tile = &e.note(12);
    const u16 *square = &e.wideNote(13);
    g.quakeTime = e.small(14);
    do {                                      // the bridge grows, two squares at a time
        g.worldPause = e.small(15);
        g.out->drawFrame();
        if (!(g.quakeTime & e.small(16)) && *square != 0xFFFF) for (int i = 0; i < 2; i++) g.ground[cellOf(place(*square++))] = *tile++;
        e.sound(17);
        g.out->waitFrame();
    } while (!(--g.quakeTime & 0x80));
    g.quakeTime = 0;
    g.out->drawFrame();
    g.worldPause = e.small(18);
    g.out->waitFrame();
    e.music(19);
    e.end();
}
void timer57(Event &e) {
    Game &g = e.g;
    if (!g.musicNow && e.note(0) != e.small(1) && ++e.note(0) == e.small(1)) e.talk(2, 3);
    if (e.note(4) != 1) return;
    e.over = true;
    e.pointer(false);
    g.out->blankWindow(0);
    calmHero(g);
    e.companionsLeave();
    e.hide(5, 6);
    placeHero(g, e.small(7), place(e.number(8)));
    Creature &c = e.creature(9);
    c.flags &= ~Free;
    c.program = e.small(10);
    c.wait = 0;
    c.place = place(e.number(11));
    c.target = place(e.number(12));
    c.facing = e.small(13);
    c.picture = e.small(14);
    g.out->drawFrame();
    e.stage(Stage::Unblank);
    g.worldPause = e.small(15);
    g.out->waitFrame();
    e.creature(16).unknown2C = e.number(17);
    e.talk(16, 18);
    e.words({19, 20});
    e.stage(Stage::Pause);
    e.note(4) = e.small(21);
    e.play(22);
    e.rebuild(23, 24, 25);
    e.sound(26);
    e.play(27);
    e.note(4) = e.small(28);
    e.hero.mode &= e.small(29);
    e.hero.action = (e.hero.action & 0xC0) | e.small(30);
    e.hero.picture = e.small(31);
    e.hero.wait = 0;
    g.heroStep = e.small(32);
    e.end();
    g.quakeTime = 0;
    g.out->drawFrame();
    g.out->drawFrame();
    e.leave(33, 34, 35);
}
void timer58(Event &e) {
    Game &g = e.g;
    u8 &heads = e.note(0);
    if (heads < e.small(1)) {                // when one is hit, all of them show it
        u8 state = 0;
        const Creature *c = &e.creature(2);
        for (int n = e.number(3); n--; c++) if (!(c->flags & (Free | Object))) state |= c->state;
        e.each(4, 5, [&](Creature &part) { part.state = state; });
    }
    if (heads == e.small(6)) {              // they grow together into a snake
        e.over = true;
        heads = e.small(7);
        e.companionsLeave();
        g.out->blankWindow(0);
        g.worldPause = e.small(8);
        g.out->pointerShape(0);
        calmHero(g);
        placeHero(g, e.small(9), place(e.number(10)));
        e.bank(0, 11);
        Creature &kept = e.creature(12);
        kept.caster = kept.lifeMax;
        e.creature(13) = kept;
        Creature &head = e.creature(14);
        head = e.creature(15);
        e.wideNote(16) = e.number(17);
        head.program = e.small(18);
        head.place = place(e.number(19));
        head.target = place(e.number(20));
        head.action = e.small(21);
        Creature *to = &e.creature(22);
        for (int n = e.number(23); n--;) *to++ = head;
        const u8 *shape = &e.note(24);
        Creature *part = &g.creatureAt(e.wideNote(25));
        const Place middle = part->place;
        for (int n = e.number(26); n--;) {
            if (--part <= g.creatures + 1) break;
            if (part->flags & Free) continue;
            part->target = {u8(middle.y + shape[0]), u8(middle.x + shape[1])};
            shape += 2;
        }
        e.creature(27).program = e.small(28);
        e.creature(29).program = e.small(30);
        e.note(31) = e.small(32);
        g.out->drawFrame();
        e.frame();
        e.music(33);
        e.stage(Stage::Unblank);
    } else if (e.note(34) == e.small(35)) { // and the end of it
        e.over = true;
        e.note(34) = e.small(36);
        e.note(37) |= e.small(38);
        e.companionsLeave();
        g.out->blankWindow(0);
        e.pointer(false);
        g.worldPause = e.small(39);
        g.out->pointerShape(0);
        calmHero(g);
        placeHero(g, e.small(40), place(e.number(41)));
        e.hero.state &= ~Shielded;
        g.guardTime = 0;
        e.frame();
        e.stage(Stage::Unblank);
        Creature &c = e.image(42);
        c.wait = 0;
        e.play(43);
        e.set(44, 45);
        g.out->drawFrame();
        e.notes({46, 47, 48, 49});
        e.play(50);
        e.together(c);
        e.note(48) = e.small(51);
        e.play(52);
        e.rebuild(53, 54, 55);
        e.sound(56);
        e.play(57);
        g.quakeTime = 0;
        e.end();
        e.note(37) |= e.small(58);
        e.leave(59, 60, 61);
    }
}

void timer13(Event &e) {
    Game &g = e.g;
    if (e.note(0) == 1) {                    // the floor breaks under him: eight squares by nine
        e.over = true;
        e.note(0) = e.small(1);
        e.pointer(false);
        e.note(2) = e.small(3);
        e.play(4);
        const u8 *tile = &e.note(5);
        for (int row = 0; row < e.number(6); row++) for (int i = 0; i < e.number(7); i++) {
            const u16 at = e.number(8) + row * e.number(9) + i * e.small(10);
            if (at != e.number(11)) for (int k = 31; k >= 0; k--) {
                GroundItem &t = g.groundItems[k];
                if (!(t.slot.item & 0x80) && word(t.place) == at) t.place = place(e.number(11));
            }
            g.ground[cellOf(place(at))] = *tile++;
        }
        e.play(12);
        e.lies();
        e.note(13) |= e.small(14);
        g.trap = {e.number(15), u16(e.small(16) | e.small(17) << 8), e.number(15)};
        g.quakeTime = 0;
        e.end();
        e.notes({18, 19, 20, 21, 22, 23});
        return;
    }
    for (Creature *c = g.effects; c < g.effects + Spells; c++) {
        if (c->flags & Free) continue;
        if (c->program == e.small(24)) {
            Creature &image = newEffect(g, e.creature(25));
            at(image, ahead(e, c->place, e.hero.facing, !c->picture ? 8 : c->picture == 1 ? 4 : 1));
            image.kind = c->kind;
            image.picture = (c->picture & 1) + e.small(26);
            image.program = Afterimage;
            image.wait = 1;
        } else if (c->program == e.small(27)) { c->program = e.small(28); c->picture = 0; }
    }
    if (e.note(29)) e.note(29)--;
}
void search13(Event &e) {
    auto s = e.search(0);
    if (s == Event::Search::Between) return;
    if (!e.leaping() && !(e.hero.action & 3)) {
        Trap t;
        if (e.g.out->mapTrap(e.hero, heroHeight(e), e.spot, t)) {
            if (doing(e.hero) != Falling) return falls(e, t.place, t.place, t.map);
            s = e.searchFor(0, t.place);    // one who falls already: the original looks for the place he falls to
        }
    }
    if (s == Event::Search::Found) return;
    if (e.height(1) == e.small(2) && e.closed(3)) e.set(3, 4);
}
// A dragon of eight parts: neck, wings, tail and what he carries.
void dragon(Event &e, const int (&n)[11]) {
    Game &g = e.g;
    if (g.quakeTime) g.quakeTime--;
    const Creature &c = e.creature(n[0]);
    if (c.flags & Free) return leaveAll(&e.creature(n[1]), 8);
    auto beside = [&](Creature &part, const Creature &body, u8 direction) { looksLike(part, body); at(part, ahead(e, body.place, direction, 4)); };
    beside(e.creature(n[2]), c, c.facing + 1);
    beside(e.creature(n[3]), c, c.facing - 1);
    Creature &head = e.creature(n[4]);
    static constexpr u8 Reaches[] = {1, 4, 8, 4, 2, 1, 1, 1};
    at(head, doing(c) == 3 ? ahead(e, c.place, e.hero.facing, Reaches[c.action & 7]) : c.place);
    head.facing = c.facing;
    head.state = c.state;
    beside(e.creature(n[5]), head, head.facing + 1);
    beside(e.creature(n[6]), head, head.facing - 1);
    if (!e.note(n[7])) {
        Creature &first = e.creature(n[8]);
        const u8 f = head.facing;
        const u8 picture = first.picture;
        Place p = ahead(e, head.place, f, 2);
        const bool straight = picture == e.small(n[9]);
        if (!straight) p = ahead(e, p, f - 1, 2);
        at(first, p);
        first.state = head.state;
        first.facing = f;
        beside(e.creature(n[10]), first, straight ? f : f + 1);
    }
}
void enter18(Event &e) { dragon(e, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}); }
void timer18(Event &e) { dragon(e, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}); changeEffects(e, e.small(11), e.small(12)); }
void timer25(Event &e) {
    Game &g = e.g;
    if (!(e.creature(0).flags & Free)) for (Creature *s = g.effects; s < g.effects + Spells; s++) {
        if (s->flags & Free || s->program != e.small(1)) continue;
        // traces of his fire: picture and distance ahead
        static constexpr struct { u8 picture, quarters; } Traces[4][3] = {{{5, 4}, {7, 0}, {}}, {{6, 8}, {4, 4}, {8, 0}}, {{5, 12}, {3, 8}, {1, 4}}, {{6, 16}, {4, 12}, {2, 8}}};
        const u8 stage = s->wait, facing = e.hero.facing;
        const Place from = s->place;
        if (stage < 4) for (auto t : Traces[stage]) if (t.picture) { Creature &c = afterimage(e, *s, ahead(e, from, facing, t.quarters), t.picture); c.target = c.place; }
    }
    if (e.note(2) != 1) return;
    e.over = true;
    e.note(2) = e.small(3);
    e.note(4) = 0;
    e.pointer(false);
    g.out->blankWindow(0);
    g.worldPause = e.small(5);
    e.stage(Stage::Background, e.number(6));
    e.bank(0, 7);
    e.bank(1, 8);
    e.bank(2, 9);
    calmHero(g);
    e.words({10, 11, 12, 13});
    e.note(14) = e.small(15);
    e.words({16, 17, 18, 19});
    e.notes({20, 21, 22, 23});
    e.hide(24, 25);
    e.companionsLeave();
    e.frame();
    e.stage(Stage::Unblank);
    if (isHero(e, 1)) e.play(26);
    else { e.words({27, 28, 29, 30}); e.notes({31, 32, 33, 34}); e.play(35); }
    e.sound(36);
    g.quakeTime = e.small(37);
    do { g.out->flash(e.small(38)); g.out->drawFrame(); } while (--g.quakeTime);
    e.note(39) |= e.small(40);
    Creature &c = e.creature(41);
    c.state |= e.small(42);
    e.hero.picture = e.small(43);
    c.picture = e.small(44);
    c.facing = e.small(45);
    g.out->flash(e.small(46));
    g.out->drawFrame();
    g.out->blankWindow(0);
    g.worldPause = e.small(47);
    e.goes(48);
    e.notes({49, 50, 51, 52, 53, 54});
    e.frame();
    e.stage(Stage::Unblank);
    e.play(55);
    g.out->blankWindow(0);
    g.worldPause = e.small(56);
    e.notes({57, 58, 59, 60, 61, 62});
    e.frame();
    e.stage(Stage::Unblank);
    e.talk(63, 64);
    e.note(65) |= e.small(66);
    e.end();
    e.leave(67, 68, 69);
}
void timer29(Event &e) {                      // floors that burn away in turns, as long as he does not stand on them
    u8 &all = e.note(0);
    if (all) {
        const u8 now = --all;
        const u8 *const times = e.g.code + e.number(1);
        for (int i = 0; i < e.number(2); i++) if (times[i] == now) { setSquare(e, e.codeWord(e.number(3) + 2 * i), 4); break; }
    }
    u8 *const clocks = &e.note(5);
    const u16 *square = &e.wideNote(6);
    for (int i = 0; i < e.number(7); i++, square++) {
        u8 &n = clocks[e.number(8) + i];
        if (!n) continue;
        if (!--n) setUnlessHero(e, *square, 9);
        else if (n == e.small(10)) setSquare(e, *square, 11);
    }
    // two rounds of squares, the second faster while a lever is down
    u8 &slow = e.note(12);
    if ((++slow & e.small(13)) >= e.small(14)) {
        slow = (slow + 8) & e.small(15);
        const u16 *const round = &e.wideNote(16);
        const int now = slow >> 3, before = (now - 1) & 3, second = e.small(17) / 2, third = e.small(18) / 2;
        setUnlessHero(e, round[now], 19);
        if (e.note(20)) setUnlessHero(e, round[now + second], 19);
        if (e.note(21)) setUnlessHero(e, round[now + third], 19);
        for (int k : {0, second, third}) setSquare(e, round[before + k], 22);
    }
    const u16 *const holes = &e.wideNote(23);
    for (int i = 0; i < e.number(24); i++) if (u8 &n = (&e.note(25))[e.number(26) + i]; n && !--n) setSquare(e, holes[i], 27);
    u8 &fast = e.note(28);
    ++fast;
    const bool due = !(fast & e.small(29)), hurried = !(e.note(30) & e.small(31));
    if (due || hurried) {
        if (!due) fast = (fast + 4) & e.small(32);
        if (fast >= e.small(33)) fast = 0;
        const u16 *const round = &e.wideNote(34);
        const int now = fast >> 2;
        setUnlessHero(e, round[now], 35);
        setSquare(e, round[now ? now - 1 : 5], 36);
    }
    changeEffects(e, u8(e.number(37)), e.number(37) >> 8);
}
void search29(Event &e) {
    Game &g = e.g;
    const auto s = e.search(0);
    if (s == Event::Search::Between) return;
    if (overPit(e, e.small(1)) && doing(e.hero) != Falling) {
        const u8 x = e.hero.place.x >> 2, y = e.hero.place.y >> 2;
        auto below = [&](int facing, int map, int where) { falls(e, e.number(2), e.number(where), u16(e.small(map) | e.small(facing) << 8)); };
        if (y > e.small(3)) return x > e.small(4) ? below(5, 6, 7) : below(8, 9, 10);
        return x < e.small(11) ? below(12, 13, 14) : below(15, 16, 17);
    }
    thingsFall(e, [](u8 height) { return height == Brittle || isSpecial(height); }, 18, 19, 20);
    if (s == Event::Search::Found) return;
    u8 &trodden = e.note(21);
    if (trodden == 0xFF || !e.walked()) return;
    const u8 h = heroHeight(e);
    if (h == e.small(22)) {                 // every square may be trodden on once
        e.become(23);
        e.sound(24);
        if (++trodden != e.small(25)) return;
        e.open(26);
        trodden = 0xFF;
    } else if (h == e.small(27)) {
        e.sound(28);
        for (int i = 0; i < e.number(29); i++) setGround(g, cellOfSquare(e.codeWord(e.number(30) + 2 * i)), e.small(31));
        trodden = 0;
        e.drop(32, 33);
    }
}
}
