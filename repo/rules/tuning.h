// What a player may turn up or down. Every value starts at "as the original"; then the rules below do nothing.
#pragma once
#include <cstdint>

namespace rules {
struct Tuning {
    int experience = 100, growth = 100;       // percent: level; strength, intellect and resistance
    int dealt = 100, taken = 100;             // percent of the damage
    int gold = 100;                           // percent of what is found
    int weaponsWear = 1, poisonHurts = 1;
    int walkPace = 100;                       // percent: how fast the game's steps follow each other while the hero is on the move
};
inline Tuning chosenTuning;
inline const Tuning *const tuning = &chosenTuning;

inline uint16_t percent(uint32_t value, int p) {
    if (p == 100 || value == 0) return uint16_t(value);
    const uint32_t v = value * uint32_t(p) / 100;
    return uint16_t(v < 1 ? 1 : v > 0xFFFF ? 0xFFFF : v);
}
}
