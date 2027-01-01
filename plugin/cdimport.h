// The CD version of Brandish 3 as a source: its files hold the same pictures, maps and texts as the floppy disks, and the same
// program built once more. Here they become the files that the engine reads. Nothing writes to the player's CD.
#pragma once
#include <string>
namespace engine {
// from: an image of the CD (.chd, .cue, .bin, .img, .iso) or a folder with its files. Puts what is missing into the folder of the game
// (gamefolder.h), and cdmusic/BGMnn.wav. Returns "" or, for the player, why it did not work; "?" = not Brandish 3 at all.
std::string importCd(const std::string &from, const std::string &work);
}
