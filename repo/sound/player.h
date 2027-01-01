// The game's music and effects without the game: driver, chip and the two timers in one box.
// Needs the player's own files: BIOS.SYS (the driver's tables), a program's data (UTY, MAIN: the effects), songs (B3_BGMnn).
#pragma once
#include <functional>
#include <vector>
#include "chip.h"
#include "driver.h"

namespace sound {

class Player final : private Board {
public:
    Player(Kind, int rate = 44100);

    bool tables(const std::vector<u8> &biosSys);            // false: not the file this was made for. Resets everything.
    void effects(const std::vector<u8> &programData);       // unpacked MAIN, UTY or DEMO, second part
    void play(const std::vector<u8> &unpackedSong);
    void stop() { driver.stop(); }
    void fade(int step) { driver.fade(u8(step)); }
    void effect(int id, int priority = 255) { driver.effect(u8(id), u8(priority)); }
    void volume(float music, float effects) { musicGain = music; effectGain = effects; }

    void render(int16_t *stereo, int frames);
    bool stopped() const { return driver.stopped(); }
    double seconds() const { return now; }
    int rounds() const;                                     // how often the slowest voice of the song has gone back to its start
    void countRounds();                                     // after each music tick; render() does it
    Driver &inside() { return driver; }
    Chip chip;
    std::function<void(int bank, u8 reg, u8 value)> listen;

private:
    void write(int bank, u8 reg, u8 value) override;
    u8 has(u8 reg) override { return regs[reg]; }
    void musicTimer(u8 tempo) override { regs[0x26] = tempo; musicDue = served + 1152 * (256 - tempo) / 3993600.0; }
    void musicOff() override { musicDue = 1e18; }
    void effectTimer(u16 count) override { effectDue = served + (count ? count : 65536) / clock; }
    void beeperPitch(u16 count) override { beepCount = count; }
    void beeperOn(bool on) override { chip.beeper(on, beepCount); }

    std::vector<u8> memory; Kind kind; Driver driver;
    u8 regs[256] = {};
    unsigned beepCount = 0;
    static constexpr double clock = 2457600;
    double now = 0, served = 0, musicDue = 1e18, effectDue = 1e18;
    long long samples = 0;
    float musicGain = 1, effectGain = 1;
    u16 last[10] = {}; int turns[10] = {};
};

}  // namespace sound
