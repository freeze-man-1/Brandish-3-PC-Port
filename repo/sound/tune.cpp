#include "tune.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace sound {
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr size_t Longest = size_t(48000) * 60 * 30;     // half an hour is enough for any song

static fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
static Bytes bytes(const std::string &n) { std::ifstream f(path(n), std::ios::binary); return Bytes(std::istreambuf_iterator<char>(f), {}); }
static uint32_t num(const Bytes &b, size_t at, int n) { uint32_t v = 0; for (int i = 0; i < n && at + size_t(i) < b.size(); i++) v |= uint32_t(b[at + size_t(i)]) << (8 * i); return v; }

static bool wav(const Bytes &b, Tune &t, std::string &why) {
    size_t at = 12, data = 0, length = 0; uint32_t format = 0, channels = 0, bits = 0; bool looped = false; size_t ls = 0, le = 0;
    while (at + 8 <= b.size()) {
        const uint32_t n = num(b, at + 4, 4); const char *id = reinterpret_cast<const char *>(&b[at]); const size_t body = at + 8;
        if (!std::memcmp(id, "fmt ", 4)) { format = num(b, body, 2); channels = num(b, body + 2, 2); t.rate = int(num(b, body + 4, 4)); bits = num(b, body + 14, 2); if (format == 0xFFFE) format = num(b, body + 24, 2); }
        if (!std::memcmp(id, "data", 4)) { data = body; length = std::min<size_t>(n, b.size() - body); }
        if (!std::memcmp(id, "smpl", 4) && num(b, body + 28, 4) > 0) { looped = true; ls = num(b, body + 44, 4); le = size_t(num(b, body + 48, 4)) + 1; }
        at = body + n + (n & 1);
    }
    const bool real = format == 3 && bits == 32;
    if (!data || channels < 1 || channels > 2 || !(real || (format == 1 && bits == 16)) || t.rate < 8000 || t.rate > 192000) { why = "only WAV with 16 bit or 32 bit float samples, one or two channels"; return false; }
    const size_t each = bits / 8 * channels, count = std::min(length / each, Longest);
    t.samples.resize(count * 2);
    for (size_t i = 0; i < count; i++) for (size_t c = 0; c < 2; c++) {
        const size_t p = data + i * each + (channels == 2 ? c : 0) * bits / 8; float v;
        if (real) { const uint32_t raw = num(b, p, 4); std::memcpy(&v, &raw, 4); if (!std::isfinite(v)) v = 0; } else v = float(int16_t(num(b, p, 2))) / 32768.f;
        t.samples[2 * i + c] = v;
    }
    t.loopStart = looped ? ls : 0; t.loopEnd = looped ? le : count;
    return true;
}

static bool ogg(const Bytes &b, Tune &t, std::string &why) {
    int error = 0; stb_vorbis *v = b.size() > 0x7FFFFFFF ? nullptr : stb_vorbis_open_memory(b.data(), int(b.size()), &error, nullptr);
    if (!v) { why = "not an OGG Vorbis file (error " + std::to_string(error) + ")"; return false; }
    const stb_vorbis_info info = stb_vorbis_get_info(v); t.rate = int(info.sample_rate);
    long long start = -1, length = -1, end = -1;
    const stb_vorbis_comment tags = stb_vorbis_get_comment(v);
    for (int i = 0; i < tags.comment_list_length; i++) {
        std::string s = tags.comment_list[i]; const size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq); for (char &c : k) c = char(std::toupper(static_cast<unsigned char>(c)));
        const long long x = std::atoll(s.c_str() + eq + 1);
        if (k == "LOOPSTART" || k == "LOOP_START") start = x; else if (k == "LOOPLENGTH" || k == "LOOP_LENGTH") length = x; else if (k == "LOOPEND" || k == "LOOP_END") end = x;
    }
    std::vector<float> part(4096 * 2);
    for (int n; t.samples.size() < Longest * 2 && (n = stb_vorbis_get_samples_float_interleaved(v, 2, part.data(), int(part.size()))) > 0;) {
        if (info.channels == 1) for (int i = 0; i < n; i++) part[size_t(2 * i + 1)] = part[size_t(2 * i)];
        t.samples.insert(t.samples.end(), part.begin(), part.begin() + 2 * n);
    }
    stb_vorbis_close(v);
    t.loopStart = start > 0 ? size_t(start) : 0; t.loopEnd = length > 0 ? t.loopStart + size_t(length) : end > 0 ? size_t(end) : t.frames();
    return true;
}

