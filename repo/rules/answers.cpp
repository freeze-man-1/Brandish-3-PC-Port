// What a map answers when the rest of the game asks it (B727): once in every picture whether colours change, before a fight which
// music the master of this place has, on the way in for the text under the map's name, and where the warp stones do not work.
#include "puzzles.h"

namespace rules {
namespace {
// What is asked, in the register AL; true is the carry flag.
enum : u8 { EveryPicture = 0, Entering = 1, Name = 2, MayWarp = 3, Master = 0x80 };

// Colours of the palette that change by turns: how long each lasts, which one comes next, and `Colours` bytes for each in a list.
struct Cycle { int left, period, stage, stages, list, palette, changed, stride, bytes; };
void copyColours(Event &e, const Cycle &c, u16 stage) {
    std::copy_n(&e.note(c.list) + stage * c.stride, c.bytes, &e.note(c.palette));
    e.note(c.changed)++;
}
bool nextStage(Event &e, const Cycle &c, u16 again) {
    u16 &left = e.wideNote(c.left), &stage = e.wideNote(c.stage);
    if (!(--left & 0x8000)) return false;
    left = e.wideNote(c.period);
    e.asked = u8(left);
    if (++stage >= e.small(c.stages)) stage = again;
    return true;
}
bool cycle(Event &e, const Cycle &c, u16 again = 0) { if (nextStage(e, c, again)) copyColours(e, c, e.wideNote(c.stage)); return false; }

// The music for the first fight with this master; later ones have the usual one.
bool firstFight(Event &e, int master, int known, int song) {
    if (e.kind != e.small(master) || !e.first(known)) return false;
    e.asked = e.small(song);
    return true;
}
bool textUnderName(Event &e, int text, int where) { return e.g.out->stage(Stage::Name, e.number(text), e.number(where)); }
}

bool asks01(Event &e) {
    if (e.asked & Master) { if (e.kind != e.small(0)) return false; e.asked = e.small(1); return true; }
    if (e.asked == Entering) return true;
    const u8 x = e.spot >> 8, y = u8(e.spot);
    return e.asked == MayWarp && x >= e.small(2) && x <= e.small(3) && y >= e.small(4) && y <= e.small(5);
}
bool asks02(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2) || firstFight(e, 3, 4, 5);
    if (e.asked == Name) {
        if (e.note(6) == e.small(7)) return textUnderName(e, 8, 9);
        if (e.note(10) == e.small(11)) return textUnderName(e, 12, 9);
        return e.note(10) < e.small(11);
    }
    return e.asked == Entering;
}
bool asksMaster(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    return e.asked == Name ? textUnderName(e, 3, 4) : e.asked == Entering;
}
bool asks17(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    return e.asked == Name ? textUnderName(e, 3, 4) : e.asked == Entering;
}
bool asks22(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    if (e.asked == Name) return textUnderName(e, 3, 4);
    if (e.asked == MayWarp) return e.note(5) & e.small(6) && !(e.note(7) & e.small(8));
    return e.asked == Entering;
}
bool asks24(Event &e) { return e.asked == Entering || e.asked == MayWarp; }
bool asksColours(Event &e) { return e.asked == EveryPicture ? cycle(e, {0, 1, 2, 3, 4, 5, 6, 8, 6}) : e.asked == Entering; }
bool asks36(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    if (e.asked == EveryPicture) return cycle(e, {3, 4, 5, 6, 7, 8, 9, 8, 6});
    return e.asked == Name ? textUnderName(e, 10, 11) : e.asked == Entering;
}
bool asksOneColour(Event &e) { return e.asked == EveryPicture ? cycle(e, {0, 1, 2, 3, 4, 5, 6, 4, 3}) : e.asked == Entering; }
bool asks46(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    if (e.asked == Name) {
        e.asked = e.small(3);
        e.stage(Stage::LoadTalk, 0, e.asked);
        return textUnderName(e, 4, 5);
    }
    if (e.asked == Entering) { e.note(6) = 1; e.wideNote(7) = 0; e.note(8) = 1; return true; }
    if (e.asked != EveryPicture) return false;
    if (!e.note(9)) return cycle(e, {10, 11, 12, 13, 14, 15, 16, 4, 3});
    const Cycle flicker{17, 18, 19, 20, 21, 22, 23, 4, 4};
    if (!nextStage(e, flicker, 0)) return false;                 // four colours, one component each
    const u8 *from = &e.note(21) + e.wideNote(19) * flicker.stride;
    for (int component : {24, 25, 26, 27}) (&e.note(22))[e.small(component)] = *from++;
    e.asked = from[-1];
    e.note(23)++;
    return false;
}
bool asks47(Event &e) {                       // the whole cycle comes once, or always while one of the rings works; else its last part
    return e.asked == EveryPicture ? cycle(e, {0, 1, 2, 3, 4, 5, 6, 8, 6}, e.note(7) ? 0 : e.number(8)) : e.asked == Entering;
}
bool asks48(Event &e) {
    if (e.asked & Master) return firstFight(e, 0, 1, 2);
    if (e.asked == EveryPicture) return cycle(e, {3, 4, 5, 6, 7, 8, 9, 8, 6}, e.note(10) ? 0 : e.number(11));
    return e.asked == Name ? textUnderName(e, 12, 13) : e.asked == Entering;
}
bool asks53(Event &e) {                       // the warp stone does not work in the hall around the stairs, nor out of it
    if (e.asked == Entering) return true;
    if (e.asked != MayWarp || e.note(0) == e.small(1)) return false;
    auto inHall = [&](u8 x, u8 y) {
        if (x < e.small(2) || x > e.small(3)) return false;
        if (x == e.small(4)) return y >= e.small(5);
        return y >= e.small(6) && (x != e.small(7) || y <= e.small(8));
    };
    return inHall(e.spot >> 8, u8(e.spot)) || inHall(e.hero.place.x >> 2, e.hero.place.y >> 2);
}
}
