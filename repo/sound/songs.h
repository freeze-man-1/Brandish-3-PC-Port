// Songs and effects of the player's own copy as WAV files.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "driver.h"

namespace sound {

struct GameSound {                                          // unpacked from the player's disks
    std::vector<u8> biosSys;
    std::map<int, std::vector<u8>> songs;                   // number -> B3_BGMnn
    std::vector<u8> gameEffects, menuEffects;               // data of MAIN and of UTY
};

// Seconds; plays from 0 to end, then from loopStart on.  exact = false: the voices are of different lengths and do not
// meet again within ten minutes; then it is the time the longest voice takes.
struct SongLength { double loopStart = 0, end = 0; bool loops = false, exact = true; };

struct ExportOptions { Kind kind = Kind::Opna; int rate = 44100; int rounds = 1; double fade = 0; bool drums = true, effects = true; };

SongLength measure(const GameSound &, int song, Kind);
// Writes BGMnn.wav (with loop points, unless it is to be faded out) and effects/game_nn.wav, effects/menu_nn.wav. Returns the number of files.
int exportSounds(const GameSound &, const std::string &folder, const ExportOptions &, const std::function<void(const std::string &)> &log);

}  // namespace sound
