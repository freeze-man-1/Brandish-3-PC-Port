// What is left of the PC-9801VX that Brandish 3 was made for: its memory and its time, in which picture, music and effects have their turns.
#pragma once
#include "cpu.h"
#include "files.h"
#include "../draw/screen.h"
#include <cstddef>
#include <memory>
#include <string>

namespace pc98 {

struct SoundOut {                                    // what makes the sound (../sound/live_sound.cpp)
    virtual ~SoundOut() = default;
    virtual void write(int bank, u8 reg, u8 value) = 0;
    virtual void beeper(bool on, unsigned count) = 0;
    virtual void render(s16 *stereo, int frames) = 0;
    virtual void reset() = 0;
};
// What goes on beside the game's own course, each in its time: with every picture, with every tick of the music and of the
// effects. What the game does itself takes no time: the time goes on when the game waits, straight to the next of them. They wait while the game holds them off, as it does where it must not be disturbed.
struct Jobs { void (*picture)(); void (*effects)(); void (*music)(); };

class Machine {
public:
    static constexpr int MemorySize = 0x110000;       // as far as a segment and an offset reach; the game has the first 640 KB
    static constexpr double FrameHz = 56.4229;                                                 // 24.83 kHz / 440 lines

    static constexpr int SoundRate = 44100;
    explicit Machine(u8 *memory);
    bool start(const Files &game);                   // starts its BR3.EXE
    void frame();                                    // to the next vertical retrace; screen.pixels() is the picture then

    // ---- jobs, and when the next tick is due
    Jobs jobs{};
    void effectsIn(u16 count);                       // of 2.4576 MHz; 0 = 65536
    void effectsOff() { st.effectsAt = 0; due_ &= u8(~Effects); }
    void musicIn(u8 tempo);
    void musicOff() { st.musicAt = 0; due_ &= u8(~Music); }

    bool aside() const { return aside_; }            // one of the jobs is at work

    // ---- sound chip and beeper
    void chip(int bank, u8 reg, u8 value);
    u8   chipHas(u8 reg) const { return st.fmReg[0][reg]; }
    void beeperPitch(u16 count);
    void beeperOn(bool on);

    bool save(const std::string &file); bool load(const std::string &file);
    bool save(std::vector<u8> &to); bool load(const std::vector<u8> &from);
    void soundOut(std::unique_ptr<SoundOut> s) { sound_ = std::move(s); }
    std::vector<s16> heard;                          // stereo samples since somebody emptied it
    void replaySound();                              // everything the sound chip was told, once more (another chip, a loaded game)
    void hear();                                     // makes the sound up to now

    int (*begins)(void *) = nullptr;                 // the game's start; called as soon as the machine runs

    // ---- for those who go on
    Cpu cpu;
    Screen screen{cpu.irqOn};
    // The time is counted in parts of a second so small that those of the timer chip (2.4576 MHz) are whole numbers of them.
    static constexpr int Multiple = 12;              // (in saved games of older builds it may be another one)
    static constexpr s64 TimerSecond = 2457600, SecondOfTime = TimerSecond * Multiple, FrameLength = s64(double(SecondOfTime) / FrameHz);
    struct Line { u8 unused1 = 0xFF, waiting = 0, unused2[2]{}; };
    struct Handle { u8 used = 0, drive = 0, mode = 0, changed = 0; u32 at = 0; s32 slot = 0; };
    struct State {                                   // everything but memory and processor. In saved files: new things only at the end
        u32 version = 1; s32 multiple = Multiple; s64 now = 0, frameStart = 0;                 // in parts of a second, see SecondOfTime
        s64 effectsAt = 0, unusedAt[3]{}, musicAt = 0;                                          // when they are due; 0 = not running
        Line line[2];                                                                          // the jobs that wait: 1 effects, 4 picture; 10 music
        u16 unused1 = 0; u8 unused2[4]{}; u16 beepCount = 0;
        Screen::Kept screen; u8 drivesLight = 0;                                               // filled for the file
        u8 keyQueue[32]{}; u8 keyFirst = 0, keyCount = 0, keyByte = 0xFF, keyReady = 0;         // only in files of build 8.4 and older: keys on their way
        u8 unused4[20]{};
        u8 unused5[2]{}, fmReg[2][256]{}, unused6[2]{}, fmKeys[8]{}, beepOff = 8;
        // DOS (saved files have room for it, used or not)
        u8 drive = 0, cache = 8; u16 dtaSeg = 0, dtaOff = 0, psp = 0; Handle handle[20];
        struct { u8 name[11]; u8 drive; s32 slot; } search{};
    } st;

private:
    void untilItWaits();
    bool goOn();                                     // who waits, or who knows the place where the game stands (core.cpp)
    enum Job : u8 { Effects = 1, Picture = 2, Music = 4 };                                      // the first is the most urgent one
    void beside();
    bool exec(const Files &game);

    u8 *mem_; u8 due_ = 0; bool aside_ = false;
    std::unique_ptr<SoundOut> sound_; s64 heardTo_ = 0; double heardPart_ = 0;
};
static_assert(offsetof(Machine::State, screen) == 80 && offsetof(Machine::State, drivesLight) == 180 && sizeof(Machine::State) == 1032);       // as in saved games
}  // namespace pc98
pc98::Machine &b3m_machine();                        // the one there is (core.cpp)
