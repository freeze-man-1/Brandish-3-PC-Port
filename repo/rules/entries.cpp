// What a map does when the hero comes in, and when a creature it waits for has died.
#include "puzzles.h"

namespace rules {
namespace {
// The hero is dying himself, and a ring is about to bring him back: then nothing more happens.
bool reviving(const Event &e) { return e.g.dying && e.g.revivalRing; }
// The music goes out, a sound, and the next step waits until it is quiet.
void quiet(Event &e, int speed, int sound, int pause) {
    e.fade(speed);
    e.sound(sound);
    e.g.worldPause = e.small(pause);
    e.silence();
}
void newSong(Event &e, int song, int speed) {
    if (e.g.musicNow != e.small(song)) { e.fade(speed); e.g.out->waitFaded(); }
    e.g.out->music(e.small(song));
}
}

// ---- entering

void enter03(Event &e) {
    if (!(e.note(0) & e.small(1)) || e.height(2) != e.small(3)) return;
    e.set(2, 4);
    e.goes(5);
}
void enter02(Event &e) {
    if (e.note(0) & e.small(1)) { e.creature(2).drop = e.number(3); return; }
    if (!(e.note(4) & e.small(5))) {
        if (!(e.note(6) & e.small(7))) { if (e.note(8) & e.small(9)) e.words({10, 11, 12, 13, 14, 15}); return; }
        if (e.note(16) != e.small(17)) return;                  // six others are here now
        e.notes({18, 19, 20, 21});
        e.bank(2, 22);
        for (int who : {23, 24, 25, 26, 27, 28, 29}) e.goes(who);
        const int others[][3] = {{30, 31, 32}, {33, 34, 35}, {36, 37, 38}, {39, 40, 41}, {42, 43, 44}, {45, 46, 47}};
        for (auto [who, where, facing] : others) {
            Creature &c = e.creature(who);
            c.flags &= ~Free;
            c.place = c.target = c.home = place(e.number(where));
            c.facing = e.small(facing);
        }
        e.rebuild(48, 49, 50);
        e.words({51, 52, 53, 54, 55, 56});
        e.note(57) = e.small(58);
        if (e.height(59) == e.small(60)) e.set(59, 61);
    } else if (e.note(62) != e.small(63)) {
        e.note(64) = e.small(65);
        e.bank(2, 66);
        const int those[][2] = {{67, 68}, {69, 70}, {71, 72}, {73, 74}, {75, 76}, {77, 78}};
        for (auto [who, text] : those) {
            Creature &c = e.creature(who);
            c.flags &= ~Free;
            c.place = c.target = c.home;
            c.action &= 0xC0;
            c.drop = e.number(text);
        }
        e.comes(79);
        for (int who : {80, 81, 82, 83, 84, 85}) e.goes(who);
        e.rebuild(86, 87, 88);
    }
}
void enter07(Event &e) { e.note(0) |= e.small(1); }
void enter09(Event &e) { if (e.note(0) == e.small(1)) e.goes(2); }
void enterPlaces(Event &e) { e.words({0, 1, 2, 3}); }
void enterPictures(Event &e) { e.note(0) = e.small(1); }
void enter48(Event &e) { e.words({0, 1}); e.note(2) = 0; e.words({3, 4}); e.note(5) = 1; }
void enter14(Event &e) {
    if (e.whose() == 1) e.goes(0);
    if (!(e.note(1) & e.small(2))) return;
    e.words({3, 4, 5, 4});
    e.notes({6, 7, 8, 9, 10, 11});
    e.words({12, 13});
    e.note(14) &= e.small(15);
    e.note(16) &= ~3;
}
void enter16(Event &e) {
    if (e.note(0) & e.small(1) || !(e.note(2) & e.small(3)) || e.note(4)) return;
    e.set(5, 6);
    calmHero(e.g);
    e.note(7) = e.small(8);
    e.words({9, 10, 11, 12});
    e.note(13) &= e.small(14);
    e.note(15) = e.small(16);
    e.comes(17);
    e.comes(18);
    for (int who : {19, 20, 21}) e.goes(who);
    if (e.whose() != 1) e.creature(22).kind = e.small(23);
}
void enter17(Event &e) {
    if (e.note(0) & e.small(1) || !(e.note(2) & e.small(3)) || e.note(4)) return;
    e.note(4) = 1;
    calmHero(e.g);
    if (e.whose() != 1) e.words({5, 6, 7, 8});
    e.note(9) = e.small(10);
    e.words({11, 12, 13, 14});
    e.note(15) &= e.small(16);
}
void enter22(Event &e) {
    if (!(e.note(0) & e.small(1))) return;
    const int squares[][2] = {{2, 3}, {4, 5}, {6, 7}, {8, 9}};
    for (auto [square, tile] : squares) e.g.ground[cellOf(place(e.number(square)))] = e.small(tile);
}
void enter23(Event &e) {
    Outside &out = *e.g.out;
    e.note(0) |= e.small(1);
    if (e.whose() == 2) e.note(2) |= e.small(3);
    if (e.note(4) & e.small(5)) {
        out.drawLife(); out.drawMagic(); out.drawStrength(); out.drawIntellect(); out.drawResist(); out.drawLevel(); out.drawInventory();
    }
    if (e.note(6) & e.small(7)) e.goes(8);
    if (e.note(9) & e.small(10)) {
        e.goes(11);
        e.goes(12);
        e.comes(13);
        if (e.height(14) == e.small(15)) e.set(14, 16);
        if (e.note(17) & e.small(18)) e.goes(19);
    }
    if (e.note(20) & e.small(21)) e.words({22, 23, 24, 25});
    if (e.note(26) == e.small(27)) {
        if (!(e.note(28) & e.small(29))) return;
        e.notes({30, 31, 32, 33});
        e.comes(34);
        if (e.whose() == 3) return e.words({35, 36, 37, 38});
        e.words({39, 40, 41, 42, 43, 44, 45, 46});
        e.notes({47, 48, 49, 50});
        e.comes(51);
    } else if (e.note(26) == e.small(52) && e.note(53) & e.small(54)) {
        e.goes(55);
        e.words({56, 57, 58, 59});
        e.notes({60, 61, 62, 63});
        e.comes(64);
        e.words({65, 66, 67, 68});
        e.notes({69, 70, 71, 72});
        e.comes(73);
    }
}
void enter26(Event &e) {
    if (!(e.note(0) & e.small(1))) return newSong(e, 2, 3);
    e.hide(4, 5);
    e.music(6);
    if (!e.note(7)) {
        e.set(8, 9);
        e.words({10, 11, 12, 13});
        e.note(14) = e.small(15);
        e.comes(16);
        e.words({17, 18, 19, 20});
        e.note(21) = e.small(22);
        e.comes(23);
        e.words({24, 25, 26, 27});
        e.note(28) = e.small(29);
        e.comes(30);
        if (e.whose() == 1) return;
        e.words({31, 32, 33, 34});
        e.note(35) = e.small(36);
        e.comes(37);
        return;
    }
    if (e.note(7) == e.small(38)) {
        e.set(39, 40);
        e.goes(41);
        if (!(e.note(42) & e.small(43))) return;
    } else if (e.note(7) != e.small(44)) return;
    e.goes(45);
}
void enter25(Event &e) {
    e.words({0, 1, 2, 3});
    if (e.note(4) & e.small(5)) { e.hide(6, 7); e.hide(8, 9); }
    else newSong(e, e.note(10) ? 11 : 12, 13);
}
void enter28(Event &e) {
    if (!(e.note(0) & e.small(1))) return newSong(e, 2, 3);
    e.music(4);
    e.hide(5, 6);
    e.set(7, 8);
    e.set(9, 8);
}
void enter42(Event &e) {
    if (e.carried(e.small(0)) && e.carried(e.small(1))) {
        Creature &c = e.creature(2);
        c.place = place(e.number(3));
        c.target = place(e.number(4));
        c.drop = e.number(5);
    } else if (!(e.note(6) & e.small(7))) {
        Creature &c = e.creature(8);
        c.place = place(e.number(9));
        c.target = place(e.number(10));
        c.drop = e.number(11);
    }
    if (!(e.note(12) & e.small(13))) return;
    Creature &c = e.creature(14);
    c.flags = (c.flags & ~Free) | e.small(15);
    c.picture = e.small(16);
    e.wideNote(17) = e.number(e.whose() == 1 ? 18 : 19);
    e.words({20, 21});
}
void enter45(Event &e) { e.note(0) = e.small(1); flow(e, 2, 3, 4); }
void enter46(Event &e) {
    e.note(0) = e.small(1);
    e.words({2, 3});
    if (isHero(e, 1)) e.goes(4);
    else if ((isHero(e, 2) || isHero(e, 3)) && !e.note(5)) {
        Creature &c = e.creature(6);
        c.program = e.small(7);
        c.kind = e.small(8);
        c.picture = e.small(9);
        c.facing = e.small(10);
        c.place = c.target = place(e.number(11));
        e.comes(12);
    }
    e.note(13) = e.small(14);
    flow(e, 15, 16, 17);
}
void enter53(Event &e) {
    const bool second = e.whose() == 1;
    e.note(0) = e.small(second ? 1 : 2);
    e.wideNote(3) = e.number(second ? 4 : 5);
}

// ---- somebody has died

void death01(Event &e) {
    if (e.dead == e.small(0)) {
        e.g.worldPause = e.small(1);
        e.g.out->waitFrame();
        e.words({2, 3, 4, 5});
        e.notes({6, 7, 8, 9});
        e.note(10) = e.small(11);
    } else if (e.dead == e.small(12)) {
        if (++e.note(13) < e.small(14)) return;
        e.g.worldPause = e.small(15);
        e.g.out->waitFrame();
        e.pointer(false);
        e.talk(16, 17);
        e.words({18, 19, 20, 21});
        e.notes({22, 23, 24, 25});
        e.pointer(true);
    } else if (e.dead == e.small(26)) {
        e.stage(Stage::Pause);
        e.comes(27);
        e.note(28) = e.small(29);
        e.g.out->drawFrame();
        e.g.worldPause = e.small(30);
        e.g.out->waitFrame();
        e.pointer(false);
        e.g.out->blankWindow(0);
        calmHero(e.g);
        e.note(31) = e.small(32);
        e.words({33, 34, 35, 36, 37, 38, 39, 40});
        e.notes({41, 42, 43, 44});
        e.goes(45);
        e.goes(46);
        e.note(47) = e.small(48);
        explore(e.g);
        e.g.out->drawFrame();
        e.stage(Stage::Unblank);
        e.pointer(true);
    }
}
void death06(Event &e) {
    if (++e.note(0) != e.small(1)) return;
    quiet(e, 2, 3, 4);
    e.music(5);
    e.set(6, 7);
    e.sound(8);
    e.note(9) = e.small(10);
}
void death07(Event &e) {
    quiet(e, 0, 1, 2);
    e.music(3);
    e.bank(0, 4);
    e.noBank(1);
    e.noBank(2);
    e.note(5) = e.small(6);
    e.note(7) |= e.small(8);
    e.open(9);
    e.companionsLeave();
}
void death09(Event &e) {
    if (e.dead != e.small(0)) {
        quiet(e, 1, 2, 3);
        e.music(4);
        e.open(5);
        e.companionsLeave();
        e.note(6) = 0xFF;
        return;
    }
    if (++e.note(7) != e.small(8)) return;
    quiet(e, 9, 10, 11);
    e.music(12);
    Creature &c = e.creature(13);
    c.flags &= ~(Free | Object);
    c.kind = e.note(14);
    c.picture = e.small(15);
    c.action = e.small(16);
}
void death10(Event &e) { if (e.dead == e.small(0)) e.set(1, 2); }
void death12(Event &e) {
    if (e.dead == e.small(0)) {
        if (++e.note(1) < e.small(2)) return;
        quiet(e, 3, 4, 5);
        e.sameMusic();
        e.set(6, 7);
        e.sound(8);
        e.note(9) = e.small(10);
    } else if (e.dead == e.small(11)) {
        quiet(e, 12, 13, 14);
        e.sameMusic();
        e.set(15, 16);
        e.sound(17);
        e.notes({18, 19, 20, 21});
    }
}
void death13(Event &e) {                      // the last of them brings somebody else in
    Game &g = e.g;
    if (!(--e.note(0) & 0x80) || reviving(e)) return;
    quiet(e, 1, 2, 3);
    e.note(4) = 1;
    Creature &c = e.creature(5);
    c.flags &= ~Free;
    c.place = place(e.number(6));
    c.target = place(e.number(7));
    c.facing = c.state = c.wait = 0;
    c.picture = e.small(8);
    c.program = e.small(9);
    e.pointer(false);
    g.out->blankWindow(e.small(10));
    g.worldPause = e.small(11);
    calmHero(g);
    e.note(12) = e.small(13);
    e.words({14, 15, 16, 17});
    e.companionsLeave();
    g.out->drawFrame();
    e.frame();
    e.stage(Stage::Unblank, 0, e.small(18));
    e.play(19);
    e.speaker(20, 21);
    e.says(22);
    e.click(); e.speakerLeaves();
    e.play(23);
    e.next = e.number(23);
    e.notes({24, 25, 26, 27});
    e.end();
}
void death15(Event &e) {
    e.next = e.number(0);
    if (e.dead != e.small(1)) return;
    quiet(e, 2, 3, 4);
    e.note(5) = e.small(6);
    e.music(7);
    e.hide(0, 8);
    e.next += sizeof(Creature) * e.number(8);
    e.open(9);
    e.notes({10, 11, 12, 13, 14, 15});
}
void death18(Event &e) {
    if (e.dead != e.small(0)) return;
    if (!e.note(1)) {
        e.note(1) = 1;
        e.g.worldPause = e.small(2);
        e.sound(3);
        e.g.out->waitFrame();
        e.goes(4);
        e.goes(5);
        Creature &c = e.creature(6);
        c.flags &= ~Free;
        c.life = c.lifeMax;
        c.pace = c.action = c.state = c.picture = 0;
        c.place = c.target;
        e.note(7) = 0;
        return;
    }
    e.note(1) = e.small(8);
    quiet(e, 9, 10, 11);
    e.music(12);
    e.set(13, 14);
    e.sound(15);
    e.hide(16, 17);
}
void death21(Event &e) {
    e.fade(0);
    e.sound(1);
    e.g.worldPause = e.small(2);
    e.bank(0, 3);
    e.bank(1, 4);
    e.silence();
    e.note(5) = 0xFF;
    e.open(6);
    e.music(7);
    e.noBank(2);
}
void death25(Event &e) {
    if (e.dead == 1) { e.note(0)++; return; }
    if (e.dead == 2) { e.note(1)++; return; }
    if (e.dead || e.note(2) || reviving(e)) return;
    e.note(2) = 1;
    e.comes(3);
    e.notes({4, 5, 6, 7});
    quiet(e, 8, 9, 10);
    e.note(11) = e.small(12);
}
void death34(Event &e) { e.note(0) = 1; quiet(e, 1, 2, 3); e.music(4); e.open(5); }
void death35(Event &e) {
    if (e.dead == e.small(0)) { e.set(1, 2); e.sound(3); }
    else if (e.dead == e.small(4) && ++e.note(5) >= e.small(6)) { e.set(7, 8); e.sound(9); }
}
void death36(Event &e) {
    if (e.dead == e.small(0)) {
        if (++e.note(1) < e.small(2)) return;
        e.set(3, 4);
        e.sound(5);
    } else if (e.dead == e.small(6)) {
        quiet(e, 7, 8, 9);
        e.music(10);
        e.open(11);
        e.hide(12, 13);
        e.note(14) = 1;
    }
}
void death37(Event &e) {
    if (++e.note(0) < e.small(1)) return;
    quiet(e, 2, 3, 4);
    e.music(5);
    e.open(6);
    e.notes({7, 8, 9, 10, 11, 12, 13, 14});
    e.companionsLeave();
}
void death38(Event &e) {
    if (e.dead == e.small(0)) { e.set(1, 2); e.sound(3); }
    else if (e.dead == e.small(4)) { e.set(5, 6); e.sound(7); }
    else if (e.dead == e.small(8)) { e.set(9, 10); e.sound(11); }
}
void death46(Event &e) {
    if (e.note(0) || reviving(e)) return;
    e.note(0) = 1;
    e.note(1) |= e.small(2);
    e.comes(3);
    e.notes({4, 5, 6, 7});
    quiet(e, 8, 9, 10);
    e.note(11) = e.small(12);
}
void death48(Event &e) {
    quiet(e, 0, 1, 2);
    e.music(3);
    e.note(4) = e.small(5);
    e.open(6);
    e.companionsLeave();
    e.bank(0, 7);
    e.bank(1, 8);
    e.bank(2, 9);
}
void death49(Event &e) {                      // what was taken from the hero lies there again
    e.open(0);
    e.sound(1);
    const u16 what = e.wideNote(2), more = e.wideNote(3);
    groundPlace(e.g) = {{u8(what), u8(what >> 8), u8(more), u8(more >> 8)}, place(e.wideNote(4))};
}
void death51(Event &e) {
    if (e.dead != e.small(0)) { e.set(1, 2); return e.sound(3); }
    if (--e.note(4) != e.small(5)) return;
    quiet(e, 6, 7, 8);
    e.note(9) = e.small(10);
}
void death52(Event &e) {
    if (--e.note(0) != e.small(1)) return;
    quiet(e, 2, 3, 4);
    e.note(5) = e.small(6);
}
void death53(Event &e) {
    if (e.dead != e.small(0)) { if (++e.note(1) >= e.small(2)) e.open(3); return; }
    if (--e.note(4) != e.small(5)) return;
    quiet(e, 6, 7, 8);
    e.note(9) = e.small(10);
}
void death56(Event &e) {
    const int crowd = e.dead == e.small(0) ? 1 : e.dead == e.small(2) ? 3 : e.dead == e.small(4) ? 5 : -1;
    e.next = e.number(crowd < 0 ? 5 : crowd);
    if (crowd < 0) return;
    quiet(e, 6, 7, 8);
    e.hide(crowd, 9);
    e.next += sizeof(Creature) * e.number(9);
    if (++e.note(10) < e.small(11)) e.sameMusic();
}
void death58(Event &e) {                      // it goes out like a flame; with the last one the way is free
    if (e.dead != e.small(0)) return;
    e.note(1)++;
    Creature &c = e.g.creatureAt(e.next);
    c.flags = (c.flags & ~Free) | e.small(2);
    c.traits = c.traits | e.small(3) | e.small(4);
    c.picture = e.small(5);
    c.action = e.small(6);
    Creature &flame = newEffect(e.g, c);
    flame.program = e.small(7);
    flame.kind = e.small(8);
    flame.picture = e.small(9);
    if (e.note(10) != e.small(11) || (e.note(12) != e.small(13) && e.wideNote(14) != e.small(15))) return;
    quiet(e, 16, 17, 18);
    e.note(19) = e.small(20);
}
void death57(Event &e) { if (reviving(e)) return; quiet(e, 0, 1, 2); e.note(3) = 1; }
}
