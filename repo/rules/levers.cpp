// What single squares of a map answer to a hand, an item or a look. True: they have answered.
#include "puzzles.h"

namespace rules {
namespace {
constexpr u16 NoRoom = 0x7405, WrongKey = 0x747C, Unlocked = 0x72A8;
constexpr u8 KeyKind = 0x12, Nothing = 0x80, UnlockedDoor = 0x94;

// The lever goes with its door. If the door is on the move, nothing happens, but the original takes its square for the lever's afterwards.
bool pull(Event &e, int door, int sound) {
    if (!e.closed(door) && !e.isOpen(door)) { e.cell = cellOfSquare(e.number(door)); return false; }
    e.swing(door);
    e.toggle();
    e.sound(sound);
    return true;
}
bool pullOpen(Event &e, int door, int sound) {
    if (!e.closed(door)) return false;
    e.open(door);
    e.toggle();
    e.sound(sound);
    return true;
}
bool isUp(const Event &e) { return e.height() == LeverUp; }
bool facing(const Event &e, int direction) { return e.hero.facing == e.small(direction); }
void message(Event &e, int text) { e.stage(Stage::MapMessage, e.number(text)); }
bool sign(Event &e, int style, int text) { e.g.out->sign(e.small(style), e.number(text)); return true; }
void clearAll(Event &e, int list, int tile) {
    for (const u16 *square = &e.wideNote(list); *square != 0xFFFF; square++) setGround(e.g, cellOfSquare(*square), e.small(tile));
}
Slot *room(Event &e) {                        // a free place in the inventory; without one it says so
    Slot *const s = e.g.own.items.own + state::Items::Bag;
    for (int i = 0; i < 15; i++) if (s[i].empty()) return s + i;
    e.g.out->message(NoRoom);
    return nullptr;
}
u8 kindOf(const Event &e) { return e.g.items[e.item->item].category; }
// Takes the first thing that lies on this square, in a chest or a niche; `which` says what it may be.
template <class F> GroundItem *lying(Event &e, int list, int count, F which) {
    const u16 here = u16(e.cell / 32 << 8 | e.cell % 32) << 2;
    GroundItem *const i = e.chests(list);
    for (int n = 0; n < e.number(count); n++) if (word(i[n].place) == here && which(i[n].slot.item)) return i + n;
    return nullptr;
}
void takes(Event &e, GroundItem &i, Slot &s) {
    s = i.slot;
    i.slot.item = Nothing;
    e.g.brokenItem = e.g.address(&e.g.items[s.item]);
}
void emptied(Event &e, int where, int tile, int sound) {
    setGround(e.g, e.wideNote(where), e.small(tile));
    e.sound(sound);
}
// A curse lies on what is in there. False: it is not closed any more.
enum class Heap { Open, NoRoom, Cursed };
Heap cursedChest(Event &e, int closed, int list, int count, int where, int tile, int sound) {
    if (e.height() != e.small(closed)) return Heap::Open;
    if (GroundItem *const i = lying(e, list, count, [](u8 item) { return !(item & Nothing); })) {
        Slot *const s = room(e);
        if (!s) return Heap::NoRoom;
        takes(e, *i, *s);
        emptied(e, where, tile, sound);
        e.g.out->drawInventory();
    } else emptied(e, where, tile, sound);
    return Heap::Cursed;
}
bool curse(Event &e, Heap h, void (*spell)(Game &, Creature &, u8), int who, int time, int shows, int text) {
    if (h != Heap::Cursed) return h == Heap::NoRoom;
    spell(e.g, e.creature(who), e.small(time));
    if (e.hero.condition & e.small(shows)) message(e, text);
    return true;
}
void unlocked(Event &e) { e.g.out->message(Unlocked); playSound(e.g, 0x14, 3); }
bool wrongKey(Event &e) { e.g.out->message(WrongKey); return true; }
}

// ---- levers

bool leverToggles(Event &e) { if (!isUp(e)) return false; e.open(0); e.toggle(); e.sound(1); return true; }
bool leverStays(Event &e) { if (!isUp(e)) return false; e.become(0); e.sound(1); e.open(2); return true; }
bool leverStaysFacing(Event &e) { if (!facing(e, 0) || !isUp(e)) return false; e.become(1); e.sound(2); e.open(3); return true; }
bool leverSwings(Event &e) { return pull(e, 0, 1); }
bool leverSwingsFacing(Event &e) { if (!facing(e, 0)) return false; pull(e, 1, 2); return true; }
bool leverSwingsOnly(Event &e) { return facing(e, 0) && pull(e, 1, 2); }
bool leverOpensFacing(Event &e) { return facing(e, 0) && pullOpen(e, 1, 2); }
bool leverTwoWays(Event &e) {
    if (e.height() != e.small(0) && !isUp(e)) return false;
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    e.sound(1);
    e.open(2);
    return true;
}
bool leverTurnsRoom(Event &e) {               // five squares by five are turned by a quarter, with what the hero has seen of them
    Game &g = e.g;
    e.toggle();
    u8 *const copy = &e.note(0);
    for (u8 *field : {g.ground, g.seen}) {
        std::copy_n(field, 1024, copy);
        const u16 from = cellOfSquare(e.number(1)), to = cellOfSquare(e.number(2));
        for (int i = 0; i < 5; i++) for (int k = 0; k < 5; k++) field[to + k - 32 * i] = copy[from + i + 32 * k];
    }
    e.sound(3);
    g.out->flash(e.small(4));
    g.out->drawFrame();
    g.mapMarked = 0xFF;
    explore(g);
    return true;
}
bool leverOfTwo(Event &e) {
    if (!e.mark(0, 1)) return false;
    e.become(2);
    e.sound(3);
    if (e.note(0) == e.small(4)) e.open(5);
    return true;
}
bool leverOfTwoFacing(Event &e) {
    if (!facing(e, 0) || !e.mark(1, 2)) return false;
    e.become(3);
    e.sound(4);
    if (e.note(1) == e.small(5)) e.open(6);
    return true;
}
bool switchOfTwo(Event &e) {
    if (!e.mark(0, 1)) return false;
    e.toggle();
    e.sound(2);
    if (e.note(0) == e.small(3)) e.open(4);
    return true;
}
bool switchOfFour(Event &e) {
    if (!facing(e, 0) || !e.mark(1, 2)) return false;
    e.sound(3);
    if (e.note(1) != e.small(4)) return true;
    e.open(5);
    message(e, 6);
    return true;
}
bool leverPowerless(Event &e) {
    if (!facing(e, 0)) return false;
    if (e.note(1) != e.small(2)) { e.g.out->message(e.number(3)); return true; }
    if (!e.mark(4, 5)) return false;
    e.become(6);
    e.sound(7);
    if (e.note(4) == e.small(8)) e.open(9);
    return true;
}
bool leversInOrder(Event &e) {
    u8 &done = e.note(0);
    if (!facing(e, 1) || done == 0xFF || done & e.small(2)) return false;
    done |= e.small(2);
    e.become(3);
    e.sound(4);
    if (done != e.small(5)) { done = 0x80; e.sound(6); }
    else if ((done & 7) == 7) { e.open(7); done = 0xFF; }
    return true;
}
bool leversOfThree(Event &e) {
    if (!facing(e, 0)) return false;
    e.note(1) |= e.small(2);
    if (!isUp(e)) return false;
    e.become(3);
    e.sound(4);
    if (e.note(1) == e.small(5) && e.closed(6)) e.open(6);
    return true;
}
bool leverRemovesEight(Event &e) {
    if (!isUp(e)) return false;
    e.become(0);
    e.sound(1);
    e.hide(2, 3);
    e.open(4);
    e.g.quakeTime = 0;
    e.note(5) = 1;
    return true;
}
bool leverRemovesTwo(Event &e) {              // and what was in a chest
    if (e.note(0) || !isUp(e)) return false;
    e.become(1);
    e.sound(2);
    e.hide(3, 4);
    for (GroundItem *c = e.chests(5), *end = c + 16; c < end; c++) if (c->slot.item == e.small(6) && word(c->place) == e.number(7)) c->slot.item = 0x80;
    return true;
}
bool leverRemovesBoulders(Event &e) {
    if (!facing(e, 0) || !isUp(e)) return false;
    e.become(1);
    e.sound(2);
    e.goes(3);
    e.goes(4);
    return true;
}
bool leverIfOtherClosed(Event &e) {
    if (!facing(e, 0)) return false;
    const int door = e.closed(1) ? 1 : e.closed(2) ? 2 : -1;
    if (door < 0 || !isUp(e)) return false;
    e.become(3);
    e.sound(4);
    e.open(door);
    return true;
}
bool leverTwoDoors(Event &e) { e.swing(0); e.swing(1); e.toggle(); e.sound(2); return true; }
bool leverAnyway(Event &e) { e.swing(0); e.toggle(); e.sound(1); return true; }
bool leverMovesThing(Event &e) {
    if (!e.note(0)) { e.note(0) = 1; e.set(1, 2); e.sound(3); }
    e.toggle();
    e.sound(4);
    e.wideNote(5) ^= 1;
    return true;
}
bool leverMovesOther(Event &e) { e.toggle(); e.sound(0); e.wideNote(1) ^= 1; return true; }
bool leverWhileThin(Event &e) {
    if (!facing(e, 0)) return false;
    if (e.height() == e.small(1)) { e.open(2); e.toggle(); e.sound(3); }
    return true;
}
bool leverPullsThrice(Event &e) {
    if (!facing(e, 0)) return false;
    pull(e, 1, 2);
    e.toggle();
    e.sound(2);
    pull(e, 3, 2);
    return true;
}
bool leverStartsClock(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    e.become(3);
    e.sound(4);
    e.open(5);
    return true;
}
bool leverRow(Event &e) {
    if (!facing(e, 0)) return false;
    e.note(1) ^= e.small(2);
    e.toggle();
    e.sound(3);
    for (int square : {4, 5, 6, 7, 8, 9, 10}) e.set(square, 11);
    e.sound(12);
    if (const u8 n = e.note(1)) setGround(e.g, cellOfSquare((&e.wideNote(13))[n]), e.small(14));
    return true;
}
bool leverNotes(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = 1;
    e.become(2);
    e.sound(3);
    return true;
}
bool leverStops(Event &e) {
    if (!facing(e, 0) || !isUp(e)) return false;
    e.become(1);
    e.sound(2);
    e.note(3) = 1;
    return true;
}
bool leverSwingsWhileUp(Event &e) { return facing(e, 0) && isUp(e) && pull(e, 1, 2); }
bool leverBuildsAndOpens(Event &e) {
    if (!facing(e, 0)) return false;
    e.set(1, 2);
    return pullOpen(e, 3, 4);
}
bool leverOpensWall(Event &e) {
    if (!facing(e, 0) || !e.closed(1)) return false;
    e.set(1, 2);
    e.become(3);
    e.sound(4);
    return true;
}
bool leverRemovesWall(Event &e) {
    if (!facing(e, 0) || !isUp(e)) return false;
    e.become(1);
    e.set(2, 3);
    e.sound(4);
    return true;
}
bool leverChangesWall(Event &e) {
    if (!facing(e, 0) || !isUp(e)) return false;
    e.become(1);
    e.set(2, 3);
    e.sound(4);
    return true;
}
bool leverStartsFlood(Event &e) {             // the note is cleared even if the lever is down already
    if (!facing(e, 0)) return false;
    e.note(1) = 0;
    if (!isUp(e)) return false;
    e.become(2);
    e.sound(3);
    e.note(1) = 1;
    return true;
}
bool leverSwingsTwo(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    e.toggle();
    e.sound(3);
    e.swing(4);
    e.swing(5);
    return true;
}
bool leverOpensOnceMore(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = 1;
    e.toggle();
    e.sound(2);
    e.open(3);
    return true;
}
bool leverOpensAlways(Event &e) { if (!facing(e, 0)) return false; e.toggle(); e.sound(1); e.open(2); return true; }
bool opensOther(Event &e) { if (e.height() == e.small(0) && e.closed(1)) e.open(1); return false; }
bool leverClosesWall(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    e.become(3);
    e.set(4, 5);
    e.sound(6);
    return true;
}
bool leverPair(Event &e) {
    if (!facing(e, 0)) return false;
    for (int lever : {1, 2}) { e.cell = cellOfSquare(e.number(lever)); e.toggle(); }
    e.sound(3);
    return true;
}
bool leverQuake(Event &e) {
    if (!facing(e, 0)) return false;
    e.toggle();
    e.g.quakeTime = e.small(1);
    do { e.g.worldPause = e.small(2); e.g.out->drawFrame(); e.sound(3); e.g.out->waitFrame(); } while (--e.g.quakeTime);
    return true;
}
bool leverOnceSilent(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = 1;
    if (!e.closed(2) && !e.isOpen(2)) return false;
    e.swing(2);
    e.toggle();
    return true;
}
bool leverChecksPlates(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    u8 pattern = 0;
    for (int i = 0; i < 5; i++) pattern = pattern << 1 | (e.g.ground[cellOfSquare(u16(e.number(2) + i))] >> 2 & 1);
    if (pattern != e.small(3)) { e.sound(4); return true; }
    e.sound(5);
    e.open(6);
    e.note(1) = 1;
    return true;
}
bool leverChecksPictures(Event &e) {          // four pictures one after the other, each a list of plates to be down and one of plates to be up
    u8 &solved = e.note(0);
    if (!facing(e, 1) || solved == 0xFF || e.note(2) || solved > 3) return false;
    const int lists[] = {3, 4, 5, 6};
    const u16 *square = &e.wideNote(lists[solved]);
    bool right = true;
    for (int wanted : {Pressed, Free1}) {
        while (right && u8(*square) != 0xFF) right = heightOf(e.g, cellOfSquare(*square++)) == wanted;
        square++;
    }
    e.sound(right ? 7 : 8);
    if (right && ++solved == 4) { solved = 0xFF; e.open(9); }
    e.set(10, 11);
    e.note(2) = e.small(12);
    return true;
}
bool leversWithTrap(Event &e) {
    u8 &pulled = e.note(0);
    if (!facing(e, 1) || pulled & e.small(2) || !isUp(e)) return false;
    e.become(3);
    e.sound(4);
    const u8 now = pulled | e.small(5);
    if (now == e.small(6)) {
        clearAll(e, 7, 8);
        e.sound(9);
        e.set(10, 11);
        pulled = 0xFF;
    } else if (pulled) {
        clearAll(e, 12, 13);
        clearAll(e, 14, 13);
        pulled = 0x80;
        e.set(15, 16);
    } else pulled = now;
    return true;
}
bool leverClearsLists(Event &e) {
    if (!facing(e, 0)) return false;
    e.toggle();
    e.sound(1);
    clearAll(e, 2, 3);
    clearAll(e, 4, 3);
    return true;
}
bool leverOpensTwo(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    e.set(3, 4);
    e.sound(5);
    e.open(6);
    e.open(7);
    return true;
}
bool leverOpensTwoForGood(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    e.become(3);
    e.set(4, 5);
    e.sound(6);
    e.open(7);
    e.open(8);
    return true;
}
bool leverChain(Event &e) {                   // every pull opens the next door and closes the one before
    u8 &pulls = e.note(0);
    if (!facing(e, 1) || e.note(2)) return false;
    e.note(2) = e.small(3);
    e.toggle();
    e.sound(4);
    const u16 *const doors = &e.wideNote(5);
    auto opens = [&](u16 door) { if (heightOf(e.g, cellOfSquare(door)) == ClosedDoor) moveDoor(e.g, door, Opens); };
    auto closes = [&](u16 door) { if (heightOf(e.g, cellOfSquare(door)) == OpenDoor) moveDoor(e.g, door, Closes); };
    if (++pulls == e.small(6)) { pulls = 0; closes(doors[1]); }
    else if (pulls == e.small(7)) opens(doors[0]);
    else { closes(doors[0]); opens(doors[1]); }
    return true;
}
bool leverWhenReady(Event &e) {
    if (e.note(0) || !facing(e, 1) || !e.note(2)) return false;
    e.note(3) = e.small(4);
    return pullOpen(e, 5, 6);
}
bool leverClockAndDoor(Event &e) {
    if (e.note(0) || !facing(e, 1)) return false;
    e.note(2) = e.small(3);
    return pullOpen(e, 4, 5);
}
bool leverBreaks(Event &e) {
    if (!facing(e, 0) || e.height(1) != e.small(2)) return false;
    e.set(1, 3);
    e.toggle();
    e.sound(4);
    return true;
}
bool leverMovesBridge(Event &e) {             // to and fro, a square at a time
    if (!facing(e, 0)) return false;
    e.toggle();
    e.sound(1);
    Place &bridge = reinterpret_cast<Place &>(e.note(2));
    u8 &way = e.note(3);
    for (int turns = 0; turns < 2; turns++) {
        if (turns) way ^= 2;
        const u16 next = word(bridge + e.g.steps[way & 3]);
        if (heightOf(e.g, cellOfSquare(next)) != e.small(4)) continue;
        const u16 before = word(bridge);
        setGround(e.g, cellOfSquare(next), e.small(5));
        bridge = place(next);
        setGround(e.g, cellOfSquare(before), e.small(6));
        break;
    }
    return true;
}
bool leverClockAndOpen(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(1) = e.small(2);
    if (!isUp(e)) return false;
    e.become(3);
    e.sound(4);
    e.open(5);
    return true;
}
bool switchOpens(Event &e) {
    if (!facing(e, 0) || e.height() != e.small(1)) return false;
    e.become(2);
    e.sound(3);
    e.open(4);
    return true;
}
bool leverSwingsThree(Event &e) {
    if (!facing(e, 0)) return false;
    e.toggle();
    e.sound(1);
    for (int door : {2, 3, 4}) e.swing(door);
    return true;
}
bool leverSwingsFirst(Event &e) {
    if (!facing(e, 0)) return false;
    if (!e.closed(1) && !e.isOpen(1)) return true;
    e.swing(1);
    e.toggle();
    e.sound(2);
    return true;
}
bool leverMendsFloor(Event &e) {
    if (!facing(e, 0) || e.height(1) == e.small(2)) return false;
    e.set(1, 3);
    e.toggle();
    e.sound(4);
    return true;
}
bool leverTakesPiece(Event &e) {
    if (!facing(e, 0)) return false;
    setGround(e.g, cellOfSquare((&e.wideNote(1))[e.small(2)]), e.small(3));
    e.note(4) = e.small(5);
    e.toggle();
    e.sound(6);
    return true;
}
bool leverTradesPieces(Event &e) {
    if (!facing(e, 0)) return false;
    setGround(e.g, cellOfSquare((&e.wideNote(1))[e.small(2)]), e.small(3));
    e.note(4) = e.small(5);
    setGround(e.g, cellOfSquare((&e.wideNote(1))[e.small(6)]), e.small(7));
    e.note(8) = e.small(9);
    e.toggle();
    e.sound(10);
    return true;
}
bool clearsSquare(Event &e) { if (e.height() == e.small(0)) return false; e.become(1); e.sound(2); return true; }
bool trapLever(Event &e) {                    // three times it gives something, later it shoots
    Game &g = e.g;
    if (!facing(e, 0) || !isUp(e)) return false;
    e.become(1);
    e.note(2) = e.small(3);
    u8 &pulls = e.note(4);
    if (pulls < e.small(5)) {
        pulls++;
        e.sound(6);
        e.lay(7, 8);
    } else if (pulls < e.small(9)) {
        pulls++;
        Creature &c = newEffect(g, e.creature(10));
        c.setPower(e.number(11));
        c.picture = 0;
        c.program = e.small(12);
        c.facing = 0;
        c.place = c.target = place(e.number(13));
        c.traits &= ~(TeachesHero | IsMagic);
        e.sound(14);
        advance(g, c, 0);
        advance(g, c, 0);
    }
    return true;
}

// ---- levers whose doors stand in the map's data

bool leverOpensListed(Event &e) {
    const u16 door = e.wideNote(0);
    if (heightOf(e.g, cellOfSquare(door)) != ClosedDoor) return false;
    moveDoor(e.g, door, Opens);
    e.toggle();
    e.sound(1);
    return true;
}
bool leverOpensListedWall(Event &e) {
    setGround(e.g, cellOfSquare(e.wideNote(0)), e.small(1));
    const u16 door = e.wideNote(2);
    if (heightOf(e.g, cellOfSquare(door)) != ClosedDoor) return false;
    moveDoor(e.g, door, Opens);
    e.toggle();
    e.sound(3);
    return true;
}
bool leverBurns(Event &e) {
    e.toggle();
    e.sound(0);
    for (int i = e.number(1), n = e.number(2); n--; i++) {
        setGround(e.g, cellOfSquare((&e.wideNote(3))[i]), e.small(4));
        (&e.note(5))[i] = (&e.note(6))[i];
    }
    return true;
}
bool leverChangesPace(Event &e) {
    e.note(0) ^= 1;
    e.note(1) = e.note(2) & 3;
    e.toggle();
    e.sound(3);
    return true;
}
bool leverStartsClockUnless(Event &e) {
    if (e.note(0)) return false;
    e.note(0) = e.small(1);
    e.toggle();
    e.sound(2);
    return true;
}
bool leverClosesForAWhile(Event &e) {
    if (e.note(0) & e.small(1)) return true;
    if (!e.isOpen(2)) return false;
    e.close(2);
    e.toggle();
    e.sound(3);
    e.note(0) = e.small(4);
    return true;
}
bool leverOpensAgain(Event &e) {
    if (!pullOpen(e, 0, 1)) return false;
    if (e.note(2) & e.small(3)) return true;
    e.set(4, 5);
    e.note(2) = 0;
    return true;
}
bool leverClears(Event &e) {
    if (e.note(0) & e.small(1)) return false;
    e.set(2, 3);
    e.toggle();
    e.sound(4);
    e.note(0) = e.small(5);
    return true;
}
bool leverOfFiveClocks(Event &e) {
    if (!e.mark(0, 1)) return false;
    e.toggle();
    e.sound(2);
    e.note(3) = e.small(4);
    e.sound(5);
    if (e.note(0) != e.small(6)) return true;
    e.sound(7);
    if (e.height(8) == e.small(9)) e.set(8, 10);
    return true;
}
bool leverOpensHere(Event &e) { return pullOpen(e, 0, 1); }

// ---- springs, holes and people

bool spring(Event &e) {
    Creature &h = e.hero;
    e.g.out->flash(e.small(0));
    if (h.life == h.lifeMax) return true;
    h.life = h.lifeMax;
    e.sound(1);
    message(e, 2);
    return true;
}
bool ambushByHand(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    for (int who : {2, 3}) { Creature &c = e.creature(who); c.flags &= ~Free; c.place = c.target = c.home; }
    e.set(4, 5);
    e.set(6, 5);
    message(e, 7);
    e.sound(8);
    return true;
}
bool saysToTheOthers(Event &e) {
    if (e.whose() == 1 || e.note(0) != e.small(1)) return false;
    message(e, 2);
    return true;
}
bool refusesKeys(Event &e) { if (kindOf(e) != KeyKind) return false; message(e, 0); return true; }
bool refusesKeysWhileClosed(Event &e) { if (kindOf(e) != KeyKind || e.height() != ClosedDoor) return false; e.g.out->message(e.number(0)); return true; }
bool saysWhileClosed(Event &e) { if (e.height() != ClosedDoor) return false; message(e, 0); return true; }
bool saysWhenSeenClosed(Event &e) { if (e.height() != ClosedDoor) return false; message(e, 0); return true; }
bool saysFromInside(Event &e) {
    const u8 tile = e.g.ground[e.cell];
    if (tile >> 2 != e.small(0) || e.hero.facing != ((tile & 3) ^ 2)) return false;
    e.g.out->message(e.number(1));
    return true;
}
bool notesTouch(Event &e) { e.note(0) = 1; return false; }
bool poisonedNeedle(Event &e) {
    if (!facing(e, 0)) return false;
    poison(e.g, e.creature(1), e.small(2));
    if (e.hero.condition & Poisoned) message(e, 3);
    return true;
}
bool poisonsWithRoom(Event &e) {              // only one who has a free place in his bag
    if (e.note(0)) return false;
    const Slot *const s = reinterpret_cast<Slot *>(&e.note(1));
    for (int i = 0; i < 15; i++) if (s[i].empty()) {
        poison(e.g, e.creature(2), e.small(3));
        e.note(0) = 1;
        break;
    }
    return false;
}
bool poisonedSign(Event &e) { if (!facing(e, 0)) return false; poison(e.g, e.creature(1), e.small(2)); return sign(e, 3, 4); }
bool takesStatue(Event &e) {
    Game &g = e.g;
    if (e.height() != e.small(0) && e.height() != e.small(1)) return false;
    const u8 item = u8(e.height() - e.small(2) + e.small(3));
    Slot *const s = room(e);
    if (!s) return true;
    *s = {item, 1, 0, 1};
    g.brokenItem = g.address(&g.items[item]);
    e.become(4);
    g.out->drawInventory();
    g.out->message(e.number(5));
    return true;
}
bool putsStatue(Event &e) {
    Game &g = e.g;
    const u8 item = e.item->item;
    if (item != e.small(0) && item != e.small(1)) return false;
    if (e.height() != e.small(2)) { g.out->message(e.number(3)); return true; }
    const u8 tile = (item - e.small(4)) * 4 + e.small(5);
    setGround(g, e.cell, tile);
    e.item->clear();
    g.out->drawInventory();
    g.out->message(e.number(6));
    const bool first = e.cell == cellOfSquare(e.number(7)), second = e.cell == cellOfSquare(e.number(8));
    e.sound((tile >> 2 == e.small(9) && first) || (tile >> 2 == e.small(10) && second) ? 11 : 12);
    const bool both = e.height(7) == e.small(9) && e.height(8) == e.small(10);
    e.note(13) = both;
    if (both) e.sound(14);
    g.ground[cellOf(place(e.number(15)))] = e.small(both ? 16 : 17);
    return true;
}
bool putsStone(Event &e) {
    Game &g = e.g;
    if (e.item->item != e.small(0) || e.note(1) != 1) return false;
    e.note(1) = 2;
    if (e.note(2) & e.small(3)) return false;
    e.item->clear();
    g.out->drawInventory();
    for (int square : {4, 5, 6, 7}) e.set(square, 8);
    return true;
}
bool signOnPillar(Event &e) { return facing(e, 0) && e.height() == e.small(1) && sign(e, 2, 3); }
bool firstKey(Event &e) {
    if (e.note(0) || kindOf(e) != KeyKind) return false;
    if (e.item->item != e.small(1)) return wrongKey(e);
    e.sound(2);
    e.note(0) = 1;
    wearItem(e.g, *e.item);
    return true;
}
bool leverOpensAndBuilds(Event &e) {
    if (!facing(e, 0) || !e.closed(1)) return false;
    e.open(1);
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    e.sound(2);
    e.set(3, 4);
    return true;
}
bool leverSwingsClean(Event &e) {
    if (!facing(e, 0) || (!e.closed(1) && !e.isOpen(1))) return false;
    e.swing(1);
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    e.sound(2);
    return true;
}
bool ringStartsSong(Event &e) {
    if (e.note(0) || e.item->item != e.small(1)) return false;
    e.music(2);
    e.note(0) = 1;
    return false;
}
bool leverStopsClock(Event &e) {
    if (!facing(e, 0)) return false;
    e.toggle();
    e.sound(1);
    e.note(2) = e.note(2) ? 0 : e.small(3);
    return true;
}
bool signNotes(Event &e) { if (!facing(e, 0)) return false; e.note(1) = 1; return sign(e, 2, 3); }
bool signForAll(Event &e) { return sign(e, 0, 1); }
bool signWithGold(Event &e) {
    if (!facing(e, 0)) return false;
    if (e.note(1)) return sign(e, 2, 3);
    sign(e, 4, 5);
    u32 &bank = reinterpret_cast<u32 &>(e.wideNote(6));
    bank += e.number(7);
    e.note(1) = 1;
    message(e, 8);
    return true;
}
bool signMarks(Event &e) { if (!facing(e, 0)) return false; e.note(1) |= e.small(2); return sign(e, 3, 4); }
bool voice(Event &e) { if (e.note(0) & e.small(1) || !facing(e, 2)) return false; e.talk(3, 4); return true; }
bool voiceAfterSign(Event &e) {
    if (e.note(0) & e.small(1) || !facing(e, 2)) return false;
    e.talk(3, e.note(4) == e.small(5) ? 6 : 7);
    return true;
}
bool ringFitsHole(Event &e) {
    if (e.height() != e.small(0) || e.item->item != e.small(1)) return false;
    wearItem(e.g, *e.item);
    e.hero.action = (e.hero.action & 0xC0) + e.small(2);
    e.sound(3);
    return true;
}
bool countsLooks(Event &e) {
    if (e.note(0) < e.small(1)) e.note(0)++;
    else { e.note(0) = e.small(1); e.words({2, 3}); }
    return false;
}
bool speaksInTurn(Event &e) {
    if (e.creature(0).flags & Free) return false;
    e.pointer(false);
    e.speaker(1, 2);
    u8 &told = e.note(3);
    e.stage(Stage::LoadTalk, 0, u8(told + e.small(4)));
    if (++told >= e.small(5)) told = e.small(6);
    e.stage(Stage::Says, Event::LoadedTalk);
    e.click(); e.speakerLeaves(); e.end();
    return true;
}
bool speaksOfHero(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.pointer(false);
    e.speaker(2, 3);
    e.tells(4);
    if (e.whose() == 1) e.tells(5); else if (e.whose() == 2) e.tells(6);
    e.tells(7);
    e.click(); e.speakerLeaves(); e.end();
    return true;
}
bool signLater(Event &e) {
    if (!facing(e, 0)) return false;
    if (e.note(1)) return sign(e, 2, 3);
    message(e, 4);
    return true;
}
bool signAtTenth(Event &e) { return facing(e, 0) && (++e.note(1), sign(e, 2, e.note(1) == e.small(3) ? 4 : 5)); }
bool lockWakesThree(Event &e) {
    const TouchedSquare lock{0, 2, MapTouch::Lock, {e.at[0]}};
    if (!touch(e.g, lock, e.spot, e.item)) return false;
    if (e.height() == ClosedDoor) return true;
    e.notes({1, 2, 3, 4, 5, 6});
    e.creature(7).condition |= Silenced;
    return true;
}
bool lockWithTwoKeys(Event &e) {
    const u8 tile = e.g.ground[e.cell];
    if (tile >> 2 != ClosedDoor) return false;
    const u8 key = e.item->item;
    if (key != e.small(0) && key != e.small(1)) return kindOf(e) == KeyKind && wrongKey(e);
    e.note(2) |= e.small(key == e.small(0) ? 3 : 4);
    wearItem(e.g, *e.item);
    e.sound(5);
    if (e.note(2) != e.small(6)) return true;
    setGround(e.g, e.cell, (tile & 3) | e.small(7));
    unlocked(e);
    return true;
}
bool emptiesHole(Event &e) {
    if (e.height() != e.small(0)) return false;
    for (GroundItem *c = e.chests(1), *end = c + 16; c < end; c++) if (c->slot.item & 0x80) {
        *c = {{e.small(2), e.small(3), 0, 0}, place(e.spot)};
        break;
    }
    return false;
}
bool findsMessage(Event &e) {                 // the hero tells what he has found there
    if (e.height() != e.small(0)) return false;
    GroundItem *const i = lying(e, 1, 2, [&](u8 item) { return item == e.small(3); });
    if (!i) return false;
    Slot *const s = room(e);
    if (!s) return true;
    takes(e, *i, *s);
    emptied(e, 4, 5, 6);
    e.g.out->drawInventory();
    e.stage(Stage::CloseMessage);
    e.pointer(false);
    e.stage(Stage::Speaker, e.number(7), u8(e.storyHero() + e.small(8)));
    e.tells(9, true);
    e.click(); e.speakerLeaves();
    e.pointer(true);
    message(e, 10);
    e.note(11) |= e.small(12);
    return true;
}
bool findsWithFriend(Event &e) {
    if (e.height() != e.small(0)) return false;
    GroundItem *const i = lying(e, 1, 2, [&](u8 item) { return item == e.small(3); });
    if (!i) return false;
    Slot *const s = room(e);
    if (!s) return true;
    takes(e, *i, *s);
    emptied(e, 4, 5, 6);
    e.g.out->drawInventory();
    e.stage(Stage::CloseMessage);
    e.pointer(false);
    e.creature(7).unknown2C = e.number(8);
    e.window(7);
    e.talks(9);
    e.click();
    e.pointer(true);
    message(e, 10);
    return true;
}
bool findsWhileWatched(Event &e) {
    if (e.height() != e.small(0)) return false;
    GroundItem *const i = lying(e, 1, 2, [&](u8 item) { return item == e.small(3); });
    if (!i) return false;
    Slot *const s = room(e);
    if (!s) return true;
    takes(e, *i, *s);
    e.g.out->message(e.number(4));
    emptied(e, 5, 6, 7);
    e.g.out->drawInventory();
    e.g.out->drawFrame();
    e.pointer(false);
    e.wideNote(8) = e.number(9);
    e.stage(Stage::Pause);
    e.stage(Stage::CloseMessage);
    e.textColour() = 7;
    e.window(10);
    e.talks(11);
    e.click();
    e.pointer(true);
    e.note(12) = e.small(13);
    return true;
}
bool chestSilences(Event &e) { return curse(e, cursedChest(e, 0, 1, 2, 3, 4, 5), silence, 6, 7, 8, 9); }
bool chestBlinds(Event &e) { return curse(e, cursedChest(e, 0, 1, 2, 3, 4, 5), blind, 6, 7, 8, 9); }
bool chestPoisons(Event &e) { return curse(e, cursedChest(e, 0, 1, 2, 3, 4, 5), poison, 6, 7, 8, 9); }
bool leverOfFourDoors(Event &e) {
    if (!facing(e, 0) || e.note(1)) return false;
    e.note(2) = e.small(3);
    setGround(e.g, e.cell, (e.height() ^ 1) << 2);
    for (int door : {4, 5, 6, 7}) e.swing(door);
    return true;
}
bool twoKeys(Event &e) {                      // the lock wants both of them, one after the other
    if (e.note(0) == e.small(1) || kindOf(e) != KeyKind) return false;
    const u8 key = e.item->item;
    if (key != e.small(2) && key != e.small(3)) return wrongKey(e);
    e.sound(4);
    if (++e.note(5) == e.small(6)) {
        if (e.height() != ClosedDoor) return false;
        setGround(e.g, e.cell, UnlockedDoor);
        wearItem(e.g, *e.item);
        unlocked(e);
    } else wearItem(e.g, *e.item);
    return true;
}
bool givesItem(Event &e) {
    Slot *const s = room(e);
    if (!s) return true;
    *s = {e.small(0), e.small(1), e.small(2), e.small(3)};
    e.g.out->drawInventory();
    e.g.brokenItem = e.g.address(&e.g.items[s->item]);
    e.g.out->message(e.number(4));
    return true;
}
}
