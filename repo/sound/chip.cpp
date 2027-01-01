#include "chip.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <numbers>
#include "ymfm_opn.h"
#include "ymfm_fm.ipp"

namespace sound {
namespace {

constexpr double kFmRate = 7987200.0 / 144, kSsgRate = 7987200.0 / 32, kPi = std::numbers::pi;
// Levels: a voice at full volume.  FM and SSG stand where NP2kai with its standard settings has them (see NOTES); the drums
// stand to FM as in the YM2608, as far as that can be said of sounds that are not the original ones.
// Far below what can be heard. What dies away must end some time: with numbers next to nothing a processor is up to a hundred times slower.
constexpr float Nothing = 1e-12f;
constexpr float kFm = 2.372f / 32768, kSsg = 0.767f / 32768, kDrums = 0.9f, kBeeper = 0.12f;

// Windowed sinc from a fixed rate to any other
template <int Channels> class Resampler {
public:
    void set(double from, double to) {
        step = from / to;
        const double cut = std::min(1.0, 0.92 * to / from);
        half = int(std::ceil(18 / cut));
        table.assign(size_t(Phases + 1) * size_t(2 * half), 0);
        for (int p = 0; p <= Phases; p++) {
            double sum = 0; float *t = &table[size_t(p) * size_t(2 * half)];
            for (int i = 0; i < 2 * half; i++) {
                const double x = i - half + 1 - double(p) / Phases, w = std::abs(x) / half;
                const double s = x == 0 ? cut : std::sin(kPi * cut * x) / (kPi * x);
                const double v = w >= 1 ? 0 : s * (0.42 + 0.5 * std::cos(kPi * w) + 0.08 * std::cos(2 * kPi * w));
                t[i] = float(v); sum += v;
            }
            for (int i = 0; i < 2 * half; i++) t[i] = float(t[i] / sum);
        }
        clear();
    }
    void clear() { for (auto &h : hist) h.assign(size_t(2 * half) * 2, 0); pos = 0; place = 0; }
    bool wants() const { return place >= 1; }                  // more input needed before the next output
    void in(const std::array<float, Channels> &v) {
        for (int c = 0; c < Channels; c++) hist[c][size_t(pos)] = hist[c][size_t(pos + 2 * half)] = v[size_t(c)];
        if (++pos == 2 * half) pos = 0;
        place -= 1;
    }
    std::array<float, Channels> out() {
        const double at = place * Phases; const int p = int(at); const float f = float(at - p);
        const float *a = &table[size_t(p) * size_t(2 * half)], *b = a + 2 * half;
        std::array<float, Channels> r{};
        for (int c = 0; c < Channels; c++) { float x, y; sums(&hist[c][size_t(pos)], a, b, 2 * half, x, y); r[size_t(c)] = x + (y - x) * f; }
        place += step;
        return r;
    }
private:
    static constexpr int Phases = 128;
    // This is most of the work of the sound, so eight at a time: the compiler may not change the order of additions by itself.
    static void sums(const float *h, const float *a, const float *b, int n, float &x, float &y) {
        typedef float Four __attribute__((vector_size(16)));
        const auto four = [](const float *p) { Four v; std::memcpy(&v, p, sizeof v); return v; };
        Four x0{}, x1{}, y0{}, y1{}; int i = 0;
        for (; i + 8 <= n; i += 8) {
            const Four h0 = four(h + i), h1 = four(h + i + 4);
            x0 += h0 * four(a + i); x1 += h1 * four(a + i + 4); y0 += h0 * four(b + i); y1 += h1 * four(b + i + 4);
        }
        x0 += x1; y0 += y1; x = x0[0] + x0[1] + x0[2] + x0[3]; y = y0[0] + y0[1] + y0[2] + y0[3];
        for (; i < n; i++) { x += h[i] * a[i]; y += h[i] * b[i]; }
    }
    double step = 1, place = 0; int half = 1, pos = 0;
    std::vector<float> table, hist[Channels];
};

// Stand-ins for the YM2608's sampled drums.  They are our own: the formulas below are all there is to them (sines,
// some sliding down, and noise from a shift register, dying away).  Nothing was taken from, measured on or fitted to the
// chip's ROM or a recording of it, so they do not sound like the real ones; lengths, pitches and loudness are guesses.
struct Drums {
    struct Voice { std::vector<float> sound; double rate = 32000, at = 1e18; uint8_t level = 0; } voice[6];
    uint8_t total = 0;

