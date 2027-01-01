#include "live_sound.h"
#include "../machine/begins.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <future>
#include <memory>
#include <string>
#include <vector>
#include "b3game.h"
#include "chip.h"
#include "driver.h"
#include "machine.h"
#include "memory.h"
#include "tune.h"

using namespace sound;

namespace {

constexpr u16 Code = memory::ServiceSegment, Data = memory::DataSegment;                 // segments of the resident part and of the game's data

// ---- where the game calls its driver (BGM0, BGM1, BGM2, all loaded at 0B99:1880) ----

enum What { Play, Stop, Begin, Remove };
struct Place { Kind kind; What what; u16 at; std::uint32_t begins; };
#include "places.inc"

std::string logName = "sound.log";
void say(const char *f, ...) {
    static int lines; if (lines++ > 500) return;
    if (FILE *o = std::fopen(logName.c_str(), "a")) { va_list a; va_start(a, f); std::vfprintf(o, f, a); va_end(a); std::fclose(o); }
}

// ---- the driver's sound chip, beeper and clocks ----

struct Direct final : Board {
    void write(int bank, u8 reg, u8 value) override { b3m_machine().chip(bank, reg, value); }
    u8 has(u8 reg) override { return b3m_machine().chipHas(reg); }
    void musicTimer(u8 tempo) override { b3m_machine().musicIn(tempo); }
    void musicOff() override { b3m_machine().musicOff(); }
    void effectTimer(u16 c) override { b3m_machine().effectsIn(c); }
    void beeperPitch(u16 c) override { b3m_machine().beeperPitch(c); }
    void beeperOn(bool on) override { b3m_machine().beeperOn(on); }
} direct;

// Which driver is at work, or none, stands at the game's own place for it (and so in its saved games): the addresses of the ticks.
constexpr u16 EffectTicks = 0x20, MusicTicks = 0x50;
struct Ticks { Kind kind; u16 music, effects; };
constexpr Ticks ticks[] = {{Kind::Beeper, 0, 0x19E7}, {Kind::Opn, 0x1B2E, 0x1BC1}, {Kind::Opna, 0x1BF9, 0x1CDA}};

const Ticks *atWork() {
    if (b3_rw(0, EffectTicks + 2) != Code) return nullptr;
    for (const Ticks &t : ticks) if (b3_rw(0, EffectTicks) == t.effects) return &t;
    return nullptr;
}
void takeOver(u16 at, u16 (&kept)[2], u16 own) {
    kept[0] = b3_rw(0, at); kept[1] = b3_rw(0, u16(at + 2));
    b3_ww(0, at, own); b3_ww(0, u16(at + 2), Code);
}
void giveBack(u16 at, const u16 (&kept)[2]) { b3_ww(0, at, kept[0]); b3_ww(0, u16(at + 2), kept[1]); }

void startDriver(Driver &d, const Ticks &t) {
    State &s = d.state();
    if (t.kind == Kind::Beeper) takeOver(EffectTicks, s.oldMusic, t.effects);
    else { s.tempo = 0xC6; takeOver(MusicTicks, s.oldMusic, t.music); takeOver(EffectTicks, s.oldTimer, t.effects); }
    s.timerUnit = 0x02C4;                                   // a tick of the effects, in cycles of the clock
    b3m_machine().effectsOff();
    d.start();
}
void removeDriver(Driver &d, const Ticks &t) {
    State &s = d.state();
    d.remove();
    b3m_machine().effectsOff();
    if (t.kind == Kind::Beeper) return giveBack(EffectTicks, s.oldMusic);
    giveBack(MusicTicks, s.oldMusic); giveBack(EffectTicks, s.oldTimer);
}

void order(const Place &p) {
    Driver d(b3_ram(Data, 0), direct, p.kind);
    switch (p.what) {
    case Play: d.play(); break;
    case Stop: d.stop(); break;
    case Begin: startDriver(d, ticks[int(p.kind)]); break;
    case Remove: removeDriver(d, ticks[int(p.kind)]);
    }
}

// ---- the sound itself ----

int sampleRate = 44100;

struct Record { std::shared_ptr<Tune> tune; std::string name, file, why; };
struct Output {
    std::unique_ptr<Chip> chip;
    float music = 1, effects = 1;
    std::string folders;
    std::future<Record> loading; std::vector<Record> kept; std::string wanted;
    std::shared_ptr<Tune> tune; TunePlayer player; float level = 0;
    bool playing = false; u16 lastTicks = 0;
} out;

const State &state() { return *reinterpret_cast<const State *>(b3_ram(Data, Driver::StateAt)); }
// The driver's variables mean something only while a driver is there.
bool alive() { const u16 head = b3_rw(Code, 0x1882); return head == 0x188A && state().loaded < 3; }

std::string songName() { const u8 n = *b3_ram(Data, 0x3138); return {'B', 'G', 'M', char('0' + n / 10 % 10), char('0' + n % 10)}; }

void beginSong(bool fromLoad) {
    out.playing = true; out.player.start(nullptr); out.tune.reset(); out.wanted.clear();
    if (out.folders.empty() || *b3_ram(Data, 0x3138) > 99) return;
    const std::string name = songName(), folders = out.folders; (void)fromLoad;
    for (const auto &r : out.kept) if (r.name == name) { out.tune = r.tune; if (r.tune) out.player.start(r.tune.get(), state().ticks * 1152.0 * (256 - 0xC6) / 3993600); return; }
    out.wanted = name;
    if (out.loading.valid()) out.loading.wait();
    out.loading = std::async(std::launch::async, [name, folders] {
        Record r{std::make_shared<Tune>(), name, "", ""};
        if (!Tune::find(folders, name, *r.tune, r.file, r.why)) r.tune.reset();
        return r;
    });
}

void follow() {                                             // what the driver is doing, before each piece of sound
    if (out.loading.valid() && out.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Record r = out.loading.get();
        if (!r.file.empty()) say("music: %s %s\n", r.file.c_str(), r.tune ? "in use" : r.why.c_str());
        if (out.kept.size() >= 4) out.kept.erase(out.kept.begin());
        out.kept.push_back(r);
        if (r.name == out.wanted) { out.wanted.clear(); out.tune = r.tune; if (out.tune && out.playing) out.player.start(out.tune.get(), state().ticks * 1152.0 * (256 - 0xC6) / 3993600); }
    }
    const State &s = state(); const bool here = alive(), plays = here && !s.stopped;
    if (plays && (!out.playing || (s.ticks < out.lastTicks && out.lastTicks - s.ticks < 0xF000))) beginSong(false);
    // A song may end by itself (master volume still up): then the recording goes on to its own end.
    if (!plays && out.playing && (!here || s.master == 0 || !out.player.tune)) { out.playing = false; out.player.start(nullptr); }
    out.lastTicks = s.ticks;
}

struct Sound final : pc98::SoundOut {
    void write(int bank, u8 reg, u8 value) override { out.chip->write(bank, reg, value); }
    void beeper(bool on, unsigned count) override { out.chip->beeper(on, count); }
    void reset() override { out.chip->reset(); }
    void render(int16_t *to, int frames) override;
};

void Sound::render(int16_t *to, int frames) {
    const unsigned n = unsigned(frames);
    follow();
    const State &s = state(); const bool here = alive(), recording = out.player.tune != nullptr;
    const float music = recording ? 0 : out.music;
    Chip::Gains g; g.fm = g.drums = music; g.beeper = here && !(s.ch[10].flags & Channel::Ended) ? out.effects : music;
    for (int i = 0; i < 3; i++) g.ssg[i] = here && s.ch[6 + i].flags & Channel::Covered ? out.effects : music;
    out.chip->gains(g);
    // the driver fades by 54 dB in 256 steps
    const float want = recording ? out.music * (s.stopped ? 1 : std::pow(10.f, -54.f * float(255 - s.master) / 255 / 20)) : 0;
    static std::vector<float> f; f.assign(n * 2, 0);
    if (recording) out.player.add(f.data(), int(n), sampleRate, 1);
    out.chip->render(to, int(n));
    for (unsigned i = 0; i < n * 2; i++) { out.level += (want - out.level) * 0.001f; to[i] = int16_t(std::clamp(to[i] + int(f[i] * out.level * 32767), -32768, 32767)); }
}

void drumKit() {
    static const char *const file[6] = {"2608_BD", "2608_SD", "2608_TOP", "2608_HH", "2608_TOM", "2608_RIM"};
    for (int i = 0; i < 6; i++) {
        Tune t; std::string name, why; if (!Tune::find(out.folders, std::string("drums/") + file[i], t, name, why)) continue;
        std::vector<float> mono; for (size_t k = 0; k < t.frames(); k++) mono.push_back((t.samples[2 * k] + t.samples[2 * k + 1]) / 2);
        if (out.chip->drum(i, mono, t.rate)) say("drum: %s in use\n", name.c_str());
    }
}

}  // namespace

