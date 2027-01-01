// The longer scenes, and the upper floors of the last tower (map 53), where every step may bring the small map back.
#include "puzzles.h"

namespace rules {
namespace {
constexpr u8 PairOfTwins = 4;

// He falls, whether he has moved or not.
void falls(Event &e, int place, int facing) {
    e.g.stairsFacing = e.small(facing);
    e.g.stairsPlace = e.number(place);
    e.g.heroStep = HeroDrops;
    e.hero.action = (e.hero.action & 0xC0) | Stepping << 3;
}
bool inTheAir(const Event &e) { const u8 now = doing(e.hero); return now == 4 || now == 5; }
void shake(Event &e, int pause, int sound) { do { e.frame(pause); e.sound(sound); } while (--e.g.quakeTime); }
// Somebody says several things; the list has the creature, the numbers of the texts and at the end whether to wait for a click.
void chat(Event &e, int list) {
    e.stage(Stage::TalkWindow, e.wideNote(list));
    const u8 *line = &e.note(list) + 2;
    while (*line < 0xFE) e.talksNumber(*line++);
    if (*line == 0xFE) e.click();
    e.g.out->drawFrame();
    e.g.out->drawFrame();
}
}

// ---- map 53

void towerStairs(Event &e) { if (e.moved()) e.stairs(0, 1, 2); else redraw(e, 3); }
void towerStairsIfKnown(Event &e) { if (e.note(0) == e.small(1) && e.moved()) e.stairs(2, 3, 4); else redraw(e, 5); }
void towerDoorsOne(Event &e) {
    if (!e.press()) return redraw(e, 0);
    e.sound(1);
    if (e.isOpen(2)) e.close(2);
    if (e.closed(3)) e.open(3);
}
void towerDoorsOther(Event &e) {
    if (!e.press()) return redraw(e, 0);
    e.sound(1);
    if (e.closed(2)) e.open(2);
    if (e.isOpen(3)) e.close(3);
}
void towerHole(Event &e) {
    if (e.note(0) < e.small(1) && isHero(e, 1) && !inTheAir(e)) falls(e, 2, 3);
    redraw(e, 4);
}
void towerHoleSeen(Event &e) {                // he is afraid twice, then he jumps
    Game &g = e.g;
    if (isHero(e, 1) && e.note(0) < e.small(1) && !inTheAir(e)) {
        if (++e.note(0) >= e.small(2)) {
            e.begin(); e.play(3);
            throwHero(g);
            e.end();
        } else {
            e.stage(Stage::MapMessage, e.number(e.note(0) == 1 ? 4 : 5));
            if (e.note(0) < e.small(6) && !inTheAir(e)) falls(e, 7, 8);
        }
    }
    redraw(e, 9);
}
void towerPictures(Event &e) {
    if (e.moved()) { e.bank(0, 0); e.bank(1, 1); e.bank(2, 2); e.music(3); }
    redraw(e, 4);
}
void towerOfTwin(Event &e) {
    if (e.moved() && e.note(0) > e.small(1)) {
        const u8 *const row = &e.note(2) + PairOfTwins * e.storyHero();
        e.bankOfMap(0) = row[3];
        e.noBank(1);
        e.noBank(2);
        e.stage(Stage::Bank1, 0, row[3]);
        e.bankOfMap(3) = row[0];
        e.stage(Stage::ShopPictures, 0, row[0]);
        e.music(3);
    }
    redraw(e, 4);
}
void towerTwinComes(Event &e) {
    if (e.moved() && !e.note(0)) {
        e.note(0) = e.small(1);
        e.begin(); e.face(2);
        const u8 *const row = &e.note(3) + PairOfTwins * e.storyHero();
        e.bankOfMap(0) = row[3];
        e.noBank(1);
        e.noBank(2);
        e.stage(Stage::Bank1, 0, row[3]);
        e.bankOfMap(3) = row[0];
        e.stage(Stage::ShopPictures, 0, row[0]);
        e.music(4);
        e.play(5);
        e.note(6) = row[1];
        e.note(7) = row[2];
        e.creature(8).flags &= ~Object;
        e.wideNote(9) = e.wideNote(10);
        e.end();
    }
    redraw(e, 11);
}
void towerTalk(Event &e) {
    if (e.moved() && e.first(0)) {
        e.begin(); e.face(1); e.play(2);
        if (isHero(e, 1)) {
            e.speaker(3, 4); e.tells(5); e.click(); e.speakerLeaves();
            e.play(6);
            e.talk(7, 8);
            e.play(9);
            e.set(10, 11);
            e.talk(12, 13);
            e.play(14);
            e.talk(15, 16);
            e.play(17);
            e.lies();
        } else {
            e.speaker(18, 19);
            e.tellsNumber(e.storyHero() + e.small(20));
            e.tells(21); e.click(); e.speakerLeaves();
            e.play(22);
            e.set(23, 24);
            e.talk(25, 26);
            e.play(27);
        }
        e.end();
    }
    redraw(e, 28);
}

// ---- the others

void scene09(Event &e) {
    Game &g = e.g;
    if (!e.moved() || !e.first(0) || e.note(1) & e.small(2)) return;
    e.begin(); e.face(3);
    Creature &c = e.creature(4);
    c = e.creature(5);
    c.kind = e.small(6);
    c.picture = e.small(7);
    c.facing = e.small(8);
    c.program = e.small(9);
    c.life = e.number(10);
    c.place = place(e.number(11));
    c.target = place(e.number(12));
    c.flags |= Free;
    if (isHero(e, 3)) e.words({13, 14});
    e.play(15);
    if (e.loses(16)) g.out->drawInventory();
    if (isHero(e, 1) || isHero(e, 2)) { Creature &h = e.creature(17); h.drop = e.small(isHero(e, 1) ? 18 : 19); g.out->talk(h); }
    Creature &other = e.creature(20);
    other.drop = e.small(isHero(e, 3) ? 21 : 22);
    g.out->talk(other);
    e.play(23);
    g.worldPause = e.small(24);
    e.set(25, 26);
    g.out->drawFrame();
    e.sound(27);
    g.out->waitFrame();
    g.worldPause = e.small(28);
    e.set(29, 30);
    e.sound(31);
    e.frame();
    g.worldPause = e.small(32);
    e.set(29, 33);
    e.frame();
    e.play(34);
    e.hero.action = (e.hero.action & 0xC0) | 0x2C;
    g.heroStep = g.heroMoved = 0;
    const u16 here = word(e.hero.place);
    g.trap = {here, u16(e.small(35) | e.hero.facing << 8), here};
    e.notes({36, 37, 38, 39});
    e.end();
}
void scene09Master(Event &e) {                // first he only shows himself, the second time the fight begins
    Game &g = e.g;
    u8 &stage = e.note(0);
    if (!e.moved() || stage > 1) return;
    e.pointer(false);
    if (stage != 1) {
        e.words({1, 2, 3, 4});
        calmHero(g);
        e.face(5); e.play(6);
        stage = 1;
        return e.end();
    }
    g.quakeTime = e.small(7);
    do {
        g.worldPause = e.small(8);
        g.out->drawFrame();
        e.sound(9);
        g.out->waitFrame();
    } while (--g.quakeTime);
    e.frame(10);
    e.music(11);
    calmHero(g);
    e.face(12);
    e.each(13, 14, [](Creature &c) { c.flags &= ~(Free | Object); c.traits &= 0x8F; });
    e.comes(15);
    e.comes(16);
    e.notes({17, 18, 19, 20, 21, 22});
    e.set(23, 24);
    e.set(25, 26);
    stage = e.small(27);
    // his six other parts stand two squares further on, each written down in the part before it
    const Place step = g.steps[e.hero.facing & 3];
    Creature *part = &e.creature(28);
    for (int i = e.number(29); i--; part++) {
        Creature &next = g.creatureAt(part->caster);
        if (part->flags & Free) { next.flags |= Free; continue; }
        next.place = next.target = {u8(part->place.y + 2 * step.y), u8(part->place.x + 2 * step.x)};
        next.facing = part->facing;
        next.state = part->state;
        if (part->caster >= e.number(30)) next.picture ^= 1;
    }
    e.play(31);
    e.each(32, 33, [&](Creature &c) { c.program = e.small(34); });
    e.notes({35, 36, 37, 38});
    e.end();
}
void scene19(Event &e) {
    Game &g = e.g;
    if (e.note(0)) return;
    e.note(0) = 1;
    auto gives = [&] {
        e.loses(1);
        e.loses(2);
        g.out->drawInventory();
        e.stage(Stage::MapMessage, e.number(3));
    };
    e.begin();
    if (isHero(e, 1)) {
        e.face(4); e.play(5);
        e.speaker(6, 7); e.tells(8); e.click(); e.speakerLeaves();
        e.play(9);
        gives();
        e.play(10);
        e.lay(11, 12);
        return e.play(13);
    }
    e.face(14); e.play(15);
    g.out->drawFrame();
    e.window(16);
    e.talksLoaded(17);
    e.talksLoaded(isHero(e, 2) ? 18 : 19);
    e.click();
    e.play(20);
    e.talk(21, 22);
    e.play(23);
    e.speaker(24, 25);
    e.tells(26);
    if (isHero(e, 2)) { for (int n : {27, 28, 29, 30}) e.tells(n); gives(); e.tells(31); }
    else if (isHero(e, 3)) { for (int n : {32, 33, 34}) e.tells(n); gives(); e.tells(35); }
    else { for (int n : {36, 37, 38, 39}) e.tells(n); gives(); e.tells(40); }
    e.click(); e.speakerLeaves();
    e.lay(11, 12);
    e.play(41); e.end();
}
void scene23a(Event &e) {
    u8 &stage = e.note(0);
    auto comes = [&] { e.begin(); e.face(1); e.play(2); };
    auto leaves = [&] { e.click(); e.speakerLeaves(); e.end(); };
    if (stage == 0) {
        stage = 1;
        comes();
        e.window(3);
        e.talksLoaded(4);
        e.talksNumber(e.storyHero() + e.small(5));
        e.click();
        e.words({6, 7, 8, 9});
        e.note(10) = e.small(11);
        e.play(12);
        e.speaker(13, 14); e.tells(15); e.click(); e.speakerLeaves();
        e.play(16); e.end();
    } else if (stage == 1) {
        if (!(e.note(17) & e.small(18))) return;
        stage = 2;
        comes();
        if (isHero(e, 3)) {
            e.speaker(19, 20); e.tells(21);
            e.words({22, 23});
        } else {
            e.speaker(24, 25); e.tells(26);
            if (isHero(e, 1)) e.tells(27); else if (isHero(e, 2)) e.tells(28);
            e.tells(29); e.says(30); e.tells(31); e.says(32); e.tells(33);
            e.words({34, 35, 36, 37});
        }
        leaves();
        e.note(38) |= e.small(39);
        e.open(40);
    } else if (stage == 2) {
        if (!(e.note(41) & e.small(42))) return;
        stage = 3;
        comes();
        if (isHero(e, 3)) {
            e.speaker(43, 44); e.tells(45); e.tells(46); e.says(47); e.tells(48);
            e.words({49, 50, 51, 52});
        } else {
            e.speaker(53, 54); e.tells(55);
            if (isHero(e, 1)) { e.tells(56); e.tells(57); }
            else if (isHero(e, 2)) { e.tells(58); e.tells(59); }
            else e.tells(60);
            e.words({61, 62, 63, 64});
            e.words({65, 66});              // meant for the second hero only, but the original forgot the jump
        }
        leaves();
        e.note(67) |= e.small(68);
        e.note(69) |= e.small(70);
        e.words({71, 72});
    }
}
void scene23b(Event &e) {
    Game &g = e.g;
    if (e.note(0) != e.small(1) || !e.first(2)) return;
    e.begin(); e.face(3);
    Creature &c = e.creature(4);
    const u8 who = e.storyHero();
    e.words({5, 6, 7, 8});
    c.unknown2C = e.number(9);
    c.picture = e.small(10);
    if (who) { e.words({11, 12, 13, 14}); c.unknown2C = e.number(15); c.picture = e.small(16); }
    if (who > 1) { e.words({17, 18, 19, 20}); c.unknown2C = e.number(21); c.picture = e.small(22); }
    if (who == 3) {
        e.words({23, 24});
        e.play(25); e.play(26);
        Creature &d = e.creature(27);
        d.program = e.small(28);
        d.pace = e.small(29);
        d.flags &= ~Object;
        d.traits &= ~Untouchable;
        return e.end();
    }
    e.loadBank(2, 30);
    e.play(31);
    if (who == 1) { e.play(32); e.goes(33); return e.end(); }
    Creature &spark = newEffect(g, e.creature(34));
    spark.place = place(e.number(35));
    spark.target = place(e.number(36));
    spark.facing = e.small(37);
    spark.picture = e.small(38);
    spark.program = e.small(39);
    spark.traits &= ~(TeachesHero | IsMagic);
    e.creature(40).traits &= 0x8F;
    e.play(41);
    e.goes(42);
    e.end();
}
void scene25Bridge(Event &e) {
    Game &g = e.g;
    if (e.note(0)) return;
    e.note(0) = 1;
    e.begin(); e.face(1);
    g.out->music(e.small(2));
    auto rest = [&](int first, int pause, int who, int text, int moves, int last) {
        chat(e, first);
        g.worldPause = e.small(pause);
        g.out->waitFrame();
        e.talk(who, text);
        e.play(moves);
        g.out->drawFrame();
        chat(e, last);
    };
    if (isHero(e, 1)) {
        e.words({3, 4, 5, 6});
        e.note(7) = e.small(8);
        e.words({9, 10, 11, 12});
        e.note(13) = e.small(14);
        e.comes(15);
        e.talk(16, 17);
        g.out->drawFrame();
        e.play(18);
        e.talk(19, 20);
        e.play(21);
        g.out->drawFrame();
        chat(e, 22);
    } else {
        e.words({23, 24, 25, 26});
        e.note(27) = e.small(28);
        e.words({29, 30, 31, 32});
        e.note(33) = e.small(34);
        e.comes(35);
        e.play(36);
        g.out->drawFrame();
        if (isHero(e, 2)) rest(37, 38, 39, 40, 41, 42);
        else if (isHero(e, 3)) rest(43, 44, 45, 46, 47, 48);
        else rest(49, 50, 51, 52, 53, 54);
    }
    e.end();
    e.sound(55);
    g.out->flash(e.small(56));
    e.goes(57);
    e.goes(58);
    e.set(59, 60);
    e.set(61, 60);
    e.leave(62, 63, 64);
}
void scene34b(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.music(1);
    if (!e.first(2)) return;
    e.begin(); e.face(3);
    Creature &c = e.creature(4), &shadow = e.creature(5);
    if (c.flags & Free) shadow.flags |= Free;
    else {
        shadow.state = c.state;
        shadow.picture = c.picture;
        shadow.facing = c.facing;
        const Place step = e.g.steps[e.hero.facing & 3];
        shadow.place = {u8(c.place.y + 4 * step.y), u8(c.place.x + 4 * step.x)};
    }
    e.play(6);
    c.program = e.small(7);
    c.traits = (c.traits & 0x8F) | e.small(8);
    c.flags &= ~Object;
    e.end();
}
void scene46b(Event &e) {
    if (!e.moved() || !e.first(0) || !(isHero(e, 2) || isHero(e, 3))) return;
    e.begin(); e.face(1);
    e.g.out->message(e.number(2));
    const u8 shield = e.hero.state & Shielded;                     // here the image keeps it
    Creature &c = e.image(3);
    c.state |= shield;
    c.wait = 0;
    e.play(4);
    e.notes({5, 6, 7, 8, 9, 10});
    e.play(11);
    e.notes({12, 13, 14, 15});
    e.play(16);
    e.together(c);
    e.play(isHero(e, 2) ? 17 : 18);
    e.end();
}
void scene48(Event &e) {
    if (e.note(0) != e.small(1)) return;
    e.note(0) = e.small(2);
    e.pointer(false);
    if (isHero(e, 3)) { e.talk(3, 4); return e.end(); }
    e.stage(Stage::MapMessage, e.number(5));
    e.words({6, 7});
    e.stage(Stage::Pause);
    e.face(8); e.play(9);
    Creature &c = e.creature(10);
    c.state |= e.small(11);
    c.picture = e.small(12);
    e.play(13);
    for (int i = e.number(14); i--;) { e.g.worldPause = e.small(15); c.state |= e.small(16); e.frame(); }
    e.play(17); e.end();
}
void scene56Four(Event &e) {                  // when four things lie in the four corners
    Game &g = e.g;
    if (!e.moved() || !e.note(0) || e.note(1)) return;
    if (!e.lies(2, 3, 4) || !e.lies(5, 6, 7) || !e.lies(8, 9, 10) || !e.lies(11, 12, 13)) return;
    e.note(1) = 1;
    e.begin();
    e.companionsLeave();
    e.face(14);
    g.worldPause = e.small(15);
    g.out->waitFrame();
    if (e.loses(16)) g.out->drawInventory();
    Creature &one = e.creature(17), &two = e.creature(18);
    one.flags &= ~Free;
    one.kind = e.small(19);
    one.picture = one.wait = 0;
    one.program = 1;
    one.place = place(e.number(20));
    one.target = place(e.number(21));
    g.out->message(e.number(22));
    e.play(23);
    two.unknown2C = e.number(24);
    e.talk(18, 25);
    two.flags &= ~Free;
    two.kind = e.small(26);
    two.picture = two.wait = two.facing = two.action = 0;
    two.program = 1;
    two.place = place(e.number(27));
    two.target = place(e.number(28));
    if (e.loses(29)) g.out->drawInventory();
    e.play(30);
    e.sound(31);
    g.out->flash(e.small(32));
    e.lay(isHero(e, 1) ? 33 : isHero(e, 2) ? 34 : isHero(e, 3) ? 35 : 36, 37);
    two.flags |= Free;
    one.flags |= Free;
    g.out->drawFrame();
    g.out->flash(e.small(38));
    e.end();
}
void scene59b(Event &e) {
    Game &g = e.g;
    if (!e.moved() || !e.first(0)) return;
    e.begin(); e.face(1);
    e.words({2, 3, 4, 5});
    g.out->moveWater();
    g.quakeTime = e.small(6);
    shake(e, 7, 8);
    e.rebuild(9, 10, 11);
    g.quakeTime = e.small(12);
    shake(e, 13, 14);
    e.rebuild(15, 16, 17);
    g.quakeTime = e.small(18);
    shake(e, 19, 20);
    flow(e, 21, 22, 23);
    e.end();
}
}