bool Tune::load(const std::string &file, Tune &t, std::string &why) {
    const Bytes b = bytes(file); t = {}; why.clear();
    if (b.size() < 44) { why = "empty or not there"; return false; }
    if (!(std::memcmp(b.data(), "RIFF", 4) ? ogg(b, t, why) : wav(b, t, why))) return false;
    if (t.frames() < 2) { why = "no sound in it"; return false; }
    fs::path beside = path(file); beside.replace_extension(".loop");
    if (std::ifstream f(beside); f) { long long a = -1, z = -1; if (f >> a >> z && a >= 0 && z >= a) { t.loopStart = size_t(a); t.loopEnd = size_t(z); } }
    t.loopEnd = std::min(t.loopEnd, t.frames());
    if (t.loopStart >= t.loopEnd) t.loopStart = t.loopEnd = 0;
    return true;
}

bool Tune::find(const std::string &folders, const std::string &name, Tune &t, std::string &file, std::string &why) {
    for (size_t at = 0; at <= folders.size();) {
        const size_t end = std::min(folders.find(';', at), folders.size()); const std::string folder = folders.substr(at, end - at); at = end + 1;
        std::error_code e;
        if (!folder.empty()) for (const char *kind : {".ogg", ".wav", ".OGG", ".WAV"}) {
            file = folder + "/" + name + kind;
            if (fs::is_regular_file(path(file), e)) return load(file, t, why);
        }
    }
    file.clear(); return false;
}

void saveWav(const std::string &file, const std::vector<int16_t> &s, int rate, size_t loopStart, size_t loopEnd) {
    std::ofstream f(path(file), std::ios::binary); const bool loop = loopEnd > loopStart;
    const auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; i++) f.put(char(v >> (8 * i))); };
    const uint32_t size = uint32_t(s.size() * 2);
    f << "RIFF"; put(36 + size + (loop ? 68 : 0), 4); f << "WAVEfmt "; put(16, 4); put(1, 2); put(2, 2); put(uint32_t(rate), 4); put(uint32_t(rate) * 4, 4); put(4, 2); put(16, 2);
    f << "data"; put(size, 4); for (int16_t v : s) put(uint16_t(v), 2);
    if (loop) { f << "smpl"; put(60, 4); for (int i = 0; i < 7; i++) put(i == 2 ? uint32_t(1000000000 / rate) : i == 3 ? 60 : 0, 4); put(1, 4); put(0, 4); put(0, 4); put(0, 4); put(uint32_t(loopStart), 4); put(uint32_t(loopEnd - 1), 4); put(0, 4); put(0, 4); }
}

void TunePlayer::start(const Tune *t, double seconds) {
    tune = t; if (!t) return;
    at = std::max(0.0, seconds) * t->rate;
    if (t->loopEnd > t->loopStart && at >= double(t->loopEnd)) at = double(t->loopStart) + std::fmod(at - double(t->loopStart), double(t->loopEnd - t->loopStart));
}

void TunePlayer::add(float *to, int frames, int rate, float gain) {
    if (!tune) return;
    const Tune &t = *tune; const bool loops = t.loopEnd > t.loopStart; const long n = long(t.frames());
    const auto get = [&](long i, int c) { if (loops && i >= long(t.loopEnd)) i = long(t.loopStart) + (i - long(t.loopStart)) % long(t.loopEnd - t.loopStart); return i < 0 || i >= n ? 0.f : t.samples[size_t(2 * i + c)]; };
    const double step = double(t.rate) / rate;
    for (int k = 0; k < frames; k++, at += step) {
        if (loops) { while (at >= double(t.loopEnd)) at -= double(t.loopEnd - t.loopStart); } else if (at >= double(n)) { tune = nullptr; return; }
        const long i = long(at); const float f = float(at - double(i));
        for (int c = 0; c < 2; c++) {
            if (t.rate == rate) { to[2 * k + c] += get(i, c) * gain; continue; }
            // four point curve through the neighbours
            const float a = get(i - 1, c), b = get(i, c), d = get(i + 1, c), e = get(i + 2, c);
            to[2 * k + c] += gain * (b + 0.5f * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a))));
        }
    }
}

}  // namespace sound
