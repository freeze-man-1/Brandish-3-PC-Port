// What the events of single maps are written with: puzzles.cpp, scenes.cpp, levers.cpp. The numbers of an event (squares, doors,
// sounds, notes) stay in the map's program; at[] says where, and the functions name them by their place in that list.
#pragma once
#include "maps.h"
#include "temper.h"
#include "team.h"
#include <algorithm>
#include <initializer_list>

namespace rules {
constexpr u8 HeroLeaps = 3, HeroClimbs = 5, HeroDrops = 4;
constexpr u8 Free1 = 2, Plate1 = 3, Pressed = 3, ClosedDoor = 0x24, OpenDoor = 8, Brittle = 0x12, Cracked = 0x15;     // heights of squares
constexpr u8 LeverUp = 0x38;
enum : u8 { Opens = 2, Closes = 3 };          // for moveDoor
constexpr u8 AgainstWind = 0x56;              // a charm
constexpr u16 Down = 0xFFFF;                  // for the map: to the one below

inline u16 cellOfSquare(u16 square) { return (square >> 8) * 32 + (square & 0xFF); }
inline u8 heightOf(const Game &g, u16 cell) { return g.ground[cell] >> 2; }

// Only somebody who has just walked there sets something off, not one who leaps over it.
inline bool walkedOn(const Game &g) { return g.heroMoved && g.heroStep != HeroLeaps; }
// A floor plate goes down or comes up again.
inline bool stepOnPlate(Game &g, u16 cell) {
    if (!walkedOn(g)) return false;
    setGround(g, cell, (heightOf(g, cell) ^ 1) << 2);
    return true;
}
inline bool swingDoor(Game &g, u16 square) {  // the other way; false: it is on the move just now
    const u8 height = heightOf(g, cellOfSquare(square));
    if (height != ClosedDoor && height != OpenDoor) return false;
    moveDoor(g, square, height == ClosedDoor ? Opens : Closes);
    return true;
}
inline bool useDoor(Game &g, u16 square) { playSound(g, 0x18, 6); return swingDoor(g, square); }
inline void drop(Game &g, u8 facing, u16 place) {
    if (!g.heroMoved) return;
    g.stairsFacing = facing;
    g.stairsPlace = place;
    g.heroStep = HeroDrops;
    g.hero.action = (g.hero.action & 0xC0) | Stepping << 3;
}
inline void warp(Game &g, u8 turn, Place to) { if (g.heroMoved) placeHero(g, (g.hero.facing + turn) & 3, to); }
inline void blowAway(Game &g, u8 direction) {
    if (g.charms[0].item != AgainstWind && g.charms[1].item != AgainstWind) knockHero(g, direction);
}

inline Slot *carried(Game &g, u8 item, u8 &looked) {   // in the hands and the inventory, then in the four bags as they turn up
    u8 bags = 0;
    auto look = [&](Slot *s, int n) -> Slot * {
        for (; n--; s++) {
            if (s->item == item) return s;
            for (int bag = 0; bag < 4; bag++) if (s->item == 0x61 + bag && !(looked & 1 << bag)) bags |= 1 << bag;
        }
        return nullptr;
    };
    looked = 0;
    Slot *const all = g.own.items.own;
    if (Slot *s = look(all, 21)) return s;
    for (;;) {
        int bag = 0;
        while (bag < 4 && !(bags & 1 << bag)) bag++;
        if (bag == 4) return team::carried(g, item);
        looked |= 1 << bag;
        bags &= ~(1 << bag);
        if (Slot *s = look(all + 21 + 12 * bag, 12)) return s;
    }
}

inline Slot *carried(Game &g, u8 item) { u8 looked; return carried(g, item, looked); }

struct Event {
    Game &g;
    const u16 *at;
    u16 index;                                // in the map's list of squares
    u16 spot;                                 // the hero's place as one number
    u16 cell;                                 // the square of the plate or lever
    u8 dead = 0;                              // number of the creature that has died
    u8 asked = 0, kind = 0;                   // what the game wants to know, and about whom; the answer is left in `asked`
    u16 next = 0;                             // the original's list of creatures goes on from here; a few deaths leave another one
    bool over = false;                        // the program ends here instead of going on to its next part
    u16 found = 0;                            // of a search: the place behind the square in the list
    Slot *item = nullptr;                     // laid on it
    Trap way{};                               // of a special floor: where it leads
    Creature &hero = g.hero;

