// From one map to the next, and the box with things that the hero carries about with the pointer.
#include "layers.h"
#include "painter.h"
#include <cstdlib>
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    RingBroke = 0x76F4, StoneAndStaff = 0x76D1, OneLeft = 0x76B6,
};
enum GoOn : u16 { CarryAgain = 0x840E };        // see options.cpp
enum Original : u16 { Explore = 0x76E8, Loop = 0x13DA, StoryGoesOn = 0x8FF8, MapScene = 0xB727, ThingsWorn = 0xD702 };
constexpr u16 Nothing = 0xFFFF;
constexpr u8 NoScene = 0xFF, SilentScene = 0x63, MostOfAKind = 100;
}

void Painter::fadeIn() {
    for (;;) {
        console.counter = 1;
        const int next = console.brightness + console.fadeStep;
        if (next > 0xFF) break;
        console.brightness = u8(next);
        host->until(Wait::Counter, [&] { return !console.counter; });
    }
    console.brightness = 0xFF;
    console.coloursChanged++;
}
Painter::Pointer Painter::waitForClick() {
    for (;;) {
        host->wait(Wait::Click);
        const Pointer p = readPointer();
        if (!p.still() && p.pressed()) return p;
    }
}

// ---- maps

// Creatures of the hero's own: all are free again.
void Painter::freeCompanions() {
    const bool second = self.program == 2;
    for (int i = 0; i < (second ? 0x10 : 0x12); i++) creatureAt(u16((second ? at::Effects : at::Companions) + i * at::CreatureSize)).flags |= 0x80;
}
void Painter::groundAt(u16 place, u8 picture) {
    u8 &square = ground(u16(high(place) * 32 + low(place)));
    square = u8((square & 3) | picture);
}
// A door that is just moving when the hero leaves is shut or open at once.
void Painter::finishDoor(int number) {
    u16 &door = course.doors.square[number];
    u8 &kind = course.doors.how[number];
    const u16 pictures = u16(at::DoorFrames + (kind & 0xC0 ? kind & 0x80 ? kind & 0x40 ? 8 : 0x0C : 4 : 0));
    groundAt(door, b(u16(pictures + 3)));
    kind = 0;
    door = 0;
}
// The map may show a scene between; it tells with the carry.
void Painter::leaveMap(u8 to) {
    course.scene = NoScene;
    Registers r = forCall(word(NoScene, to));
    host->call(MapScene, r);
    if (!r.carry) return closeCover(0);
    course.scene = r.al();
    console.cycleOff = 1;
    fadeMusic(2);
    console.frameTimer = 180;
    console.fadeStep = 4;
    fadeOut();
}
void Painter::sceneBetween() {
    if (course.scene == NoScene || course.scene == SilentScene) return;
    dropMessage();
    console.onePageOnly = 1;
    clear();
    host->until(Wait::FramesOver, [&] { return !console.frameTimer; });
    const u8 tune = course.musicOfScene;
    course.musicOfScene = 2;
    music(tune, 0);
    talkPicture(0x8219, course.scene);
    putPlanes(w(at::PictureSegment), 0, 0x1912);
    Registers r = forCall(1);
    host->call(MapScene, r);
    newColours(at::SceneColours);
    console.fadeStep = 4;
    fadeIn();
    r = forCall(2);
    host->call(MapScene, r);
    waitForClick();
    fadeMusic(2);
    console.fadeStep = 8;
    fadeOut();
    course.tinted = 0;
    newColours(at::MapColours);
    copyPages();
    console.onePageOnly = 0;
    console.cycleOff = 0;
}
void Painter::showMap() {
    if (course.scene == NoScene) {
        stack -= 2;
        showView(0);
        stack += 2;
        return;
    }
    frameBelow(18);
    console.fadeStep = 4;
    fadeIn();
    course.scene = NoScene;
}
void Painter::changeMap(u8 map, u8 facing, u16 place) {
    hidePointer();
    course.overlayOn = course.tinted = 0;
    leaveMap(map);
    const u8 fallen = course.plate.stage;
    course.plate.stage = 0;
    if (fallen) groundAt(course.plate.square, 0x34);
    for (int i = 0; i < 6; i++) if (course.doors.square[i]) finishDoor(i);
    heroOffMap();
    b(at::QuickSlot) = 0;
    storeMap();
    creatures[0].facing = facing;
    creatures[0].target = state::Place::of(place);
    const state::Place before = creatures[0].place;            // the place is saved as the new one, but stays the old one until the map is there
    creatures[0].place = state::Place::of(place);
    self.map = map;
    storeHero();
    creatures[0].place = before;
    onBothPages([&] { block({8, 0x100, 0x8F, 0x187}, 7); });
    sceneBetween();
    creatures[0].place = state::Place::of(place);
    enterMap(map);
    newColours(at::MapColours);
    playMap();
}
void Painter::playMap() {
    own.forgetMaps();
    own.forgetView();
    course.plate.stage = 0;
    memset(course.doors.square, 0, sizeof course.doors.square);
    freeCompanions();
    setArea(at::GameAreas);
    Registers r = forCall(0);
    r.si = at::Creatures;
    host->call(Explore, r);
    showMap();
    forgetTarget();
    showPointer();
    console.stepTimer = 120;
    const u16 after = u16(stack + 2);          // whoever called is forgotten
    if (!course.loadedByScroll) host->leave(Loop, after);
    course.loadedByScroll = 0;
    host->leave(StoryGoesOn, after);
    std::abort();                              // never reached
}

