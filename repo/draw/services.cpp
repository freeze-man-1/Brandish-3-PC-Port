#include "services.h"
#include <cstring>

namespace draw::service {
namespace {
enum Text : u16 { WrongKey = 0x747C, KeyTurned = 0x72A8, AKey = 0x74A6 };
enum Original : u16 { MapTrap = 0xB71E, MapDeath = 0xB721, WearThing = 0x8908 };
constexpr u8 KeyKind = 0x12;

u16 squareAt(u16 place, int shift) { return u16((high(place) >> shift) * 32 + (low(place) >> shift)); }
void freeOf(Painter &p, Registers &r, u16 first, int count, u16 none) {
    for (int i = 0; i < count; i++) if (p.creatureAt(r.di = u16(first + i * at::CreatureSize)).flags & 0x80) return;
    r.di = none;
}
void way(Painter &p, Registers &r, u8 mask) { r.cx = p.w(u16(at::Steps + (r.al() & mask) * 2)); }
u8 kindOf(Painter &p, u8 thing) { return p.b(u16(at::Items + thing * 16 + 3)); }
}

void groundBelow(Painter &p, Registers &r) { r.bx = squareAt(r.dx, 2); r.ax = p.ground(r.bx); }
void groundOf(Painter &p, Registers &r) { r.ax = p.ground(squareAt(r.dx, 0)); }
void wayOf(Painter &p, Registers &r) { way(p, r, 3); }
void wayOfEight(Painter &p, Registers &r) { way(p, r, 7); }
void record(Painter &, Registers &r) { r.di = u16(at::Items + r.al() * 16); }
void recordOfSlot(Painter &p, Registers &r) {
    r.bx = u16(at::LeftHand + static_cast<signed char>(r.al()) * 4);
    r.ax = p.namedPair(r.bx);
    record(p, r);
}
void freeEffect(Painter &p, Registers &r) { freeOf(p, r, 0x1192, 0x10, 0x1192); }
void freeCreature(Painter &p, Registers &r) { freeOf(p, r, 0x0C00, 0x1D, 0x0C00); }
void freeCompanion(Painter &p, Registers &r) { freeOf(p, r, 0x1136, 2, 0); }
void copyCreature(Painter &p, Registers &r) { p.creatureAt(r.di) = p.creatureAt(r.bx); }
void facingBack(Painter &p, Registers &r) { r.al((p.creatures[0].facing + 2) & 3); }

// Heights 0Ah to 0Ch are holes; the others the map is asked about.
void fallInto(Painter &p, Registers &r) {
    Registers q = r;
    groundBelow(p, q);
    q.ax >>= 2;
    if (q.al() >= 0x0A && q.al() <= 0x0C) {
        q.bx = q.ax;
        p.course.plate.stage = 1;
        p.course.plate.square = u16(p.creatureAt(q.si).place.number() >> 2);
        p.sound(0x1A06);
        p.course.trap.harm = 0x0A;
        p.course.trap.place = 0x0A;
        p.course.trap.map = 0xFFFF;
        q.ax = q.bx;
    }
    p.host->call(MapTrap, q);
    r.carry = q.carry;
    if (!q.carry) return;
    p.course.trap.harm = q.ax == 0xFFFF ? q.dx : 1;
    p.course.trap.place = q.dx;
    p.course.trap.map = q.ax;
}
void mixAreas(Painter &p) {
    if (!(p.creatures[0].condition & 0x10)) return;
    static constexpr u8 Areas[] = {0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x14};
    for (int i = 0; i < 9; i++) p.w(u16(at::Glitter + 4 + i * 6)) = Areas[i];
    for (int i = 0; i < 9; i++) {
        const u16 v = p.random() & 0x0107;
        if (!high(v)) p.w(u16(at::Glitter + 4 + i * 6)) = u16(v + 0x0A);
    }
    p.setArea(at::Glitter);
}
void toggleMode(Painter &p, Registers &r, u8 mode) {
    if (!(r.ah() & 4)) p.panel.button = p.panel.button == mode ? 0 : mode;       // held: nothing new
    p.modes();
}

// In the hands and the bag, then in the boxes that lie there. DL of the original: low bits boxes not looked into yet, high bits those met.
void findThing(Painter &p, Registers &r) {
    const u8 thing = r.al();
    u8 closed = 0x0F, met = 0;
    const auto look = [&](u16 from, int count) {
        r.bx = from;
        for (; count; count--, r.bx = u16(r.bx + 4)) {
            const u8 here = p.named(r.bx);
            if (here == thing) return true;
            if (here >= 0x61 && here <= 0x64 && closed >> (here - 0x61) & 1) met |= u8(1 << (here - 0x61));
        }
        return false;
    };
    r.carry = 0;
    if (look(at::LeftHand, 0x15)) return;
    while (const u8 next = met & closed) {
        int box = 0;
        while (!(next >> box & 1)) box++;
        closed &= u8(~(1 << box));
        if (look(u16(at::Boxes + box * 0x30), 0x0C)) return;
    }
    r.carry = 1;
}

// The list of what lies about: the newest first, what is furthest behind is lost.
void roomOnGround(Painter &p, Registers &r) {
    if (r.di != at::saved::GroundItems) {
        memmove(&p.named(at::saved::GroundItems + at::saved::GroundItemSize), &p.named(at::saved::GroundItems), u16(r.di - at::saved::GroundItems));
        r.di = at::saved::GroundItems;
    }
    p.named(r.di) = 0x80;
}
void dropRecord(Painter &p, Registers &r) {
    const auto stays = [&](u16 at) { return p.b(u16(at::Items + p.named(at) * 16)) & 0x10; };        // things of the story are not lost
    if (!(p.named(at::saved::GroundItems) & 0x80) && stays(at::saved::GroundItems)) {
        u16 other = at::saved::GroundItems + at::saved::GroundItemSize;
        while (!(p.named(other) & 0x80) && stays(other)) other = u16(other + at::saved::GroundItemSize);
        for (int i = 0; i < 4; i += 2) { const u16 v = p.namedPair(u16(other + i)); p.namedPair(u16(other + i)) = p.namedPair(u16(at::saved::GroundItems + i)); p.namedPair(u16(at::saved::GroundItems + i)) = v; }
    }
    memmove(&p.named(at::saved::GroundItems), &p.named(at::saved::GroundItems + at::saved::GroundItemSize), 0xBA);
    r.di = at::saved::LastGroundItem;
    p.named(r.di) = 0x80;
}

void keyTurns(Painter &p, Registers &) { p.message(KeyTurned); p.sound(0x1403); }
void noSuchKey(Painter &p, Registers &) { p.message(WrongKey); }
void isKey(Painter &p, Registers &r) {
    r.carry = kindOf(p, p.named(r.bx)) == KeyKind;
    if (r.carry) p.message(AKey);
}
void keyHole(Painter &p, Registers &r) {
    groundOf(p, r);
    const u8 ground = r.al();
    r.ax = word(ground >> 2, ground);
    r.carry = 0;
    if (r.al() != 0x24) return;
    const u8 thing = p.named(r.bx);
    if (thing == r.cl()) {
        r.al((ground & 3) | 0x94);
        p.groundAt(r.dx, r.al());
        Registers q = r;
        p.host->call(WearThing, q);
        keyTurns(p, r);
        r.carry = 1;
        return;
    }
    r.al(thing);
    record(p, r);
    if (kindOf(p, thing) != KeyKind) return;
    noSuchKey(p, r);
    r.carry = 1;
}
void targetIs(Painter &p, Registers &r) { p.panel.targetFrames = 0x28; p.panel.nextTarget = r.bx; }

// Creature SI has no life left. The one who asked does not go on then.
void dies(Painter &p, Registers &r) {
    state::Creature &c = p.creatureAt(r.si);
    if (c.life || c.state & 0x0C) return;
    r.bx = r.si;
    const u16 hero = p.creatures[0].place.number();
    r.dx = c.place.number();
    const auto distance = [](u8 a, u8 c) { const u8 d = u8(a - c); return u8(d & 0x80 ? -d : d); };
    r.cx = word(u8(low(hero) - low(r.dx)), u8(high(hero) - high(r.dx)));
    r.al(u8(distance(low(hero), low(r.dx)) + distance(high(hero), high(r.dx))));
    if (r.al() <= 0x14) p.sound(0x0A08);
    const u8 state = c.flags |= 0x80;
    const u8 leaves = low(c.leaves);
    if (state & 1 && leaves >= 0x80) {
        r.al(u8(leaves - 0x80));
        p.host->call(MapDeath, r);
    } else if (state & 1) {
        dropRecord(p, r);
        r.ax = c.leaves;
        p.named(r.di) = r.al();
        p.named(u16(r.di + 1)) = r.ah();
        p.named(u16(r.di + 2)) = 0;
        p.named(u16(r.di + 3)) = r.ah();
        r.dx = c.target.number();
        p.namedPair(u16(r.di + 4)) = r.dx;
    } else if (state & 2) {                    // comes back where it began
        c.state = 0;
        c.action &= 0xF8;
        c.life = c.lifeMax;
        c.place = c.target = c.home;
        c.mode |= 2;
        const u8 rest = c.kind;
        c.kind = 0;
        c.picture = 0x3F;
        c.flags &= 0x7E;
        c.magic = word(c.flags, rest);
        c.flags = u8((c.flags | 0x60) & 0xF7);
        c.wait = 0xFA;
    }
    r.carry = Registers::Nobody;
    p.host->leave(p.w(u16(p.stack + 2)), u16(p.stack + 4), &r);
}
}