extern "C" {

int b3_sound_start(int rate) {
    sampleRate = rate;
    out.chip = std::make_unique<Chip>(sampleRate); drumKit();
    b3m_machine().soundOut(std::make_unique<Sound>()); b3m_machine().replaySound();
    return 1;
}
int b3_sound_order(unsigned at) {
    for (const Place &p : places) if (p.at == at && pc98::begins(b3_ram(Code, p.at)) == p.begins) { order(p); return 1; }
    return 0;
}
void b3_sound_effects_tick(void) { if (const Ticks *t = atWork()) Driver(b3_ram(Data, 0), direct, t->kind).effectTick(); }
void b3_sound_music_tick(void) { if (const Ticks *t = atWork()) Driver(b3_ram(Data, 0), direct, t->kind).musicTick(); }
void b3_sound_loaded(void) { out.playing = false; out.player.start(nullptr); b3m_machine().replaySound(); }
void b3_sound_volume(int music, int effects) { const auto f = [](int v) { return float(std::clamp(v, 0, 100)) / 100; }; out.music = f(music); out.effects = f(effects); }
void b3_sound_folders(const char *folders) { out.folders = folders ? folders : ""; out.kept.clear(); out.playing = false; out.player.start(nullptr); out.tune.reset(); if (out.chip) drumKit(); }
void b3_sound_log(const char *file) { logName = file; }

}
