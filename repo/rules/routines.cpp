#include "ownfloor.h"
#include "routines.h"
#include "../machine/begins.h"
#include "maps.h"
#include "places.h"
#include <algorithm>
#include <optional>
#include <cstring>
#include <string>
#include <vector>
using namespace rules;

namespace live {
namespace {
using R = Registers;
using G = Game;
constexpr unsigned Hero = memory::Creatures;
constexpr unsigned AnyResult = AllRegisters | Carry;

// ---- arguments and results

Creature &creature(G &g, u16 address) { return g.creatureAt(address); }
Slot &slot(G &g, u16 address) { return g.slotAt(address); }
Creature &self(G &g, R &r) { return creature(g, r.si); }        // the creature a routine is about
Creature &victim(G &g, R &r) { return creature(g, r.bx); }
u16 word(const G &g, u16 address) { return u16(g.memory[address] | g.memory[u16(address + 1)] << 8); }

// A pointer in BX, 0 and no carry for nothing.
template <class T> void found(G &g, R &r, const T *p) { r.bx = p ? g.address(p) : 0; r.carry = p; }

// The step the original keeps in CX, four times as long as in the table.
u16 step4(const G &g, u8 direction) { const Place s = square(g.steps[direction & 3]); return rules::word(s); }

// After looking at the square ahead its height is in AX, its cell in BX and its place in DX;
// AX and BX stay as they were if the square is off the map or taken by a spell.
void squareSeen(G &g, R &r, bool stopsAtEffects) {
    Place p;
    const Creature &c = self(g, r);
    const bool onMap = squareAhead(g, c, r.al(), p);
    r.cx = step4(g, r.al());
    r.dx = rules::word(p);
    if (!onMap || (stopsAtEffects && effectAt(g, c, p))) return;
    r.bx = u16(cellOf(p));
    r.ax = g.ground[r.bx] >> 2;
}

// ---- adapters for whole families

template <bool (*F)(G &, const Creature &, u8), bool StopsAtEffects> void ask(G &g, R &r) {
    r.carry = F(g, self(g, r), r.al());
    squareSeen(g, r, StopsAtEffects);
}
template <void (*F)(G &, Creature &, u8)> void move(G &g, R &r) { F(g, self(g, r), r.al()); }
template <void (*F)(G &)> void plain(G &g, R &) { F(g); }
template <void (*F)(G &, Creature &)> void about(G &g, R &r) { F(g, self(g, r)); }
void companion(G &g, Creature &c) { companionProgram(g, c); }
template <void (*F)(G &, const Creature &)> void lesson(G &g, R &r) { F(g, victim(g, r)); }
template <void (*F)(G &, Creature &, u8)> void affliction(G &g, R &r) { F(g, victim(g, r), r.al()); }
template <Use (*F)(G &, Creature &)> void use(G &g, R &r) { r.carry = F(g, self(g, r)) == Use::Kept; }
template <Use (*F)(G &)> void useAlone(G &g, R &r) { r.carry = F(g) == Use::Kept; }
// BP points to the registers its caller has saved; the slot of the item is among them.
template <Use (*F)(G &, Creature &, Slot &)> void useSlot(G &g, R &r) { r.carry = F(g, self(g, r), slot(g, word(g, r.bp + 8))) == Use::Kept; }
template <Walk (*F)(G &, Creature &)> void walk(G &g, R &r) {
    const u16 random = g.random;
    const Walk w = F(g, self(g, r));
    r.al(w == Walk::Moved);
    r.zero = w != Walk::Moved;
    r.carry = w == Walk::TurnedAtCorner;
    if (w == Walk::Turned && g.random == random) r.di = Hero;    // a dead end: it has looked for the hero
}
template <Hand H> void swing(G &g, R &r) { heroSwing(g, H, r.cx >> 8 & 1); }

constexpr unsigned Seen = AnyResult;

// ---- MAIN

constexpr Routine Main[] = {
    {"frame", LoopHead, 0xCE0B1EAC, 0, plain<frame>, 0x13FD},
    {"allCreatures", 0x95D0, 0xBB37931A, 0, plain<allCreatures>},
    // chance and sound
    {"randomWord", 0x4B1E, 0x725BC460, AllRegisters, [](G &g, R &r) { r.ax = randomWord(g); }},
    {"randomBelow", 0x4B0C, 0x23DDE31B, AllRegisters, [](G &g, R &r) { r.al(randomBelow(g, r.al())); }},
    {"playSound", 0x1282, 0xFAA7E629, AnyResult, [](G &g, R &r) { playSound(g, r.ah(), r.al()); }},

    // places
    {"distanceToHero", 0x51B0, 0xE10F2987, AllRegisters, [](G &g, R &r) {
        const Place p = place(r.dx), h = g.hero.place;
        r.al(distanceToHero(g, p));
        r.cx = rules::word({u8(h.y - p.y), u8(h.x - p.x)}); }},
    {"directionToHero", 0x51D3, 0x0DA17798, AllRegisters, [](G &g, R &r) {
        const Place p = self(g, r).place, h = g.hero.place;
        const Place d{u8(p.y - h.y), u8(p.x - h.x)};
        r.al(directionToHero(g, self(g, r)));
        r.cx = rules::word(d);
        r.dx = rules::word({u8(d.y & 0x80 ? -d.y : d.y), u8(d.x & 0x80 ? -d.x : d.x)});
        r.di = Hero; }},
    {"squareAhead", 0x4D6D, 0x02F21829, AnyResult, [](G &g, R &r) {
        Place p;
        r.carry = !squareAhead(g, self(g, r), r.al(), p);
        r.cx = step4(g, r.al());
        r.dx = rules::word(p); }},
    {"creatureAhead", 0x4DA7, 0x6E1E8B35, AnyResult, [](G &g, R &r) { found(g, r, creatureAhead(g, self(g, r), r.al())); }},
    {"thingAhead", 0x4DD4, 0x39FDB7C7, AllRegisters, [](G &g, R &r) { found(g, r, thingAhead(g, self(g, r), r.al())); }},
    {"itemAhead", 0x4E90, 0x923B1799, AnyResult, [](G &g, R &r) { found(g, r, itemAhead(g, self(g, r), r.al())); }},
    {"creatureOver", 0x4E13, 0xDAEB3BAC, AnyResult, [](G &g, R &r) { found(g, r, creatureOver(g, self(g, r))); }},
    {"creatureAt", 0x4E54, 0x45F09C70, AnyResult, [](G &g, R &r) { found(g, r, creatureAt(g, self(g, r), place(r.dx))); }},
    {"effectAt", 0x4EF0, 0x02631753, AnyResult, [](G &g, R &r) { r.carry = effectAt(g, self(g, r), place(r.dx)); }},
    {"wallAhead", 0x4EBD, 0xA4473C5B, Seen, ask<wallAhead, true>},
    {"cliffAhead", 0x4ED9, 0xEF63F3D4, Seen, ask<cliffAhead, false>},
    {"shutAhead", 0x5278, 0x47A0FFA6, Seen, ask<shutAhead, true>},
    {"shutToFliers", 0x52AC, 0xCDD87AD9, Seen, ask<shutToFliers, false>},
    {"lookAhead", 0x4CE0, 0x8A0468F4, CX | DX | Kept, [](G &g, R &r) {
        Creature &c = self(g, r);
        lookAhead(g, c);
        r.al(c.facing);
        Place p;
        squareAhead(g, c, c.facing, p);
        r.cx = step4(g, c.facing);
        r.dx = rules::word(p); }},
    {"onScreen", 0x6D6D, 0x48D1FE78, AnyResult, [](G &g, R &r) { r.carry = !onScreen(g, place(r.dx)); }},

    // moving
    {"advance", 0x9320, 0x72C19E07, AllRegisters, move<advance>},
    {"step", 0x9296, 0x72C19E07, AllRegisters, move<step>},
    {"glide", 0x9470, 0x72C19E07, AllRegisters, move<glide>},
    {"leap", 0x93B0, 0x72C19E07, AllRegisters, move<leap>},
    {"turnBy", 0x71DC, 0x95558070, AllRegisters, [](G &g, R &r) { turnBy(g, self(g, r), r.al()); r.al(self(g, r).facing); }},
    {"explore", 0x76E8, 0x68FBD7E3, AllRegisters, [](G &g, R &r) { if (r.si == Hero) explore(g); }},       // scenes ask it for others too
    {"finishStep", 0x76B7, 0xFD9CE3D8, AL | Kept, about<finishStep>},
    {"calmHero", 0xAC79, 0x60433964, AllRegisters, plain<calmHero>},
    {"knock", 0xA028, 0x378B3015, AllRegisters, [](G &g, R &r) { knock(g, victim(g, r), r.al()); }},
    {"recoverFromKnock", 0xA05E, 0x02E7DAB4, AllRegisters, move<recoverFromKnock>},
    {"jump", 0x74FE, 0x36DCE999, SI | BP, [](G &g, R &r) { jump(g, r.ah()); }},
    {"removeSparks", 0x99D7, 0xF072EE3A, AllRegisters, plain<removeSparks>},

    // items
    {"armourOf", 0x534E, 0x1923135E, AllRegisters & ~DX, [](G &g, R &r) { r.ax = armourOf(g, u8(r.dx), u8(r.dx >> 8)); }},
    {"wearItem", 0x8908, 0xB8B29A14, AllRegisters, [](G &g, R &r) { wearItem(g, slot(g, r.bx)); }},
    {"joinRings", 0x853B, 0xEC0DD3A1, SI | BX | BP, [](G &g, R &r) { joinRings(g, slot(g, r.si), slot(g, r.bx), r.ah()); }, 0x85C7},

    // fights
    {"teachStrength", 0xA39C, 0xB3F04A8A, AllRegisters, lesson<teachStrength>},
    {"teachIntellect", 0xA3C3, 0xD7F08336, AllRegisters, lesson<teachIntellect>},
    {"teachExperience", 0xA3EE, 0xB1F04764, AllRegisters, lesson<teachExperience>},
    // A blow that cannot land gives back a bit that was left in CH.
    {"strike", 0xA0B9, 0x33964B54, AnyResult, [](G &g, R &r) {
        const Hit h = strike(g, self(g, r), victim(g, r), r.ax);
        r.carry = h == Hit::None ? r.cx >> 8 & 1 : h == Hit::Heavy; }},
    // The monsters' programs take the carry for a heavy hit, as with a blow; it never is one.
    {"castAt", 0xA258, 0x47682A91, AnyResult, [](G &g, R &r) { castAt(g, self(g, r), victim(g, r), r.ax); r.carry = false; }},
    {"freeze", 0x9BDC, 0x4799C7B0, BX | DX | Kept, [](G &g, R &r) { freeze(g, self(g, r), victim(g, r)); }},
    {"harm", 0xA06A, 0x5CDFEBD2, AllRegisters, [](G &g, R &r) {
        Creature &v = victim(g, r);
        if (v.life && r.ax) r.dx = v.lifeMax >> 2;
        harm(g, v, r.ax); }},

    // time
    {"countDown", 0x896A, 0x4E74A3FF, AllRegisters, [](G &g, R &r) { countDown(g); r.ax = 0; }},
    {"painfulGround", 0x810F, 0xC8F14B63, (AllRegisters & ~AX) | Carry, [](G &g, R &r) { r.carry = painfulGround(g); }},
    {"loseLevel", 0x90C4, 0xBBD21471, DX | Kept, plain<loseLevel>, 0x911D},
    {"silence", 0x831A, 0x99D6B146, AllRegisters, affliction<silence>},
    {"poison", 0x834A, 0x3C0FD784, AllRegisters, affliction<poison>},
    {"blind", 0x837A, 0x88727B00, AllRegisters, affliction<blind>},

    // using items
    {"healingPotion", 0x8B0F, 0x61ADC2EC, AnyResult, use<healingPotion>},
    {"magicPotion", 0x8B36, 0xCCB94024, AnyResult, use<magicPotion>},
    {"healingPoison", 0x8B50, 0x5E7B45CE, AnyResult, use<healingPoison>},
    {"magicPoison", 0x8B7A, 0x1E132A48, AnyResult, use<magicPoison>},
    {"antidote", 0x8B97, 0x57899415, AnyResult, use<antidote>},
    {"healSpell", 0x8BC2, 0xF0CFFFB5, AnyResult, use<healSpell>},
    {"fireSpell", 0x8C29, 0x7DEF278B, AnyResult, use<fireSpell>},
    {"fireRing", 0x8CA2, 0xAB6812A2, AnyResult, use<fireRing>},
    {"iceSpell", 0x8CB0, 0xF5036A98, AnyResult, use<iceSpell>},
    {"iceRing", 0x8D21, 0xAB6812A2, AnyResult, use<iceRing>},
    {"novaSpell", 0x8D2F, 0x103B2A17, AnyResult, use<novaSpell>},
    {"novaRing", 0x8DD0, 0xAB6812A2, AnyResult, use<novaRing>},
    {"guardSpell", 0x8DDF, 0xC48A7C4F, AnyResult, use<guardSpell>},
    {"guardRing", 0x8E1E, 0x4005AB7C, AnyResult, use<guardRing>},
    {"powerSpell", 0x8E35, 0xC48A7C4F, AnyResult, use<powerSpell>},
    {"powerRing", 0x8E74, 0xD8762507, AnyResult, use<powerRing>},
    {"hidingPotion", 0x8E8D, 0x6D79C9EF, AnyResult, use<hidingPotion>},
    {"searchScroll", 0x8EA9, 0x60B10A26, AnyResult, use<searchScroll>},
    {"coinToss", 0x8F1E, 0x135D30B3, AnyResult, useAlone<coinToss>},
    {"throwDagger", 0x91C6, 0x093EB364, SI | BP | Carry, useSlot<throwDagger>},
    {"throwNinjaDagger", 0x91DC, 0xD4BED869, SI | BP | Carry, useSlot<throwNinjaDagger>},
    {"bomb", 0x920C, 0x45E63CD9, AnyResult, [](G &g, R &r) { r.carry = bomb(g, self(g, r), slot(g, word(g, r.bp + 8)), r.dx) == Use::Kept; }},
    {"bell", 0x9273, 0x8BF4BC2B, AnyResult, useAlone<bell>},
    {"strangeRing", 0x9282, 0x6D240EDE, AnyResult, use<strangeRing>},
    {"releaseThrown", 0x8087, 0x6C45F6E5, SI | BP, plain<releaseThrown>},

    // the programs of spells and thrown things
    {"fadeProgram", 0x99FB, 0xEC8A8CDD, SI | BP, about<fadeProgram>},
    {"thrownProgram", 0x9A14, 0xBE750FFC, SI | BP, about<thrownProgram>},
    {"boltProgram", 0x9ABB, 0x9A9E15C3, SI | BP, about<boltProgram>},
    {"blastProgram", 0x9C5E, 0x14FF1737, SI | BP, about<blastProgram>},
    {"flameProgram", 0x9CB8, 0x7BEE1B95, SI | BP, about<flameProgram>},
    {"smokeProgram", 0x9D27, 0x58696592, SI | BP, about<smokeProgram>},
    {"leechProgram", 0x9D33, 0x9A9E15C3, SI | BP, about<leechProgram>},
    {"stoneProgram", 0x9E34, 0x65757244, SI | BP, about<stoneProgram>},
    {"quickBoltProgram", 0x9EC3, 0xD0AD8868, SI | BP, about<quickBoltProgram>},
    {"bombProgram", 0x9F0C, 0x5CE5662B, SI | BP, about<bombProgram>},

    // death and return
    {"die", 0xA020, 0xDBB5ED63, BP, [](G &g, R &r) { g.looker = r.si; die(g, self(g, r)); }},
    {"comeBack", 0x96E8, 0x903AC498, SI | BP, about<comeBack>},

    // monsters on their feet
    {"preyAround", 0x9716, 0x14B9C577, AllRegisters | Zero, [](G &g, R &r) {
        const u8 prey = preyAround(g, self(g, r));
        r.al(u8(self(g, r).facing + 2));
        r.ah(prey);
        r.zero = !prey; }},
    {"preyAt", 0x977C, 0x525F3691, AnyResult, [](G &g, R &r) {
        const Creature *c = preyAt(g, place(r.dx));
        r.carry = c;
        r.bx = c ? g.address(c) : g.address(rules::word(g.hero.place) == r.dx ? &g.hero : &g.companions[1]); }},
    // The victim is in BX. AX is left as the original leaves it, some monsters go on counting with it.
    {"preyAhead", 0x9805, 0xA5A537D9, AnyResult, [](G &g, R &r) {
        const Creature &m = self(g, r);
        const Creature *c = preyAhead(g, m);
        r.carry = c;
        r.cx = step4(g, m.facing);
        const Place p = m.place + place(r.cx);
        r.ax = rules::word(p);
        const bool heroThere = same(p, g.hero.place) || same(p, g.hero.target);
        r.bx = c ? g.address(c) : g.address(heroThere ? &g.hero : &g.companions[1]);
        if (heroThere && !g.hiddenTime && !g.dying) r.al(g.hero.action & 0x38); }},
    {"heroInLine", 0x5142, 0xD8AC8BA8, AnyResult, [](G &g, R &r) { r.carry = !heroInLine(g, self(g, r)); }},
    {"awayFromHero", 0x5209, 0x5683FA41, AX | DX | Kept, [](G &g, R &r) {
        u8 exits = r.ah();
        r.al(awayFromHero(g, place(r.dx), exits));
        r.ah(exits); }},
    {"wander", 0x9897, 0x8CE3F00F, AL | Kept | Carry | Zero, walk<wander>},
    {"hover", 0x9932, 0x4DCB9FF8, AL | Kept | Carry | Zero, walk<hover>},
    {"turnAtCorner", 0x98EA, 0x60A00236, AL | DX | Kept | Carry, [](G &g, R &r) { turnAtCorner(g, self(g, r), r.ah()); r.al(0); r.carry = true; }},
    {"turnAtRandom", 0x990E, 0xED179368, AL | DX | Kept | Carry, [](G &g, R &r) { turnAtRandom(g, self(g, r)); r.al(0); r.carry = false; }},

    // the hero is moved, and moves
    {"knockHero", 0x821E, 0x8FFC8298, AnyResult & ~AX, [](G &g, R &r) {
        const Creature &h = g.hero;
        if (h.life && (h.action >> 3 & 7) != 3 && h.action & 7) r.dx = rules::word(h.target);
        r.carry = !knockHero(g, r.al()); }},
    {"throwHero", 0x829B, 0xB762980F, BX | Kept, plain<throwHero>},
    {"placeHero", 0x8051, 0xACBF25BC, AllRegisters, [](G &g, R &r) { placeHero(g, r.al(), place(r.dx)); }},
    {"pushChest", 0x94F5, 0x3D9E43B3, AllRegisters, about<pushChest>, 0, [](const G &, const R &r) { return r.si == Hero; }},
    {"walkBack", 0x749E, 0x3B354431, SI | BP, plain<walkBack>},
    {"walkRight", 0x7496, 0x6DD268C2, SI | BP, [](G &g, R &) { walkSideways(g, 1); }},
    {"walkLeft", 0x748E, 0x546A3C7F, SI | BP, [](G &g, R &) { walkSideways(g, 3); }},
    {"walkForward", 0x742D, 0xB934778B, DX | SI | BP, plain<walkForward>},
    {"turnLeft", 0x7448, 0x42D02DFF, SI | BP, [](G &g, R &r) { turnHero(g, u8(-1), r.ah()); }},
    {"turnRight", 0x746B, 0x42D02DFF, SI | BP, [](G &g, R &r) { turnHero(g, 1, r.ah()); }},

    // doors and chests
    {"climbStairs", 0x14C5, 0x49467E7A, 0, [](G &g, R &r) { climbStairs(g, r.al(), r.ah(), r.dx); }},
    {"moveDoor", 0x7627, 0x2D2F7AB3, AllRegisters, [](G &g, R &r) { moveDoor(g, r.dx, r.al()); }},
    {"doorsTick", 0x7586, 0xE245F580, AllRegisters, plain<doorsTick>},
    {"setGround", 0x767B, 0xA76F8DC3, AllRegisters, [](G &g, R &r) { setGround(g, r.bx, r.al()); }},
    {"setGroundAt", 0x768B, 0xF6D20C8C, AllRegisters, [](G &g, R &r) { setGround(g, u16((r.dx >> 8) * 32 + (r.dx & 0xFF)), r.al()); }},
    {"openChest", 0x801A, 0x800C691C, AllRegisters, [](G &g, R &r) { openChest(g, self(g, r), r.bx); }},

    // things: using, looking, taking, dropping
    {"useSlot", 0x87FF, 0x8285528F, 0, [](G &g, R &r) { useSlot(g, slot(g, r.bx)); }},
    {"lookFront", 0x7258, 0x7C279E1C, 0, [](G &g, R &r) { lookFront(g, {r.al(), r.ah()}); }},
    {"takeFront", 0x72EC, 0x46FBAF3C, 0, [](G &g, R &r) { takeFront(g, {r.al(), r.ah()}); }},
    {"dropItem", 0x7B6A, 0x39D67692, 0, [](G &g, R &r) { dropItem(g, (&g.leftHand)[r.al()]); }},
    {"hammer", 0x8C00, 0xC7E3A7B9, AnyResult, use<hammer>},
    {"addGold", 0x7740, 0x889FA101, AllRegisters, [](G &g, R &r) { addGold(g, r.ax); }},
    {"boxHoldsPrecious", 0x78BC, 0xF31A4985, AnyResult, [](G &g, R &r) { r.carry = boxHoldsPrecious(g, r.al()); }},
    {"trapped", 0x4FF4, 0x22CA5977, AnyResult, [](G &g, R &r) { r.carry = trapped(g, place(r.dx)); }},
    {"nothingAt", 0x4F19, 0xDE5D127A, AnyResult, [](G &g, R &r) {
        const Place p = place(r.dx);
        r.carry = !nothingAt(g, p);
        r.bx = 0;                             // or whoever is there
        for (const Creature *c = g.creatures + 31; r.carry && c >= g.creatures; c--)
            if (!(c->flags & Free) && !(c->mode & 0x20) && (same(c->place, p) || same(c->target, p))) r.bx = g.address(c); }},
    {"pickMarker", 0x7DBB, 0x8FB9ADD0, SI | BP, plain<pickMarker>},
    {"followRoute", 0xA810, 0x77725DA1, 0, plain<followRoute>},
    {"choosePace", 0x1466, 0xB70AD75C, AllRegisters & ~AX, plain<choosePace>},
    {"unitPrice", 0x538E, 0x4A251D9E, AllRegisters, [](G &g, R &r) { const u32 p = unitPrice(g, u8(r.dx), r.dx >> 8); r.ax = u16(p); r.dx = p >> 16; }},
};

// ---- the hero programs

struct Program { u32 start; u32 sum; u16 startCharge; u8 swings; };   // sum of the table at its start (17 bytes), of all bytes
constexpr Program Programs[] = {
    {0x7DF7F39B, 0xB2BE68FB, 0xE9A5, 7},
    {0x7BADBBA2, 0xED5C3F43, 0xEEF2, 10},
    {0x7E9422AA, 0x2BB06FC7, 0xEF72, 18},
    {0x133F15B1, 0x783E19A7, 0xF008, 10},
    {0xF3A8CF40, 0x44116A2C, 0xE715, 2},
    {0xEC23D118, 0x127A079D, 0xE7CD, 5},
    {0x61415F7B, 0x48F87531, 0xE879, 5},
    {0xE3C4C273, 0x92ED4351, 0xE76D, 4},
    {0x358B8B6A, 0x2CB91CCC, 0xE791, 4},
    {0xC5D49845, 0x251B1B95, 0xE9C3, 6},
    {0x9B1EE8C9, 0xB2525E60, 0xE736, 2},
};

// The files of monsters: sum of all bytes, and a bit for each program there is in C++.
struct MonsterFile { u8 number; u32 sum; u32 written; };
constexpr MonsterFile MonsterFiles[] = {
    {0, 0x7F483E5B, 0x00000000}, {2, 0x390A36C5, 0x00000000}, {10, 0x18C13075, 0x00003FFF}, {11, 0xA2771109, 0x000003FF},
    {12, 0xCD921612, 0x000001FF}, {20, 0x63CFEBCF, 0x0000003F}, {21, 0xFE64996F, 0x000007FF},
    {22, 0x6CA9B0F9, 0x00001FFF}, {23, 0x7B24B5FF, 0x000019FF}, {25, 0x4C41FFB2, 0x0000007F},
    {26, 0xF80BD129, 0x0000001F}, {27, 0xCE948C6A, 0x0000001F}, {30, 0x4059F3EA, 0x000001FF},
    {31, 0x322427DF, 0x0000001F}, {32, 0x4FC57A2E, 0x000007FF}, {33, 0x1767F5BC, 0x0000003F},
    {40, 0x0030AEC4, 0x00003DBC}, {41, 0x7056C2C9, 0x000005FF}, {42, 0xC1A81641, 0x00001D3F},
    {43, 0x821D4EF9, 0x00003D3F}, {44, 0x42C13B9F, 0x0000053F}, {45, 0xF95BA3EE, 0x00003D3F},
    {46, 0x0CBF3CE2, 0x00003C1F}, {47, 0x798AA7D9, 0x000000FF},
};
u8 loadedFile(const G &g) { return g.own.floor.monsters; }
const MonsterFile *findFile(u8 number) {
    for (const MonsterFile &f : MonsterFiles) if (f.number == number) return &f;
    return nullptr;
}
constexpr u8 FirstMonsterProgram = 20;
constexpr int LastFile = 47;
void monster(G &g, R &r) { Creature &m = self(g, r); monsterProgram(g, m, loadedFile(g), m.program - FirstMonsterProgram, r.al()); }
// These two leave SI on another record; the loop over the creatures does not look at it.
bool losesItself(int file, unsigned k) { return file == 32 && (k == 7 || k == 9); }
bool monsterWritten(const G &g, const R &r) {
    const unsigned k = g.creatureAt(r.si).program - FirstMonsterProgram;
    const MonsterFile *f = findFile(loadedFile(g));
    return f && k < 32 && f->written >> k & 1;
}

u32 sumOf(const u8 *p, unsigned n) { return pc98::begins(p, n); }

bool swingKnown(const G &g, const R &) { return g.swing < Programs[g.kind].swings; }
}

std::span<const Routine> mainRoutines() { return Main; }

bool monsterKnown(const G &g, const Creature &c) {
    const MonsterFile *const f = findFile(loadedFile(g));
    const unsigned k = c.program - FirstMonsterProgram;
    return f && k < 32 && f->written >> k & 1;
}
u16 throughJumps(const u8 *code, u16 at) {
    for (int i = 0; i < 4; i++) {
        if (code[at] == 0xEB) at = u16(at + 2 + int8_t(code[at + 1]));
        else if (code[at] == 0xE9) at = u16(at + 3 + (code[at + 1] | code[at + 2] << 8));
        else break;
    }
    return at;
}

bool sameHeroProgram(const u8 *code, int program) {
    return pc98::begins(code + HeroCode, 17) == Programs[program].start;
}

int heroProgramIn(const u8 *code) {
    for (int i = 0; i < int(std::size(Programs)); i++)
        if (sameHeroProgram(code, i)) return sumOf(code + HeroCode, HeroCodeSize) == Programs[i].sum ? i : -1;
    return -1;
}

std::span<const Routine> heroRoutines(const u8 *code, int program) {
    static std::vector<Routine> list;
    list.clear();
    auto add = [&](Routine r) { r.begins = pc98::begins(code + r.entry); list.push_back(r); };
    auto inTable = [&](unsigned i) { return u16(code[HeroCode + i] | code[HeroCode + i + 1] << 8); };
    // the same instructions in each program, but not at the same place
    auto each = [&](u32 sum, std::size_t bytes, auto then) {
        const u8 *const end = code + HeroCode + HeroCodeSize;
        for (const u8 *p = code + HeroCode; (p = pc98::findBegins(p, end, sum, bytes)) != end; p++) then(u16(p - code));
    };

    add({"updateEquipment", inTable(2), {}, AnyResult, [](G &g, R &r) { r.carry = !updateEquipment(g); }});
    add({"heroTick", inTable(10), {}, 0, plain<heroTick>});
    if (program == 1 || program == 2 || program == 3 || program == 6) add({"companion", inTable(12), {}, SI, about<companion>});
    add({"startAttack", inTable(8), {}, AllRegisters, [](G &g, R &) { startAttack(g, g.hero); }});
    add({"blowFrame", inTable(6), {}, SI, plain<blowFrame>, 0, swingKnown});
    add({"startCharge", Programs[program].startCharge, {}, SI, [](G &g, R &r) { startCharge(g, r.ah()); }});
    each(0x9B4339EA, 8, [&](u16 at) {
        add({"recoverMagic", at, {}, AllRegisters & ~AX, plain<recoverMagic>, u16(at + 0x1E)}); });
    // after the instruction that saves the registers, up to where the numbers are drawn
    each(0xAB3BCA46, 8, [&](u16 at) {
        add({"shownPowers", u16(at + 1), {}, 0, [](G &g, R &) { shownPowers(g, creature(g, g.looker)); }, u16(at + (program == 2 ? 0x73 : 0x6F))}); });
    if (program == 0) {                       // elsewhere in the other programs, and not yet compared there
        add({"heroSteps", 0xDDCD, {}, SI | BP, plain<heroSteps>});
        add({"heroFalls", 0xDEF0, {}, SI | BP, [](G &g, R &r) { r.returns = !heroFalls(g); }, 0xDF69});
        each(0xF5DDE7AD, 7, [&](u16 at) {
            const u8 jump = code[at + 7];
            if (jump == 0x41) add({"heroSwing right", at, {}, SI | BP, swing<Hand::Right>});
            else if (jump == 0x62) add({"heroSwing left", at, {}, SI | BP, swing<Hand::Left>});
            else if (jump == 0x03 && code[at + 11] == 0x32) add({"heroSwing both", at, {}, SI | BP, swing<Hand::Both>});
        });
    }
    return list;
}

int monsterFileIn(const u8 *code, u8 number) {
    const u32 sum = sumOf(code + MonsterCode, MonsterCodeSize);
    for (const int shop : {ShopFile, HealerFile}) if (sum == findFile(u8(shop))->sum) return shop;       // the number stays that of the map's monsters in a shop
    const MonsterFile *f = findFile(number);
    return f && f->sum == sum ? number : -1;
}

std::span<const Routine> monsterRoutines(const u8 *code, int file) {
    static std::vector<Routine> list;
    static std::vector<std::string> names;
    list.clear();
    names.clear();
    names.reserve(32);
    auto add = [&](Routine r) { r.begins = pc98::begins(code + r.entry); list.push_back(r); };
    if (file == ShopFile) {
        add({"sellingPrice", 0xCC42, {}, 0, [](G &g, R &r) { sellingPrice(g, slot(g, r.bx)); }, 0xCC8F});
        add({"buyingPrice", 0xCDAF, {}, 0, [](G &g, R &r) { buyingPrice(g, slot(g, r.bx)); }, 0xCDDC});
        add({"storageFee", 0xD543, {}, AllRegisters, [](G &g, R &r) { storageFee(g, slot(g, r.bx)); }});
        add({"sell", 0xD0F6, {}, BP, [](G &g, R &r) { sell(g, (&g.leftHand)[r.al()]); }});
        add({"buy", 0xD14B, {}, BP, [](G &g, R &r) { buy(g, slot(g, r.bx)); }});
        add({"repairPrice", 0xD198, {}, SI | BP | Carry, [](G &g, R &r) { r.carry = !repairPrice(g, slot(g, r.bx)); }});
        add({"openStore", 0xC800, {}, AllRegisters, [](G &g, R &r) { openStore(g, r.al()); }});
        add({"closeStore", 0xC887, {}, AllRegisters, [](G &g, R &r) { closeStore(g, r.al()); }});
        add({"tidyStore", 0xC8CB, {}, AllRegisters, plain<tidyStore>});
        add({"deposit", 0xD3B7, {}, AllRegisters, [](G &g, R &r) { deposit(g, slot(g, r.bx)); }});
        add({"repair weapon", 0xD200, {}, AllRegisters, [](G &g, R &r) { repair(g, slot(g, r.bx), false); }});
        add({"repair armour", 0xD2A0, {}, AllRegisters, [](G &g, R &r) { repair(g, slot(g, r.bx), true); }});
        add({"engrave", 0xD339, {}, AllRegisters, [](G &g, R &r) { engrave(g, slot(g, r.bx)); }});
        add({"withdraw", 0xD3FB, {}, AllRegisters, [](G &g, R &r) { withdraw(g, slot(g, r.bx)); }});
        add({"reclaim", 0xD475, {}, AllRegisters, [](G &g, R &r) { reclaim(g, slot(g, r.bx)); }});
        return list;
    }
    if (file == HealerFile) {
        constexpr u16 Loop = 0xC92B;
        add({"cures, silence", 0xC9F0, {}, 0, [](G &g, R &) { refillCures(g, Cure::Silence); }, Loop});
        add({"cures, poison", 0xCA6F, {}, 0, [](G &g, R &) { refillCures(g, Cure::Poison); }, Loop});
        add({"cures, blindness", 0xCAFA, {}, 0, [](G &g, R &) { refillCures(g, Cure::Blindness); }, Loop});
        add({"healAll", 0xCB85, {}, 0, [](G &g, R &) { healAll(g); }, Loop});
        return list;
    }
    const MonsterFile *f = findFile(u8(file));
    if (file == LastFile) {                   // places 8 and 9 hold the damage rules of the last fight
        add({"last strike", 0xD016, {}, AllRegisters | Carry, [](G &g, R &r) {
            const Hit h = strike(g, self(g, r), victim(g, r), r.ax);
            r.carry = h == Hit::None ? r.cx >> 8 & 1 : h == Hit::Heavy; }});
        add({"last castAt", 0xD0D2, {}, AllRegisters, [](G &g, R &r) { castAt(g, self(g, r), victim(g, r), r.ax); }});
    }
    for (unsigned k = 0; f && k < 32; k++) {
        if (!(f->written >> k & 1)) continue;
        const u16 at = u16(code[MonsterCode + 2 * k] | code[MonsterCode + 2 * k + 1] << 8);
        if (std::any_of(list.begin(), list.end(), [&](const Routine &r) { return r.entry == at; })) continue;   // some share a routine
        names.push_back("monster " + std::to_string(file) + "." + std::to_string(k));
        add({names.back().c_str(), at, {}, losesItself(file, k) ? 0u : unsigned(SI), monster, 0, monsterWritten});
    }
    return list;
}

namespace {
std::span<const MapRoutine> loadedMap;
u8 loadedNumber;
const MapRoutine &mapRoutineAt(u16 entry) { return *std::find_if(loadedMap.begin(), loadedMap.end(), [&](const MapRoutine &m) { return m.entry == entry; }); }
const char *r_name(const MapRoutine &m) { return m.puzzle ? nameOf(*m.puzzle) : ""; }
void event(G &g, R &r) {
    const MapRoutine &m = mapRoutineAt(r.entry);
    MapCall c{u16(r.di / 2), place(r.dx), r.al(), r.si, false, r.ah()};
    mapEvent(g, m, c);
    r.si = c.next;
    r.returns = c.over;
    if (m.puzzle && std::string(r_name(m)).starts_with("asks")) { r.al(c.dead); r.carry = c.yes; }
    if (m.puzzle && std::string(r_name(m)).starts_with("blocks")) r.carry = c.yes;
    if (m.puzzle && std::string(r_name(m)).starts_with("floor")) { r.carry = c.yes; if (c.yes) { r.ax = c.way.map; r.dx = c.way.place; } }
    if (c.found) { r.si = Hero; r.di = c.found; r.dx = c.place; }
}
void look(G &g, R &r) {
    const u8 *const at = g.code + mapRoutineAt(r.entry).at[0], *const count = g.code + (at[0] | at[1] << 8);
    const u16 squares = u16(count[0] | count[1] << 8);
    const int i = eventHere(g, squares);
    const Place p = g.hero.place;
    r.si = Hero;
    r.dx = rules::word(p);
    r.returns = i < 0;
    if (i >= 0) r.di = u16(0x2004 + 2 * i);
    else if (!((p.x | p.y) & 3)) r.di = u16(0x2002 + 2 * squares);
}
void floor(G &g, R &r) {
    Trap t{};
    r.carry = mapFloor(g, mapRoutineAt(r.entry), r.al(), t);
    if (r.carry) { r.ax = t.map; r.dx = t.place; }
}
void creatureOfMap(G &g, R &r) { Creature &m = self(g, r); mapCreature(g, m, g.mapNumber, m.program, r.dx); }
// Touching and looking: only if the square is of a known kind, or nothing special.
const TouchList &listAt(u16 entry) { for (const TouchList &l : touchListsOf(loadedNumber)) if (l.entry == entry) return l; std::abort(); }
void touchSquare(G &g, R &r) {
    const TouchList &l = listAt(r.entry);
    const TouchedSquare *t = touched(g, l, r.dx, r.bx ? &slot(g, r.bx) : nullptr);
    r.carry = t && touch(g, *t, r.dx, r.bx ? &slot(g, r.bx) : nullptr, r.al());
}
bool touchKnown(const G &g, const R &r) {
    const TouchedSquare *t = touched(g, listAt(r.entry), r.dx, r.bx ? &slot(const_cast<G &>(g), r.bx) : nullptr);
    return !t || t->what != MapTouch::Unknown;
}
const char *nameOf(MapEvent e) {
    static constexpr const char *Names[] = {"look", "leave", "stairs", "stairs, not leaping", "drop", "drop, not leaping", "drop ahead", "drop ahead, not leaping", "drop by list",
        "warp", "warp left", "warp right", "warp, calm", "warp by list", "turn back", "turn back, not leaping", "wind", "wind, always",
        "plate: door", "plate: two doors", "plate: door, plate: door", "plate: opens", "plate", "plate: hole", "plate: bolt", "plate: two bolts", "plate: two fires", "hidden switch", "wake",
        "crack", "crack, landing", "noise", "puzzle", "floor", "floor, way down", "floor, way up"};
    return Names[int(e)];
}
}

// Many maps began with a look whether the game still called its test of the disks. There is no such test any more: that piece is passed over.
constexpr u32 LookStart = 0x2BE0E861;                // of six of its bytes, those that are alike everywhere
std::optional<Routine> looksAtCall(const u8 *code) {
    for (const u16 at : {u16(MapCode + 0x2B), u16(MapCode + 0x2C)}) {
        const u8 *const c = code + at, some[] = {c[0], c[1], c[4], c[5], c[0x11], c[0x26]};
        if (c[0] == 0xEB) return Routine{"nothing any more", at, pc98::begins(c), 0, [](G &, R &) {}, throughJumps(code, at)};        // made from the CD version
        if (pc98::begins(some, sizeof some) != LookStart) continue;
        Routine r{"looks at the call", at, {}, 0, [](G &, R &) {}, u16(at + 0x28 + int8_t(c[0x27]))};
        r.begins = pc98::begins(c);
        return r;
    }
    return {};
}
std::span<const Routine> mapRoutines(const u8 *code, u8 number) {
    static std::vector<Routine> list;
    list.clear();
    // On the way to another map the game has the new number already, while the old program still shows the scene between them.
    constexpr u8 LastMap = 59;
    const u32 sum = sumOf(code + MapCode, MapCodeSize);
    loadedMap = mapRoutinesOf(number, sum);
    for (u8 n = 1; n <= LastMap && !loadedMap.data(); n++) if (loadedMap = mapRoutinesOf(n, sum); loadedMap.data()) number = n;
    loadedNumber = number;
    for (const MapRoutine &m : loadedMap) {
        const std::string own = r_name(m);
        const bool isFloor = m.what >= MapEvent::Floor;
        const unsigned results = m.what == MapEvent::Look || own.starts_with("search") ? SI | DI | DX : isFloor || own.starts_with("floor") ? AnyResult & ~BX
            : own.starts_with("death") ? unsigned(SI) : own.starts_with("asks") ? Carry | AL : own.starts_with("blocks") ? unsigned(Carry) : 0u;
        Routine r{m.puzzle ? nameOf(*m.puzzle) : nameOf(m.what), m.entry, {}, results, m.what == MapEvent::Look ? look : isFloor ? floor : event, m.stop};
        r.chooses = m.stop && (m.what == MapEvent::Look || own.starts_with("search"));
        r.begins = pc98::begins(code + m.entry);
        list.push_back(r);
    }
    if (ownfloor::isProgram(code + MapCode)) {
        Routine r{"step of an own floor", ownfloor::FrameEntry, {}, 0, [](G &g, R &) { ownfloor::step(g); }};
        r.begins = pc98::begins(code + r.entry);
        list.push_back(r);
        Routine hand{"touch on an own floor", ownfloor::TakesEntry, {}, unsigned(Carry), [](G &g, R &r) { r.carry = ownfloor::takes(g, r.dx, r.bx ? &slot(g, r.bx) : nullptr); }};
        hand.begins = pc98::begins(code + hand.entry);
        list.push_back(hand);
        return list;
    }
    if (!loadedMap.data()) return list;         // not a program that is known
    if (const auto look = looksAtCall(code)) list.push_back(*look);
    // Map 1 takes nothing, in a longer way than the others.
    constexpr u32 TakesNothing = 0xFF6A429B; constexpr std::size_t SoMany = 11;
    if (const u16 takes = throughJumps(code, u16(MapCode + 3)); pc98::begins(code + takes, SoMany) == TakesNothing) {
        Routine r{"takes nothing", takes, {}, DX | Carry, [](G &, R &r) { r.dx = u16(r.dx >> 2 | r.dx << 14); r.carry = false; }};
        r.begins = pc98::begins(code + takes);
        list.push_back(r);
    }
    for (const TouchList &l : touchListsOf(number)) {
        Routine r{l.looks ? SignRoutine : "touch", l.entry, {}, l.looks ? unsigned(Carry) : unsigned(AnyResult), touchSquare, 0, touchKnown};
        r.begins = pc98::begins(code + l.entry);
        list.push_back(r);
    }
    // programs 11 to 16 of its creatures; the entries are jumps, long or short
    static std::vector<std::string> names;
    names.clear();
    names.reserve(8);
    for (u8 k = 11; k < 17; k++) {
        const u16 at = u16(MapCode + 3 * (k - 7));
        const u16 entry = code[at] == 0xEB ? u16(at + 2 + int8_t(code[at + 1])) : u16(at + 3 + (code[at + 1] | code[at + 2] << 8));
        if (!mapCreatureWritten(number, k) || std::any_of(list.begin(), list.end(), [&](const Routine &r) { return r.entry == entry; })) continue;
        names.push_back("creature " + std::to_string(number) + "." + std::to_string(k));
        const int name = number * 100 + k;
        const unsigned kept = name == 5011 || name == 611 || name == 1812 || name == 3411 ? 0u : unsigned(SI);       // these leave si elsewhere; nobody asks for it
        Routine r{names.back().c_str(), entry, {}, kept, creatureOfMap, 0, [](const G &g, const R &r) { return mapCreatureWritten(g.mapNumber, creature(const_cast<G &>(g), r.si).program); }};
        r.begins = pc98::begins(code + entry);
        list.push_back(r);
    }
    return list;
}
}
