// A dungeon of its own: floors that are made anew for each game, apart from the story, one below the other.
// Pictures, music, monsters and things come from the player's own untouched floors; only the plan is made here.
#pragma once
#include <cstdint>
#include <string>

namespace engine::dungeon {
constexpr std::uint32_t MostSeed = 999999;
// The floors, from the first to the last: each takes the place of one of the story's, with its pictures and monsters, and has things of the
// story's floors from..to. No monster is stronger than that; the story would have given the hero more time to grow.
struct Slot { std::uint8_t map, from, to, music, life, strength, defence, level; };
constexpr Slot Slots[] = {
    {3, 2, 7, 14, 8, 5, 2, 5}, {5, 2, 9, 14, 16, 8, 5, 7}, {13, 4, 12, 20, 28, 12, 9, 10}, {14, 9, 14, 21, 38, 17, 14, 13},
    {17, 10, 17, 26, 52, 23, 19, 16}, {26, 13, 20, 22, 68, 31, 25, 19}, {31, 16, 27, 29, 84, 40, 32, 23}, {37, 19, 32, 34, 100, 50, 40, 27},
};
struct Start { std::uint8_t map, x, y, facing; };              // where the hero begins
std::uint32_t mark(std::uint32_t seed);                        // for the game's own saves, as that of a randomized game
bool read(std::uint32_t mark, std::uint32_t &seed);            // false: no game of this kind
bool build(std::uint8_t *floors, std::uint32_t seed, Start &); // the same seed gives the same dungeon on every computer. false: it could not be made
std::string check(const std::uint8_t *floor, const Start &);   // can all of one floor be reached, and the way out without the locked parts? Empty: yes
std::string checkStairs(const std::uint8_t *floors, const Start &);         // does each floor lead to the next one's entrance?
}
