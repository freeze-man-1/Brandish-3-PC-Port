// The last pieces of the map programs: special floors that lead elsewhere than most, what nobody may enter, the work done on the way
// in, and the scenes in which the ground or a many-part creature goes on moving by itself.
#include "puzzles.h"
#include <array>

namespace rules {
namespace {
constexpr u8 FirstSpecial = 10, Deep = 14, LastSpecial = 15;      // heights of special floors
constexpr u8 FirstWarp = 0x17, LastWarp = 0x1A;
bool special(const Event &e) { return e.asked >= FirstSpecial && e.asked <= LastSpecial; }
bool warping(const Event &e) { return e.asked >= FirstWarp && e.asked <= LastWarp; }
// A special floor lets him fall, or leads to another map.
bool falls(Event &e, int harm) { e.way = {0, Down, e.number(harm)}; return true; }
bool leads(Event &e, int map, u8 facing, u16 where) { e.way = {0, u16(e.small(map) | facing << 8), where}; return true; }
u16 heroSquare(const Event &e) { return word(e.hero.place) >> 2 & 0x3F3F; }
bool falls(Event &e, int harm, int deeper) { return falls(e, e.asked == Deep ? deeper : harm); }

struct Waves { int runs, phase, phases, size, pictures, table, colours; };
void wave(Event &e, const Waves &w) { patternFlows(e, w.runs, w.phase, w.phases, w.size, w.pictures, w.table, w.colours); }
void playInWaves(Event &e, u16 moves, const Waves &w) { playWith(e, moves, [&] { wave(e, w); }); }
// He turns, then the scene begins.
void opens(Event &e, int facing, int moves, const Waves &w) {
    e.begin();
    playInWaves(e, e.turnTo(facing), w);
    playInWaves(e, e.number(moves), w);
}
void speech(Event &e, int who, int name, int text) { e.speaker(who, name); e.tells(text, true); e.click(); e.speakerLeaves(); }
}

// ---- what nobody may enter

bool blocksOne(Event &e) { return e.asked == e.small(0); }

// ---- special floors

bool floor02(Event &e) { return special(e) && falls(e, e.asked == LastSpecial ? 0 : 1); }
bool floor03(Event &e) {
    if (!special(e)) return false;
    return e.asked == LastSpecial ? leads(e, 0, e.small(1), e.number(2)) : falls(e, 3, 4);
}
bool floor08(Event &e) {
    if (!special(e)) return false;
    if (e.asked != LastSpecial) return falls(e, 0, 1);
    return word(e.hero.place) == e.number(2) ? leads(e, 3, e.small(4), e.number(5)) : leads(e, 6, e.small(7), e.number(8));
}
bool floor10(Event &e) {
    if (warping(e)) return leads(e, 0, e.hero.facing, e.number(1));
    if (!special(e)) return false;
    if (e.asked != LastSpecial) return falls(e, 2, 3);
    return leads(e, 4, e.hero.facing, heroSquare(e) == e.number(5) ? word(e.hero.place) : e.number(6));
}
bool floor13(Event &e) {
    if (warping(e)) { e.note(0) |= e.small(1); return leads(e, 2, e.small(3), e.number(4)); }
    return special(e) && falls(e, 5, 6);
}
bool floor25(Event &e) {                      // some of the holes are over the same place of the map below
    if (!special(e)) return false;
    bool shaft = e.asked == LastSpecial;
    if (e.asked < Deep) for (int square : {0, 1, 2, 3, 4, 5, 6}) shaft |= e.spot == e.number(square);
    return shaft ? leads(e, 7, e.hero.facing, word(e.hero.place)) : falls(e, 8, 9);
}
bool floor29(Event &e) {                      // four ways out, one for each part of the map
    if (e.asked != e.small(0) && !special(e)) return false;
    if (special(e) && e.asked != LastSpecial) return falls(e, 1, 2);
    const u8 x = heroSquare(e) >> 8, y = u8(heroSquare(e));
    if (y <= e.small(3)) return x >= e.small(4) ? leads(e, 5, e.small(6), e.number(7)) : leads(e, 8, e.small(9), e.number(10));
    return x <= e.small(11) ? leads(e, 12, e.small(13), e.number(14)) : leads(e, 15, e.small(16), e.number(17));
}
bool floor43(Event &e) {
    if (!special(e) && (e.asked < e.small(0) || e.asked > e.small(1))) return false;
    return heroSquare(e) >> 8 > e.small(2) ? leads(e, 3, e.hero.facing, e.number(4)) : leads(e, 5, e.hero.facing, e.number(6));
}
bool floor44(Event &e) {
    if (!special(e) && (e.asked < e.small(0) || e.asked > e.small(1))) return false;
    return leads(e, 2, e.hero.facing, e.number(3));
}
bool floor48(Event &e) {                      // to the same place, whoever it is
    const Creature &c = e.g.creatureAt(e.next);
    return special(e) && leads(e, 0, c.facing, word(c.place));
}
bool floor53(Event &e) {
    if (!special(e)) return false;
    const Creature &c = e.g.creatureAt(e.next);
    return e.asked == LastSpecial ? leads(e, 0, c.facing, e.number(1)) : falls(e, 2, 3);
}
bool floor54(Event &e) {
    if (!special(e)) return false;
    return e.asked == LastSpecial ? leads(e, 0, e.small(1), e.number(2)) : falls(e, 3, 4);
}
bool floorOfLastTowers(Event &e) {
    if (e.asked != e.small(0) && (e.asked < e.small(1) || e.asked > e.small(2))) return false;
    return leads(e, 4, e.small(5), e.number(3));
}
bool floor59(Event &e) { return special(e) && falls(e, 0); }

// ---- on the way in

void enter08(Event &e) {
    if (!(e.note(0) & e.small(1))) return;
    e.set(2, 3);
    e.goes(4);
    e.note(5) &= e.small(6);
}
void enter15(Event &e) { e.words({0, 1, 2, 3}); }
void enter27(Event &e) {
    if (!(e.note(0) & e.small(1))) {
        if (e.g.musicNow != e.small(2)) { e.fade(3); e.g.out->waitFaded(); }
        e.g.out->music(e.small(2));
        return;
    }
    e.hide(4, 5);
    e.music(6);
}
void enter31(Event &e) { e.note(0) = e.small(1); wave(e, {2, 3, 4, 5, 6, 7, 8}); }
void enter33(Event &e) {
    e.note(0) = e.small(1);
    wave(e, {2, 3, 4, 5, 6, 7, 8});
    if (isHero(e, 1)) e.goes(9);
}
void enterStill(Event &e) { e.note(0) = e.small(1); }
void enter47(Event &e) { e.notes({0, 1}); e.words({2, 3}); e.notes({4, 5}); }
void enter56(Event &e) {                      // three giants with an arm on either side and something behind them
    for (auto [giant, home] : {std::pair{0, 1}, {2, 3}, {4, 5}}) {
        Creature &c = e.creature(giant);
        c.caster = e.number(home);
        if (c.flags & Free) continue;
        const u8 *picture = &e.note(6) + u8(c.magic);
        const int row = e.small(7);
        c.picture = picture[0];
        auto part = [&](Creature &p, u8 direction, u8 looks) {
            const Place step = e.g.steps[direction & 3];
            p.place = {u8(c.place.y + 3 * step.y), u8(c.place.x + 3 * step.x)};
            p.state = c.state;
            p.picture = looks;
        };
        part((&c)[1], c.facing, picture[row]);
        part((&c)[2], c.facing + 1, picture[2 * row]);
        part((&c)[3], c.facing + 3, picture[2 * row]);
    }
}
void enter58(Event &e) {                      // the last fight has other rules for harm: a jump over the start of each of the two routines
    Game &g = e.g;
    u8 *const code = const_cast<u8 *>(g.code);
    for (auto [rule, first, second, oldFirst, oldSecond] : {std::array{0, 1, 2, 3, 4}, std::array{5, 6, 7, 8, 9}})
        for (int half = 0; half < 2; half++) {
            u16 &there = *reinterpret_cast<u16 *>(code + e.number(rule) + 2 * half);
            const u16 jump = e.codeWord(e.number(half ? second : first));
            if (there != jump) e.wideNote(half ? oldSecond : oldFirst) = there;
            there = jump;
        }
    e.notes({10, 11});
    if (e.note(12) >= e.small(13)) return;
    const Creature &body = e.creature(14);         // its limbs lie around it, another way for each direction
    const int from = 24 * body.facing;
    Creature *limb = &e.creature(15);
    for (int i = 0; i < e.number(16); i++, limb++) {
        const Place off = place((&e.wideNote(17))[from / 2 + i]);
        limb->place = {u8(body.place.y + off.y), u8(body.place.x + off.x)};
        limb->target = {u8(body.target.y + off.y), u8(body.target.x + off.x)};
        limb->facing = (&e.note(18))[from + 2 * i];
    }
}
void enter59(Event &e) {                      // he comes flying, with hardly any life left
    e.notes({0, 1});
    flow(e, 2, 3, 4);
    if (!(e.note(5) & e.small(6))) return;
    calmHero(e.g);
    throwHero(e.g);
    e.notes({7, 8});
    e.words({9, 10, 11, 12});
    e.notes({13, 14});
    e.words({15, 16});
    e.note(17) &= e.small(18);
}

// ---- map 1: the ground glows while they talk

void scene01a(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7)) return;
    e.notes({8, 9});
    opens(e, 10, 11, w);
    e.notes({12, 13, 14, 15});
    e.end();
}
void scene01b(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7) != e.small(8)) return;
    e.notes({9, 10});
    opens(e, 11, 12, w);
    speech(e, 13, 14, 15);
    playInWaves(e, e.number(16), w);
    e.end();
}
void scene01c(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7)) return;
    e.notes({8, 9});
    opens(e, 10, 11, w);
    e.notes({12, 13, 14, 15, 16, 17});
    e.end();
}
void scene01d(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7)) return;
    e.notes({8, 9});
    opens(e, 10, 11, w);
    speech(e, 12, 13, 14);
    playInWaves(e, e.number(15), w);
    e.end();
}
void scene01e(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7)) return;
    e.notes({8, 9});
    opens(e, 10, 11, w);
    e.notes({12, 13, 14, 15});
    e.end();
}
void scene01f(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7) != e.small(8)) return;
    e.notes({9, 10});
    e.pointer(false);
    e.talk(11, 12);
    addGold(e.g, e.number(13));
    playInWaves(e, e.number(14), w);
    speech(e, 15, 16, 17);
    playInWaves(e, e.number(18), w);
    e.set(19, 20);
    e.words({21, 22, 23, 24, 25, 26, 27, 28, 29, 30});
    e.end();
}
void scene01g(Event &e) {
    const Waves w{0, 1, 2, 3, 4, 5, 6};
    if (e.note(7)) return;
    e.notes({8, 9});
    opens(e, 10, 11, w);
    speech(e, 12, 13, 14);
    playInWaves(e, e.number(15), w);
    e.note(16) |= e.small(17);
    playInWaves(e, e.number(18), w);
    playInWaves(e, e.number(19), w);
    e.end();
    e.notes({20, 21, 22, 23});
    e.leave(24, 25, 26);
}

