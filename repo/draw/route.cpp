// The way the hero finds by himself to a square that was clicked on the map; and the spell that takes him there at once.
#include "painter.h"
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    QueueBytes = 0x40,
    SwitchAreas = 0x6FE2,
    FoundWay = 0xB300, WayWalked = 0xB500,     // in the code segment: one byte for each leg: direction, steps; F0 ends it
    MapTrap = 0xB71E, MapBlocks = 0xB724, MapScene = 0xB727, GameLoop = 0x13DA,
};
enum GoOn : u16 { RouteAgain = 0xA450, RouteFound = way::NoCarry, RouteGivenUp = way::WithCarry, LeapAgain = 0x8F5E, LeapDone = way::NoCarry };       // see options.cpp
enum Text : u16 { AskSquare = 0x7778, NoWay = 0x779F, NotMarked = 0x772B, NotThere = 0x773A, AskLeap = 0x7720, NotEnough = 0x736A };
enum Square : u8 { Free = 0x80, Closed = 0x40, Leap = 0x90, Leaping = 0x10, Goal = 0x20, Kind = 0x10 };     // below 20h: found, bits 0-1 the way there
enum Option : u8 { OverTraps = 2, ThroughMonsters = 4, ThroughDoors = 8 };
constexpr u8 Doors[] = {0x24, 0x25}, EndOfWay = 0xF0, MostSteps = 0x0F;
constexpr int Side = 32, MostTurns = 100000;
}

// Which square of the map lies under the pointer. false: none that he knows.
bool Painter::squareOnMap(u8 area, u16 &square) {
    const bool whole = area == 2;
    const u8 mark = whole ? markOfWholeMap() : markOfSmallMap();
    u16 text = NotMarked;
    if (mark & 0x80) {
        if ((mark & 0x7F) >= 0x10) return false;
        if (whole) square = word(u8(u16(console.readY - 0x48) >> 3), u8(u16(console.readX - 0xC0) >> 3));
        else {
            const u16 y = u16(console.readY - 0x100);
            const u8 x = u8(u8(low(console.readX) - 8) >> 3);
            const u16 at = u16(x * Side + (low(y) >> 3) + course.mapCorner);
            square = word(u8(at % Side), u8(at / Side));
        }
        const u8 height = ground(u16(high(square) * Side + low(square))) >> 2;
        if (height < course.walkHeight) return true;
        text = NotThere;
    }
    message(text);
    sound(0x2400);
    waitCounter(0x28);
    return false;
}

// Every square once: free, a trap he may leap over, or not to be entered.
void Painter::squaresForWay(Registers r) {
    const u16 hero = course.mapRedraw;         // his arrow hides the square below it
    const u8 arrow = this->seen(hero);
    if (hero != 0xFFFF) this->seen(hero) = course.mapUnder;
    r.es = w(at::BufferSegment);
    r.bx = at::saved::Ground;                  // (whoever is asked may look at them)
    r.si = at::saved::HeroMap;
    r.di = 0;
    for (r.cx = 0x400; r.cx; r.cx--) {
        const u8 seen = floor.seen[r.di];
        u8 as = Closed;
        r.ax = word(seen, Closed);
        if (seen & 0x80) {                     // he knows it
            r.ax = word(floor.ground[r.di] >> 2, Free);
            const u16 before = r.ax;
            host->call(MapTrap, r);
            const bool trap = r.carry;
            r.ax = before;
            if (trap) as = course.trapsAs;
            else {
                host->call(MapBlocks, r);
                const u8 height = r.al();
                as = r.ah();
                if (r.carry || height >= course.flyHeight) {
                    const bool door = height == Doors[0] || height == Doors[1];
                    if (!door || !(self.options & ThroughDoors)) as >>= 1;
                } else if (height >= course.walkHeight) as = course.trapsAs;
            }
        }
        segment(r.es)[r.di++] = as;
        r.bx++;
        r.si++;
    }
    if (course.mapRedraw != 0xFFFF) this->seen(course.mapRedraw) = arrow;
}

