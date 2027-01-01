// saves.cpp: every saved game is one file in the folder "saves", written in the background, whole or not at all.
#pragma once
#include "randomize.h"
#include "../repo/machine/files.h"
#include <cstdint>
#include <string>
#include <vector>

namespace engine::saves {
using Bytes = std::vector<std::uint8_t>;
struct Save { std::string id, title, where; int level = 0; long long time = 0; bool good = false; };       // id: quick, auto1.., slot1.., before

// A new game from the player's own untouched floors; what was played until now becomes a save. choice null: everything where it always was.
bool canBegin();                                               // are there the files of a disk 0 or 8 as it was at first?
bool begin(const randomize::Choice *choice, std::uint32_t dungeon = 0);      // dungeon: the seed of one, in place of the story. false: it has said why
void lookForFresh();                                           // files have been added
// The import (gamefolder.cpp): the player's files from disk 0 or the CD, kept once as they are and once more if nobody has played on them.
std::string takeFirst(const std::string &work, const pc98::Files &from);
bool hasFirst(const std::string &work);
bool hasUntouched(const std::string &work);
pc98::Files untouchedFloors(const std::string &work);         // the player's files as they were at first, or else as they came
pc98::Files &files();                                          // the player's files as the game sees them; written(): the game has changed one
void written();
pc98::Files floors();                                          // those with the floors as they were at first, if there are such
std::string start(const std::string &work);                    // before the machine starts; empty: all is well
void frame(bool playing);                                      // before each frame of the game
void finish();                                                 // the program ends: waits until all is written
const std::vector<Save> &list();                               // in the order in which they are shown
std::string freeSlot();                                        // the first slot without a save, empty: there are enough
std::string title(const std::string &id);
bool keep(const std::string &id);                              // not while busy()
bool bring(const std::string &id);                             // the game as it was then; what is played now goes to "before" first
void remove(const std::string &id);
bool keepAt(const std::string &file);                          // the same for a file elsewhere (cheats), written when it returns
bool bringFrom(const std::string &file);
void say(const std::string &text);                             // for the player, on the screen
std::string takeNote();
}