// ---- the others

// Too many turns on this square: he does not go the way he wants.
void countsVisits(Event &e) {
    if (!e.moved()) { e.over = true; return; }
    ++e.note(0);
}
void scene12(Event &e) {                      // on the bridge, above the clouds
    const auto play = [&](int moves) { playWith(e, e.number(moves), [&] { clouds(e, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}); }); };
    if (e.note(12) || e.hero.picture == e.small(13)) return;
    e.pointer(false);
    e.notes({14, 15});
    e.sound(16);
    calmHero(e.g);
    play(17);
    e.speaker(18, 19); e.says(20); e.click(); e.speakerLeaves();
    e.notes({21, 22, 23, 24, 25, 26});
    play(27);
    e.window(28); e.talks(29); e.click();
    e.g.out->drawFrame();
    e.end();
}
void scene18(Event &e) {                      // the dragon lands
    const auto play = [&](u16 moves) { playWith(e, moves, [&] { dragon(e, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}); }); };
    if (e.note(11)) return;
    e.pointer(false);
    e.music(12);
    calmHero(e.g);
    play(e.turnTo(13));
    play(e.number(14));
    e.notes({15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30});
    e.notes({31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46});
    e.creature(47).flags &= e.small(48);
    e.notes({49, 50});
    e.end();
}
void looksAgain19(Event &e) { e.over = false; }              // here and below the game looked whether its test of the disks was still whole
void scene19Door(Event &e) {                  // once without the thing that is asked for, once with it
    const bool before = !e.note(0);
    if (!before && (!e.carried(e.small(1)) || e.note(2) == e.small(3))) return;
    if (before) {
        e.notes({4, 5});
        e.g.out->music(e.small(6));
        e.pointer(false);
        e.notes({7, 8, 9, 10});
        calmHero(e.g);
        e.face(11); e.play(12);
        e.speaker(13, 14); e.says(15); e.click(); e.speakerLeaves();
        e.play(16);
        e.set(17, 18);
        e.fade(19);
        e.g.worldPause = e.small(20);
    } else {
        e.notes({21, 22});
        e.note(23) |= e.small(24);
        e.g.out->music(e.small(25));
        e.pointer(false);
        e.notes({26, 27, 28, 29});
        calmHero(e.g);
        e.face(30); e.play(31);
        e.speaker(32, 33); e.says(34); e.click(); e.speakerLeaves();
        e.play(35);
        e.fade(36);
        e.g.worldPause = e.small(37);
    }
    e.silence();
    e.sameMusic();
    if (!before) e.open(38);
    e.end();
}
namespace {
// After a fight in the arena: what he has won is told and paid.
void prize(Event &e, int host, int words, const int (&n)[6]) {
    e.creature(host).drop = e.number(words);
    e.g.out->talk(e.creature(host));
    const u16 *const won = &e.wideNote(n[0]);
    wideDigits(&e.note(n[1]), won[0]);
    e.g.out->message(e.number(n[2]));
    const u32 most = e.number(n[4]) << 16 | e.number(n[5]);
    u16 *const purse = &e.wideNote(n[3]);
    u32 sum = (purse[0] | purse[1] << 16) + (won[0] | won[1] << 16);
    if (sum > most) sum = most;
    purse[0] = u16(sum);
    purse[1] = sum >> 16;
}
}
void arenaDoorA(Event &e) {
    if (!(e.note(0) & e.small(1))) {
        if (!e.note(2)) return;
        e.notes({3, 4});
        e.begin(); e.face(5); e.play(6); e.end();
        return e.leave(7, 8, 9);
    }
    e.note(10) &= e.small(11);
    if (e.note(12) & e.small(13)) prize(e, 14, 15, {16, 17, 18, 19, 20, 21});
    else e.talk(14, 22);
}
void arenaDoorB(Event &e) {
    if (!(e.note(0) & e.small(1))) {
        if (!e.note(2)) return;
        e.notes({3, 4});
        return e.leave(5, 6, 7);
    }
    e.note(8) &= e.small(9);
    if (e.note(10) & e.small(11)) prize(e, 12, 13, {14, 15, 16, 17, 18, 19});
    else e.talk(12, 20);
}
void scene28Begins(Event &e) {
    if (!e.moved() || e.note(0)) { e.over = true; return; }
    e.notes({1, 2});
}
void scene28Self(Event &e) {                  // he meets himself
    e.begin(); e.face(0);
    Creature &self = e.image(1);
    e.play(2);
    const bool second = isHero(e, 1), third = isHero(e, 2);
    e.speaker(3, 4);
    e.tells(5);
    if (second || third) e.tells(second ? 6 : 7);
    e.tells(8);
    if (second || third) e.tells(second ? 9 : 10);
    e.tells(11);
    e.click(); e.speakerLeaves();
    e.play(12);
    e.together(self);
    e.end();
}
void scene37(Event &e) {
    const auto play = [&](u16 moves) {
        playWith(e, moves, [&] { for (auto [body, sides] : {std::pair{0, 1}, {2, 3}, {4, 5}}) wings(e, body, sides, 6, 7, 8, 9, 10); });
    };
    if (!e.moved() || e.note(11)) return;
    e.notes({12, 13});
    e.pointer(false);
    e.music(14);
    calmHero(e.g);
    play(e.turnTo(15));
    play(e.number(16));
    e.notes({17, 18, 19, 20, 21, 22});
    e.g.out->flash(e.small(23));
    e.end();
}
void opensForWalker(Event &e) {
    if (!e.walked() || e.height() != e.small(0)) { e.over = true; return; }
    e.become(1);
    e.sound(2);
    e.open(3);
    Creature *c = &e.creature(4);
    for (int i = 0; i < 4; i++, c++) { c->flags &= ~Free; c->wait = e.small(5); }
    const u8 *const now = e.g.code + u16(e.number(6) + e.number(7)), *const end = e.g.code + e.number(8);
    if (!std::equal(now, end, e.g.code + e.number(9))) e.note(10) |= e.small(11);
}
void lastVictory(Event &e) {                  // the way to the ending, up to where the original takes over
    Game &g = e.g;
    e.fade(0);
    e.wideNote(1) = e.wideNote(2);
    std::copy_n(&e.wideNote(3), e.number(4), &e.wideNote(5));
    g.frameTimer = e.number(6);
    g.quietMove = e.small(7);
    const u8 *const last = &e.note(8), *const now = &e.note(9);        // all colours move to others, by steps
    e.wideNote(10) = e.number(8);
    u8 *const apart = &e.note(11);
    for (int i = 0; i < e.number(12); i++) apart[i] = now[i] - last[i];
    e.notes({13, 14, 15, 16, 17, 18});
    g.out->waitFaded();
    e.stage(Stage::Pause);
}