// From the goal outwards, square after square; each one remembers the way it was reached.
// Two traps side by side can keep the original busy for ever (its own fault: the game stands still). Here that ends: false.
bool Painter::spreadWay(u16 goal) {
    u8 *const map = segment(w(at::BufferSegment));
    course.wayQueueIn = course.wayQueueOut = course.wayQueued = 0;
    struct Way { u8 number; int by; };
    static constexpr Way Left{2, -1}, Down{3, Side}, Right{0, 1}, Up{1, -Side};
    u8 y = high(goal), x = low(goal);
    const auto cell = [](u8 row, u8 column) { return u16(row * Side + static_cast<signed char>(column)); };
    u16 at = cell(y, x);
    map[at] = Goal;
    const auto enter = [&](Way way) {
        const u16 to = u16(at + way.by);
        if (map[to] & Kind) {                  // to leap the square behind has to be free
            const u8 behind = map[u16(to + way.by)];
            if (!(behind & 0x80) || behind & Kind) return;
        }
        course.wayQueued += 1;
        map[to] = u8((map[to] & Kind) | way.number);
        const u16 slot = course.wayQueueIn;
        const u8 ny = u8(y + (way.number == 3) - (way.number == 1)), nx = u8(x + (way.number == 0) - (way.number == 2));
        w(u16(at::TextsAt + slot)) = word(nx, ny);
        course.wayQueueIn = slot + 2 < QueueBytes ? u16(slot + 2) : 0;
    };
    for (int turn = 0; turn < MostTurns; turn++) {
        const bool leaping = map[at] & Leaping;
        const auto look = [&](Way way, bool there, bool behindThere) {
            if (!there) return;
            const u8 next = map[u16(at + way.by)];
            if (!(next & 0x90)) return;
            if (leaping && next & 0x80) {      // he comes out of a leap: straight on only
                const u8 from = map[u16(at - way.by)];
                if (!behindThere || from & 0x80 || from & 0x50) return;
            }
            enter(way);
        };
        look(Left, x != 0, x < Side);
        look(Down, y < Side, y != 0);
        look(Right, x < Side, x != 0);
        look(Up, y != 0, y < Side);
        course.wayQueued = u16(course.wayQueued - 1);
        if (course.wayQueued & 0x8000) return true;
        const u16 slot = course.wayQueueOut, square = w(u16(at::TextsAt + slot));
        course.wayQueueOut = slot + 2 < QueueBytes ? u16(slot + 2) : 0;
        y = high(square);
        x = low(square);
        at = cell(y, x);
    }
    return false;
}

// Back from a creature's square to the goal, as legs of up to 15 steps.
void Painter::writeWay(u16 creature) {
    const u8 *const map = segment(w(at::BufferSegment));
    const u16 place = u16(creatureAt(creature).place.number() >> 2);
    u16 at = u16(high(place) * Side + low(place)), to = FoundWay;
    u8 direction = 0, steps = 0;
    const auto leg = [&] { code(to) = u8(direction << 4 | steps); to++; };
    if (map[at] < Goal) {
        direction = map[at] & 3;
        steps = 1;
        for (int all = 0;; all++) {
            if (all > Side * Side) { to = FoundWay; steps = 0; break; }       // round and round, see spreadWay: no way
            at = u16(direction == 0 ? at - 1 : direction == 1 ? at + Side : direction == 2 ? at + 1 : at - Side);
            const u8 here = map[at];
            if (here >= Goal) break;
            const bool on = here & Leaping || (here & 3) == direction;
            if (on && steps < MostSteps) { steps++; continue; }
            leg();
            steps = 1;
            if (!on) direction = here & 3;
        }
        if (steps) leg();
    }
    code(to) = EndOfWay;
}

void Painter::planRoute(const Registers &r) {
    hidePointer();
    closeCover(4);
    mapScreen();
    window({0xBF, 0x2F, 0x1C0, 0x40});
    routeSwitches();
    setArea(at::MapAreas);
    setArea(SwitchAreas);
    openCover(4);
    showPointer();
    message(AskSquare);
    pushAll(r);
    host->leave(RouteAgain, u16(stack - pushed));
}
// One look at the pointer; the place where the original goes on.
u16 Painter::routeLook(const Registers &r) {
    const Pointer p = readPointer();
    if (p.still()) return RouteAgain;
    if (p.buttons & 2) { clearMessage(); return RouteGivenUp; }
    if (!(p.buttons & 1)) return RouteAgain;
    if (p.area >= 3 && p.area <= 5) {
        self.options ^= u8(p.area == 3 ? OverTraps : p.area == 4 ? ThroughMonsters : ThroughDoors);
        routeSwitches();
    }
    if (p.area != 2 && p.area != 0x13) return RouteAgain;
    u16 square = r.dx;
    if (squareOnMap(p.area, square)) {
        course.trapsAs = self.options & OverTraps ? Leap : Free;
        Registers now = forCall(0);
        now.dx = square;
        now.bp = r.bp;
        squaresForWay(now);
        spreadWay(square);
        writeWay(at::Creatures);
        if (code(FoundWay) != EndOfWay) {
            course.onHisWay = 1;
            course.way = WayWalked;
            course.wayLegs = 1;
            for (int i = 0; i < 0x200; i++) code(u16(WayWalked + i)) = code(u16(FoundWay + i));
            clearMessage();
            return RouteFound;
        }
        message(NoWay);
        sound(0x2400);
        waitCounter(0x28);
    }
    message(AskSquare);
    return RouteAgain;
}
void Painter::showMapForChoice() {             // A500
    hidePointer();
    closeCover(4);
    mapScreen();
    setArea(at::MapAreas);
    openCover(4);
    showPointer();
}

