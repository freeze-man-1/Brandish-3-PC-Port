// Lists for people who make mods, written from the player's own game.
#pragma once
#include "mods.h"
// maps: the files with the floors. Returns what to tell the player.
std::string exportLists(const std::string &folder, const pc98::Files &game, const pc98::Files &maps, const ItemTable &, const TextTable &, Log);
