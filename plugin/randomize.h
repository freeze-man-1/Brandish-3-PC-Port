// A new game with other things on its floors. Ordinary loot changes places with ordinary loot; whatever a floor may ask for (keys, things
// of the story, spells, rings, hammers, bombs, coins ...) stays where it always was, so every game can be played to its end. The ordinary
// monsters of a floor and the weapons and armour in shops may change as well.
#pragma once
#include <cstdint>
#include <string>

namespace engine::randomize {
enum Kind : std::uint8_t { Fixed, Weapon, Armour, Shield, Potion, Rare, Money };
Kind kindOf(std::uint8_t item);                                // what may change places with what
constexpr int Maps = 59, FloorSize = 0x1800;                   // the floors as the game's disk has them, one behind the other
struct Choice {
    std::uint32_t seed = 0;                                    // 1 to MostSeed
    bool everywhere = false, weapons = true, potions = true, gold = true;
    int monsters = 0;                                          // 0 as always, 1 mixed, 2 with leaders among them
    bool shops = false;
    bool operator==(const Choice &) const = default;
};
constexpr std::uint32_t MostSeed = 999999;
std::uint32_t mark(const Choice &);                            // four bytes that stay in the game's own saves; a normal game has 0 there
bool read(std::uint32_t mark, Choice &);                       // false: a normal game
std::string words(const Choice &);
int shuffle(std::uint8_t *floors, const Choice &);             // the same choice gives the same game on every computer. Returns how many things moved
struct Good { std::uint8_t item, uses, bonus, extra; };        // on a shelf
struct Worth { std::uint8_t kind; std::uint32_t price; };      // of an item, from the game's own table
constexpr int MostGoods = 24;
int stock(Good *shelf, int goods, int map, int shop, const Choice &, const Worth *items);      // what this shop has instead; returns how many. Always the same in one game
}
