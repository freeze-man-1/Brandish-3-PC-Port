// Only for a front end with a bag of its own: something out of the bag is used or put on at once, by the game's own rules.
#pragma once
#include "rules.h"

namespace rules::quick {
enum class Do : u8 { Nothing, Use, Wear, TakeOff, PutDown, OpenAndPut, IntoChest };      // OpenAndPut: a shut chest before him is opened first
constexpr int Worn = 6, All = 21;             // places: left hand, body, right hand, magic, two charms, then the bag
struct Wish { Do what = Do::Nothing; u8 place = 0, item = 0; };
inline Wish wish;                             // of the player, until the hero listens
enum class Answer : u8 { None, Done, Refused, NoRoom, Opened };           // Opened: the chest, the thing can follow
inline Answer answer;                         // what came of the last one

int placeFor(const Game &, u8 item);          // where it is worn, -1: nowhere
Do doing(const Game &, u8 item);              // what a click on it in the bag does
int freePlace(const Game &);                  // in the bag, -1: none
// Changes places like the page of the hero's things does. false: these do not go together, all is as before. Draws nothing.
bool wear(Game &, int from);
bool takeOff(Game &, int from);
// How hard one blow of the hero's hits, played through again and again with other luck. Only on a copy of the game's memory with an Outside
// that does nothing: this moves him elsewhere and sends everybody else away. like: who is hit, sides: 0 from behind, 1 from the side, 2 from the front.
struct Hits { u16 least = 0, most = 0; bool any() const { return most != 0; } };
Hits tryBlows(Game &, const Creature &like, int side);
bool work(Game &);                            // does what is wished; false: nothing was
}