    Event(Game &game, const u16 *numbers, u16 which, Place here) : g(game), at(numbers), index(which), spot(word(here)), cell(u16(cellOf(here))) {}
    Event(Game &game, const u16 *numbers, u16 leverCell) : g(game), at(numbers), index(0), spot(0), cell(leverCell) {}

    u16 codeWord(u16 a) const { return u16(g.code[a] | g.code[u16(a + 1)] << 8); }
    u8 small(int i) const { return g.code[at[i]]; }
    u16 number(int i) const { return codeWord(at[i]); }
    u16 wideCode(int i) const { return codeWord(number(i)); }          // what a number points to in the program
    // what a number points to in the game's data
    u8 &note(int i) const { return *g.at(number(i)); }
    u16 &wideNote(int i) const { return *reinterpret_cast<u16 *>(g.at(number(i))); }
    Creature &creature(int i) const { return g.creatureAt(number(i)); }

    // squares; without a number: the one the hero stands on
    u8 height() const { return heightOf(g, cell); }
    u8 height(int i) const { return heightOf(g, cellOfSquare(number(i))); }
    void become(int tile) const { setGround(g, cell, small(tile)); }
    void set(int square, int tile) const { setGround(g, cellOfSquare(number(square)), small(tile)); }
    void toggle() const { setGround(g, cell, (g.ground[cell] & 0xFC) ^ 4); }
    bool closed(int door) const { return height(door) == ClosedDoor; }
    bool isOpen(int door) const { return height(door) == OpenDoor; }
    void open(int door) const { moveDoor(g, number(door), Opens); }
    void close(int door) const { moveDoor(g, number(door), Closes); }
    void swing(int door) const { swingDoor(g, number(door)); }
    void shut(int door) const { if (!closed(door)) close(door); }

    bool moved() const { return g.heroMoved; }
    bool leaping() const { return g.heroStep == HeroLeaps; }
    bool walked() const { return walkedOn(g); }
    bool press() const { return stepOnPlate(g, cell); }
    // Many plates work a door. While that one is on the move the original loses the plate: it takes the door's square for it afterwards.
    bool pressDoor(int door) {
        if (!press()) return false;
        if (!useDoor(g, number(door))) cell = cellOfSquare(number(door) >> 2);
        return true;
    }
    bool sink(int tile) const {               // a plate that stays down
        if (!walked() || height() != Free1) return false;
        become(tile);
        return true;
    }
    // One plate or lever of several; each counts once. True if it was new.
    bool mark(int notes, int bit) const {
        if (note(notes) & small(bit)) return false;
        note(notes) |= small(bit);
        return true;
    }
    // Is the hero on a square of the map's list? The event itself follows then. False: no; `onSquare` tells whether he is between two of them.
    enum class Search { Found, Nothing, Between };
    Search search(int count) {
        over = true;
        spot = rules::word(hero.place);
        cell = u16(cellOf(hero.place));
        if ((hero.place.x | hero.place.y) & 3) return Search::Between;
        return searchFor(count, spot);
    }
    Search searchFor(int count, u16 where) {
        over = true;
        spot = where;
        for (int i = 0; i < codeWord(number(count)); i++) if (g.eventSquares[i] == where) {
            over = false;
            found = u16(0x2004 + 2 * i);                   // (as the original's list has it)
            return Search::Found;
        }
        return Search::Nothing;
    }
    // A clock in one of the notes: true in the step in which it runs out.
    bool runsOut(int clock) const { return note(clock) && !--note(clock); }

    bool first(int noted) const { if (note(noted)) return false; note(noted) = 1; return true; }

    void sound(int i) const { playSound(g, number(i) >> 8, u8(number(i))); }
    void drop(int place, int facing) const { rules::drop(g, small(facing), number(place)); }
    void leave(int place, int map, int facing) const { g.out->changeMap(small(map) | small(facing) << 8, number(place)); }
    void stairs(int place, int map, int facing) const { climbStairs(g, small(map), small(facing), number(place)); }

