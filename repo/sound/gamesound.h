// Finds the songs and effects in the game's files (needs port/gamefiles.h).
#pragma once
#include <string>
#include <vector>
#include "songs.h"
#include "../machine/files.h"
namespace sound {
GameSound fromFiles(const pc98::Files &);
// For a menu: starts writing in the background, or says how far it is. The sentence is for the player.
std::string exportInBackground(const pc98::Files &, const std::string &folder);
}