    static double noise(uint32_t &r) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return double(r) / 2147483648.0 - 1; }
    Drums() {
        const double rate = 32000;
        const auto make = [&](int which, double seconds, double peak, auto f) {
            auto &s = voice[which].sound; s.resize(size_t(seconds * rate)); float top = 0;
            for (size_t i = 0; i < s.size(); i++) { const double left = 1 - double(i) / double(s.size()); s[i] = float(f(double(i) / rate) * std::min(1.0, left * 8)); top = std::max(top, std::abs(s[i])); }
            for (auto &x : s) x *= float(peak / top);
        };
        uint32_t r = 0x2545F491; double phase = 0, low = 0, high = 0;
        const auto turn = [&](double hz) { phase += 2 * kPi * hz / rate; return std::sin(phase); };
        make(0, 0.22, 0.95, [&](double t) { return turn(48 + 130 * std::exp(-t * 45)) * std::exp(-t * 16) + 0.25 * noise(r) * std::exp(-t * 400); });
        phase = 0;
        make(1, 0.20, 0.80, [&](double t) { const double n = noise(r); low += 0.55 * (n - low); return 0.7 * turn(185 + 60 * std::exp(-t * 60)) * std::exp(-t * 28) + low * std::exp(-t * 20); });
        const auto metal = [&](double t) { double x = 0; for (double hz : {3170., 4237., 5013., 6451., 7883., 9127.}) x += std::sin(2 * kPi * hz * t + 3 * std::sin(2 * kPi * hz * 0.37 * t)); return x / 6; };
        make(2, 0.70, 0.45, [&](double t) { const double n = noise(r), h = n - high; high += 0.5 * h; return (0.6 * metal(t) + 0.5 * h) * (std::exp(-t * 6) + 0.6 * std::exp(-t * 60)); });
        make(3, 0.08, 0.40, [&](double t) { const double n = noise(r), h = n - high; high += 0.7 * h; return (0.4 * metal(t) + h) * std::exp(-t * 55); });
        phase = 0;
        make(4, 0.28, 0.85, [&](double t) { return turn(105 + 60 * std::exp(-t * 22)) * std::exp(-t * 13) + 0.12 * noise(r) * std::exp(-t * 150); });
        phase = 0;
        make(5, 0.05, 0.60, [&](double t) { return (turn(1720) + 0.6 * std::sin(phase * 0.29)) * std::exp(-t * 110) + 0.3 * noise(r) * std::exp(-t * 500); });
    }
    void write(uint8_t reg, uint8_t v) {
        if (reg == 0x10) { for (int i = 0; i < 6; i++) if (v >> i & 1) voice[i].at = v & 0x80 ? 1e18 : 0; }
        else if (reg == 0x11) total = v & 0x3F;
        else if (reg >= 0x18 && reg <= 0x1D) voice[reg - 0x18].level = v;
    }
    void quiet() { for (auto &v : voice) { v.at = 1e18; v.level = 0; } total = 0; }
    void add(float &l, float &r, double rate, float gain) {
        for (auto &v : voice) {
            if (v.at >= double(v.sound.size()) - 1) continue;
            const size_t i = size_t(v.at); const float f = float(v.at - double(i)); v.at += v.rate / rate;
            const float x = (v.sound[i] + (v.sound[i + 1] - v.sound[i]) * f) * gain * std::pow(10.f, -0.75f * float((63 - total) + (31 - (v.level & 31))) / 20);
            if (v.level & 0x80) l += x;
            if (v.level & 0x40) r += x;
        }
    }
};

struct Silence final : ymfm::ymfm_interface {};               // the chip's timers and ports lead nowhere: the driver is called from outside

}  // namespace

struct Chip::Inside {
    using Fm = ymfm::fm_engine_base<ymfm::opna_registers>;
    struct Write { uint8_t bank, reg, value; };
    int rate;
    Silence fmPorts, ssgPorts; Fm fm{fmPorts}; ymfm::ssg_engine ssg{ssgPorts}; Drums drums;
    Resampler<2> fmOut; Resampler<1> ssgOut;
    std::deque<Write> waiting;
    std::deque<std::array<float, 2>> fmReady; std::deque<std::array<float, 1>> ssgReady;
    bool six = false, beepOn = false; unsigned beepCount = 0; double beepPhase = 0, ssgDue = 0;
    float dcIn = 0, dcOut = 0, amplitude[16] = {}, middle[3] = {};
    Gains want, now;

