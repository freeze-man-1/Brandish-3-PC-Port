// Squares with something of their own: an inn, a guessing game, a ferry, the counter of the arena, things thrown on somebody.
#include "puzzles.h"

namespace rules {
namespace {
constexpr u8 RightButton = 0;
u16 withoutPart(u16 place) { return place & 0xFFFC; }
// The question stands at a place of its own; the pointer goes back afterwards.
bool saysYes(Event &e, int x, int y, int text) {
    u16 left = e.number(x), top = e.number(y);
    e.pointer(true);
    std::swap(e.g.pointerX, left);
    std::swap(e.g.pointerY, top);
    const bool yes = e.g.out->ask(e.number(text)) == 1;
    std::swap(e.g.pointerX, left);
    std::swap(e.g.pointerY, top);
    e.pointer(false);
    return yes;
}
bool leaves(Event &e) { e.speakerLeaves(); e.end(); return true; }
bool says(Event &e, int text) { e.tells(text); e.click(); return leaves(e); }
bool closes(Event &e) { e.click(); e.g.out->drawFrame(); e.end(); return true; }
void loadsTalk(Event &e, u8 n) { e.stage(Stage::LoadTalk, 0, n); }
// The map puts one of its texts into the description that the program of a scene reads.
void intoRecord(Event &e, int where, u16 what) { reinterpret_cast<u16 &>(const_cast<u8 &>(e.g.code[e.number(where)])) = what; }
// Back to the map: its monsters' program again, and the hero stands.
void backOnMap(Event &e, int file, int picture, int stays) {
    e.stage(Stage::ShopPictures, 0, e.note(file));
    e.notes({picture, picture + 1, stays, stays + 1});
}
void backInLight(Event &e, int step, int file, int picture, int stays) {
    e.g.out->drawFrame();
    e.notes({step, step + 1});
    e.stage(Stage::FadeIn);
    backOnMap(e, file, picture, stays);
}
void remembers(Event &e, int talked, int note, int what) { if (e.note(talked)) e.note(note) = e.small(what); }
void looksAtHero(Event &e, Creature &c) { c.facing = directionToHero(e.g, c); }
void shuffle(Event &e, const int (&n)[7]) {   // the seven masters in the order of their fights, and one for the end
    e.wideNote(n[0]) = e.number(n[1]);
    u8 *const list = &e.note(n[2]);
    for (int i = 0; i < e.number(n[4]); i++) list[i] = e.small(n[3]) + i;
    for (int i = e.number(n[6]); i--;) {
        const u8 a = randomBelow(e.g, e.small(n[5])), b = randomBelow(e.g, e.small(n[5]));
        std::swap(list[a], list[b]);
    }
}
u32 &purse(Event &e, int note) { return *reinterpret_cast<u32 *>(&e.note(note)); }
}

bool passage(Event &e) {                      // over the water for a hundred
    if (!(e.note(0) & e.small(1)) || e.note(2)) return false;
    e.pointer(false);
    e.speaker(3, 4);
    e.textColour() = e.small(5);
    e.tells(6);
    if (!saysYes(e, 7, 8, 9)) return says(e, 10);
    if (e.g.gold < e.number(11)) return says(e, 12);
    e.g.gold -= e.number(11);
    e.lay(13, 14);
    e.tells(15);
    e.click();
    e.speakerLeaves();
    const u16 moves = e.number(word(e.hero.place) == e.number(16) ? 17 : 18);
    e.note(19) = e.small(20);
    e.stage(Stage::PlayMoves, moves);
    e.end();
    return true;
}
bool inn(Event &e) {
    e.pointer(false);
    e.g.out->drawFrame();
    std::fill_n(&e.wideNote(0), e.number(1), e.number(2));
    e.window(3);
    e.talksLoaded(4);
    if (!saysYes(e, 5, 6, 7)) { e.talksLoaded(8); return closes(e); }
    if (e.g.gold < e.number(9)) { e.talksLoaded(10); return closes(e); }
    e.g.gold -= e.number(9);
    e.talksLoaded(11);
    e.click();
    e.g.out->drawFrame();
    e.stage(Stage::MapMessage, e.number(12));
    e.end();
    e.notes({13, 14, 15, 16});
    e.note(17) |= e.small(18);
    return true;
}
bool guessing(Event &e) {                     // heads or tails, as long as he likes
    Game &g = e.g;
    if (e.creature(0).flags & Free) return false;
    if (!e.carried(e.small(1)) && !e.carried(e.small(2))) { e.talk(3, 4); return true; }
    auto ends = [&] {
        e.click();
        g.out->drawFrame();
        g.out->palette(e.number(5));
        e.end();
        return true;
    };
    e.pointer(false);
    g.out->drawFrame();
    e.window(6);
    e.talksLoaded(7);
    if (!saysYes(e, 8, 9, 10)) { e.talksLoaded(11); return ends(); }
    if (g.gold < e.number(12)) { e.talksLoaded(13); return ends(); }
    bool again;
    do {                                      // from here on nobody asks whether he still has any
        e.talksLoaded(14);
        g.out->palette(e.number(15));
        e.pointer(true);
        u8 choice;
        do {
            e.stage(Stage::Menu, e.number(16));
            choice = g.out->choose(e.number(17));
        } while (choice == RightButton);
        e.pointer(false);
        e.note(18) = choice;
        u16 his = e.number(19), other = e.number(20);
        if (choice != e.small(21)) std::swap(his, other);
        u8 *const program = const_cast<u8 *>(g.code);         // the two words are put into what is said
        *reinterpret_cast<u16 *>(program + e.number(22)) = his;
        *reinterpret_cast<u16 *>(program + e.number(23)) = other;
        e.talks(24);
        e.click();
        e.sound(25);
        const u8 coin = g.frame & e.small(26);
        g.out->message(e.number(coin ? 27 : 28));
        if (coin + 1 == choice) {
            e.talksLoaded(29);
            g.gold += e.small(30);
            if (g.gold > (u32(e.number(31)) << 16 | e.number(32))) g.gold = u32(e.number(33)) << 16 | e.number(34);
        } else {
            e.talksLoaded(35);
            g.gold -= e.small(36);
        }
        e.talksLoaded(37);
        again = saysYes(e, 38, 39, 40);
        e.stage(Stage::CloseMessage);
    } while (again);
    e.talksLoaded(11);
    return ends();
}
bool begsForLife(Event &e) {                  // three times something for a hero who is nearly dead
    if (e.note(0) > e.small(1) || e.creature(2).flags & Free) return false;
    e.pointer(false);
    e.speaker(3, 4);
    u8 text = e.small(5);
    if (!e.note(6)) { text--; e.note(7) = e.small(8); }
    e.tellsNumber(text, true);
    if (e.hero.life <= e.hero.lifeMax / 4) {
        if (e.note(9) <= e.small(10)) {
            e.note(11)++;
            e.tells(12);
            const u16 what = e.number(13);
            groundPlace(e.g) = {{u8(what), u8(what >> 8), 0, u8(what >> 8)}, place(e.number(14))};
        } else e.tells(15);
        e.click();
    }
    return leaves(e);
}
bool thrownOn(Event &e) {                     // on one of the creatures with program 25: the bottle breaks and hurts it
    const u16 square = withoutPart(e.spot);
    for (int i = 0; i < 32; i++) {
        Creature &c = e.g.creatures[i];
        if (c.flags & Free || (word(c.target) != square && word(c.place) != square) || c.program != e.small(0)) continue;
        strike(e.g, e.hero, c, e.number(1));
        e.sound(2);
        wearItem(e.g, *e.item);
        return true;
    }
    return false;
}
bool entersArena(Event &e) {
    e.pointer(false);
    e.note(0) = e.small(1);
    shuffle(e, {2, 3, 4, 5, 6, 7, 8});
    wideDigits(&e.note(9), e.wideNote(10));
    intoText(e, &e.note(11), 12, 13);
    intoText(e, e.g.at(u16(e.number(14) + e.note(15) * 16)), 16, 17);
    e.speaker(18, 19);
    e.tells(20);
    e.says(21);
    e.wideNote(22) = e.wideNote(23);
    e.wideNote(24) = e.number(25);
    if (!saysYes(e, 26, 27, 28)) return says(e, 29);
    if (e.wideNote(30) < e.small(31)) return says(e, 32);
    e.wideNote(33) -= e.small(34);
    e.note(35) = e.small(36);
    e.note(37) |= e.small(38);
    e.note(39) &= e.small(40);
    e.note(41) = e.small(42);
    return leaves(e);
}
bool entersAsGuest(Event &e) {                // in the body of one of the others
    Game &g = e.g;
    e.pointer(false);
    e.note(0) = e.small(1);
    e.speaker(2, 3);
    e.tells(4);
    if (purse(e, 5) < e.small(6)) return says(e, 7);
    g.out->palette(e.number(8));
    e.pointer(true);
    e.stage(Stage::Menu, e.number(9));
    u8 who = g.out->choose(e.number(10));
    if (who == RightButton) who = e.small(11);
    e.pointer(false);
    if (who == e.small(12)) return leaves(e);
    e.note(13) = e.small(14);
    e.note(15) |= e.small(16);
    e.note(17) |= e.small(18);
    e.note(19) = e.small(20);
    e.note(21) = g.heroProgram;
    g.heroProgram = who + e.small(22);
    shuffle(e, {23, 24, 25, 26, 27, 28, 29});
    e.note(30) = e.small(31);
    g.out->drawModes();
    purse(e, 5) -= e.small(32);
    return leaves(e);
}
bool waitsForNews(Event &e) {                 // what he says goes on with the story
    u8 &state = e.note(0);
    auto meets = [&](int who, int window) { looksAtHero(e, e.creature(who)); e.window(window); };
    if (state >= e.small(1)) return false;
    if (state == e.small(2)) {
        if (e.note(3) & e.small(4)) return false;
        if (!(e.note(5) & e.small(6))) {
            e.pointer(false);
            meets(7, 8);
            e.talksLoaded(9);
            e.talksLoaded(10);
            e.click();
            e.end();
            return true;
        }
        state = e.small(11);
    }
    if (state == e.small(12)) {
        if (!(e.note(13) & e.small(14))) {
            e.pointer(false);
            meets(15, 16);
            e.talksLoaded(17);
            e.talksLoaded(isHero(e, 1) ? 18 : 19);
            e.click();
            e.end();
            return true;
        }
        state = e.small(20);
    }
    if (state != e.small(21) && state != e.small(22)) return false;
    e.pointer(false);
    state = e.small(23);
    meets(24, 25);
    e.talksLoaded(26);
    e.talksLoaded(isHero(e, 1) ? 27 : 28);
    e.click();
    e.note(29) |= e.small(30);
    e.end();
    return true;
}
bool signsOfList(Event &e) {
    const u16 square = e.spot >> 2 | e.spot << 14;
    const u16 *const list = &e.wideNote(0);
    for (int i = 0; i < e.number(1); i++) if (list[i] == square) {
        if (e.height() != e.small(2) || e.hero.facing != (&e.note(3))[i]) return false;
        e.g.out->sign(e.small(4), e.codeWord(u16(e.number(5) + 2 * i)));
        return true;
    }
    return false;
}
bool coinForDoors(Event &e) {                 // heads or tails says which of the two opens
    if (word(e.hero.place) != e.number(0) || e.note(1)) return false;
    if (e.item->item != e.small(2) && e.item->item != e.small(3)) return false;
    e.note(4) = e.small(5);
    const bool other = e.g.tick & e.small(6);
    e.g.out->message(e.number(other ? 7 : 8));
    e.sound(9);
    moveDoor(e.g, e.number(other ? 10 : 11), e.small(12));
    return true;
}
bool looksAtOneOfSeven(Event &e) {
    Creature *const c = &e.creature(0);
    for (int i = 0; i < e.number(1); i++) if (!(c[i].flags & Free) && word(c[i].place) == withoutPart(e.spot)) {
        e.stage(Stage::MapMessage, e.number(2));
        return true;
    }
    return false;
}
bool coinInTheMiddle(Event &e) {
    const u16 here = word(e.hero.place) >> 2;
    const u8 x = here >> 8, y = u8(here);
    if (x < e.small(0) || x > e.small(1) || y < e.small(2) || y > e.small(3)) return false;
    const bool other = e.g.tick & e.small(4);
    e.g.out->message(e.number(other ? 5 : 6));
    e.sound(7);
    if (e.height(8) == e.small(9) && e.height(10) == e.small(11)) moveDoor(e.g, e.number(other ? 12 : 13), e.small(14));
    return true;
}
bool startsShaking(Event &e) {                // the item itself is not used up by it
    if (e.note(0) != e.small(1)) return false;
    e.note(2) = e.small(3);
    e.words({4, 5, 6, 7, 8, 9});
    e.note(10) = e.small(11);
    return false;
}
bool wakesSleeper(Event &e) {
    if (e.creature(0).flags & Free || e.note(1)) return false;
    e.note(2) = e.small(3);
    e.begin();
    e.play(4);
    Creature &c = e.creature(5);
    c.program = e.small(6);
    c.flags &= e.small(7);
    c.traits &= e.small(8);
    c.wait = e.small(9);
    c.picture = e.small(10);
    c.unknown2C = e.number(11);
    e.note(12) = e.small(13);
    e.end();
    return true;
}
bool ferry(Event &e) {                        // for a thing that he carries
    if (e.creature(0).flags & Free) return false;
    e.pointer(false);
    e.speaker(1, 2);
    if (e.note(3)) e.tells(4);
    else {
        e.note(5) = e.small(6);
        e.tellsNumber((e.whose() < e.small(7) ? e.whose() : 0) + e.small(8));
        e.tells(9);
    }
    if (!saysYes(e, 10, 11, 12)) return says(e, 13);
    Slot *const paid = e.carried(e.small(14));
    if (!paid) return says(e, 15);
    wearItem(e.g, *paid);
    e.stage(Stage::MapMessage, e.number(16));
    e.sound(17);
    e.tells(18);
    looksAtHero(e, e.creature(19));
    e.lay(20, 21);
    e.click();
    e.speakerLeaves();
    e.play(word(e.hero.place) == e.number(22) ? 23 : 24);
    e.end();
    return true;
}
bool strikesAround(Event &e) {                // whoever stands on one of the four sides
    u8 direction = e.hero.facing;
    for (int n = e.number(0); n--; direction = (direction + 1) & e.small(1)) {
        Creature *const c = creatureAhead(e.g, e.hero, direction);
        if (!c || c->drop) continue;
        c->drop = e.number(2);
        c->state |= e.small(3);
    }
    return false;
}
bool weaponShop(Event &e) {
    u8 talk = e.small(0);
    if (e.whose() && e.whose() < e.small(1)) talk = e.small(e.note(2) ? 3 : 4);
    loadsTalk(e, talk);
    e.note(5) = e.small(6);
    e.stage(Stage::ShopScene, e.number(7));
    remembers(e, 8, 9, 10);
    return true;
}
bool toolShop(Event &e) {
    loadsTalk(e, e.small(e.note(0) == e.small(1) ? 2 : 3));
    e.note(4) = e.small(5);
    e.wideNote(6) = e.number(7);
    e.stage(Stage::ShopScene, e.number(8));
    return true;
}
bool magicShop(Event &e) {
    e.note(0) = e.small(1);
    loadsTalk(e, e.small(e.note(2) ? 3 : 4));
    e.note(5) = e.small(6);
    e.stage(Stage::ShopScene, e.number(7));
    remembers(e, 8, 9, 10);
    return true;
}
bool lastShop(Event &e) {
    e.note(0) = e.small(1);
    loadsTalk(e, e.small(e.note(2) ? 3 : 4));
    e.stage(Stage::ShopScene, e.number(5));
    remembers(e, 6, 7, 8);
    return true;
}
bool healer(Event &e) {
    e.fade(0);
    loadsTalk(e, e.small(e.note(1) ? 2 : 3));
    e.stage(Stage::ShopPictures, 0, e.small(4));
    e.stage(Stage::SceneProgram, e.number(5));
    remembers(e, 6, 7, 8);
    // the step of the light, the file of the monsters, the hero's picture, the words that stay
    constexpr int Step = 9, StepValue = 10, File = 11, Picture = 12, PictureValue = 13, Stays = 14, StaysValue = 15;
    static_assert(StepValue == Step + 1 && PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backInLight(e, Step, File, Picture, Stays);
    return true;
}
bool wanderingTrader(Event &e) {
    e.note(0) = e.small(1);
    intoRecord(e, 2, e.number(e.note(3) ? 4 : 5));
    e.note(6) = e.small(7);
    e.stage(Stage::ShopScene, e.number(8));
    remembers(e, 9, 10, 11);
    return true;
}
bool traderOnTheWay(Event &e) {
    e.note(0) = e.small(1);
    intoRecord(e, 2, e.number(e.note(3) ? 4 : 5));
    loadsTalk(e, e.asked);                    // whatever number is left there; the record has a text of its own
    e.note(6) = e.small(7);
    e.stage(Stage::ShopScene, e.number(8));
    remembers(e, 9, 10, 11);
    return true;
}
bool creatureTrades(Event &e) {               // it is meant to turn to the hero, and back when he has gone
    // But the original has lost where the creature is and looks at the start of the memory, where nothing is:
    // the creature stays as it was. The same here.
    const u16 lost = e.item ? e.g.address(e.item) : 0;
    u8 &traits = *e.g.at(u16(lost + e.small(0))), &facing = *e.g.at(u16(lost + e.small(1)));
    const u8 turned = e.small(2);
    e.note(3) = e.small(4);
    if (traits & turned) {
        traits |= facing;
        facing = u8(e.hero.facing + 2) & 3;
    }
    e.g.out->drawFrame();
    e.fade(5);
    e.stage(Stage::ShopPictures, 0, 0);
    e.stage(Stage::SceneProgram, e.number(6));
    if (traits & e.small(7)) {
        const u8 before = traits;
        traits = e.small(8);
        facing = before & e.small(9);
    }
    e.stage(Stage::Pause);
    constexpr int Step = 10, StepValue = 11, File = 12, Picture = 13, PictureValue = 14, Stays = 15, StaysValue = 16;
    static_assert(StepValue == Step + 1 && PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backInLight(e, Step, File, Picture, Stays);
    return true;
}
bool guardOfTheDoor(Event &e) {               // he opens it for a thing that one shows him
    if (e.hero.facing != e.small(0)) return false;
    e.pointer(false);
    e.speaker(1, 2);
    u8 &met = e.note(3);
    if (met == e.small(4)) {
        e.says(5);
        if (isHero(e, e.small(6))) e.says(7);
    } else if (met) e.says(e.carried(e.small(8)) ? 9 : 10);
    else {
        e.says(11);
        if (!e.carried(e.small(12))) e.says(13);
        else {
            moveDoor(e.g, e.number(21), e.small(22));      // (the game looked first whether its own program was still whole)
            e.says(23);
            e.note(24) = e.small(25);
            if (isHero(e, e.small(26))) e.says(27);
        }
    }
    e.click();
    return leaves(e);
}
bool threeReels(Event &e) {
    e.stage(Stage::ShopPictures, 0, e.small(0));
    e.stage(Stage::SceneProgram);
    constexpr int File = 1, Picture = 2, PictureValue = 3, Stays = 4, StaysValue = 5;
    static_assert(PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backOnMap(e, File, Picture, Stays);
    return true;
}
bool cardTable(Event &e) {
    const_cast<u8 &>(e.g.code[e.number(0)]) = e.small(1);         // who deals, and what one may bet
    const_cast<u8 &>(e.g.code[e.number(2)]) = e.small(3);
    e.stage(Stage::ShopPictures, 0, e.small(4));
    e.stage(Stage::SceneProgram, e.number(5));
    e.g.out->drawFrame();
    constexpr int File = 6, Picture = 7, PictureValue = 8, Stays = 9, StaysValue = 10;
    static_assert(PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backOnMap(e, File, Picture, Stays);
    return true;
}
bool otherCardTable(Event &e) {
    const_cast<u8 &>(e.g.code[e.number(0)]) = e.small(1);
    const_cast<u8 &>(e.g.code[e.number(2)]) = e.small(3);
    e.stage(Stage::ShopPictures, 0, e.small(4));
    e.stage(Stage::SceneProgram, e.number(5));
    e.g.out->drawFrame();
    constexpr int File = 6, Picture = 7, PictureValue = 8, Stays = 9, StaysValue = 10;
    static_assert(PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backOnMap(e, File, Picture, Stays);
    return true;
}
bool prizesForMedals(Event &e) {
    e.note(0) = e.small(1);
    e.stage(Stage::ShopPictures, 0, e.small(2));
    e.stage(Stage::SceneProgram, e.number(3));
    e.g.out->drawFrame();
    constexpr int File = 4, Picture = 5, PictureValue = 6, Stays = 7, StaysValue = 8;
    static_assert(PictureValue == Picture + 1 && StaysValue == Stays + 1);
    backOnMap(e, File, Picture, Stays);
    return true;
}
bool shopInTown(Event &e) {                   // says something else later in the story
    loadsTalk(e, e.small(e.note(0) & e.small(1) ? 2 : 3));
    e.note(4) = e.small(5);
    e.stage(Stage::ShopScene, e.number(6));
    return true;
}
bool shopWithMusic(Event &e) {
    e.note(0) = e.small(1);
    loadsTalk(e, e.small(e.note(2) & e.small(3) ? 4 : 5));
    e.note(6) = e.small(7);
    e.stage(Stage::ShopScene, e.number(8));
    return true;
}
bool shopWithStore(Event &e) {                // what comes from the store of another one is laid outside
    loadsTalk(e, e.small(e.note(0) & e.small(1) ? 2 : 3));
    e.note(4) = e.small(5);
    e.wideNote(6) = e.number(7);
    e.stage(Stage::ShopScene, e.number(8));
    return true;
}
bool shopBehindTheWall(Event &e) {            // he goes in, and out again
    if (e.hero.facing != e.small(0)) return false;
    e.pointer(false);
    e.toggle();
    e.sound(1);
    calmHero(e.g);
    e.face(2);
    e.play(3);
    e.pointer(true);
    const bool other = isHero(e, e.small(4)) || isHero(e, e.small(5));
    intoRecord(e, 6, e.number(other ? e.note(7) ? 8 : 9 : e.note(7) ? 10 : 11));
    e.note(12) = e.small(13);
    e.note(14) = e.small(15);
    e.stage(Stage::ShopScene, e.number(16));
    remembers(e, 17, 18, 19);
    e.pointer(false);
    e.play(20);
    calmHero(e.g);
    e.pointer(true);
    return true;
}
bool shopOfTwoTexts(Event &e) {
    const bool other = e.whose() && e.whose() < e.small(0), known = e.note(1);
    e.note(2) = e.small(3);
    intoRecord(e, 4, e.number(other ? known ? 5 : 6 : known ? 7 : 8));
    e.note(9) = e.small(10);
    e.stage(Stage::ShopScene, e.number(11));
    remembers(e, 12, 13, 14);
    return true;
}
bool shopThatLooksAtItself(Event &e) {
    e.note(0) = e.small(1);
    const bool later = e.note(2) & e.small(3);
    loadsTalk(e, e.small(later ? 4 : 5));
    e.note(6) = e.small(7);
    e.stage(Stage::ShopScene, e.number(later && e.note(8) & e.small(9) ? 10 : 11));
    // (here the game looked whether its own program was still whole)
    return true;
}
bool shopBehindTheDoor(Event &e) {
    e.note(0) = e.small(1);
    loadsTalk(e, e.small(2));
    e.note(3) = e.small(4);
    e.stage(Stage::DoorScene, e.number(5));
    // as on entering the map
    e.wideNote(6) = e.number(7);
    e.note(8) = e.small(9);
    e.wideNote(10) = e.number(11);
    e.note(12) = e.small(13);
    return true;
}
}