    void hide(int first, int count) const { each(first, count, [](Creature &c) { c.flags |= Free; }); }
    void appear(int first, int count) const { each(first, count, [](Creature &c) { c.flags &= ~Free; }); }
    template <class F> void each(int first, int count, F f) const { Creature *c = &creature(first); for (int n = number(count); n--; c++) f(*c); }
    // Does this item lie at that place? Among the things of closed chests, 16.
    GroundItem *chests(int list) const { return reinterpret_cast<GroundItem *>(g.at(number(list))); }
    bool lies(int list, int item, int place) const {
        const GroundItem *const c = chests(list);
        for (int i = 0; i < 16; i++) if (c[i].slot.item == small(item) && rules::word(c[i].place) == number(place)) return true;
        return false;
    }

    // ---- scenes: the pointer is gone and the hero stands still while they last
    void stage(Stage s, u16 text = 0, u16 n = 0) const { g.out->stage(s, text, n); }
    void begin() const { pointer(false); calmHero(g); }
    void pointer(bool on) const { stage(on ? Stage::ShowPointer : Stage::HidePointer); }
    void end() const { pointer(true); }
    void play(int moves) const { stage(Stage::PlayMoves, number(moves)); }
    void face(int direction) const { stage(Stage::PlayMoves, turnTo(direction)); }
    u16 turnTo(int direction) const {         // the hero turns the shorter way
        constexpr u16 NoTurn = 0x8128, ToTheRight = 0x811D, Round = 0x8108, ToTheLeft = 0x8111;
        constexpr u16 Turns[] = {NoTurn, ToTheRight, Round, ToTheLeft};
        return Turns[(small(direction) - g.hero.facing) & 3];
    }
    void frame() const { g.out->drawFrame(); g.out->waitFrame(); }
    void frame(int pause) const { g.worldPause = small(pause); frame(); }
    void talk(int who, int text) const { creature(who).drop = number(text); g.out->talk(creature(who)); }
    // somebody whose picture is shown speaks; the longer texts are in files, by number
    void speaker(int who, int name) const { stage(Stage::Speaker, number(name), small(who)); }
    void says(int text) const { stage(Stage::Says, number(text)); }
    void tellsNumber(u8 n, bool white = false) const {
        stage(Stage::LoadTalk, 0, n);
        if (white) textColour() = 7;
        stage(Stage::Says, LoadedTalk);
    }
    void tells(int n, bool white = false) const { tellsNumber(small(n), white); }
    void click() const { g.out->waitClick(); }
    void speakerLeaves() const { stage(Stage::SpeakerLeaves); }
    // or in the small window over the map
    void window(int who) const { stage(Stage::TalkWindow, number(who)); }
    void talks(int text) const { stage(Stage::TalkText, number(text)); }
    void talksNumber(u8 n) const { stage(Stage::LoadTalk, 0, n); stage(Stage::TalkText, LoadedTalk); }
    void talksLoaded(int n) const { talksNumber(small(n)); }
    static constexpr u16 LoadedTalk = 0xAF00;
    u8 &textColour() const { return g.own.course.textColour; }
    u8 whose() const { return team::whose(g.heroProgram); }                  // whose story it is, even if another one walks
    u8 storyHero() const { return whose() < 4 ? whose() : 0; }

    // pictures of the map's creatures, three banks; music
    u8 &bankOfMap(int bank) const { return g.own.floor.creatures[bank]; }
    void loadBank(int bank, int i) const { stage(Stage(int(Stage::Bank1) + bank), 0, small(i)); }
    void bank(int bank, int i) const { bankOfMap(bank) = small(i); loadBank(bank, i); }
    void noBank(int bank) const { bankOfMap(bank) = 0xFF; }
    void music(int i) const { g.own.floor.music = small(i); g.out->music(small(i)); }

    void sameMusic() const { g.out->music(g.own.floor.music); }
    void fade(int speed) const { g.out->fadeMusic(small(speed)); }
    void silence() const { g.out->waitFaded(); g.out->waitFrame(); }