// ---- map 24: the arena. Seven fights, against the masters or, as a guest, with a body and things that are drawn by lot.

namespace {
struct Copies { int from, to, count; };
void copyWords(Event &e, const Copies &c) { std::copy_n(&e.wideNote(c.from), e.number(c.count), &e.wideNote(c.to)); }
const u8 *nameOf(Event &e, int names, u16 who) { return e.g.at(*reinterpret_cast<const u16 *>(e.g.at(u16(e.number(names) + 2 * who)))); }
u16 opponent(Event &e, int fight, int order) { const u16 n = e.wideNote(fight); return (n & 0xFF00) | *e.g.at(u16(e.number(order) + n)); }
void looksOf(Event &e, u16 who, int picture, int pictures, int pace, int paces) {
    e.note(picture) = *e.g.at(u16(e.number(pictures) + 4 * who));
    e.note(pace) = *e.g.at(u16(e.number(paces) + 4 * who));
}
// All his wounds and spells are gone.
void healed(Event &e, const int (&n)[15]) {
    Creature &h = e.hero;
    h.life = h.lifeMax;
    h.magic = h.magicMax;
    h.state &= e.small(n[0]);
    h.condition &= e.small(n[1]) & e.small(n[2]) & e.small(n[3]);
    h.state &= e.small(n[4]) & e.small(n[5]);
    for (int time : {n[6], n[7], n[8], n[9], n[10], n[11]}) e.note(time) = 0;
    e.words({n[12], n[13]});
    e.g.out->palette(e.number(n[14]));
    e.g.out->drawLife(); e.g.out->drawMagic(); e.g.out->drawStrength(); e.g.out->drawIntellect();
    e.g.out->drawResist(); e.g.out->drawLevel(); e.g.out->drawInventory(); e.g.out->drawModes();
}
// Who comes next: a copy of the record that the map or, for a guest, a list in the program has.
void nextOpponent(Event &e, const int (&n)[28]) {
    Game &g = e.g;
    Creature &c = e.creature(n[0]);
    if (e.note(n[1]) & e.small(n[2])) {
        c = *reinterpret_cast<const Creature *>(g.code + u16(e.number(n[3]) + e.note(n[4]) * sizeof(Creature)));
        c.kind = e.small(n[5]);
    } else c = *reinterpret_cast<const Creature *>(g.at(u16(e.number(n[6]) + u8(e.note(n[7]) + e.small(n[8])) * sizeof(Creature))));
    const u16 who = opponent(e, n[9], n[10]);
    e.stage(Stage::Bank1, 0, u8(u8(who) + e.small(n[11])));
    e.note(n[12]) = *g.at(u16(e.number(n[13]) + 4 * who));
    e.stage(Stage::ShopPictures, 0, e.note(n[12]));
    c.condition |= e.small(n[14]);
    if (u8(who) == e.small(n[15])) c.condition &= e.small(n[16]);
    c.unknown2C = *reinterpret_cast<const u16 *>(g.at(u16(e.number(n[17]) + 2 * who)));
    c.program = e.small(n[18]);
    c.action = e.small(n[19]);
    c.picture = e.small(n[20]);
    c.pace = e.small(n[21]);
    c.wait = e.small(n[22]);
    c.place = place(e.number(n[23]));
    c.target = place(e.number(n[24]));
    c.facing = e.small(n[25]);
    c.flags &= e.small(n[26]);
    c.mode &= e.small(n[27]);
}
// What there is to win: for a guest it depends on both.
void setPrizes(Event &e, const int (&n)[13]) {
    if (!(e.note(n[0]) & e.small(n[1]))) { e.wideNote(n[2]) = (&e.wideNote(n[3]))[e.note(n[4])]; return; }
    e.wideNote(n[5]) = (&e.wideNote(n[6]))[8 * e.note(n[7]) + e.note(n[8])];
    e.wideNote(n[9]) = (&e.wideNote(n[10]))[8 * e.note(n[11]) + e.note(n[12])];
}
// The host says who fights whom, and for how much.
void announce(Event &e, bool guest, const int (&n)[57]) {
    Game &g = e.g;
    u8 *const digits = &e.note(n[0]);
    const int text = guest ? n[1] : n[2];
    wideDigits(digits, e.wideNote(guest ? n[3] : n[4]));
    if (guest) {
        intoText(e, &e.note(n[5]), n[6], n[7]);
        wideDigits(digits, e.wideNote(n[8]));
        intoText(e, &e.note(n[9]), n[10], n[11]);
        intoText(e, nameOf(e, n[12], g.heroProgram), n[13], n[14]);
        intoText(e, nameOf(e, n[15], opponent(e, n[16], n[17])), n[18], n[19]);
    } else {
        intoText(e, &e.note(n[20]), n[21], n[22]);
        intoText(e, nameOf(e, n[23], opponent(e, n[24], n[25])), n[26], n[27]);
    }
    e.window(n[28]);
    if (!e.note(n[29])) {
        e.talksNumber(g.heroProgram + e.small(n[30]));
        e.notes({n[31], n[32]});
    }
    *reinterpret_cast<u16 *>(const_cast<u8 *>(g.code) + u16(e.number(text) + int8_t(e.small(n[33])))) = u16((e.wideNote(n[34]) + 1) << 8 | u8((e.wideNote(n[34]) + 1) >> 8)) + e.number(n[35]);      // which fight
    e.talks(text);
    e.click();
    Creature &c = newEffect(g, e.creature(n[36]));     // he walks out of himself to have a look
    e.note(n[37]) &= e.small(n[38]);
    e.notes({n[39], n[40]});
    c.program = e.small(n[41]);
    c.wait = e.small(n[42]);
    e.apart() = e.number(n[43]);
    g.quietMove = e.small(n[44]);
    e.play(n[45]);
    e.together(c);
    const u16 who = opponent(e, n[46], n[47]);
    looksOf(e, who, n[48], n[49], n[50], n[51]);
    e.notes({n[52], n[53]});
    e.window(n[54]);
    e.talksNumber(u8(who) + e.small(n[55]));
    e.talks(n[56]);
    e.click();
    g.out->drawFrame();
    g.out->drawFrame();
    e.end();
}
}
void looksAgain24(Event &) {}
void enter24(Event &e) {
    Game &g = e.g;
    e.notes({0, 1, 2, 3, 4, 5});
    e.words({6, 7, 8, 9});
    e.notes({10, 11, 12, 13});
    if (!(e.note(14) & e.small(15))) return;
    e.notes({16, 17});
    e.note(18) &= e.small(19);
    Creature &c = e.creature(20);
    c.place = place(e.number(21));
    c.target = place(e.number(22));
    c.facing = e.small(23);
    e.words({24, 25, 26, 27});
    if (e.note(28) & e.small(29)) {     // as a guest: his own body and things wait in the map's notes
        e.note(30) = randomBelow(g, e.small(31));
        e.note(32) = randomBelow(g, e.small(33));
        Creature &h = g.hero;
        e.creature(34) = h;
        const Place here = h.place;
        h = *reinterpret_cast<const Creature *>(g.code + u16(e.number(35) + e.note(36) * sizeof(Creature)));
        h.place = h.target = here;
        e.notes({37, 38, 39, 40, 41, 42, 43, 44});
        e.wideNote(45) = e.number(46) + g.heroProgram * 16;
        copyWords(e, {47, 48, 49});
        std::fill_n(&e.wideNote(50), e.number(51), e.number(52));
        auto lot = [&](int list, u8 n) { return g.code[u16(e.number(list) + n)]; };
        Slot &weapon = *reinterpret_cast<Slot *>(&e.note(53)), &armour = *reinterpret_cast<Slot *>(&e.note(54));
        weapon = {lot(55, randomBelow(g, e.small(56))), e.small(57), e.small(58), e.small(59)};
        const u8 second = 2 * randomBelow(g, e.small(60));
        armour = {lot(61, second), e.small(62), lot(63, second), e.small(64)};
        Slot *bag = reinterpret_cast<Slot *>(&e.note(65));
        for (int i = 0; i < e.number(66); i++) *bag++ = {lot(67, randomBelow(g, e.small(68))), e.small(69), e.small(70), e.small(71)};
        bag = reinterpret_cast<Slot *>(&e.note(72));
        bag[0] = {e.small(73), e.small(74), e.small(75), e.small(76)};
        bag[1] = {e.small(77), e.small(78), e.small(79), e.small(80)};
        e.stage(Stage::HeroProgram, 0, u16(g.heroProgram | e.small(81) << 8));
        refreshEquipment(e.g);
        e.notes({82, 83});
    }
    healed(e, {84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98});
}
void arenaFight(Event &e) {
    Game &g = e.g;
    if (!e.note(0)) return;
    e.notes({1, 2});
    e.pointer(false);
    healed(e, {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17});
    calmHero(g);
    nextOpponent(e, {18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45});
    setPrizes(e, {46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58});
    announce(e, e.note(59) & e.small(60), {61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117});
}
void arenaGuestFight(Event &e) {
    Game &g = e.g;
    if (!e.note(0)) return;
    e.notes({1, 2});
    e.pointer(false);
    healed(e, {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17});
    calmHero(g);
    nextOpponent(e, {18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45});
    setPrizes(e, {46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58});
    e.play(59);
    announce(e, true, {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116});
}
void timer24(Event &e) {
    Game &g = e.g;
    auto isGuest = [&] { return e.note(0) & e.small(1); };
    // Back to the town. A guest gets his own body and things again.
    auto leaves = [&](bool guest) {
        if (guest) {
            g.hero = e.creature(2);
            copyWords(e, {3, 4, 5});
            g.heroProgram = e.note(6);
            e.stage(Stage::HeroProgram, 0, g.heroProgram);
            refreshEquipment(e.g);
        }
        e.notes({7, 8, 9, 10});
        e.note(11) |= e.small(12);
        e.notes({13, 14});
        if (guest) e.leave(15, 16, 17); else e.leave(18, 16, 19);
    };
    if (g.musicNow) {                         // the fight goes on
        if (!e.note(20)) return;
        if (g.dying) { e.notes({21, 22}); return; }
    }
    e.over = true;
    if (!g.musicNow) {                        // he lies there until the player presses a button
        if (!(g.out->readPointer().buttons & 1)) return;
        e.companionsLeave();
        e.note(23) &= e.small(24);
        if (!isGuest()) {
            g.out->pointerShape(0);
            throwHero(g);
            e.words({25, 26});
            e.notes({27, 28});
        }
        return leaves(isGuest());
    }
    // he has won
    e.sound(29);
    g.out->drawFrame();
    e.click();
    e.notes({30, 31});
    g.out->blankWindow(0);
    e.pointer(false);
    e.words({32, 33});
    e.note(34) = 0;
    g.out->pointerShape(0);
    e.companionsLeave();
    calmHero(g);
    e.stage(Stage::ForgetTarget);
    placeHero(g, e.small(35), place(e.number(36)));
    e.goes(37);
    u16 &fight = e.wideNote(38);
    if (fight == e.small(39) && !isGuest()) { e.words({40, 41, 42, 43}); e.notes({44, 45, 46, 47}); }
    g.out->drawFrame();
    g.out->drawFrame();
    e.stage(Stage::Pause);
    e.stage(Stage::Unblank, 0, 0);
    e.notes({48, 49});
    u16 &won = e.wideNote(50);
    const u32 sum = won + e.wideNote(51);
    won = u16(sum) + (sum >> 16);             // the original adds the carry to the same half
    u8 *const digits = &e.note(52);
    wideDigits(digits, won);
    if (fight > e.small(53)) {             // the last of all
        e.fade(54);
        g.worldPause = e.small(55);
        e.silence();
        e.music(56);
        e.play(57);
        e.window(58); e.talks(59); e.click();
        return leaves(false);             // a guest never comes this far
    }
    if (fight < e.small(53)) {
        intoText(e, digits, 60, 61);
        intoText(e, nameOf(e, 62, g.heroProgram), 63, 64);
        e.window(65); e.talks(66);
        e.pointer(true);
        u16 x = e.number(67), y = e.number(68);
        std::swap(g.pointerX, x);
        std::swap(g.pointerY, y);
        const u8 answer = g.out->ask(e.number(69));
        std::swap(g.pointerX, x);
        std::swap(g.pointerY, y);
        if (answer != 1) { e.note(70) |= e.small(71); return leaves(isGuest()); }
        const bool guest = isGuest();
        fight++;
        if (guest) e.note(72) = randomBelow(g, e.small(73)); else e.note(74)++;
        return e.notes({75, 76});
    }
    intoText(e, digits, 77, 78);
    intoText(e, nameOf(e, 79, g.heroProgram), 80, 81);
    e.window(82); e.talks(83); e.talks(84); e.click();
    e.note(85) |= e.small(86);
    if (isGuest()) return leaves(isGuest());
    e.words({87, 88});                  // the lord of the arena himself comes down
    e.notes({89, 90});
    g.out->drawFrame();
    g.out->drawFrame();
    e.fade(91);
    nextOpponent(e, {92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119});
    healed(e, {120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134});
    setPrizes(e, {135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147});
    g.worldPause = e.small(148);
    e.silence();
    e.play(149);
    e.window(150); e.talks(151);
    looksOf(e, e.number(152), 153, 154, 155, 156);
    e.notes({157, 158, 159, 160});
    e.words({161, 162});
    e.click();
    e.music(163);
    g.out->drawFrame();
    e.end();
}

