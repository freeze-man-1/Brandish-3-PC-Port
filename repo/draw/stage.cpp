// Scenes of the maps: a list of commands moves creatures about, step by step, while the game's picture goes on. Also small scenes
// that MAIN plays itself, and the box as it is opened.
#include "painter.h"
#include "../rules/team.h"
#include <cstdlib>
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    BoxAreas = 0x6FF6,
};
enum Original : u16 { Creatures = 0x95D0, StepOver = 0x7586, Advance = 0x9320, TurnBy = 0x71DC, Glide = 0x9470, Explore = 0x76E8, MoveDoor = 0x7627, Talk = 0x7E4A };
enum GoOn : u16 { BoxInput = 0x8752, BoxDone = 0x8A7D, BoxClosed = way::BackTwice, BoxAndHeroGone = way::Back, SceneDone = 0x8201, DoorSceneDone = 0x818E, Scene = 0xC700 };
// while somebody is on the way in a scene, his drop is the number of moves left and their way
u8 &movesLeft(state::Creature &c) { return reinterpret_cast<u8 *>(&c.drop)[0]; }
u8 &moveWay(state::Creature &c) { return reinterpret_cast<u8 *>(&c.drop)[1]; }
constexpr u8 EndOfScene = 0xFF, EndOfCommands = 0x80, FirstCommand = 0x20;
constexpr u16 LastCreature = 0x1164;
}

Registers Painter::callWith(u16 routine, int al, u16 creature) {
    Registers r = forCall(al < 0 ? 0 : u16(al));
    r.si = creature;
    if (al < 0) r.carry = Registers::AnyArguments;
    host->call(routine, r);
    return r;
}

// ---- scenes of the maps

// Commands up to the end of this step, then everybody who is on the way moves on.
void Painter::stageStep(u16 &at, u16 who) {
    const auto byte = [&] { return b(at++); };
    const auto number = [&] { const u16 v = w(at); at = u16(at + 2); return v; };
    const auto start = [&](u8 way) { state::Creature &c = creatureAt(who); c.condition |= 1; moveWay(c) = way; movesLeft(c) = byte(); };
    if (course.pauseSteps != 1) course.pauseSteps--;
    else
        for (u8 c = byte(); c != EndOfCommands; c = byte()) {
            if (c < FirstCommand || c > 0x80) { who = u16(at::Creatures + c * at::CreatureSize); continue; }
            switch (c) {
            case 0x20: start(0); break;        // forward, back, right, left
            case 0x21: start(0xFF); break;
            case 0x22: start(1); break;
            case 0x23: start(2); break;
            case 0x24: callWith(TurnBy, 0xFF, who); break;
            case 0x25: callWith(TurnBy, 1, who); break;
            case 0x26: creatureAt(who).picture = byte(); break;
            case 0x27:
                creatureAt(who).target = creatureAt(who).place = state::Place::of(number());
                callWith(Explore, -1, who);
                break;
            case 0x28: creatureAt(who).flags |= 0x80; break;     // away, and there again
            case 0x29: creatureAt(who).flags &= 0x7F; break;
            case 0x2A: console.counter = byte(); break;
            case 0x2B: course.pauseSteps = byte(); break;
            case 0x2C: callWith(Glide, 0, who); callWith(Glide, 0, who); break;
            case 0x2D: {
                Registers r = forCall(byte());
                r.dx = number();
                host->call(MoveDoor, r);
                break;
            }
            case 0x2E: message(number()); break;
            case 0x2F: {
                creatureAt(who).drop = number();
                Registers r = forCall(0);
                r.bx = who;
                r.carry = Registers::AnyArguments;
                host->call(Talk, r);
                break;
            }
            case 0x30: music(byte(), 0); break;
            case 0x31: fadeMusic(byte()); break;
            case 0x32: { const u8 weight = byte(); sound(word(byte(), weight)); break; }
            case 0x33: creatureAt(who).facing = byte(); break;
            }
        }
    for (u16 c = LastCreature; c >= at::Creatures; c = u16(c - at::CreatureSize)) {
        state::Creature &one = creatureAt(c);
        if (!(one.condition & 1)) continue;
        const u8 way = moveWay(one);
        if (c == at::Creatures) callWith(Advance, way, c);
        else if (--one.wait & 0x80) {
            one.wait = one.pace;
            one.picture ^= 1;
            callWith(Advance, way, c);
        }
        if (!--movesLeft(one)) one.condition &= 0xFE;
    }
    if (course.heroFlies) creatures[0].picture = 0x3F;
}
void Painter::playMoves(u16 commands, u16 creature) {
    course.pauseSteps = 1;
    while (b(commands) != EndOfScene || course.pauseSteps != 1) {
        console.counter = 6;
        callWith(Creatures, -1, commands);
        stageStep(commands, creature);             // each step begins with the one the caller had
        callWith(StepOver, -1, commands);
        course.tick++;
        moveWater();
        frameBelow(18);
        host->until(Wait::Counter, [&] { return !console.counter; });
    }
}
void Painter::speaker(u8 number, u16 name) {
    hidePointer();
    closeCover(2);
    darken(0x000F);
    portrait(number, name);
}

