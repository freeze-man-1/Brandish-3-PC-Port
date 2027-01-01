// The scenes in the dungeon that the endings show again: a small copy of the game's own view of the dungeon, with
// actors that follow a script. Only what the films really use is here.
#pragma once
#include "film.h"
#include <vector>

namespace films {

struct Spot {                                      // four steps to a square of the map
    u8 y, x;
    bool operator==(const Spot &) const = default;
};
struct Step { std::int8_t y, x; };
inline Spot operator+(Spot p, Step s) { return {u8(p.y + s.y), u8(p.x + s.x)}; }
inline Step operator*(Step s, int n) { return {std::int8_t(s.y * n), std::int8_t(s.x * n)}; }

struct Actor {                                     // 46 bytes, as in the game itself
    enum Flags : u8 { Free = 0x80, NotThere = 0x40, Unreal = 0x20, Small = 4 };
    enum State : u8 { Drawn = 0x80, InFront = 0x40, OnFloor = 0x20, HasTurned = 1 };
    enum Look : u8 { Between = 1, Leaping = 2, WasHit = 4, Lit = 8, Posing = 0x40 };
    enum Traits : u8 { Reflects = 8 };
    u8 flags, state, look, traits;
    u8 moving;                                     // 1: moves by itself for some steps
    u8 action;                                     // bits 0-2 phase, 3-5 what it does, 6-7 direction of the step under way
    u8 picture, kind;
    Spot place, target;
    u8 facing, program, pace, wait;
    Word life;
    u8 between_[2];
    u8 pose, pose2_;
    u8 more_[2];
    Word power;
    u8 more2_[2];
    Word strength;
    u8 more3_[8];
    u8 steps, direction;
    Word clock;
    u8 more4_[4];

    int doing() const { return action >> 3 & 7; }
    int phase() const { return action & 3; }
};
static_assert(sizeof(Actor) == 0x2E);

class Memories : public Film {
public:
    using Film::Film;
    // A stage set up by prepare(). The original's callers, the outermost first, for the bridge.
    void play(u16 script);
    void prepare(u16 stage);
    void loadLetters();                            // pictures that all stages share
    u8 bookPage() const { return d.byte(0x76D3); } // number of the picture after it

private:
    // ---- actors
    static constexpr u16 Hero = memory::Creatures, Effects = memory::Effects, Companions = memory::Companions;
    Actor &actor(u16 at) const { return *reinterpret_cast<Actor *>(d.at(at)); }
    Actor &hero() const { return actor(Hero); }
    u16 address(const Actor &a) const { return u16(reinterpret_cast<const u8 *>(&a) - d.base); }
    u8 view() const { return d.byte(0xBDE); }      // where the hero looks: up in the picture
    Step ahead(int direction) const;
    Step aslant(int direction) const;              // 0-3 the four sides, 4-7 the corners

    // ---- the stage
    u8 height(Spot) const;
    bool inside(Spot p) const { return p.x < 0x80 && p.y < 0x80; }
    bool shut(Spot p, u8 limit) const { return !inside(p) || height(p) >= limit; }
    u8 walkLimit() const { return d.byte(0x649A); }
    u8 flyLimit() const { return d.byte(0x649B); }
    void loadTiles(u8 number, u8 archive);
    void loadActors(u8 number, u8 archive);
    void loadHero(u8 number, u8 hero);
    void countTransparent(u16 firstTile, u16 count);
    void numberTiles(u16 at, u16 count, u16 first);
    void warmColours(u16 from);
    void moveWater();

    // ---- the script
    u16 scriptStep(u16 script);
    void command(u8 what, u16 &script, Actor *&who);
    void sceneFunction(u16 number, Actor &who);
    void walkActors();
    void titleStep();
    void prepareWords(u16 text);
    void stageRule();                              // what holds in this stage each time

    // ---- the picture
    u16 cut_ = 0;
    void drawView();
    void composeGround(Spot at);
    void findVisible();
    void drawActors();
    void drawActor(Actor &, u16 picture, Spot at);
    void drawActorPicture(Actor &, u16 picture, Spot at);
    u16 pictureOf(const Actor &) const;
    u16 groundTiles(Spot square) const;
    u16 combine(u16 below, u16 above);
    u8 *tile(u16 number) const { return segment(d.tiles) + number * 128; }
    bool visible(Spot) const;

    // ---- how actors move
    void step(Actor &, int direction);             // a quarter of a square on
    void tryStep(Actor &, int direction);
    Actor *actorAt(const Actor &self, int direction) const;
    Actor *touching(const Actor &self) const;
    Actor *preyAhead(const Actor &) const;
    u8 preyAround(const Actor &) const;
    bool heroIsPrey() const;
    enum class Walk { Turned, TurnedAtCorner, Moved };
    Walk wander(Actor &);
    bool canWalk(const Actor &, int direction) const;
    void turnTo(Actor &, u8 around);
    void turnAtRandom(Actor &);
    u8 towardsHero(const Actor &) const;
    bool seesHero(const Actor &) const;
    void hit(const Actor &attacker, Actor &victim);
    Actor &newEffect(u16 model = 0x6570);
    Actor *newCompanion(u16 model);

    void actAll();                                 // memories_actors.cpp
    void act(Actor &);
    void placeEffect(Actor &, u8 kind, u8 picture, u8 program, u8 wait, Spot, u8 facing);
    void showOnce(Actor &);
    void stroller(Actor &);
    void missile(Actor &);
    void bolt(Actor &);
    void fire(Actor &);
    void arrow(Actor &);
    void fighter(Actor &);
    void fighterVanishes(Actor &);
    void fighterRests(Actor &);
    void fighterSeesHero(Actor &);
    void fighterShoots(Actor &);
    void trace(Actor &, u8 wait);
    void soldier(Actor &);
    void shadow(Actor &);
    void shadowFires(Actor &, u8 kind, u8 picture, u8 wait, u16 power);
    void beastBody(Actor &);
    void beastHead(Actor &);
    Actor &beastFlame(Actor &, u8 picture);
    void burst(Actor &);
    void spirit(Actor &);
    void familiar(Actor &);
    void guest(Actor &);

    // ---- what holds in each stage
    void ringOfGuards();
    void twoAtOnce();
    void threeSnakes();
    void snake(Actor *head);
    void bigBeast();
    Actor &effectAtHero(u8 kind, u8 picture, u8 program, u8 wait, int steps);
    void burstOfFour(Actor &, u8 kind, u8 picture);
    void rowOfFire(Actor &, bool bigFirst);
    void scatter(u8 picture);
};
}
