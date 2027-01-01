// Brandish 3's music and sound effect driver.
//
// The game came with three drivers: for the beeper, for the PC-9801-26K board (YM2203: 3 FM + 3 SSG voices)
// and for the PC-9801-86 board (YM2608: 6 FM + 3 SSG voices + drums).  This class does the work of all three.
// It knows nothing about the machine around it: it reads and writes the 64 KB data segment of the game, where its
// own variables, the song and the effects live too, and talks to the sound board through Board.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace sound {

using u8 = uint8_t; using u16 = uint16_t; using s8 = int8_t; using s16 = int16_t;

enum class Kind { Beeper, Opn, Opna };              // numbers as in the game's settings: BGM0, BGM1, BGM2

struct Board {
    virtual ~Board() = default;
    virtual void write(int bank, u8 reg, u8 value) = 0;  // sound chip; bank 1 = registers of FM voices 4-6 (YM2608)
    virtual u8 has(u8 reg) = 0;                          // what the chip was last told; only the mixer register 7 is ever asked for
    virtual void musicTimer(u8 tempo) = 0;               // the next musicTick, in 256 - tempo steps of 0.29 ms
    virtual void musicOff() = 0;
    virtual void effectTimer(u16 count) = 0;             // the next effectTick, in cycles of a clock of 2.4576 MHz
    virtual void beeperPitch(u16 count) = 0;
    virtual void beeperOn(bool) = 0;
};

#pragma pack(push, 1)
struct Channel {                                    // 32 bytes
    u8 wait, unused1;                               // ticks to the next note
    u16 at;                                         // next byte of the notes
    u8 type;                                        // FM: algorithm; SSG: 80 no noise, 40 no tone, 1F noise pitch
    u8 patch;                                       // FM: instrument; SSG: place in the envelopes; drums: which
    u8 volume, note;
    s8 detune;
    u8 gate;                                        // note is released this many ticks before its end
    u8 ties;                                        // bit 0: tied to the next note; older notes above
    u8 envStep, envWait, envGoal, envLevel;
    u8 unused2[2];
    u8 bendDelay, bendWait;                         // vibrato: ticks before it starts, ticks between steps
    u16 bendStep;
    u8 bendTurns;                                   // steps until it turns round
    u8 bendTicks; s16 bend; u8 bendCount;           // the same, running
    u16 pitch;
    u8 pan;                                         // FM: register B4; SSG: octave
    u8 shown;                                       // volume last sent to the chip
    u8 number, flags;
    enum { NewNote = 1, NewSound = 2, Silent = 4, NoBend = 8, Covered = 0x40, Ended = 0x80 };
};
struct Envelope { u8 step, wait, goal, level; };    // four of them per sound: attack (with first level), two more, release

struct State {                                      // DS:2CB0
    Channel ch[12];                                 // 0-2 FM 4-6, 3-5 FM 1-3, 6-8 SSG, 9 drums, 10-11 effect (covers SSG 2 and 3)
    u8 length[16];                                  // operand bytes of commands F0-FF
    u8 stopped; u16 ticks;
    u8 fading, fadeStep;
    u8 effectPriority, effectWanted;                // the game writes these two; wanted 80 = none
    u8 master;                                      // FF = full, sinks while fading
    u8 inEffect;                                    // 3 while effects are played, else 0
    u8 muted;                                       // writes are dropped: an effect uses the voice
    u16 unused2; u8 unused3;
    u8 tempo, effectTempo;                          // timer = 256 - tempo
    u16 unused4, oldMusic[2], oldTimer[2], unused5;
    u8 unused6[17];
    u8 bank;                                        // 4 while FM 4-6 are worked on
    u8 loaded, wantedKind, effectsOff;
    u16 musicBusy, effectBusy;                      // ticks that came while one was running
    u8 fmVolume[20], carriers[8];
    u16 fmPitch[12], ssgPitch[12];
    u16 timerUnit, unused[1];
    u8 beeperFm;                                    // the beeper plays an FM voice of the song
    u8 envelope[16][16];                            // 10-14 are written by songs
};
#pragma pack(pop)
static_assert(sizeof(Channel) == 32 && sizeof(State) == 0x2FC5 - 0x2CB0);