// ---- in each step

void timer14(Event &e) {
    Game &g = e.g;
    if (e.note(0) & e.small(1)) {     // back from his own dream
        e.over = true;
        e.note(2) &= e.small(3);
        heroTick(g);
        e.pointer(false);
        e.play(4);
        if (e.first(5)) speech(e, 6, 7, 8);
        return e.end();
    }
    if (!g.asleep) return;
    e.sound(9);
    e.notes({10, 11});
    e.stage(Stage::MapMessage, e.number(12));
    g.out->closeWindow(e.small(13));
}
void timer55(Event &e) {                      // a door that is open while three creatures stand on three squares
    const Creature *c = &e.creature(0);
    int there = 0;
    for (int i = 0; i < e.number(1); i++, c++)
        if (!(c->flags & Free)) for (int square : {2, 3, 4}) if (word(c->place) == e.number(square)) { there++; break; }
    if (there == e.small(5)) { if (e.closed(6)) e.open(6); }
    else if (e.isOpen(6)) e.close(6);
}
void search35(Event &e) {                     // ground that throws the hero back
    if (e.search(0) != Event::Search::Nothing || e.leaping()) return;
    const u8 tile = e.g.ground[cellOf(e.hero.place)];
    if (tile >> 2 != e.small(1)) return;
    knockHero(e.g, tile & 3);
    if (e.note(2)) return;
    e.note(3) = e.small(4);
}
void timer59Quake(Event &e) { if (e.g.quakeTime) { e.g.quakeTime--; e.sound(0); } }
void timer59Count(Event &e) { u16 &n = e.wideNote(0); if (++n > e.number(1)) n = e.number(2); }
void search59(Event &e) {                     // hot ground, and the hall trembles now and then
    flow(e, 0, 1, 2);
    const Event::Search s = e.search(3);
    if (s != Event::Search::Nothing) return;
    if (e.leaping()) e.note(4) &= e.small(5);
    else {
        const u8 height = heightOf(e.g, cellOf(e.hero.place));
        for (int hot : {6, 7, 8, 9}) if (height == e.small(hot)) { painful(e, 10, 11, 12); break; }
    }
    if (!e.g.quakeTime && u8(randomWord(e.g)) <= e.small(13)) e.notes({14, 15});
}

