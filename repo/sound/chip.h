// The sound chip as a stream of samples: register writes in, 16 bit stereo at any rate out.
// FM and SSG voices come from ymfm (Aaron Giles, BSD 3-Clause, see third/ymfm/LICENSE).  The drums of the YM2608 are
// sampled in a ROM inside the chip, which is not ours to give away: Drums makes sounds of its own in their place.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

namespace sound {

class Chip {
public:
    struct Gains {                                  // 1 = as on the PC-98
        float fm = 1, ssg[3] = {1, 1, 1}, drums = 1, beeper = 1;
    };
    explicit Chip(int rate = 44100);
    ~Chip();

    void reset();
    void write(int bank, uint8_t reg, uint8_t value);   // takes effect at the next sample rendered
    void beeper(bool on, unsigned count);               // square wave, count in cycles of 2.4576 MHz
    void render(int16_t *stereo, int frames);           // writes frames * 2 values
    void render(float *stereo, int frames);             // the same before clipping, 1.0 = full scale
    void gains(const Gains &);                          // slides there within a few milliseconds
    bool drum(int which, const std::vector<float> &mono, int rate);     // 0-5: bass, snare, top cymbal, hi-hat, tom, rim: another sound for it
    void silenceDrums();                                // for good: no stand-ins
    int rate() const;

private:
    struct Inside;
    std::unique_ptr<Inside> in;
};

}  // namespace sound