// ---- scenes of the monsters' own programs

// The program at C700 reads its description at CS:SI, which the map has set. It stays as long as the player likes, so nothing of ours
// waits for it: the original calls it, and comes back into the second piece.
void Painter::monsterScene(Registers r) {
    fadeMusic(4);
    monsterProgram(0);
    const u16 before = stack;
    pushAll(r);
    r.al(0);
    goOnWith(Scene, SceneDone, &r, u16(before - pushed));
}
void Painter::sceneOver() {
    frameBelow(2);
    console.fadeStep = 8;
    fadeIn();
    monsterProgram(floor.monsters);
}
void Painter::monsterSceneDone() {
    sceneOver();
    creatures[0].picture = 0;
    console.messageStays = 0;
}
// The hero goes three steps through a door, plays, and comes back.
void Painter::throughDoor(u8 down, u8 right) {
    console.walkCounter = 6;
    const u16 place = creatures[0].place.number();
    creatures[0].place = state::Place::of(word(u8(low(place) + right), u8(high(place) + down)));
    creatures[0].picture = (creatures[0].picture + 1) & 3;
    frameBelow(4);
    host->until(Wait::Walking, [&] { return !console.walkCounter; });
}
void Painter::doorScene(Registers r) {
    const Registers start = r;
    fadeMusic(4);
    monsterProgram(0);
    const u16 door = course.aheadSquare;
    course.squareBefore = ground(u16(high(door) * 32 + low(door))) & 0xFC;
    groundAt(door, 0x48);
    const u16 way = w(u16(0x70F6 + (creatures[0].facing & 3) * 2)), before = creatures[0].place.number(), sp = stack;
    pushAll(start);
    stack = u16(sp - pushed);
    for (int i = 0; i < 3; i++) throughDoor(high(way), low(way));
    r.dx = creatures[0].place.number();
    r.cx = way;
    r.ax = r.dx;
    r.al(creatures[0].picture);
    creatures[0].place = state::Place::of(before);
    goOnWith(Scene, DoorSceneDone, &r);
}
void Painter::doorSceneDone(Registers r) {     // DX the place behind the door, CX the way
    creatures[0].place = state::Place::of(r.dx);
    creatures[0].facing ^= 2;
    sceneOver();
    const u8 down = u8(-high(r.cx)), right = u8(-low(r.cx));
    throughDoor(down, right);
    throughDoor(down, right);
    groundAt(course.aheadSquare, course.squareBefore);
    sound(0x1107);
    throughDoor(down, right);
    creatures[0].picture = 0;
    console.messageStays = 0;
}

void Painter::returnAll(u16 at, int carry) {
    Registers r = forCall(w(at + 14));
    r.di = w(at); r.si = w(at + 2); r.bp = w(at + 4); r.bx = w(at + 8); r.dx = w(at + 10); r.cx = w(at + 12);
    r.carry = carry;
    host->leave(w(at + 16), u16(at + 18), &r);
    std::abort();
}

// ---- a box is opened. It is one of the hero's things; whoever used it does not go on, but the one who called that one

void Painter::openBox(u8 kind, Registers r) {
    r.al(kind);
    named(w(u16(r.bp + 8))) += 4;                // shown open
    inventory();
    hidePointer();
    course.windowOpen = 1;
    items.hand.box = kind;
    items.hand.boxAt = u16(at::Boxes + 0x30 * (kind <= 3 ? kind : 0));
    closeCover(5);
    setArea(BoxAreas);
    console.onePageOnly = 0xFFFF;
    coverView(0x0100);
    for (u16 &seen : items.boxSeen) seen = 0xFFFE;
    boxContents();
    openCover(5);
    showPointer();
    pushAll(r);
    goOnWith(BoxInput, BoxDone, nullptr, u16(stack - pushed));
}
u16 Painter::closeBox() {
    static constexpr u8 FirstFull = 0x65, LastFull = 0x68;
    hidePointer();
    console.onePageOnly = 0;
    closeCover(5);
    for (int i = 0; i < 0x15; i++) {
        u8 &thing = items.own[i].item;
        if (thing >= FirstFull && thing <= LastFull) thing = u8(thing - 4);
    }
    inventory();
    course.windowOpen = 0;
    if (shop.openBox) return BoxAndHeroGone;
    setArea(at::GameAreas);
    frameBelow(2);
    openCover(5);
    showPointer();
    return BoxClosed;
}

// ---- start of the game