class Driver {
public:
    enum : u16 { StateAt = 0x2CB0, SongPointer = 0x3139, Effects = 0x6000, BeeperEffects = 0x6100, KeyCtrl = 0x5976 };

    Driver(u8 *dataSegment, Board &b, Kind k) : ds(dataSegment), board(b), kind(k), s(*reinterpret_cast<State *>(dataSegment + StateAt)) {}

    void start();                                   // chip to a known state, timers on
    void remove();
    void play();                                    // the song at SongPointer
    void stop();
    void fade(u8 step) { s.fadeStep = step; if (!s.stopped) s.fading = 1; }     // ends in stop() (beeper: at once)
    void effect(u8 id, u8 priority) { if (s.effectsOff != 1 && priority >= s.effectPriority) { s.effectPriority = priority; s.effectWanted = id; } }

    void musicTick();                               // timer B of the sound chip; beeper: does nothing
    void effectTick();                              // the PC's timer; beeper: music and effects

    bool stopped() const { return s.stopped; }
    State &state() const { return s; }
    u8 *memory() const { return ds; }

private:
    enum class Part { Fm, Ssg, Drums, Beep };
    static constexpr u8 End = 0xFF;                 // "this channel is finished for this tick"

    u8 *ds; Board &board; Kind kind; State &s;

    u8 &b(u16 at) { return ds[at]; }
    u16 w(u16 at) { return u16(ds[at] | ds[u16(at + 1)] << 8); }
    u8 table(size_t at) { return ds[u16(StateAt + at)]; }
    u16 pitchTable(size_t at, u8 note) { return w(u16(StateAt + at + 2 * (note & 15))); }
    u8 *env(int at) { return &s.envelope[0][0] + at; }
    int firstFm() const { return kind == Kind::Opna ? 0 : 3; }
    Channel *song() { return s.ch; }
    Channel &drums() { return s.ch[9]; }
    u8 *drumLevel() { return &drums().envStep; }    // six bytes, B8 of the drums' record

    void out(u8 reg, u8 value);
    void musicTimer(); void effectTimer(); void beeperTimer();
    void quietSsg(); void silence(); void resetPan();
    template <class F> void eachFm(F f);

    void musicStep(); void effectStep(); void beeperStep();
    void wantedEffect(); void startEffect(Channel &, u16 notes, Channel &covered);
    void rewindLoops(const Channel &);
    bool allEnded(int from, int count);

    bool command(Part, Channel &, u16 &p, u8 code); // false: channel done
    bool fmEnd(Channel &), ssgEnd(Channel &), beepEnd(Channel &), drumsEnd(Channel &);
    bool nextNote(Part, Channel &, u16 &p);
    void takeNote(Channel &, u16 &p);

    void fmTick(Channel &); void keyOn(Channel &); void keyOff(Channel &); void loadPatch(Channel &);
    void fmLevel(Channel &); void fmPitch(Channel &, u16); u16 fmNote(const Channel &);

    void ssgTick(Channel &); void envelopeTick(Channel &, bool beep); void attack(Channel &); void release(Channel &);
    void level(Channel &, u8), beepLevel(Channel &, u8); void mixer(Channel &); void ssgPitch(Channel &); void ssgNote(Channel &);
    void ownEnvelope(Channel &, u16 &p);

    void drumsTick(); void drumsLevel(); template <class F> void eachDrum(F f);

    void beepTick(Channel &); void beep(const Channel &); void beepOff();

    void bendStart(Channel &); void bendStep(Channel &); void bendTurn(Channel &);
};

}  // namespace sound
