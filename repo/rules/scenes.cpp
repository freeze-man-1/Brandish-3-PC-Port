// Scenes: somebody speaks, creatures walk by themselves, the music changes. Each belongs to one map; the order of the
// steps is that of the original, because the player sees every one of them.
#include "puzzles.h"

namespace rules {
namespace {
// Which of the four heroes; the forms of other games count as the first one.

// The hero meets himself in the last fights: his pictures, taken from a list in the map's data.
constexpr u8 PairOfTwins = 4;
void bankOfHero(Event &e, int list) {
    const u8 *const row = &e.note(list) + PairOfTwins * e.storyHero();
    e.bankOfMap(0) = row[3];
    e.noBank(1);
    e.noBank(2);
    e.stage(Stage::Bank1, 0, row[3]);
    e.bankOfMap(3) = row[0];
    e.stage(Stage::ShopPictures, 0, row[0]);
}
const u8 *twinRow(Event &e, int list) { return &e.note(list) + PairOfTwins * e.storyHero(); }
}

// ---- music and pictures of a part of the map

void part(Event &e) { if (!e.moved()) return; e.music(0); e.bank(0, 1); e.bank(1, 2); e.bank(2, 3); }
void partPicturesFirst(Event &e) { if (!e.moved()) return; e.bank(0, 0); e.bank(1, 1); e.bank(2, 2); e.music(3); }
void partOfHero(Event &e) {
    if (!e.moved() || e.note(0) <= e.small(1)) return;
    bankOfHero(e, 2);
    e.music(3);
}
void partOneBank(Event &e) {
    if (e.moved() && e.note(0) != e.small(1)) {
        e.bank(0, 2);
        e.noBank(1);
        e.noBank(2);
        e.note(3) = e.note(4) = 0xFF;
    }
    e.note(5) = 0;
}
void partTwoSongs(Event &e) {
    if (!e.moved()) return;
    e.music(e.note(0) & e.small(1) ? 2 : 3);
    e.note(4) = e.small(5);
    e.bank(0, 6);
    e.bank(1, 7);
    e.bank(2, 8);
}
void partOfDanger(Event &e) {
    if (!e.moved() || e.note(0) & e.small(1) || e.note(2) != e.small(3)) return;
    e.music(4);
    e.note(5) = e.small(6);
    e.bank(0, 7);
    e.noBank(1);
    e.noBank(2);
}
void songAndDoor(Event &e) { if (!e.moved()) return; e.music(0); e.pressDoor(1); }
void partOfMaster(Event &e) {
    if (!e.moved() || e.note(0) == e.small(1)) return;
    e.bank(0, 2);
    e.noBank(1);
    e.noBank(2);
    if (e.note(0) == e.small(3)) e.music(4);
}
void partOneBankSong(Event &e) { if (!e.moved()) return; e.music(0); e.bank(0, 1); e.noBank(1); e.noBank(2); }
void partTwoBanks(Event &e) { if (!e.moved()) return; e.bank(1, 0); e.bank(2, 1); e.music(2); }
void partOfFight(Event &e) {
    if (!e.moved() || e.note(0) == e.small(1)) return;
    e.bank(1, 2);
    e.noBank(2);
    if (e.note(0)) e.music(e.note(3) == e.small(4) ? 5 : 6);
}
void partSecondBank(Event &e) {
    if (!e.moved()) return;
    e.music(0);
    e.noBank(0);
    e.note(1) = 0xFF;
    e.bank(1, 2);
}
void partBeforeFight(Event &e) {
    if (e.note(0)) return;
    e.bankOfMap(0) = e.small(1);
    e.noBank(1);
    e.loadBank(0, 1);
    if (e.note(2)) e.music(3);
}
void partOfCave(Event &e) {
    if (e.moved()) { e.bank(0, 0); e.bank(1, 1); e.bank(2, 2); e.music(3); }
    e.note(4) = 0;
}
void caveMaster(Event &e) {
    if (e.moved() && e.note(0) != e.small(1)) {
        e.music(2);
        if (!e.note(0)) {
            Creature &m = e.creature(3);
            m.program = e.small(4);
            m.action = e.small(5);
            e.note(0) = 1;
        }
    }
    e.note(6) = 0;
}
void partOfDead(Event &e) {
    if (!e.moved() || e.note(0) == e.small(1)) return;
    e.bank(0, 2);
    e.note(3) = e.note(4) = 0xFF;
    if (e.note(5)) e.music(6);
}
void partBankSong(Event &e) { if (!e.moved()) return; e.bank(0, 0); e.music(1); }
void partWhileAlive(Event &e) {
    if (!e.moved() || e.note(0) == e.small(1)) return;
    e.bankOfMap(0) = e.small(2);
    e.noBank(1);
    e.noBank(2);
    e.loadBank(0, 2);
    if (e.note(3)) e.music(4);
}
void partAfterTalk(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.bankOfMap(0) = e.small(1);
    e.noBank(1);
    e.noBank(2);
    e.loadBank(0, 1);
    if (e.note(2) == e.small(3)) e.music(4);
}
void partOfStars(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.bankOfMap(0) = e.small(1);
    e.noBank(1);
    e.noBank(2);
    e.loadBank(0, 1);
    if (e.note(2)) e.music(3);
}
void partTwoBanksSong(Event &e) { if (!e.moved()) return; e.bank(0, 0); e.bank(1, 1); e.noBank(2); e.music(2); }
void partQuiet(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.bankOfMap(0) = e.small(1);
    e.noBank(1);
    e.noBank(2);
    e.loadBank(0, 1);
}
void partWithGuests(Event &e) {               // without a certain item they are gone, and so is something on the ground
    if (!e.moved()) return;
    e.music(0);
    e.bank(0, 1);
    e.bank(1, 2);
    int third = 3;
    if (!e.carried(e.small(4))) {}
    else third = 5;
    if (third == 5 && !e.note(6)) {
        e.hide(7, 8);
        e.removeItems([&](const GroundItem &i) { return i.slot.item == e.small(9); });
        e.note(6) = 1;
        third = 10;
    }
    e.bank(2, third);
}
void song(Event &e) { if (e.moved()) e.music(0); }
void partOfGuard(Event &e) {
    if (!e.moved() || e.note(0) != e.small(1)) return;
    e.music(2);
    e.bank(0, 3);
    e.noBank(1);
    e.noBank(2);
}
void guardWakes(Event &e) {
    if (!e.moved() || !e.first(0)) return;
    e.note(1) = e.small(2);
    e.music(3);
    e.bank(0, 4);
    e.noBank(1);
    e.noBank(2);
}
void songAndDrop(Event &e) { e.music(0); e.drop(1, 2); }
void songOnceAndDrop(Event &e) { if (e.note(0) < e.small(1)) e.music(2); e.drop(3, 4); }

// ---- on the way

void scene02a(Event &e) {
    if (e.note(0) || !(e.note(1) & e.small(2))) return;
    e.note(0) = 1;
    e.begin(); e.face(3); e.play(4); e.end();
}
void scene02b(Event &e) {
    if (e.note(0)) return;
    e.note(0) = 1;
    e.begin(); e.face(1); e.play(2);
    e.speaker(3, 4);
    e.stage(Stage::LoadTalk, 0, e.storyHero() + e.small(5));
    e.textColour() = e.small(6);
    e.stage(Stage::Says, Event::LoadedTalk);
    e.click(); e.speakerLeaves();
    e.play(7); e.end();
}
void scene02c(Event &e) {
    if (!(e.note(0) & e.small(1)) || e.note(2)) return;
    e.note(2) = 1;
    e.begin(); e.face(3); e.play(4);
    const u8 who = e.whose();
    if (who == 1) e.talk(5, 6); else if (who == 2) e.talk(5, 7);
    e.talk(5, 8);
    if (who == 1) e.talk(5, 9); else if (who == 2) e.talk(5, 10);
    for (int program : {11, 12, 13, 14, 15, 16}) e.note(program) = e.small(17);
    e.end();
}
void scene02d(Event &e) {
    if (e.note(0)) return;
    e.note(0) = 1;
    e.begin(); e.face(1);
    const u8 who = e.storyHero();
    e.wideNote(2) = who + e.number(3);
    e.note(4) = e.small(who == 3 ? 5 : who ? 6 : 7);
    e.words({8, 9, 10, 11});
    if (e.whose() && e.whose() < 4) { e.play(12); return e.end(); }
    e.play(13);
    e.speaker(14, 15);
    e.tells(16);
    e.click(); e.speakerLeaves();
    e.play(17); e.end();
}
void scene05(Event &e) {
    if (e.note(0)) return;
    e.note(0) = 1;
    e.begin(); e.face(1);
    e.textColour() = e.small(2);
    if (!isHero(e, 1)) {
        e.speaker(3, 4);
        e.says(5);
        if (isHero(e, 2)) e.says(6);
        e.says(7);
        if (isHero(e, 2)) e.says(8);
        e.says(9);
        e.click(); e.speakerLeaves();
        e.note(10) = e.small(11);
        e.play(12);
    } else {
        e.speaker(13, 14);
        e.says(15);
        e.click(); e.speakerLeaves();
        e.note(16) = e.small(17);
        e.play(18);
        e.lies();
    }
    e.end();
}
void scene06(Event &e) {                      // the pointer stays
    if (!e.moved() || e.note(0)) return;
    e.music(1);
    if (!e.first(2)) return;
    calmHero(e.g);
    e.face(3); e.play(4);
    e.note(5) = e.small(6);
}
void scene08a(Event &e) {
    if (!e.moved() || isHero(e, 2) || isHero(e, 3) || !e.first(0)) return;
    e.begin(); e.face(1); e.play(2);
    const bool second = isHero(e, 1);
    e.speaker(second ? 3 : 4, 5);
    e.tells(second ? 6 : 7);
    e.click(); e.speakerLeaves();
    e.play(8); e.end();
}
void scene08b(Event &e) {                     // the pointer does not come back by itself
    if (!e.moved() || !(e.note(0) & e.small(1)) || !e.first(2)) return;
    e.pointer(false);
    e.stage(Stage::MapMessage, e.number(3));
    e.sound(4);
    calmHero(e.g);
    e.face(5); e.play(6);
    e.stage(Stage::MapMessage, e.number(7));
    e.set(8, 9);
    e.note(10) = e.small(11);
    e.play(12);
    e.note(13) = e.small(14);
    e.g.out->drawFrame();
    e.window(15); e.talks(16); e.click();
    e.note(17) = e.small(18);
    e.words({19, 20});
    e.note(21) = e.small(22);
}
void scene13(Event &e) {
    if (e.note(0)) return e.drop(1, 2);
    if (e.note(3) != e.small(4)) return;
    e.note(0) = 1;
    e.pointer(false);
    e.music(5);
    calmHero(e.g);
    e.play(6);
    e.window(7); e.talks(8); e.click();
    e.play(9);
    e.note(10) = e.small(11);
    e.end();
}
void scene14(Event &e) {
    if (!e.moved() || !e.first(0) || isHero(e, 1)) return;
    e.pointer(false);
    e.face(1); e.play(2);
    e.set(3, 4);
    e.sound(5);
    e.note(6) = e.small(7);
    e.play(8); e.end();
}
void scene16(Event &e) {
    Game &g = e.g;
    if (e.note(0) != e.small(1)) return;
    e.note(0) = e.small(2);
    e.note(3) |= e.small(4);
    e.begin();
    e.play(5);
    e.window(6);
    e.stage(Stage::TalkText, e.codeWord(e.number(7) + 2 * e.storyHero()));
    e.talks(8);
    e.talks(isHero(e, 1) ? 9 : 10);
    e.click();
    g.out->drawFrame();
    e.play(11);
    auto still = [&](bool on) {
        for (int who : {12, 13}) { u8 &state = e.creature(who).state; on ? state |= Frozen : state &= ~Frozen; }
        g.out->drawFrame();
        e.frame();
    };
    g.worldPause = e.small(14);
    still(true);
    e.window(6); e.talks(15); e.click();
    e.lay(16, 17);
    e.lay(18, 17);
    g.out->drawFrame();
    e.play(19);
    g.worldPause = e.small(20);
    still(false);
    e.window(6); e.talks(21); e.click();
    if (isHero(e, 1)) {
        e.play(22);
        e.window(6); e.talks(23); e.click();
        g.out->drawFrame();
        return e.end();
    }
    e.play(24);
    for (int item : {25, 26}) e.removeItems([&](const GroundItem &i) { return i.slot.item == e.small(item) && word(i.place) == e.number(17); });
    g.out->drawFrame();
    g.out->drawFrame();
    e.window(6); e.talks(27); e.click();
    g.out->drawFrame();
    e.play(28);
    e.end();
    e.goes(29);
    e.leave(30, 31, 32);
}
void scene17(Event &e) {
    if (e.note(0) != e.small(1)) return;
    e.note(0) = e.small(2);
    e.note(3) |= e.small(4);
    e.note(5) = e.small(6);
    e.begin();
    e.play(isHero(e, 1) ? 7 : 8);
    if (isHero(e, 1) && !(e.carried(e.small(9)) && e.carried(e.small(10)))) {
        e.window(11); e.talks(12); e.click();
        return e.end();
    }
    e.play(13);
    e.speaker(14, 15);
    e.says(16);
    e.click(); e.speakerLeaves();
    if (!isHero(e, 1)) {
        e.play(17);
        e.lay(18, 19);
        e.lay(20, 21);
        e.play(22);
    }
    e.end();
}
void scene20(Event &e) {
    if (!e.moved() || !e.first(0)) return;
    calmHero(e.g);
    Creature &c = e.creature(1);
    c.flags &= ~Free;
    c.program = e.small(2);
    c.action = e.small(3);
    if (!isHero(e, 1)) return;
    e.play(4);
    e.lies();
}
void scene21(Event &e) {
    if (e.note(0) || !e.moved()) return;
    e.pointer(false);
    e.note(0) = 1;
    calmHero(e.g);
    e.music(1);
    e.face(2); e.play(3);
    e.note(4) = e.small(5);
    e.play(6);
    e.note(4) = e.small(7);
    e.note(8) = e.small(9);
    e.end();
}
void scene22a(Event &e) {
    if (!e.moved() || !(e.note(0) & e.small(1)) || !e.first(2)) return;
    calmHero(e.g);
    e.talk(3, 4);
}
void scene22b(Event &e) {
    if (!e.moved() || !e.first(0) || isHero(e, 1)) return;
    e.begin(); e.face(1); e.play(2);
    e.words({3, 4});
    e.end();
}
void scene25(Event &e) {
    Game &g = e.g;
    if (e.note(0)) return;
    e.note(0) = 1;
    e.note(1) = 1;
    e.music(2);
    e.words({3, 4, 5, 6});
    e.note(7) = e.small(8);
    e.comes(9);
    e.begin(); e.face(10); e.play(11);
    e.speaker(12, 13);
    e.tells(14);
    e.click(); e.speakerLeaves();
    e.play(15);
    e.sound(16);
    g.out->flash(e.small(17));
    e.note(18) |= e.small(19);
    e.play(20);
    e.words({21, 22});
    e.play(23);
    e.bankOfMap(0) = e.small(24);
    e.noBank(1);
    e.noBank(2);
    e.loadBank(0, 24);
    e.notes({25, 26, 27, 28, 29, 30});
    e.play(31);
    e.note(25) = e.small(32);
    const u8 facing = e.note(29);
    const u16 at = e.wideNote(3);
    e.comes(33); e.note(34) = facing; e.wideNote(35) = at;
    e.comes(36); e.note(37) = facing; e.wideNote(38) = at;
    e.comes(39); e.note(40) = facing; e.wideNote(41) = at;
    e.end();
}
void scene26(Event &e) {
    Game &g = e.g;
    if (e.note(0) || !(e.note(1) & e.small(2))) return;
    e.note(0) = 1;
    e.pointer(false);
    g.worldPause = e.small(3);
    g.out->drawFrame();
    e.frame();
    e.window(4);
    e.talksLoaded(5);
    if (isHero(e, 2)) e.talksLoaded(6);
    e.click();
    g.out->drawFrame();
    g.out->drawFrame();
    addGold(g, e.number(7));
    g.out->message(e.number(8));
    e.click();
    e.stage(Stage::CloseMessage);
    e.window(4);
    e.talksLoaded(9);
    e.click();
    g.out->drawFrame();
    e.end();
    e.leave(10, 11, 12);
}
void scene28(Event &e) {
    if (!e.moved() || !e.first(0)) return;
    e.begin(); e.face(1);
    Creature &c = e.image(2);
    e.play(3);
    e.window(4);
    e.talksLoaded(5);
    if (isHero(e, 1)) e.talksLoaded(6); else if (isHero(e, 2)) e.talksLoaded(7);
    e.talksLoaded(8);
    e.click();
    e.play(9);
    e.together(c);
    e.end();
}
void trap34(Event &e) {                       // takes the charm that the hero carries and lays it down elsewhere
    if (!e.loses(0)) return;
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    e.sound(1);
    e.lay(2, 3);
    e.stage(Stage::MapMessage, e.number(4));
    e.g.out->drawInventory();
}
void scene34a(Event &e) {
    Game &g = e.g;
    if (!e.moved() || e.note(0) != e.small(1)) return;
    e.note(0) = e.small(2);
    e.note(3) |= e.small(4);
    e.begin(); e.face(5); e.play(6);
    e.talk(7, 8);
    e.lay(9, 10);
    g.worldPause = e.small(11);
    g.out->drawFrame();
    e.frame();
    g.out->drawFrame();
    if (e.loses(12)) {
        g.out->drawInventory();
        g.out->message(e.number(13));
    }
    e.play(14); e.end();
}
void scene36(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.music(1);
    if (!e.first(2)) return;
    e.begin(); e.face(3);
    e.each(4, 5, [&](Creature &c) { c.place = c.target = place(e.number(6)); c.facing = e.small(7); });
    e.note(8) = e.small(9);
    e.play(10); e.end();
}
void scene39(Event &e) {
    if (e.note(0)) return;
    e.note(0) = 1;
    if (isHero(e, 3)) return;
    e.pointer(false);
    e.loadBank(0, 1);
    calmHero(e.g);
    e.face(2);
    e.wideNote(3) = e.number(isHero(e, 1) ? 4 : isHero(e, 2) ? 5 : 6);
    e.play(7);
    e.stage(Stage::Bank1, 0, e.bankOfMap(0));
    e.end();
}
void scene42(Event &e) {
    if (!e.moved() || !e.first(0)) return;
    e.begin(); e.face(1); e.play(2);
    e.speaker(3, 4);
    e.tellsNumber(e.storyHero() + e.small(5));
    e.click(); e.speakerLeaves();
    e.play(6);
    e.set(7, 8);
    e.sound(9);
    e.play(10); e.end();
    e.hero.action &= 0xC0;
    e.stairs(11, 12, 13);
}
void scene43a(Event &e) {
    if (!e.moved() || !e.first(0)) return;
    e.begin(); e.play(1); e.face(2); e.end();
}
void scene43b(Event &e) {
    if (!e.moved() || !e.first(0) || isHero(e, 1)) return;
    e.begin(); e.face(1); e.play(2);
    e.set(3, 4);
    e.sound(5);
    e.play(6); e.end();
}
void scene46a(Event &e) {
    if (!e.moved() || !e.first(0) || e.note(1) & e.small(2)) return;
    e.begin(); e.face(3); e.play(4);
    e.creature(5).unknown2C = e.number(6);        // its name
    e.speaker(7, 8);
    const u8 who = e.whose();
    if (who == 1) e.tells(9); else if (who == 2) e.tells(10);
    e.tells(11);
    if (who == 1) e.tells(12); else if (who == 2) e.tells(13); else if (who == 3) e.tells(14);
    e.tells(15);
    e.click(); e.speakerLeaves();
    e.music(16);
    e.note(17) = e.small(18);
    e.end();
}
void scene49(Event &e) {                      // something is taken out of the hero's hands or his bag: the first thing there is
    Game &g = e.g;
    if (e.note(0)) return;
    e.note(0) = 1;
    e.begin(); e.face(1); e.play(2);
    Slot *s = reinterpret_cast<Slot *>(&e.note(3));
    for (int n = e.number(4); n--; s++) {
        if (s->item & 0x80) continue;
        const u16 what = s->item | s->uses << 8, more = s->bonus | s->extra << 8;
        e.wideNote(5) = more;
        e.wideNote(6) = what;
        s->clear();
        refreshEquipment(g);
        g.out->drawInventory();
        g.brokenItem = g.address(&g.items[u8(what)]);
        g.out->message(e.number(7));
        break;
    }
    e.notes({8, 9, 10, 11});
    e.end();
}
void takesArmour(Event &e) {
    Game &g = e.g;
    if (!e.moved() || g.body.item == 0xFF) return;
    GroundItem &i = groundPlace(g);
    i = {g.body, place(e.number(0))};
    g.body.clear();
    refreshEquipment(g);
    g.out->drawInventory();
}
void twin51(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.note(0) = e.small(1);
    e.begin(); e.face(2);
    bankOfHero(e, 3);
    e.music(4);
    e.play(5);
    const u8 *const row = twinRow(e, 3);
    e.note(6) = row[1];
    e.note(7) = row[2];
    e.wideNote(8) = e.wideNote(9);
    e.end();
}
void twin52(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.note(0) = e.small(1);
    e.begin(); e.face(2);
    bankOfHero(e, 3);
    e.music(4);
    e.play(5);
    const u8 *const row = twinRow(e, 3);
    e.note(6) = row[1];
    e.note(7) = row[2];
    e.wideNote(8) = e.wideNote(9);
    Creature &c = e.creature(10);
    c.traits &= ~(Frozen | Shielded);
    c.flags &= ~Object;
    e.end();
}
void twins54(Event &e) {
    if (!e.moved() || e.note(0)) return;
    e.note(0) = e.small(1);
    e.begin(); e.face(2);
    bankOfHero(e, 3);
    e.music(4);
    e.play(5);
    const u8 *const row = twinRow(e, 3);
    e.note(6) = e.note(7) = row[1];
    e.note(8) = e.note(9) = row[2];
    e.wideNote(10) = e.wideNote(11);
    e.wideNote(12) = e.wideNote(13);
    e.creature(14).flags &= ~Object;
    e.creature(15).flags &= ~Object;
    e.end();
}
void scene57(Event &e) {
    if (e.note(0)) return e.drop(1, 2);
    e.note(0) = 1;
    e.note(3) |= e.small(4);
    e.begin();
    e.note(5) = e.small(6);
    e.play(7);
    e.speaker(8, 9);
    e.tells(10);
    e.tells(isHero(e, 1) ? 11 : isHero(e, 2) ? 12 : isHero(e, 3) ? 13 : 14);
    e.tells(15);
    e.click();
    e.music(16);
    e.speakerLeaves();
    e.creature(17).program = e.small(18);
    e.end();
}
void scene59a(Event &e) {                     // the hall is rebuilt around the hero, twice
    Game &g = e.g;
    if (!e.moved() || !e.first(0)) return;
    e.begin();
    auto shakes = [&] { do { e.frame(1); e.sound(2); } while (--g.quakeTime); };
    auto stands = [&](int where) { g.hero.place = g.hero.target = place(e.number(where)); explore(g); };
    g.quakeTime = e.small(3);
    shakes();
    e.rebuild(4, 5, 6);
    stands(7);
    g.quakeTime = e.small(8);
    shakes();
    e.rebuild(9, 10, 11);
    stands(12);
    g.quakeTime = e.small(13);
    shakes();
    e.end();
}

// ---- with music that goes out first

void throughTheGate(Event &e) {               // another part of the town, with other pictures
    Game &g = e.g;
    g.out->blankWindow(0);
    e.pointer(false);
    g.worldPause = e.small(0);
    e.fade(1);
    e.stage(Stage::Background, e.number(2));
    e.note(3) = e.small(4);
    e.stage(Stage::Area, 0, e.small(4));
    placeHero(g, e.small(5), place(e.number(6)));
    g.out->drawFrame();
    e.silence();
    e.music(7);
    e.end();
    e.stage(Stage::Unblank);
}
void scene40(Event &e) {
    if (e.note(0) != e.small(1)) return;
    e.note(0) = e.small(2);
    e.note(3) |= e.small(4);
    e.pointer(false);
    e.g.out->music(e.small(5));
    calmHero(e.g);
    e.face(6); e.play(7);
    e.speaker(8, 9);
    auto leaves = [&](int moves) { e.click(); e.speakerLeaves(); e.play(moves); };
    switch (e.whose()) {
    case 1: e.tells(10); leaves(11); e.play(12); break;
    case 2: e.tells(13); e.tells(14); e.tells(15); leaves(16); e.play(17); break;
    case 3: e.tells(18); e.tells(19); leaves(20); e.play(21); break;
    default: e.tells(22); leaves(23);
    }
    e.fade(24);
    e.play(25);
    e.g.out->waitFaded();
    e.sameMusic();
    e.end();
}
void scene56(Event &e) {
    Game &g = e.g;
    if (e.note(0)) {
        if (e.note(1) && (e.carried(e.small(2)) || e.carried(e.small(3)) || e.carried(e.small(4)) || e.carried(e.small(5))) && e.moved()) e.stairs(6, 7, 8);
        return;
    }
    if (!e.moved()) return;
    const u8 who = e.whose();
    e.note(0) = 1;
    e.pointer(false);
    g.out->music(e.small(9));
    calmHero(g);
    e.companionsLeave();
    e.creature(10).unknown2C = e.number(11);
    e.talk(10, 12);
    e.face(13); e.play(14);
    if (who == 1) { e.talk(15, 16); e.play(17); }
    e.speaker(18, 19);
    e.tells(20);
    if (who == 1) e.tells(21); else if (who == 2) e.tells(22);
    if (e.carried(e.small(23))) e.tells(24);
    else { e.note(0) = 0; e.tells(25); }
    e.tells(who == 1 ? 26 : who == 2 || who == 3 ? 27 : 28);
    e.click(); e.speakerLeaves();
    e.fade(29);
    e.play(30);
    g.out->waitFaded();
    e.sameMusic();
    e.end();
}
}