// The spell needs all the magic there is.
void Painter::leapSpell(const Registers &r) {
    const auto end = [&](u16 place) { pushAll(r); host->leave(place, u16(stack - pushed)); };       // last: whoever waits before needs the stack
    if (const state::Creature &c = creatureAt(r.si); c.magic != c.magicMax) {
        message(NotEnough);
        sound(0x2405);
        end(LeapDone);
    }
    sound(0x0F05);
    flash(1);
    showMapForChoice();
    message(AskLeap);
    end(LeapAgain);
}
bool Painter::leapLook(const Registers &r) {
    const Pointer p = readPointer();
    if (p.still() || !p.pressed()) return true;
    if (!(p.buttons & 2)) {
        if (p.area != 2 && p.area != 0x13) return true;
        u16 square = r.dx;
        bool there = squareOnMap(p.area, square);
        if (there) {
            Registers q = forCall(3);
            q.dx = square;
            q.si = r.si;
            q.bp = r.bp;
            host->call(MapScene, q);
            square = q.dx;
            if (q.carry) {
                message(NotThere);
                sound(0x2400);
                waitCounter(0x28);
                there = false;
            }
        }
        if (!there) { message(AskLeap); return true; }
        course.stairsFacing = creatures[0].facing;
        course.stairsPlace = u16(square * 4);
        course.stairsTaken = 1;
        self.step = 4;
        creatures[0].action = u8((creatures[0].action & 0xC0) | 0x20);
        creatures[0].magic = 0;
    }
    hidePointer();
    setArea(at::GameAreas);
    closeCover(4);
    frameBelow(2);
    frameBelow(2);
    clearMessage();
    openCover(4);
    showPointer();
    return false;
}

// With two keys held while loading, a page of text comes and then the player leaps where he likes, for the price of a level.
void Painter::leapAfterLoading(const Registers &r) {
    constexpr u16 FirstText = 0x100, WhereTo = 0x7753, LosesLevel = 0x90C4;
    constexpr int Lines = 11;
    w(at::MemberTexts + 4) = 0x3030;
    service(4, w(at::PictureSegment), at::ArchiveMain, at::MemberTexts, 0, 0);
    const u8 *const texts = segment(w(at::PictureSegment));
    u16 from = word(texts[FirstText], texts[FirstText + 1]), to = at::TextsAt;
    do while ((b(to++) = texts[from++])) {} while (texts[from]);
    hidePointer();
    clearMessage();
    darken(0x000F);
    u16 text = at::TextsAt, line = 0x1414;
    for (int i = 0; i < Lines; i++, line += 0x640) text = print(text, line).next;
    showPointer();
    const auto click = [&] {
        for (;;) {
            host->wait(Wait::Click);
            const Pointer p = readPointer();
            if (!p.still() && p.pressed()) return p;
        }
    };
    const auto leave = [&] {
        frameOfGame();
        frameOfGame();
        clearMessage();
        setArea(at::GameAreas);
        host->leave(GameLoop, stack);
    };
    if (click().buttons & 2) leave();
    flash(1);
    showMapForChoice();
    for (;;) {
        message(WhereTo);
        Pointer p;
        do p = click(); while (!(p.buttons & 2) && p.area != 2 && p.area != 0x13);
        if (p.buttons & 2) leave();
        u16 square = r.dx;
        if (!squareOnMap(p.area, square)) continue;
        Registers q = forCall(3);
        q.dx = square;
        q.si = r.si;
        q.bp = r.bp;
        host->call(MapScene, q);
        if (q.carry) {
            message(NotThere);
            sound(0x2400);
            waitCounter(0x28);
            continue;
        }
        course.stairsFacing = creatures[0].facing;
        course.stairsPlace = u16(q.dx * 4);
        course.stairsTaken = 1;
        pushAll(r);
        host->leave(LosesLevel, u16(stack - pushed));
    }
}
void Painter::leapAfterLoadingDone() {
    allGauges();
    frameOfGame();
    frameOfGame();
    clearMessage();
    setArea(at::GameAreas);
    host->leave(GameLoop, u16(stack + pushed));
}
}