    explicit Inside(int r) : rate(r) { fmOut.set(kFmRate, r); ssgOut.set(kSsgRate, r); reset();
        ssg.write(7, 0x3F); ymfm::ssg_engine::output_data o;                    // tone and noise off: the voice stands at its volume
        for (uint8_t v = 0; v < 16; v++) { ssg.write(8, v); ssg.output(o); amplitude[v] = float(o.data[0]); }
        ssg.reset(); }
    void reset() {
        fm.reset(); fm.set_clock_prescale(6); ssg.reset(); drums.quiet(); waiting.clear(); fmReady.clear(); ssgReady.clear();
        fmOut.clear(); ssgOut.clear(); six = false; beepOn = false; dcIn = dcOut = 0; ssgDue = 0; middle[0] = middle[1] = middle[2] = 0;
    }
    // An SSG voice swings between 0 and its volume.  Taking its middle away at once saves the loudspeaker a thump at every note.
    void findMiddle() {
        auto &r = ssg.regs();
        for (uint32_t i = 0; i < 3; i++) { const float a = r.ch_envelope_enable(i) ? 0 : amplitude[r.ch_amplitude(i)]; middle[i] = r.ch_tone_enable_n(i) && r.ch_noise_enable_n(i) ? a : a / 2; }
    }
    void apply(const Write &w) {
        if (w.bank) { if (w.reg >= 0x30) fm.write(uint16_t(0x100 | w.reg), w.value); }
        else if (w.reg < 0x10) { ssg.write(w.reg, w.value); findMiddle(); }
        else if (w.reg < 0x20) drums.write(w.reg, w.value);
        else if (w.reg == 0x29) six = w.value & 0x80;
        else if (w.reg == 0x22 || w.reg == 0x28 || w.reg >= 0x30) fm.write(w.reg, w.value);     // not the timers
    }
    // One sample of the FM part, 1/55467 s.  One register write is let through each time: about the pace of the
    // real programs, and a key that is let go and pressed again at the same moment is seen by the chip.
    void step() {
        if (!waiting.empty()) { apply(waiting.front()); waiting.pop_front(); }
        const auto slide = [](float &a, float b) { a += (b - a) * 0.004f; if (std::abs(a) < Nothing) a = 0; };
        slide(now.fm, want.fm); slide(now.drums, want.drums); slide(now.beeper, want.beeper); for (int i = 0; i < 3; i++) slide(now.ssg[i], want.ssg[i]);
        fm.clock(Fm::ALL_CHANNELS);
        Fm::output_data o; fm.output(o.clear(), 1, 32767, six ? 0x3F : 0x07);
        fmReady.push_back({float(o.data[0]) * kFm * now.fm, float(o.data[1]) * kFm * now.fm});
        for (ssgDue += kSsgRate / kFmRate; ssgDue >= 1; ssgDue--) {
            ssg.clock();
            ymfm::ssg_engine::output_data s; ssg.output(s);
            float x = 0; for (int i = 0; i < 3; i++) x += (float(s.data[i]) - middle[i]) * now.ssg[i];
            x *= kSsg;
            if (beepOn && beepCount > 1) {
                const double add = 2457600 / kSsgRate / beepCount, end = beepPhase + add;   // part of this sample spent in the high half
                const auto high = [](double p) { return std::floor(p) * 0.5 + std::min(p - std::floor(p), 0.5); };
                x += kBeeper * now.beeper * float((high(end) - high(beepPhase)) / add);
                beepPhase = end - std::floor(end);
            }
            dcOut = x - dcIn + dcOut * 0.9995f; dcIn = x;                     // the board passes no direct current (20 Hz)
            if (std::abs(dcOut) < Nothing) dcOut = 0;
            ssgReady.push_back({dcOut});
        }
    }
    void frame(float &l, float &r) {
        while (fmOut.wants()) { while (fmReady.empty()) step(); fmOut.in(fmReady.front()); fmReady.pop_front(); }
        while (ssgOut.wants()) { while (ssgReady.empty()) step(); ssgOut.in(ssgReady.front()); ssgReady.pop_front(); }
        const auto f = fmOut.out(); const auto s = ssgOut.out();
        l = f[0] + s[0]; r = f[1] + s[0];
        drums.add(l, r, rate, kDrums * now.drums);
    }
};

Chip::Chip(int rate) : in(std::make_unique<Inside>(rate)) {}
Chip::~Chip() = default;
void Chip::reset() { in->reset(); }
void Chip::write(int bank, uint8_t reg, uint8_t value) { in->waiting.push_back({uint8_t(bank), reg, value}); }
void Chip::beeper(bool on, unsigned count) { in->beepOn = on; in->beepCount = count; }
void Chip::gains(const Gains &g) { in->want = g; }
void Chip::silenceDrums() { for (auto &v : in->drums.voice) v.sound.assign(2, 0); }
int Chip::rate() const { return in->rate; }
bool Chip::drum(int which, const std::vector<float> &mono, int rate) {
    if (which < 0 || which > 5 || mono.size() < 2 || rate <= 0) return false;
    auto &v = in->drums.voice[which]; v.sound = mono; v.rate = rate; v.at = 1e18; return true;
}
void Chip::render(float *to, int frames) { for (; frames > 0; frames--, to += 2) in->frame(to[0], to[1]); }
void Chip::render(int16_t *to, int frames) {
    // the loudest places of some songs go beyond 16 bits: bend them instead of cutting them off
    const auto fit = [](float x) { const float a = std::abs(x), y = a < 0.75f ? a : 0.75f + 0.25f * std::tanh((a - 0.75f) * 4); return int16_t(std::lround(std::copysign(y * 32767.f, x))); };
    for (; frames > 0; frames--, to += 2) { float l, r; in->frame(l, r); to[0] = fit(l); to[1] = fit(r); }
}

}  // namespace sound
