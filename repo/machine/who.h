// Who goes on at a place of the game's program. Each part of the C++ answers for its own places, directly from its lists.
#pragma once
#include "b3game.h"
#include "begins.h"
#include <algorithm>
#include <cstring>
#include <vector>

struct Who { b3_fn fn; void *user; };
using Take = bool (*)(Who, void *);              // true: that was the right one, ask no further
using Finder = bool (*)(uint16_t at, Take, void *);

// In this order they are asked (core.cpp). Each: the place, in the segment of the game's program.
bool cheatsAt(uint16_t at, Take, void *);        // ../port/hero.cpp
bool rulesAt(uint16_t at, Take, void *);         // ../rules/live.cpp: those of the game itself
bool drawingAt(uint16_t at, Take, void *);       // ../draw/drawlive.cpp
bool filmsAt(uint16_t at, Take, void *);         // ../films/live_films.cpp
bool startupAt(uint16_t at, Take, void *);       // ../system/startup.cpp
bool programsAt(uint16_t at, Take, void *);      // ../rules/live.cpp: those of the hero, the map and the monsters

// A list of routines, by the places where they begin. Different programs are loaded to the same places: a routine is only
// there if the first bytes of its program are.
class Beginnings {
public:
    template <class List> void of(const List &routines) {
        all_.clear();
        for (const auto &r : routines) all_.push_back({r.entry, uint16_t(all_.size()), r.begins});
        std::stable_sort(all_.begin(), all_.end(), [](const One &a, const One &b) { return a.at < b.at; });
    }
    void none() { all_.clear(); }
    // f(number in the list) for each that begins there now, until one says true
    template <class F> bool each(uint16_t at, const uint8_t *there, F f) const {
        std::size_t i = std::size_t(std::lower_bound(all_.begin(), all_.end(), at, [](const One &a, uint16_t b) { return a.at < b; }) - all_.begin());
        if (i == all_.size() || all_[i].at != at) return false;
        const uint32_t now = pc98::begins(there);
        for (; i < all_.size() && all_[i].at == at; i++)                     // (f may load another list)
            if (all_[i].begins == now && f(std::size_t(all_[i].number))) return true;
        return false;
    }
private:
    struct One { uint16_t at, number; uint32_t begins; };
    std::vector<One> all_;
};