void Painter::prepareScreen() {
    console.brightness = 0;
    waitFrame(Wait::StartFrame);
    clear();
    clearText(0);
    course.textColour = 7;
    setArea(at::GameAreas);
    memset(own.tileKinds, 1, sizeof own.tileKinds);
    own.forgetMaps();
    own.forgetView();
    memset(own.modes, 0xFF, 12);
    course.overlayOn = 0;
    for (int i = 0; i < 0x1E4; i++) w(u16(at::Overlay + i * 2)) = 0x00FF;
    course.heroFlies = course.combo = course.dodge = 0;
    choosePointer(0);
    w(at::MusicAt) = 0xD4FA;
    w(at::MusicWords) = 0x0E00;
}
void Painter::beginGame() {
    b(at::StateFrom) = b(at::SlotInUse);
    b(at::StateTo) = 0;
    copyHero();
    ownCharacters(0);
    thingShapes();
    effectShapes();
    picture(0x0A, 0);
    copyPages();
    keepMarkers();
    b(at::QuickSlot) = 0;
    loadHero();
    clocksOf(story, course, false);
}
void Painter::beginPlay() {
    modes();
    darken(0x000F);
    frameBelow(2);
    frameBelow(2);
    console.cycleOff = 0;
    callWith(Explore, -1, at::Creatures);
    console.fadeStep = 8;
    fadeIn();
    movePointer(0x138, 0xE0);
    console.pointerHidden = 0;
}
void Painter::movePointer(u16 x, u16 y) {      // within its limits
    const auto within = [&](u16 v, u16 from, u16 to) { return short(v) < short(from) ? from : short(v) > short(to) ? to : v; };
    const bool held = s.held();
    s.hold();
    console.pointerX = within(x, console.pointerLimits[0], console.pointerLimits[2]);
    console.pointerY = within(y, console.pointerLimits[1], console.pointerLimits[3]);
    if (!held) s.release();
}

// ---- what single maps draw by themselves

// Three pictures out of long strips, each one when it has moved.
void Painter::slidingPictures() {
    enum : u8 { Steps = 0x02, What = 0x10, Moved = 0x04, Drawn = 0x0A };      // notes of the map
    enum : u8 { Pictures = 1, Flicker = 2, Flip = 0x10 };
    constexpr u16 Lines = 96, Bytes = 4, Strip = 0x3480, Plane = 0x1180;
    if (course.scene != 1) return;
    note(Steps) = 10;
    const u8 what = floor.notes[What];
    if (what & Pictures) {
        const u8 *const strips = segment(w(at::SegmentC));
        for (u16 i = 0; i < 3; i++) {
            const u16 now = note(u8(Moved + i * 2));
            if (now == note(u8(Drawn + i * 2))) continue;
            note(u8(Drawn + i * 2)) = now;
            const u8 *from = strips + u16((now & 0x3FF) * Bytes + i * Strip);
            for (const auto plane : {Screen::Blue, Screen::Red, Screen::Green}) {
                for (u16 y = 0; y < Lines; y++) s.put(plane, u16(0x25A0 + i * 6 + y * Screen::Line), from + y * Bytes, Bytes);
                from += Plane;
            }
        }
    }
    if (what & Flicker) console.allColours[0] = console.allColours[1] = console.allColours[2] = (console.allColours[0] + 1) & 3;
    if (what & Flip) {
        floor.notes[What] &= u8(~Flip);
        flipShown();
    }
}
void Painter::shipInWindow() {
    constexpr u16 Places = 0xC257, Words = 5, Lines = 106;
    const u8 hero = rules::team::whose(self.program);
    const u16 at = u16(Places + (hero < 4 ? hero : 0) * 2);
    keep(word(code(at), code(at + 1)), Words, Lines);
    putPicture(w(at::BufferSegment), 6, 0x3721, Words, Lines);
    block({0x90, 0x11B, 0x1DF, 0x18A}, 0, 0x0F);
}
// The time that is left, on both pages.
void Painter::clockOfMap() {
    enum : u16 { Text = 0x22C4, Place = 0x75B7 };
    if (console.pointerX < 0x188 || console.pointerX > 0x1E0 || console.pointerY <= 0x150) console.pointerLeft = 1;
    hidePointer();
    pen(0);
    for (int page = 0; page < 2; page++) {
        flipDrawn();
        for (u16 y = 0; y < 16; y++) s.fill(Screen::Blue, u16(Place - 1 + y * Screen::Line), 0xFF, 6);
    }
    penDone();
    print(Text, Place);
    showPointer();
    console.pointerLeft = 0;
}
// The game is won.
void Painter::toTheEnding() {
    constexpr u8 Endings = 4;
    hidePointer();
    clearText(0);
    clear();
    self.program = rules::team::whose(self.program);          // the ending is his with whom the game began
    u8 *const resident = segment(word(code(0), code(1)));
    code(0x0A) = resident[0x0A] = Endings;
    code(0x0B) = resident[0x0B] = 0;
    host->leave(0x1432, stack);
    std::abort();
}
}
