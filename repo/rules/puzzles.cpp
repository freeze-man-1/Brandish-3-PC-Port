// Puzzles: plates, doors, holes and the like that one map has for itself.
#include "puzzles.h"

namespace rules {
namespace {
// Marked by plates one after the other in the right order; `upTo` is how it looks when this one is due.
constexpr u8 Solved = 0xFF, Spoilt = 0x80;

void opensOnce(Event &e, int door) {          // a plate that is up opens a closed door
    if (e.height() != Free1 || !e.walked() || !e.closed(door)) return;
    e.open(door);
    playSound(e.g, 0x18, 6);
    e.press();
}
bool treads(Event &e, int sound) {            // true even if the plate was down already
    if (!e.walked()) return false;
    if (e.height() == Free1) { setGround(e.g, e.cell, Pressed << 2); e.sound(sound); }
    return true;
}
void fillsHole(Event &e, int hole, int tile) { if (e.height(hole) != 0x30) e.set(hole, tile); }
void clearsHole(Event &e, int hole, int tile) { if (e.height(hole) == 0x30) e.set(hole, tile); }
// The squares of a list in the map's data.
void setAll(Event &e, int list, int count, int tile) {
    const u16 *const squares = &e.wideNote(list);
    for (int i = 0; i < e.number(count); i++) setGround(e.g, cellOfSquare(squares[i]), e.small(tile));
}
void wakes(Event &e, int which) { e.g.creatures[e.small(which)].flags &= ~Free; }
void blows(Event &e, int direction) { if (!e.leaping()) blowAway(e.g, e.small(direction)); }
}

void nothing(Event &) {}

// ---- to other places and maps

void dropsByOrder(Event &e) {
    if (!e.moved()) return;
    const u16 n = e.codeWord(e.number(0) + 2 * e.index) - 1;
    drop(e.g, e.g.code[u16(e.number(1) + n)], e.codeWord(e.number(2) + 2 * n));
}
void notesAndLeaves(Event &e) { e.note(0) = e.small(1); e.leave(2, 3, 4); }
void guestLeaves(Event &e) { e.note(0) = e.small(1); e.creature(2).flags |= Free; e.leave(3, 4, 5); }
void marksAndLeaves(Event &e) { e.note(0) |= e.small(1); e.leave(2, 3, 4); }
void leavesPlayer(Event &e) { if (e.note(0) & e.small(1)) e.note(2) = e.small(3); e.leave(4, 5, 6); }
void leavesAlone(Event &e) { if (e.note(0) & e.small(1)) e.creature(2).flags |= Free; e.leave(3, 4, 5); }
void leavesOrDrops(Event &e) {                // it depends on keys held down
    if (e.note(0) & e.small(1) && e.note(2) == e.small(3)) e.drop(4, 5);
    else e.leave(6, 7, 8);
}
void dropsWhereBroken(Event &e) { if (e.height() == e.small(0)) e.drop(1, 2); }
void drops(Event &e) { e.drop(0, 1); }
void dropsHere(Event &e) { drop(e.g, e.hero.facing, word(e.hero.place)); }
void dropsOrStays(Event &e) {
    if (!e.moved()) return;
    if (e.note(0)) e.drop(1, 2); else dropsHere(e);
}
void dropsByItem(Event &e) { if (e.lies(0, 1, 2)) e.drop(3, 4); else e.drop(5, 6); }
void stairs(Event &e) { if (e.moved()) e.stairs(0, 1, 2); }
void stairsForWalkers(Event &e) { if (e.walked()) e.stairs(0, 1, 2); }
void stairsIfNoted(Event &e) { if (e.moved() && e.note(0) & e.small(1)) e.stairs(2, 3, 4); }
void stairsIfKnown(Event &e) { if (e.note(0) == e.small(1) && e.moved()) e.stairs(2, 3, 4); }
void stairsNoted(Event &e) { if (!e.moved()) return; e.note(0) |= e.small(1); e.stairs(2, 3, 4); }
void stairsForItem(Event &e) { if (e.note(0) == e.small(1) && e.moved()) e.stairs(2, 3, 4); }
void stairsForKind(Event &e) { if (e.g.items[e.note(0)].category == e.small(1) && e.moved()) e.stairs(2, 3, 4); }

void turnsBack(Event &e) { warp(e.g, 2, e.hero.place); }
void turnsRight(Event &e) { warp(e.g, 1, e.hero.place); }
void turnsLeft(Event &e) { warp(e.g, 3, e.hero.place); }
void calmsAndTurns(Event &e) { calmHero(e.g); placeHero(e.g, (e.hero.facing + 1) & 3, e.hero.place); }
void warpsUnlessNoted(Event &e) { if (!e.note(0)) warp(e.g, 0, place(e.number(1))); }
void plateDoorWarp(Event &e) {
    e.pressDoor(0);
    warp(e.g, 2, place(e.number(1)));
    if (e.moved()) calmHero(e.g);
}
void windForWalkers(Event &e) { if (e.walked()) blowAway(e.g, e.small(0)); }
void windOverIce(Event &e) {
    if (!e.walked()) return;
    if (e.height(0) != 0x11) {
        if (e.whose() != 1) return blows(e, 1);
        e.set(0, 2);
        e.sound(3);
    }
    blows(e, 4);
}

// ---- plates that work doors

void doorPlateDoor(Event &e) { e.pressDoor(0); e.press(); e.pressDoor(1); }
void plateDoors2(Event &e) { e.pressDoor(0); e.pressDoor(1); }
void plateDoors3(Event &e) { e.pressDoor(0); e.pressDoor(1); e.pressDoor(2); }
void pressTwoDoors(Event &e) { if (!e.press()) return; e.pressDoor(0); e.pressDoor(1); }
void plateDoor(Event &e) { e.pressDoor(0); }
void walkerOpens(Event &e) {
    if (!e.walked() || !e.closed(0)) return;
    e.open(0);
    e.sound(1);
    e.press();
}
void opensLate(Event &e) {                    // the original looks for the plate at a wrong place: quarters of squares taken for squares
    if (heightOf(e.g, cellOfSquare(e.spot)) == Free1 || !e.walked() || !e.closed(0)) return;
    e.open(0);
    e.sound(1);
    e.press();
}
void opensDoor(Event &e) { opensOnce(e, 0); }
void opensTwo(Event &e) { if (e.height() != Free1) return; opensOnce(e, 0); e.press(); opensOnce(e, 1); }
void opensThree(Event &e) { opensOnce(e, 0); e.press(); opensOnce(e, 1); e.press(); opensOnce(e, 2); }
void opensAtOnce(Event &e) {
    if (!e.walked() || !e.closed(0)) return;
    e.set(0, 1);
    e.sound(2);
    e.press();
}
void opensAtOnceLoud(Event &e) {
    if (!e.walked() || !e.closed(0)) return;
    e.set(0, 1);
    e.press();
    e.sound(2);
}
void opensWithSound(Event &e) {
    if (!e.walked() || !e.closed(0)) return;
    e.open(0);
    e.press();
    e.sound(1);
}
void opensAndChanges(Event &e) {
    if (!e.walked() || !e.closed(0)) return;
    e.open(0);
    e.become(1);
    e.set(2, 3);
    e.sound(4);
}
void closesAndChanges(Event &e) {
    if (!e.walked() || e.closed(0)) return;
    e.close(0);
    e.become(1);
    e.set(2, 3);
    e.sound(4);
}
void closesOpen(Event &e) {
    if (!e.isOpen(0) || !e.press()) return;
    e.sound(1);
    e.close(0);
    e.set(2, 3);
}
void closesOnly(Event &e) { if (!e.isOpen(0) || !e.press()) return; e.sound(1); e.close(2); }
void closesWithWall(Event &e) { if (!e.isOpen(0) || !e.press()) return; e.sound(1); e.set(2, 3); e.close(4); }
void opensPair(Event &e) {
    if (!e.closed(0) || !e.press()) return;
    e.set(1, 2);
    e.open(3);
    e.open(4);
}
void closesPair(Event &e) {
    if (e.note(0) || !e.isOpen(1) || !e.press()) return;
    e.set(2, 3);
    e.close(4);
    e.close(5);
}
void opensQuietly(Event &e) { if (e.closed(0) && e.press()) e.open(1); }
void opensFour(Event &e) {
    if (e.note(0) || !e.press()) return;
    e.note(0) = 1;
    for (int door : {1, 2, 3, 4}) e.open(door);
}
void opensForGood(Event &e) {
    if (e.note(0) || !e.closed(1) || !e.press()) return;
    e.sound(2);
    e.note(0) = 1;
    e.open(1);
}
void closesThenOpens(Event &e) {              // and when all three doors' plates are down, a wall goes
    if (e.note(0) || !e.isOpen(1) || !e.press()) return;
    e.sound(2);
    e.close(1);
    if (e.height(3) != Pressed || e.height(4) != Pressed) return;
    e.set(5, 6);
    e.sound(7);
}
void firstPlateDoor(Event &e) {
    if (e.note(0) || !e.walked()) return;
    e.set(1, 2);
    e.note(0) = 1;
    e.pressDoor(3);
}
void platesBack(Event &e) {
    if (!e.note(0) || !e.walked()) return;
    e.become(1);
    e.set(2, 3);
    e.sound(4);
    e.note(0) = 0;
}
void landsOnPlate(Event &e) {
    constexpr u8 LandingPicture = 0x17;
    if (!e.note(0) || e.hero.picture != LandingPicture) return;
    e.become(1);
    e.set(2, 3);
    e.sound(4);
    e.note(0) = 0;
}
void pressDoorIfUp(Event &e) { if (e.walked() && e.height() != Pressed) e.pressDoor(0); }
void sinksAndMovesDoor(Event &e) {
    if (!e.walked() || e.height() != Free1) return;
    setGround(e.g, e.cell, Pressed << 2);
    e.set(0, 1);
    e.sound(2);
    moveDoor(e.g, e.number(3), e.small(4));
}
void tradesDoorForHole(Event &e) {
    if (!treads(e, 0)) return;
    fillsHole(e, 1, 2);
    if (e.isOpen(3)) e.close(3);
    e.set(4, 5);
}
void tradesHoleForDoor(Event &e) {
    if (!treads(e, 0)) return;
    clearsHole(e, 1, 2);
    if (e.closed(3)) e.open(3);
    e.set(4, 5);
}
void doorAndHiddenDoor(Event &e) {
    if (!e.walked()) return;
    e.pressDoor(0);
    if (!e.closed(1)) return;
    e.set(1, 2);
    e.sound(3);
}
void opensWhileClosed(Event &e) {
    if (e.closed(0) && e.press()) {
        e.sound(1);
        e.set(2, 3);
        e.sound(4);
    }
    e.note(5) = 0;
}
void swingsFarDoor(Event &e) { if (!e.press()) return; e.sound(0); e.swing(1); }
void closesFarDoor(Event &e) { if (!e.press()) return; e.sound(0); if (e.isOpen(1)) e.close(1); }
void opensFarDoor(Event &e) { if (!e.press()) return; e.sound(0); if (e.closed(1)) e.open(1); }
void opensIfClosed(Event &e) { if (!e.press()) return; e.sound(0); if (e.closed(1)) e.open(1); }
void closesClosed(Event &e) {                 // only a closed door is told to close
    if (!e.press()) return;
    e.sound(0);
    if (e.closed(1)) e.close(1);
}
void closesThenOpensOther(Event &e) {
    if (!e.press()) return;
    e.press();
    e.sound(0);
    if (e.closed(1)) e.close(1);
    e.press();
    e.sound(2);
    if (e.closed(3)) e.open(3);
}
void doorAndSwitch(Event &e) {
    if (!e.press()) return;
    e.press();
    const u16 plate = e.cell;
    e.pressDoor(0);
    e.cell = plate;
    e.set(1, e.height() == Free1 ? 2 : 3);
}
void closesThree(Event &e) {
    if (e.note(0) || !e.press()) return;
    e.sound(1);
    for (int door : {2, 3, 4}) e.shut(door);
}
void closesFour(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    for (int square : {1, 2, 3, 4}) e.set(square, 5);
    for (int door : {6, 7, 8, 9}) e.shut(door);
}
void closesTwoAndResets(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    e.shut(1);
    e.shut(2);
    e.note(3) = 0;
    setAll(e, 4, 5, 6);
}
void resets(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    e.note(1) = 0;
    setAll(e, 2, 3, 4);
}
void resetsAndCloses(Event &e) {
    if (!e.walked()) return;
    e.toggle();
    e.sound(0);
    e.note(1) = 0;
    for (int square : {2, 3, 4}) e.set(square, 5);
    e.shut(6);
}
void crossedPlates(Event &e) {                // two plates, only one of them down; every second time the door moves
    if (!e.walked() || e.height() != Free1) return;
    e.become(0);
    e.sound(1);
    e.set(2, 3);
    e.note(4) ^= 1;
    if (e.note(4)) e.swing(5);
}
void doorForThreeItems(Event &e) {
    if (!e.walked()) return;
    if (e.lies(0, 1, 2) && e.lies(3, 4, 5) && e.lies(6, 7, 8) && e.closed(9)) e.open(9);
    e.pressDoor(10);
}
void opensWhenThrown(Event &e) { if (e.moved() && (e.hero.action & 0x38) == e.small(0) && e.closed(1)) e.open(1); }

// ---- plates that stay down

void countedPlates(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    if (++e.note(2) == e.small(3)) e.open(4);
}
void markedPlates(Event &e) {
    if (!e.walked() || !e.mark(0, 1)) return;
    e.become(2);
    e.sound(3);
    if (e.note(0) != e.small(4)) return;
    e.set(5, 6);
    e.sound(7);
}
void markedPits(Event &e) {
    if (!e.walked() || !e.mark(0, 1)) return;
    e.become(2);
    e.sound(3);
    if (e.note(0) == e.small(4)) e.set(5, 6);
}
void markedSquares(Event &e) {
    if (!e.mark(0, 1)) return;
    e.become(2);
    e.sound(3);
    if (e.note(0) == e.small(4)) e.set(5, 6);
}
void markedDoor(Event &e) {
    if (e.note(0) & e.small(1) || !e.press()) return;
    e.sound(2);
    e.note(0) |= e.small(1);
    if (e.note(0) == e.small(3)) e.open(4);
}
void setsFuse(Event &e) {
    if (e.note(0) & e.small(1) || !e.press()) return;
    e.note(0) |= e.small(1);
    e.note(2) = e.small(3);
    e.sound(4);
}
void platesInOrder(Event &e) {
    u8 &done = e.note(0);
    if (done == Solved || done & e.small(1) || !e.press()) return;
    done |= e.small(1);
    e.sound(2);
    if (done != e.small(3)) { done = Spoilt; return e.sound(4); }
    if ((done & 7) != 7) return;
    e.open(5);
    done = Solved;
    e.g.out->stage(Stage::MapMessage, e.number(6));
}
void sinkingInOrder(Event &e) {
    u8 &done = e.note(0);
    if (!e.walked() || done == Solved || done & e.small(1)) return;
    done |= e.small(1);
    e.become(2);
    e.sound(3);
    if (done == e.small(4)) {
        done = Solved;
        e.open(5);
        e.note(6) = Solved;
        e.g.out->stage(Stage::MapMessage, e.number(7));
    } else if (done != e.small(8)) done = Spoilt;
}
void starInOrder(Event &e) {
    if (!e.walked() || e.note(0) == Solved) return;
    e.toggle();
    e.sound(1);
    u16 &done = e.wideNote(2);
    if (!(done & e.number(3))) {
        done |= e.number(3);
        if (done == e.number(4)) return;
    }
    e.note(0) = 1;
}
void starJudged(Event &e) {
    if (!e.walked() || e.note(0) == Solved) return;
    e.toggle();
    e.sound(1);
    if (!e.note(0) && e.wideNote(2) == e.number(3)) {
        e.open(4);
        e.note(0) = Solved;
        return;
    }
    for (int square : {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}) e.set(square, 17);
    e.sound(18);
    e.note(0) = 0;
    e.wideNote(2) = 0;
}
void opensWhenKnown(Event &e) {
    if (!e.walked() || e.note(0) || !(e.note(1) & e.small(2))) return;
    e.become(3);
    e.open(4);
    e.note(0) = 1;
}
void allOrNone(Event &e) {                    // the door is open while all plates are alike
    if (!e.walked()) return;
    e.toggle();
    e.sound(0);
    const u16 *const plates = &e.wideNote(1);
    int up = 0, down = 0;
    for (int i = 0; i < e.number(2); i++) ++(heightOf(e.g, cellOfSquare(plates[i] >> 2)) == Free1 ? up : down);
    if (up && down) { if (e.isOpen(3)) e.close(3); }
    else if (e.closed(3)) e.open(3);
}
void sinksAndSets(Event &e) { if (!e.sink(0)) return; e.set(1, 2); e.sound(3); }
void sinksSetsLoud(Event &e) { if (!e.sink(0)) return; e.sound(1); e.set(2, 3); e.sound(4); }
void sinksByTurns(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    if (e.note(2)) e.note(2) = 0;
    else { e.note(2) = 1; e.set(3, 4); }
}
void sinksAndStops(Event &e) { if (!e.sink(0)) return; e.sound(1); e.note(2) = 0; e.note(3) = 0; }
void sinksAndCloses(Event &e) { if (e.sink(0)) e.close(1); }
void sinksOpensDoor(Event &e) { if (!e.sink(0)) return; e.sound(1); e.open(2); }
void sinksOpensTwo(Event &e) { if (!e.sink(0)) return; e.sound(1); e.open(2); e.open(3); }
void sinksClearsAll(Event &e) { if (!e.sink(0)) return; e.sound(1); setAll(e, 2, 3, 4); }
void opensHeavily(Event &e) {
    if (e.leaping()) return;
    e.note(0) = e.small(1);
    if (e.height() != Free1) return;
    e.become(2);
    e.sound(3);
    e.set(4, 5);
}
void breaksFloor(Event &e) { if (e.height() != Free1) return; e.become(0); e.set(1, 2); e.sound(3); }
void breaksThree(Event &e) {
    if (e.height() != Free1) return;
    e.become(0);
    for (int square : {1, 2, 3}) e.set(square, 4);
    e.sound(5);
}
void cracksHere(Event &e) { if (e.height() == e.small(0)) { e.become(1); e.sound(2); } }
void cracksThere(Event &e) {
    if (!e.walked() || e.height(0) != e.small(1)) return;
    e.set(0, 2);
    e.press();
    e.sound(3);
}
void breaksUnderWalker(Event &e) { if (!e.walked() || e.height(0) != Brittle) return; e.set(0, 1); e.sound(2); }
void breaksWhenLanding(Event &e) {
    if (!e.moved() || e.hero.picture != e.small(0) || e.height(1) != Brittle) return;
    e.set(1, 2);
    e.sound(3);
}
void breaksAtSecond(Event &e) {
    if (!e.moved() || e.note(0) >= e.small(1)) return;
    if (++e.note(0) < e.small(1)) return;
    e.sound(2);
    e.set(3, 4);
}
void labyrinth(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    for (int square : {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) e.set(square, 13);
    for (int square : {14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25}) e.set(square, 26);
    e.set(27, 28);
}
void twoWalls(Event &e) { if (!e.sink(0)) return; e.sound(1); e.set(2, 3); e.set(4, 5); }

// ---- plates that change something else

void startsClock(Event &e) { if (e.note(0) || !e.press()) return; e.note(1) = e.small(2); e.sound(3); }
void startsClockLoud(Event &e) { if (e.note(0) || !e.press()) return; e.sound(1); e.note(2) = e.small(3); }
void notesPlate(Event &e) { if (e.note(0) || !e.press()) return; e.sound(1); e.note(2) = 1; }
void clockOnOff(Event &e) { if (!e.press()) return; e.sound(0); e.note(1) = e.note(1) & 0x80 ? 0 : e.small(2); }
void twoNotes(Event &e) { if (!e.press()) return; e.sound(0); e.note(1) = e.small(2); e.note(3) = e.small(4); }
void clearsNotes(Event &e) { e.note(0) = 0; e.note(1) = 0; }
void remembers(Event &e) { e.note(0) |= e.small(1); }
void notesOthers(Event &e) { if (e.whose() != 1 && e.moved()) e.note(0) = e.small(1); }
void noteByNumber(Event &e) { if (e.moved()) (&e.note(0))[e.number(1)] = e.small(2); }
void clearsNote(Event &e) { if (e.moved()) e.note(0) = 0; }
void setsNote(Event &e) { if (e.walked()) e.note(0) = 1; }
void startsWall(Event &e) { if (!e.press()) return; e.sound(0); e.note(1) = 0; e.note(2) = 1; e.set(3, 4); }
void stopsAll(Event &e) {
    if (e.height() != Free1 || !e.press()) return;
    e.sound(0);
    e.note(1) = 1;
    for (int n : {2, 3, 4}) e.note(n) = 0;
    for (int square : {5, 6, 7}) e.set(square, 8);
}
void opensAtTheRightTime(Event &e) {
    if (!e.closed(0) || !e.press()) return;
    e.sound(1);
    if (e.note(2) == e.small(3)) e.open(4);
}
void burnsAll(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    for (int i = 0; i < e.number(1); i++) setGround(e.g, cellOfSquare(e.codeWord(e.number(2) + 2 * i)), e.small(3));
    e.set(4, 5);
    e.note(6) = e.small(7);
}
void burnsPair(Event &e) {                    // each belongs to another one, which goes with it
    if (!e.walked()) return;
    const u16 i = e.number(0);
    e.set(1, 2);
    (&e.note(3))[i] = (&e.note(4))[i];
    setGround(e.g, cellOfSquare((&e.wideNote(5))[i]), e.small(2));
}
void lightsFuse(Event &e) {
    if (!e.walked()) return;
    u8 *const clocks = &e.note(0);
    u16 *const places = reinterpret_cast<u16 *>(clocks + 16);
    for (int i = 0; i < 16; i++) {
        if (clocks[i]) continue;
        clocks[i] = e.small(1);
        places[i] = e.spot;
        return;
    }
}
void swapsWall(Event &e) {
    if (!e.press()) return;
    setGround(e.g, cellOfSquare(e.number(0)), (e.height(0) == e.small(1) ? e.small(2) : e.small(1)) << 2);
    e.sound(3);
}
void flips(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    setGround(e.g, cellOfSquare(e.number(1)), e.height(1) ? 0 : e.small(2));
}
void clearsFour(Event &e) {
    if (!e.press()) return;
    e.sound(0);
    if (!e.g.ground[cellOfSquare(e.number(1))]) return;
    for (int square : {2, 3, 4, 5}) e.set(square, 6);
}
void breaksWithPlate(Event &e) {
    if (e.height() != Free1 || !e.press()) return;
    e.sound(0);
    if (e.height(1) != e.small(2)) e.set(1, 3);
}
void breaksAndClears(Event &e) {
    if (e.note(0) != e.small(1)) { e.note(0) = e.small(1); e.hide(2, 3); }
    if (e.height() != Free1 || !e.press()) return;
    e.sound(4);
    if (e.height(5) != e.small(6)) e.set(5, 7);
}
void onePiece(Event &e) { if (!e.press()) return; e.sound(0); pieces(e, 1, 2, 1, 3, 4, 5); }
void sevenPieces(Event &e) { if (!e.press()) return; e.sound(0); pieces(e, 1, 2, 7, 3, 4, 5); }
void piecesGone(Event &e) {
    if (e.height() != e.small(0)) return;
    pieces(e, 1, 2, 6, 3, 4, 5);
    e.note(6) = e.small(7);
    e.drop(8, 9);
}
void rebuilds(Event &e) {
    if (e.note(0) || !e.press()) return;
    e.sound(1);
    e.open(2);
    const u8 *const tiles = &e.note(3);
    const u16 *const places = &e.wideNote(4);
    for (int i = 0; i < e.number(5); i++) e.g.ground[cellOf(place(places[i]))] = tiles[i];
}

// ---- items that lie at the right place

void statue(Event &e) {
    if (e.height(0) == e.small(1)) { e.set(2, 3); e.set(4, 5); return; }
    const GroundItem *const c = e.chests(6);
    bool lies = false;
    for (int i = 0; i < 16; i++) lies |= word(c[i].place) == e.number(7) && !(c[i].slot.item & 0x80);
    if (lies) { e.set(8, 9); e.set(10, 11); }
    else { e.set(12, 13); e.set(14, 15); }
}
void itemSetsWall(Event &e) {
    if (e.note(0) || !e.lies(1, 2, 3)) return;
    e.note(0) = 1;
    e.set(4, 5);
    e.sound(6);
}
void itemNoted(Event &e) {
    if (!e.lies(0, 1, 2)) { e.note(3) &= ~e.small(4); return; }
    if (e.note(3) & e.small(4)) return;
    e.note(3) |= e.small(4);
    e.sound(5);
}
void itemOpensDoor(Event &e) { if (e.note(0) || !e.lies(1, 2, 3)) return; e.open(4); e.note(0) = 1; }
void eitherItemClears(Event &e) {
    if (e.note(0) || !(e.lies(1, 2, 3) || e.lies(4, 5, 6))) return;
    e.sound(7);
    for (const u16 *square = &e.wideNote(8); *square != 0xFFFF; square++) setGround(e.g, cellOfSquare(*square), e.small(9));
    e.note(0) = 1;
}

// ---- creatures and missiles

void plateArrow(Event &e) {
    Game &g = e.g;
    if (e.note(0) || !e.press()) return;
    Creature &arrow = newEffect(g, e.creature(1));
    arrow.place = arrow.target = place(e.number(2));
    arrow.facing = e.small(3);
    arrow.program = e.small(4);
    arrow.kind = e.small(5);
    arrow.picture = 0;
    arrow.setPower(e.number(6));
    advance(g, arrow, 0);
    advance(g, arrow, 0);
    e.sound(7);
}
void holdsHero(Event &e) { if (e.note(0) || !e.press()) return; e.sound(1); e.hero.wait = e.small(2); e.hero.state |= Frozen; }
void wakesFour(Event &e) {
    if (!e.first(0)) return;
    for (int who : {1, 2, 3, 4}) {
        Creature &c = e.creature(who);
        c.picture = 0;
        c.program = 0x17;
        c.flags &= ~Object;
    }
}
void crowdLeaves(Event &e) { if (!e.note(0)) e.hide(1, 2); }
void crowdAppears(Event &e) { if (e.walked() && e.first(0)) e.appear(1, 2); }
void groupAppears(Event &e) { if (e.moved() && e.first(0)) e.appear(1, 2); }
void ambush(Event &e) {
    if (!e.walked() || !e.first(0)) return;
    u16 at = e.number(1);
    e.each(2, 3, [&](Creature &c) {
        c.flags &= ~Free;
        c.action = 0;
        c.facing = 3;
        c.place = place(e.codeWord(at));
        at += 2;
    });
}
void twoStages(Event &e) {
    if (!e.press()) return;
    u8 &done = e.note(0);
    if (!(done & 4)) {
        if (done & 1) { e.press(); return; }
        done |= 1;
        e.sound(1);
        wakes(e, 2);
        wakes(e, 3);
    } else {
        if (done & 2) { e.press(); return; }
        done |= 2;
        e.sound(4);
        e.open(5);
    }
}
void wakesTwo(Event &e) {
    if (e.note(0) || !e.press()) return;
    e.note(0) = 1;
    e.sound(1);
    wakes(e, 2);
    wakes(e, 3);
}
void guestAppears(Event &e) {
    if (e.note(0) || e.whose() == 2 || e.whose() == 3) return;
    Creature &c = e.creature(1);
    c.flags &= ~Free;
    if (e.whose() == 1) c.kind = e.small(2);
}
void rollsTwo(Event &e) {
    if (e.leaping() || e.height() != Free1) return;
    e.become(0);
    e.sound(1);
    e.creature(2).program = e.creature(3).program = 11;
}
void rollsTwoSoundLate(Event &e) {
    if (e.leaping() || e.height() != Free1) return;
    e.creature(0).program = e.creature(1).program = 11;
    e.become(2);
    e.sound(3);
}
void rollsOthers(Event &e) {
    if (e.height() != Free1) return;
    e.become(0);
    e.sound(1);
    e.creature(2).program = e.creature(3).program = 12;
}
void rollsFour(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    for (int who : {2, 3, 4, 5}) e.creature(who).program = 11;
}
void removesFour(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    for (int who : {2, 3, 4, 5}) e.creature(who).flags |= Free;
    e.g.quakeTime = 0;
}
void setsNoteSinking(Event &e) { if (!e.sink(0)) return; e.sound(1); e.note(2) = e.small(3); }
void removesOne(Event &e) { if (!e.sink(0)) return; e.sound(1); e.creature(2).flags |= Free; e.g.quakeTime = 0; }
void rollsAndCloses(Event &e) {
    if (!e.sink(0)) return;
    e.sound(1);
    e.creature(2).program = 11;
    e.close(3);
}
}
