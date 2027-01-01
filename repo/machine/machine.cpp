#include "machine.h"
#include "memory.h"
#include "state.h"
#include "../draw/scratch.h"
#include <algorithm>
#include <cstdio>

namespace pc98 {

namespace {
constexpr s64 kFm = 7987200;                         // clock of the YM2608
struct Silence : SoundOut { void write(int, u8, u8) override {} void beeper(bool, unsigned) override {} void render(s16 *to, int n) override { std::memset(to, 0, size_t(n) * 4); } void reset() override {} };
}  // namespace

Machine::Machine(u8 *memory) : mem_(memory), sound_(std::make_unique<Silence>()) {
    cpu.mem = mem_;
}

// ---- time
void Machine::frame() {
    due_ |= Picture;
    for (const s64 end = st.frameStart + FrameLength; !cpu.stopped;) {
        untilItWaits();
        s64 next = end;
        for (const s64 at : {st.effectsAt, st.musicAt}) if (at) next = std::min(next, at);
        st.now = std::max(st.now, next);
        if (st.effectsAt && st.now >= st.effectsAt) { st.effectsAt = 0; due_ |= Effects; }
        if (st.musicAt && st.now >= st.musicAt) { st.musicAt = 0; due_ |= Music; }
        if (st.now >= end) break;
    }
    st.frameStart += FrameLength; hear(); screen.make();
    if (st.frameStart > (s64(1) << 40)) {                                 // long before anything overflows
        const s64 d = st.frameStart; for (s64 *p : {&st.effectsAt, &st.musicAt}) if (*p) *p -= d;
        st.frameStart = 0; st.now -= d; heardTo_ -= d;
    }
}
void Machine::untilItWaits() {
    constexpr int Most = 100000;                                          // steps: whoever never waits is not to stop everything else
    cpu.waits = false;
    for (int steps = 0; !cpu.waits && !cpu.stopped && steps < Most; steps++) {
        while (due_ && cpu.irqOn) beside();
        if (!goOn()) cpu.nobody();
    }
}
void Machine::effectsIn(u16 count) { st.effectsAt = st.now + s64(count ? count : 0x10000) * Multiple; }
void Machine::musicIn(u8 tempo) { st.fmReg[0][0x26] = tempo; st.musicAt = st.now + s64(256 - tempo) * 2304 * SecondOfTime / kFm; }

// The game finds its registers as they were.
void Machine::beside() {
    const u8 job = u8(due_ & -due_); due_ &= u8(~job);
    if (!jobs.picture) return;
    const Cpu kept = cpu; cpu.irqOn = false; cpu.wake = nullptr; aside_ = true;
    (job == Effects ? jobs.effects : job == Picture ? jobs.picture : jobs.music)();
    const char *const stopped = cpu.stopped; cpu = kept; cpu.stopped = stopped; aside_ = false;
}

// ---- sound: always made up to the moment at which something changes
void Machine::hear() {
    const s64 t = st.now; if (t <= heardTo_) return;
    const double n = double(t - heardTo_) * SoundRate / double(SecondOfTime) + heardPart_; const size_t frames = size_t(n); heardPart_ = n - double(frames); heardTo_ = t;
    if (!frames || frames > size_t(SoundRate)) return;                    // (more than a second: nobody listens)
    if (heard.size() > size_t(SoundRate) * 2) heard.clear();
    const size_t at = heard.size(); heard.resize(at + frames * 2); sound_->render(&heard[at], int(frames));
}

void Machine::replaySound() {
    sound_->reset(); const auto &r = st.fmReg; auto again = [&](int b, int a) { sound_->write(b, u8(a), r[b][a]); };
    again(0, 0x29); again(0, 0x22);
    for (int b = 0; b < 2; b++) {
        for (int a = 0x30; a < 0xB7; a++) if ((a & 3) != 3 && (a < 0xA0 || a >= 0xB0)) again(b, a);
        for (int i = 0; i < 3; i++) { again(b, 0xA4 + i); again(b, 0xA0 + i); }
    }
    for (int i = 0; i < 8; i++) if ((i & 3) != 3) sound_->write(0, 0x28, u8(st.fmKeys[i] | i));
    for (int a = 0; a < 14; a++) again(0, a);
    again(0, 0x11); for (int a = 0x18; a < 0x1E; a++) again(0, a);
    sound_->beeper(!st.beepOff, st.beepCount);
}

void Machine::chip(int bank, u8 reg, u8 value) {
    st.fmReg[bank][reg] = value; hear(); sound_->write(bank, reg, value);
    if (!bank && reg == 0x28) st.fmKeys[value & 7] = value & 0xF0;
}
void Machine::beeperPitch(u16 count) { st.beepCount = count; hear(); sound_->beeper(!st.beepOff, count); }
void Machine::beeperOn(bool on) { st.beepOff = on ? 0 : 8; hear(); sound_->beeper(on, st.beepCount); }

// ---- keeping everything in a file. It has the memory as the PC-98 had it: letters and picture behind the game's 640 KB, then a room
// where nothing was, the picture's fourth plane, a piece above 1 MB, and the second page.
static constexpr size_t Text = 0x8000, Free = 0x20000, Second = 0xE8000 + 0x10000, Names = 2 * 260;     // (names of disks were at the end)
bool Machine::save(std::vector<u8> &to) {
    if (cpu.stopped) return false;
    u16 r[14]; std::memcpy(r, cpu.r, 16); std::memcpy(r + 8, cpu.s, 8); r[12] = cpu.ip; r[13] = cpu.flags();
    st.line[0].waiting = u8((due_ & Effects ? 1 : 0) | (due_ & Picture ? 4 : 0)); st.line[1].waiting = due_ & Music ? 0x10 : 0;
    const u32 size = sizeof st; to.clear(); to.reserve(1200000);
    auto put = [&](const void *p, size_t n) { const u8 *b = static_cast<const u8 *>(p); to.insert(to.end(), b, b + n); };
    put("B3MACH04", 8); put(&size, 4);
    draw::scratch().keep(mem_ + memory::DataSegment * 16);
    state::now().keep(mem_ + memory::DataSegment * 16);
    std::vector<u8> text(Text), own(Screen::OwnBytes); screen.keep(st.screen, text.data(), own.data());
    put(&st, sizeof st); put(r, sizeof r);
    auto planes = [&](int page, int from, int n) { for (int i = from; i < from + n; i++) put(screen.plane(page, i), Screen::PlaneSize); };
    put(mem_, kRamEnd); put(text.data(), text.size()); planes(0, 0, 3); to.resize(to.size() + Free); planes(0, 3, 1); put(mem_ + 0x100000, 0x10000); planes(1, 0, 4);
    put(own.data(), own.size());
    to.resize(to.size() + Names);
    return true;
}
bool Machine::save(const std::string &file) {
    std::vector<u8> b; if (!save(b)) return false;
    FILE *f = fopen(file.c_str(), "wb"); if (!f) return false;
    const bool ok = fwrite(b.data(), 1, b.size(), f) == b.size();
    return fclose(f) == 0 && ok;
}
bool Machine::load(const std::string &file) {
    FILE *f = fopen(file.c_str(), "rb"); if (!f) return false;
    std::vector<u8> b(2000000); b.resize(fread(b.data(), 1, b.size(), f)); fclose(f); return load(b);
}
bool Machine::load(const std::vector<u8> &b) {
    char head[8]; u32 size = 0; State n; u16 r[14]; std::vector<u8> m(Second + 4 * Screen::PlaneSize), own(Screen::OwnBytes), names(Names); size_t at = 0;
    auto get = [&](void *p, size_t k) { if (b.size() - at < k) return false; std::memcpy(p, b.data() + at, k); at += k; return true; };
    const bool ok = get(head, 8) && (!std::memcmp(head, "B3MACH04", 8) || !std::memcmp(head, "B3MACH03", 8)) && get(&size, 4) && size <= sizeof st && get(&n, size) && get(r, sizeof r) &&
                    get(m.data(), m.size()) && get(own.data(), own.size()) && get(names.data(), names.size());
    if (!ok) return false;
    const u8 *const p = m.data(), *const planes = p + kRamEnd + Text;
    std::memcpy(mem_, p, kRamEnd); std::memcpy(mem_ + 0x100000, p + 0xE8000, 0x10000);
    draw::scratch().bring(mem_ + memory::DataSegment * 16);
    state::now().bring(mem_ + memory::DataSegment * 16); state::now().here = true;       // only the game itself is ever saved
    for (int i = 0; i < 4; i++) { screen.bringPlane(0, i, planes + size_t(i) * Screen::PlaneSize + (i == 3 ? Free : 0)); screen.bringPlane(1, i, p + Second + size_t(i) * Screen::PlaneSize); }
    screen.bring(n.screen, p + kRamEnd, own.data());
    st = n; std::memcpy(cpu.r, r, 16); for (int i = 0; i < 4; i++) cpu.seg(i, r[8 + i]);
    cpu.ip = r[12]; cpu.flags(r[13]); cpu.stopped = nullptr; cpu.wake = nullptr;
    cpu.waits = false;
    if (const s64 theirs = std::clamp(st.multiple, 1, 200); theirs != Multiple) {                    // a second had other parts
        for (s64 *at : {&st.frameStart, &st.effectsAt, &st.musicAt}) if (*at || at == &st.frameStart) *at = st.now + (*at - st.now) * Multiple / theirs;
        st.multiple = Multiple;
    }
    due_ = u8((st.line[0].waiting & 1 ? Effects : 0) | (st.line[0].waiting & 4 ? Picture : 0) | (st.line[1].waiting & 0x10 ? Music : 0));
    st.beepOff &= 8;                                                      // (build 8.4 and older kept other things beside it)
    heardTo_ = st.now; replaySound();
    return true;
}
}  // namespace pc98
