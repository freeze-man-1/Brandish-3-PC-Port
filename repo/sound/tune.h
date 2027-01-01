// A recording that takes the place of a song: OGG Vorbis or WAV (16 bit or float) with loop points.
// Loop: tags LOOPSTART and LOOPLENGTH (or LOOPEND) in an OGG, the "smpl" part of a WAV, or a text file beside it,
// <name>.loop, with "start end" in samples.  Without any of these the recording repeats from its start to its end;
// "0 0" in the text file: it is played once.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sound {

struct Tune {
    std::vector<float> samples;                         // left, right, left ...
    int rate = 44100;
    size_t loopStart = 0, loopEnd = 0;                  // in frames; equal = played once
    size_t frames() const { return samples.size() / 2; }
    static bool load(const std::string &file, Tune &to, std::string &why);
    static bool find(const std::string &folders, const std::string &name, Tune &to, std::string &file, std::string &why);
};
void saveWav(const std::string &file, const std::vector<int16_t> &stereo, int rate, size_t loopStart = 0, size_t loopEnd = 0);

// plays a Tune at any rate
struct TunePlayer {
    const Tune *tune = nullptr; double at = 0;
    void start(const Tune *t, double seconds = 0);
    void add(float *stereo, int frames, int rate, float gain);
};

}  // namespace sound
