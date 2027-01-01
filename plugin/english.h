// The English texts, made on the player's computer out of their own copy of CODEC BABEL's fan translation: a patch (.bps) for the CD version.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace engine {
// Writes english.tsv into the work folder, which holds the game's files already (from disks or CD). Returns "" or what is wrong, for the player.
std::string importEnglish(const std::vector<std::uint8_t> &patch, const std::string &work);
}
