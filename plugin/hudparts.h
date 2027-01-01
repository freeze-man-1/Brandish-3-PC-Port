// What hud.cpp and mapbook.cpp draw with: both make pictures from the game's letters, colours and map.
#pragma once
#include "engine.h"
#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace engine::hudparts {
using Colour = std::array<int, 3>;
constexpr Colour White{255, 255, 255}, Gold{250, 214, 130}, Warning{255, 112, 88}, Black{0, 0, 0};
constexpr int Unseen = 7;
extern HudPart *to;                                            // the picture under work
extern float light;                                            // 0 to 1: the game's colours fade when it goes from map to map

void dot(int x, int y, Colour);
void box(int x, int y, int wide, int high, Colour);
void text(int x, int y, const std::string &, Colour);          // small letters, 8 dots each: A to Z, 0 to 9 and - . ! '
Colour ofGame(int number);

int seenAt(unsigned cell);                                     // what the game's map says of it: 0-7 one colour, 8-15 with a heart; Unseen
unsigned heroCell();                                           // cells: x * 32 + y; 1024: nowhere
std::string floorName();
void textTo(int right, int y, const std::string &, Colour);
void thing(int number, int x, int y);                         // the picture of a thing, 32 x 32
void heroSign(int x, int y, int facing);                       // 8 x 8

// w white, g gold, o orange, r red, b blue, s steel, n green
struct Sign { const char *name; const char *dots[9]; };
void drawSign(int x, int y, const Sign &);                     // x, y: its middle

enum class Kind : u8 { None, Shop, Weapons, Magic, Tools, Healer, Inn, Spring, Cards, Reels, Prizes, Arena, Coins, Ferry };
struct Place { float x, y; Kind what; int squares; };           // in squares; the middle of those that belong together
extern std::vector<Place> places;
void lookForPlaces();
const Sign &signOf(Kind);
std::vector<std::pair<int, bool>> locked();                    // cells of this map; true: a door, false: a chest
void lockSign(int x, int y, bool door);                        // 8 x 8, x, y: its corner
enum class Find : u8 { Crack, Switch, StrangeWall, StrangeFloor, Door, Way };                    // what he has come by; Door, Way: not yet entered
struct Found { int cell; Find what; };
std::vector<Found> finds();                                    // on this map
void findSign(int x, int y, Find);                             // 8 x 8, x, y: its corner
const char *nameOf(Find);
}

// mapbook.cpp: what the player has written into the map himself, and the way he came
namespace engine::mapbook {
extern unsigned version;                                       // counted up at each change of what the small map shows
// at: from squares (the middle of the first is .5, .5) to dots, false: outside. turned: quarters by which the map lies turned
using At = std::function<bool(float x, float y, int &px, int &py)>;
void drawMarks(const At &, float perSquare, int turned, bool steps, bool paths, bool stamps);
std::string noteAt(unsigned cell);                             // there or on a square beside it, or nothing
}