// ---- things in the hand

void Painter::flashMessage(u16 text) {
    flash(1);
    console.onePageOnly = 0;
    message(text);
    console.onePageOnly = 1;
}
// Too many of one kind of ring: something happens at once.
void Painter::ringBreaks(u8 ring) {
    u8 noise = ring == 0x46 ? 0x0B : ring == 0x47 ? 0x0D : ring == 0x48 ? 0x0C : 0x0F;
    if (ring < 0x46 || ring > 0x4B || ring == 0x49) {
        creatures[0].state |= 0x20;
        self.guardTime = u8(self.guardTime > 0xFF - 0x78 ? 0xFF : self.guardTime + 0x78);
    }
    sound(word(2, noise));
    flashMessage(RingBroke);
}
u16 Painter::slotOfArea(u8 area) {             // 21 slots of the hero's; in a box the last twelve are those of the box
    u8 n = u8(area - 0x80);
    if (n >= 0x15 && items.hand.box) n = u8(n + (items.hand.box == 1 ? 0x0C : items.hand.box == 2 ? 0x18 : 0x24));
    return u16(at::LeftHand + n * 4);
}
// Puts what is in one slot into another. false: it cannot be.
bool Painter::putThing(u16 from, u16 to) {
    u8 *const a = &named(from), *const c = &named(to);
    const auto taken = [&] { namedPair(from) = Nothing; namedPair(from + 2) = Nothing; };
    const auto together = [&] {                // up to 100 of a kind lie in one place
        const u8 sum = u8(a[1] + c[1]);
        c[1] = sum > MostOfAKind ? MostOfAKind : sum;
        if (sum > MostOfAKind) a[1] = u8(sum - MostOfAKind); else taken();
        return true;
    };
    const bool part = a[0] >= 0x58 && a[0] <= 0x5B;
    if (from != to && part) {                  // two parts that cancel each other out: the larger number is left over
        if (a[0] == c[0]) return together();
        const u8 less = a[0] < c[0] ? a[0] : c[0], more = a[0] < c[0] ? c[0] : a[0];
        if ((less == 0x58 || less == 0x5A) && more == less + 1) {
            if (c[1] == a[1]) {
                taken();
                namedPair(to) = Nothing;
                namedPair(to + 2) = Nothing;
                flashMessage(StoneAndStaff);
                return true;
            }
            if (c[1] > a[1]) c[1] = u8(c[1] - a[1]);
            else namedPair(to) = word(a[0], u8(a[1] - c[1]));
            taken();
            flashMessage(OneLeft);
            return true;
        }
    } else if (from != to && a[0] == c[0]) {
        switch (a[0]) {
        case 0x50: case 0x5C: case 0x5D: case 0x5E: case 0x69: case 0x6A: case 0x6D: return together();
        case 0x46: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x4B: {        // rings add up, now and then one breaks: a rule of the game's
            constexpr u16 Loses = 0xC000;
            u8 sum = u8(c[1] + a[1]);
            bool breaks = false;
            if (random() > Loses && sum >> 3) { sum = u8(sum - (sum >> 3)); breaks = true; }
            if (sum > MostOfAKind) { sum = MostOfAKind; breaks = true; }
            c[1] = sum;
            taken();
            if (breaks) ringBreaks(c[0]);
            return true;
        }
        }
    }
    // Otherwise they change places. The box itself does not go into the box.
    const u8 box = u8(0x61 + items.hand.box), full = u8(box + 4);
    const auto isBox = [&](u8 thing) { return thing == box || thing == full; };
    u16 one = to, other = from;
    if (!isBox(named(from))) { one = from; other = to; }
    if ((isBox(named(from)) || isBox(named(to))) && one >= at::Boxes) return false;
    const auto change = [&] {
        for (int i = 0; i < 4; i += 2) { const u16 v = namedPair(u16(one + i)); namedPair(u16(one + i)) = namedPair(u16(other + i)); namedPair(u16(other + i)) = v; }
        Registers r = forCall(0);
        r.carry = Registers::AnyArguments;
        r.si = one;
        r.bx = other;
        host->call(word(code(ThingsWorn), code(ThingsWorn + 1)), r);
        return !r.carry;
    };
    if (change()) return true;
    change();
    return false;
}
static bool slotThere(u8 area) { return area >= 0x80 && area != 0xA1; }
void Painter::carryThing(const Registers &r) {
    pushAll(r);
    push(console.onePageOnly);
    const u16 below = u16(stack - pushed);
    console.onePageOnly = 1;
    const u16 from = slotThere(r.al()) ? slotOfArea(r.al()) : 0;
    if (!from || namedPair(from) == Nothing) { stack = below; carryOver(); }
    items.hand.thing = namedPair(from);
    items.hand.from = from;
    items.hand.x = Nothing;
    items.hand.y = Nothing;
    hidePointer();
    B3_CARRYING(true);
    host->leave(CarryAgain, below);
}
void Painter::carryOver() {
    B3_CARRYING(false);
    refreshHero();
    console.onePageOnly = w(stack);
    returnAll(u16(stack + 2));
}
// One look; the place where the original goes on.
u16 Painter::carryLook() {
    const Pointer p = readPointer();
    if (!p.still() && p.buttons & 2) {
        bringBackUnderThing();
        showPointer();
        carryOver();
    }
    if (!p.still() && p.pressed() && slotThere(p.area)) {
        if (putThing(items.hand.from, slotOfArea(p.area))) {
            bringBackUnderThing();
            boxContents();
            console.onePageOnly = 0;
            inventory();
            console.onePageOnly = 1;
            showPointer();
            carryOver();
        }
        sound(0x2400);
    }
    const auto within = [](u16 at, u16 most) { const int v = short(u16(at - 12)); return u16((v < 0 ? 0 : v >= most ? most : v) & 0xFFF8); };
    const u16 x = within(console.readX, 0x260), y = within(console.readY, 0x170);
    if (x == items.hand.x && y == items.hand.y) return CarryAgain;
    items.hand.x = x;
    items.hand.y = y;
    bringBackUnderThing();
    keepUnderThing(x, y);
    thingAt(x, y);
    return CarryAgain;
}
}
