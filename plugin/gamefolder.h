// The folder "game" beside the saves: the game's files, taken out of the player's disk images or CD once. From then on nobody needs those.
#pragma once
#include "../repo/machine/files.h"
namespace engine {
std::string gameFolder(const std::string &work);
// The parts of the game (by the numbers of its disks, 0 to 7) that are not there yet.
std::vector<int> missingParts(const std::string &work);
// Takes the files of one part out of `from`, if they are not there yet. Returns "" or what is wrong, for the player.
std::string takePart(const std::string &work, int number, const pc98::Files &from);
std::string importDisk(const std::vector<std::uint8_t> &image, const std::string &work, int &number);       // number as in diskimage.h; work empty: only that
bool wantsPart(const std::string &work, int number);           // also an untouched disk 0, for new games
}