// ---- what the game asks. The parts that draw stay with the original, so these begin behind them.

namespace {
bool fightMusic(Event &e, int kind, int known, int song) {
    if (e.kind != e.small(kind) || !e.first(known)) return false;
    e.asked = e.small(song);
    return true;
}
}
bool asks23(Event &e) {
    if (e.asked & 0x80) {
        if (fightMusic(e, 0, 1, 2) || fightMusic(e, 3, 4, 5) || fightMusic(e, 6, 7, 8)) return true;
        if (e.kind != e.small(9) || !e.first(10)) return false;
        e.notes({11, 12});
        e.asked = e.small(isHero(e, 1) ? 13 : isHero(e, 3) ? 14 : 15);
        return true;
    }
    if (e.asked != 2) return e.asked < 4;
    const u8 part = e.note(16);            // of the town, by the number of its pictures
    int text = isHero(e, 2) ? 17 : 18;
    if (part != e.small(19)) text = part == e.small(20) ? 21 : part == e.small(22) ? 23 : part == e.small(24) ? 25 : part == e.small(26) ? 27 : 28;
    e.asked = e.small(text);
    e.stage(Stage::LoadTalk, 0, e.asked);
    return e.g.out->stage(Stage::Name, e.number(29), e.number(30));
}
bool asks54Master(Event &e) { return fightMusic(e, 0, 1, 2); }
bool asks54Name(Event &e) { return e.g.out->stage(Stage::Name, e.number(0), e.number(1)); }
bool asks54Warp(Event &e) {                   // not out of the middle hall, nor into it
    if (e.note(0) == e.small(1)) return false;
    auto inHall = [&](u16 square) { const u8 x = square >> 8, y = u8(square); return x >= e.small(2) && x <= e.small(3) && y >= e.small(4) && y <= e.small(5); };
    return inHall(e.spot) || inHall(heroSquare(e));
}
bool asks59(Event &e) {
    Game &g = e.g;
    if (e.asked) return e.asked == 1;
    if (!e.note(0)) {                     // two colours take turns
        u16 &left = e.wideNote(1), &stage = e.wideNote(2);
        if (!(--left & 0x8000)) return false;
        left = e.wideNote(3);
        e.asked = u8(left);
        if (++stage >= e.small(4)) stage = 0;
        std::copy_n(&e.note(5) + 4 * stage, 3, &e.note(6));
        e.note(7)++;
        return false;
    }
    u8 &still = e.note(8);                // or all of them go over to the last ones
    const u8 step = e.note(9);
    const u8 *const last = g.at(e.wideNote(10));
    u8 *const now = &e.note(11);
    bool carry = still < step;
    if (carry) std::copy_n(last, 2 * e.number(12), now);
    else {
        still -= step;
        const u8 *const apart = &e.note(13);
        for (int i = 0; i < e.number(14); i++) {
            const int d = int8_t(apart[i]);
            const u8 part = u8((d < 0 ? 1 - d : 1 + d)) * still >> 8, more = d < 0 ? -part : part;
            carry = last[i] + more > 0xFF;
            now[i] = last[i] + more;
        }
    }
    e.note(7)++;
    return carry;
}
}