    // many small changes at once: pairs of a place in the data and what it becomes
    void notes(std::initializer_list<int> l) const { for (auto i = l.begin(); i != l.end(); i += 2) note(i[0]) = small(i[1]); }
    void words(std::initializer_list<int> l) const { for (auto i = l.begin(); i != l.end(); i += 2) wideNote(i[0]) = number(i[1]); }
    void comes(int who) const { creature(who).flags &= ~Free; }
    void goes(int who) const { creature(who).flags |= Free; }
    void lay(int item, int place) const {     // on the ground
        const u16 what = number(item);
        GroundItem &i = groundPlace(g);
        i = {{u8(what), u8(what >> 8), 0, 0}, rules::place(number(place))};
    }
    // Takes things from the ground. When one is gone the original looks on from the first again, but not longer in all than it takes for 32.
    template <class F> void removeItems(F which) const {
        GroundItem *i = g.groundItems;
        for (int n = 32; n--; i++) {
            if (!which(*i)) continue;
            for (; i > g.groundItems; i--) *i = i[-1];
            i->slot.item = 0x80;
        }
    }
    Slot *carried(u8 item) const { return rules::carried(g, item, looked); }
    bool loses(int item) const { Slot *s = carried(small(item)); if (s) s->clear(); return s; }
    mutable u8 looked = 0;
    // The hero lies on the ground and gets up by himself.
    void lies() const { g.trap.harm = 0; hero.action = (hero.action & 0xC0) | 0x2C; g.heroStep = 0; g.heroMoved = 0; }
    // While the hero walks out of himself, an image of him stays behind.
    u16 &apart() const { return g.own.course.heroFlies; }
    Creature &image(int program) const {
        hero.state &= ~Shielded;
        g.guardTime = 0;
        Creature &c = newEffect(g, hero);
        c.program = small(program);
        apart() = 1;
        g.quietMove = 1;
        return c;
    }
    void together(Creature &c) const { apart() = 0; g.quietMove = 0; c.flags |= Free; hero.picture = 0; }
    void companionsLeave() const {
        // the third hero keeps his two
        for (Creature *c = g.heroProgram == 2 ? g.effects : g.companions; c < g.effects + 16; c++) c->flags |= Free;
    }
    // Squares of a list in the data become what another list says.
    void rebuild(int tiles, int places, int count) const {
        for (int i = 0; i < number(count); i++) g.ground[cellOf(place((&wideNote(places))[i]))] = (&note(tiles))[i];
    }
};

// ---- what several of the files need
inline bool isHero(const Event &e, u8 n) { return e.whose() == n; }
// Pieces of a floor that come and go; the map notes for each whether it is there.
inline void pieces(Event &e, int first, int firstNote, int count, int list, int tile, int there) {
    for (int i = 0; i < count; i++) {
        setGround(e.g, cellOfSquare((&e.wideNote(list))[e.small(first) + i]), e.small(tile));
        (&e.note(firstNote))[i] = e.small(there);
    }
}
// Water that this map lets flow itself: two rows of four pictures.
inline void flow(Event &e, int rests, int phase, int cells) {
    if (e.wideNote(rests)) return;
    const u8 picture = ((e.note(phase) + 1) & 3) << 2;
    u8 *const ground = &e.note(cells);
    for (int i = 0; i < 1024; i++) {
        const u8 tile = ground[i] & 0xFC;
        for (u8 first : {0x5C, 0xC8}) if (tile >= first && tile <= first + 12) ground[i] = first + picture;
    }
}
// The small map is drawn anew if somebody has asked for it.
inline void redraw(Event &e, int asked) {
    if (!e.note(asked)) return;
    e.note(asked) = 0;
    e.g.out->drawMiniMap();
}

// A list of moves is played as Stage::PlayMoves does it, and in each step the map moves something of its own as well.
template <class F> void playWith(Event &e, u16 moves, F own) {
    constexpr u8 End = 0xFF;
    Game &g = e.g;
    u8 &rest = g.own.course.pauseSteps;
    rest = 1;
    while (g.memory[moves] != End || rest != 1) {
        g.worldPause = 6;
        g.out->moveCreatures();
        moves = g.out->sceneStep(moves);
        doorsTick(g);
        own();
        g.tick++;
        g.out->drawFrame();
        g.out->waitFrame();
    }
}
// Some of what is said has names and numbers that are put into the text itself, in the map's program.
inline void intoText(Event &e, const u8 *from, int where, int letters) { std::copy_n(from, 2 * e.number(letters), const_cast<u8 *>(e.g.code) + e.number(where)); }
// Defined in timers.cpp
void patternFlows(Event &, int runs, int phase, int phases, int size, int pictures, int table, int colours);
void clouds(Event &, const int (&n)[12]);
void dragon(Event &, const int (&n)[11]);
void wings(Event &, int body, int sides, int left, int right, int when, int flash, int flashPicture);
void painful(Event &, int damage, int steps, int sound);

struct Puzzle { const char *name; void (*event)(Event &); bool (*lever)(Event &); };
}
