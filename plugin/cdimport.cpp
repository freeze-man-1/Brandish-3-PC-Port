#include "cdimport.h"
#include "disc.h"
#include "gamefiles.h"
#include "gamefolder.h"
#include <map>
#include "tune.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

namespace engine {
namespace {
namespace fs = std::filesystem;
struct Piece { std::uint32_t sumBefore; unsigned sizeBefore; std::uint32_t sumAfter; unsigned sizeAfter, from, to; };
#include "cdrecipe.inc"

constexpr std::uint16_t DateOfTheGame = 0x1D64;
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
std::string upper(std::string s) { for (char &c : s) c = char(std::toupper(static_cast<unsigned char>(c))); return s; }
std::uint32_t dword(const std::uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | std::uint32_t(p[3]) << 24; }
void put(Bytes &b, std::size_t at, std::uint32_t v, int n) { while (n--) { b[at++] = std::uint8_t(v); v >>= 8; } }

std::uint32_t sum(const Bytes &b) {
    static const auto t = [] { std::array<std::uint32_t, 256> a{}; for (std::uint32_t i = 0; i < 256; i++) { std::uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1; a[i] = c; } return a; }();
    std::uint32_t c = ~0u;
    for (std::uint8_t v : b) c = c >> 8 ^ t[(c ^ v) & 255];
    return ~c;
}

// ---- the CD: files of its data track, and sound of the others

using Files = std::map<std::string, Bytes>;                    // of the folder that holds BR3MAIN.KLB
constexpr std::uint32_t MostFile = 2000000;
bool ours(const std::string &name) { return name.size() >= 7 && !name.compare(0, 3, "BR3") && (name.ends_with(".KLB") || name.ends_with(".KHD") || name == "BR3.EXE"); }

class Image {
public:
    explicit Image(const std::string &file, std::uint64_t from = 0) : disc_(openDisc(file)), from_(from) {
        if (!disc_) return;
        std::uint8_t h[16] = {};
        if (isChd(file)) size_ = SoundSector;
        static constexpr std::uint8_t Sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};
        if (disc_->read(from_, h, 16) && !std::memcmp(h, Sync, 12)) { size_ = 2352; skip_ = h[15] == 2 ? 24 : 16; }
        const Bytes v = read(16, 2048);
        good_ = v.size() == 2048 && !std::memcmp(&v[1], "CD001", 5);
        if (good_) { root_ = dword(&v[158]); rootSize_ = dword(&v[166]); }
    }
    bool good() const { return good_; }
    Files files() { Files f; entries_ = 0; look(root_, rootSize_, 0, f); return f; }

private:
    std::unique_ptr<Disc> disc_;
    std::uint64_t from_;
    unsigned size_ = 2048, skip_ = 0, entries_ = 0;
    std::uint32_t root_ = 0, rootSize_ = 0;
    bool good_ = false;

    Bytes read(std::uint32_t sector, std::uint32_t size) {
        Bytes b;
        if (size > MostFile) return b;
        b.resize(size);
        for (std::uint32_t at = 0; at < size; at += 2048, sector++) {
            if (!disc_->read(from_ + std::uint64_t(sector) * size_ + skip_, &b[at], std::min(2048u, size - at))) return {};
        }
        return b;
    }
    bool look(std::uint32_t sector, std::uint32_t size, int deep, Files &to) {
        const Bytes d = read(sector, size);
        std::vector<std::pair<std::uint32_t, std::uint32_t>> inside;
        std::map<std::string, std::pair<std::uint32_t, std::uint32_t>> found;
        for (std::size_t at = 0; at + 34 <= d.size() && ++entries_ < 20000;) {
            const std::size_t n = d[at], letters = d[at + 32];
            if (!n) { at = (at / 2048 + 1) * 2048; continue; }     // the next sector
            if (at + n > d.size() || 33 + letters > n) break;
            std::string name(d.begin() + long(at) + 33, d.begin() + long(at + 33 + letters));
            name = upper(name.substr(0, name.find(';')));
            const auto place = std::make_pair(dword(&d[at + 2]), dword(&d[at + 10]));
            if (!(d[at + 25] & 2)) { if (ours(name)) found[name] = place; }
            else if (letters > 1 || name[0] > 1) inside.push_back(place);
            at += n;
        }
        if (found.contains("BR3MAIN.KLB")) { for (const auto &[n, p] : found) to[n] = read(p.first, p.second); return true; }
        if (deep < 4) for (const auto &p : inside) if (look(p.first, p.second, deep + 1, to)) return true;
        return false;
    }
};

// The list of tracks. Files are only looked for beside it, whatever path it names.
std::vector<Track> tracks(const std::string &cue) {
    std::vector<Track> all;
    std::error_code e;
    if (fs::file_size(path(cue), e) > 65536 || e) return all;
    std::ifstream in(path(cue));
    std::string text, file;
    bool raw = false;
    while (std::getline(in, text)) {
        std::istringstream s(text);
        std::string word;
        s >> word;
        word = upper(word);
        if (word == "FILE") {
            const auto a = text.find('"'), b = text.rfind('"');
            std::string kind;
            if (a != std::string::npos && b > a) { file = text.substr(a + 1, b - a - 1); std::istringstream(text.substr(b + 1)) >> kind; } else s >> file >> kind;
            if (const auto cut = file.find_last_of("/\\:"); cut != std::string::npos) file.erase(0, cut + 1);
            raw = upper(kind) == "BINARY";
            const fs::path folder = path(cue).parent_path();
            std::string there;
            for (fs::directory_iterator i(folder, e), end; !e && i != end; i.increment(e)) {
                const auto u = i->path().filename().u8string();
                if (const std::string n(u.begin(), u.end()); upper(n) == upper(file)) { const auto w = i->path().u8string(); there.assign(w.begin(), w.end()); }
            }
            file = there;
        } else if (word == "TRACK") {
            Track t;
            std::string kind;
            s >> t.number >> kind;
            t.file = raw ? file : "";
            t.sound = upper(kind) == "AUDIO";
            all.push_back(t);
        } else if (word == "INDEX" && !all.empty()) {
            int n = 0, m = 0, sec = 0, f = 0;
            char c;
            if (!(s >> n >> m >> c >> sec >> c >> f) || m < 0 || m > 99 || sec < 0 || sec > 59 || f < 0 || f > 74) continue;
            const std::uint64_t at = std::uint64_t((m * 60 + sec) * 75 + f) * 2352;
            if (all.size() > 1 && all[all.size() - 2].file == all.back().file && !all[all.size() - 2].to) all[all.size() - 2].to = at;
            if (n == 1) all.back().from = at;
        }
    }
    for (Track &t : all) if (!t.to && !t.file.empty()) { const auto n = fs::file_size(path(t.file), e); t.to = e ? 0 : n; }
    return all;
}

// ---- the program: from the CD's version to that of the floppy disks

bool changed(Bytes &b) {
    const std::uint32_t before = sum(b);
    for (const Piece &p : pieces) {
        if (p.sumBefore != before || p.sizeBefore != b.size()) continue;
        Bytes to;
        std::size_t at = p.from;
        const auto number = [&] { unsigned v = 0; for (int s = 0;; s += 7) { const unsigned c = table[at++]; v |= (c & 127) << s; if (c < 128) return v; } };
        long from = 0;
        while (at < p.to) {
            const unsigned n = number();
            if ((n & 3) == 1) { to.insert(to.end(), table + at, table + at + n / 4); at += n / 4; continue; }       // numbers
            if ((n & 3) == 2) { to.insert(to.end(), n / 4, 0); continue; }                     // what the C++ has no use for
            if ((n & 3) == 3) { const std::size_t i = to.size(); to.insert(to.end(), n / 4, 0); to[i] = 0xEB; to[i + 1] = std::uint8_t(number()); continue; }    // the same, and how far to go
            const unsigned step = number();
            from += step & 1 ? -long(step / 2) - 1 : long(step / 2);
            const std::size_t start = to.size();
            to.insert(to.end(), b.begin() + from, b.begin() + from + n / 4);
            from += n / 4;
            std::size_t place = start;
            for (unsigned k = number(); k; k--) { place += number(); to[place] = std::uint8_t(to[place] + table[at++]); }
        }
        if (to.size() != p.sizeAfter || sum(to) != p.sumAfter) return false;
        b = std::move(to);
        return true;
    }
    return false;
}

// The game's packing with single flag bits (gamefiles.cpp unpacks it), as short as it gets: some pieces lie in memory just above the
// place they are unpacked to, so they must not be longer than those of the disks.
class Packer {
public:
    explicit Packer(const Bytes &d) : d_(d) {}
    Bytes run() {
        for (std::size_t at = 0; at < d_.size() || !at;) {
            const std::size_t end = std::min(d_.size(), at + 60000);
            chunk(at, end);
            at = end;
            out_.push_back(at < d_.size());
        }
        return out_;
    }

private:
    struct Way { std::uint32_t cost = ~0u; std::uint16_t size = 0, distance = 0; };      // distance 0: a byte as it is; 0xFFFF: one byte repeated
    const Bytes &d_;
    Bytes out_;
    std::size_t flags_ = 0;
    int used_ = 0;

    void bit(unsigned b) {
        if (used_ == 16) { flags_ = out_.size(); out_.resize(flags_ + 2); used_ = 0; }
        if (b) out_[flags_ + std::size_t(used_ / 8)] |= std::uint8_t(1 << used_ % 8);
        used_++;
    }
    void bits(unsigned v, int n) { while (n--) bit(v >> n & 1); }
    void byte(unsigned v) { out_.push_back(std::uint8_t(v)); }
    static unsigned costOf(std::size_t n) { return n < 6 ? unsigned(n - 1) : n < 14 ? 8 : 13; }
    void size(std::size_t n) {
        if (n < 6) { for (std::size_t i = 2; i < n; i++) bit(0); bit(1); return; }
        bits(0, 4);
        if (n < 14) { bit(1); bits(unsigned(n - 6), 3); } else { bit(0); byte(unsigned(n - 14)); }
    }
    void chunk(std::size_t from, std::size_t end) {
        constexpr std::size_t Far = 8191, Near = 255, Longest = 269;
        const std::size_t n = end - from;
        std::vector<Way> way(n + 1);
        std::vector<std::size_t> last(65536, end), before(n, end);
        std::vector<std::array<std::uint16_t, 4>> found(n);     // longest near and far piece: size, distance
        for (std::size_t i = 0; i + 1 < n; i++) {
            const std::uint8_t *here = &d_[from + i];
            const std::size_t most = std::min(Longest, n - i), key = std::size_t(here[0] | here[1] << 8);
            auto &f = found[i];
            for (std::size_t j = last[key]; j != end && i - j <= Far; j = before[j]) {
                std::size_t k = 2;
                while (k < most && d_[from + j + k] == here[k]) k++;
                const int which = i - j <= Near ? 0 : 2;
                if (k > f[std::size_t(which)]) f[std::size_t(which)] = std::uint16_t(k), f[std::size_t(which + 1)] = std::uint16_t(i - j);
                if (k == most) break;
            }
            before[i] = last[key];
            last[key] = i;
        }
        way[n].cost = 0;
        std::size_t same = 0;
        for (std::size_t i = n; i--;) {
            same = i + 1 < n && d_[from + i] == d_[from + i + 1] ? same + 1 : 1;
            Way &w = way[i];
            w = {way[i + 1].cost + 9, 1, 0};
            const auto offer = [&](std::size_t size, unsigned cost, std::size_t distance) { if (const auto c = way[i + size].cost + cost; c < w.cost) w = {c, std::uint16_t(size), std::uint16_t(distance)}; };
            for (std::size_t k = 2; k <= found[i][0]; k++) offer(k, 10 + costOf(k), found[i][1]);
            for (std::size_t k = 2; k <= found[i][2]; k++) offer(k, 15 + costOf(k), found[i][3]);
            for (std::size_t k = 14; k <= std::min<std::size_t>(same, 14 + 4095); k = k == same || k < 29 ? k + 1 : same) offer(k, k < 30 ? 28 : 36, 0xFFFF);
        }
        const std::size_t head = out_.size();
        out_.resize(head + 4);                              // size, 0 for this packing, the first flags
        flags_ = head + 2;
        used_ = 8;
        for (std::size_t i = 0; i < n; i += way[i].size) {
            const Way &w = way[i];
            if (!w.distance) { bit(0); byte(d_[from + i]); continue; }
            bit(1);
            if (w.distance == 0xFFFF) {
                bit(1); bits(0, 5); byte(1);
                const unsigned more = w.size - 14u;
                bit(more > 15);
                if (more > 15) { bits(more >> 8, 4); byte(more & 255); } else bits(more, 4);
                byte(d_[from + i]);
                continue;
            }
            if (w.distance <= Near) { bit(0); byte(w.distance); } else { bit(1); bits(w.distance >> 8, 5); byte(w.distance & 255u); }
            size(w.size);
        }
        bits(3, 2); bits(0, 5); byte(0);
        put(out_, head, std::uint32_t(out_.size() - head), 2);
    }
};

// An archive with its program pieces changed. false: neither the CD's version nor that of the disks.
bool convert(Bytes &index, Bytes &data) {
    if (index.size() < 16 || std::memcmp(index.data(), "KLIB 0.1", 8)) return false;
    const unsigned n = index[9] | index[10] << 8;
    if (index.size() < 16 + 32 * n) return false;
    Bytes all;
    for (unsigned i = 0; i < n; i++) {
        std::uint8_t *e = &index[16 + 32 * i];
        const std::size_t from = dword(e + 20), room = std::size_t(e[26] | e[27] << 8) * 16;
        std::size_t size = std::size_t(e[24] | e[25] << 8);
        if (room > size + 16) size += (room - size) & ~std::size_t(0xFFFF);
        if (from > data.size() || size > data.size() - from) return false;
        Bytes piece(data.begin() + long(from), data.begin() + long(from + size));
        std::vector<Bytes> parts = unpack(piece);
        const bool plain = parts.size() == 1 && parts[0] == piece;
        bool any = false;
        for (Bytes &p : parts) any |= changed(p);
        if (any) {
            piece.clear();
            for (const Bytes &p : parts) { if (p.size() < 16) continue;      // (some bytes left over behind the end)
                const Bytes b = plain ? p : Packer(p).run(); piece.insert(piece.end(), b.begin(), b.end()); }
        }
        put(index, std::size_t(e - index.data()) + 20, std::uint32_t(all.size()), 4);
        all.insert(all.end(), piece.begin(), piece.end());
        put(index, std::size_t(e - index.data()) + 24, std::uint32_t(piece.size()), 2);
        const std::size_t whole = (all.size() + 15) & ~std::size_t(15);
        put(index, std::size_t(e - index.data()) + 26, std::uint32_t((whole - dword(&index[16 + 32 * i + 20])) / 16), 2);
        all.resize(whole);
    }
    data = std::move(all);
    return true;
}

// Sums over everything in an archive, unpacked, as the floppy disks have it.
struct Known { const char *archive; std::uint32_t sum; };
constexpr Known known[] = {
#include "cdsums.inc"
};
std::uint32_t contents(const Bytes &index, const Bytes &data) {
    Bytes all;
    const unsigned n = index[9] | index[10] << 8;
    for (unsigned i = 0; i < n; i++) {
        const std::uint8_t *e = &index[16 + 32 * i];
        const std::size_t from = dword(e + 20), room = std::size_t(e[26] | e[27] << 8) * 16;
        std::size_t size = std::size_t(e[24] | e[25] << 8);
        if (room > size + 16) size += (room - size) & ~std::size_t(0xFFFF);
        all.insert(all.end(), e, e + 12);
        for (const Bytes &p : unpack(Bytes(data.begin() + long(from), data.begin() + long(from + size)))) if (p.size() >= 16) all.insert(all.end(), p.begin(), p.end());
    }
    return sum(all);
}

// ---- into the folder of the game

constexpr const char *OnDisk[8][12] = {
    {"BR3MAIN", "BR3SDT1", "BR3SDT0"}, {"BR3DAT1", "BR3PRG1"}, {"BR3DAT2", "BR3PRG2"}, {"BR3DAT3", "BR3PRG3"}, {"BR3DAT4", "BR3PRG4"},
    {"BR3DAT5", "BR3PLY0", "BR3PLY1", "BR3PLY2", "BR3PLY3", "BR3PLY4", "BR3PLY5", "BR3PLY6", "BR3PLY7", "BR3PLY8", "BR3PLY9", "BR3PLYA"}, {"BR3DAT6"}, {"BR3DAT7"},
};
std::string take(Files &f, const std::string &work) {
    std::vector<std::pair<int, pc98::Files>> all;              // first everything is looked at, then written
    const auto put = [](pc98::Files &to, const std::string &name, const Bytes &b) { std::uint8_t n[11]; pc98::Files::toName(name.c_str(), n); to.put(n, DateOfTheGame, 0, b); };
    for (int n = 0; n < 8; n++) {
        if (!wantsPart(work, n)) continue;
        pc98::Files files;
        if (!n) {
            if (!f.contains("BR3.EXE")) return "The CD's files are not complete: BR3.EXE is missing.";
            put(files, "BR3.EXE", f["BR3.EXE"]);
        }
        for (const char *a : OnDisk[n]) {
            if (!a) break;
            const std::string name = a;
            Bytes &index = f[name + ".KHD"], &data = f[name + ".KLB"];
            if (index.empty() || data.empty()) return "The CD's files are not complete: " + name + " is missing or damaged.";
            if (!convert(index, data)) return "The CD's file " + name + " is damaged.";
            const auto k = std::find_if(std::begin(known), std::end(known), [&](const Known &x) { return name == x.archive; });
            if (k == std::end(known) || contents(index, data) != k->sum) return "This CD has another version of " + name + " than the one known here, or it is damaged. If you patched it into English, choose the original CD, and the patch (.bps) beside it.";
            put(files, name + ".KHD", index);
            put(files, name + ".KLB", data);
        }
        all.push_back({n, std::move(files)});
    }
    for (const auto &[n, files] : all) if (const std::string wrong = takePart(work, n, files); !wrong.empty()) return wrong;
    return "";
}

// Two of the CD's ten recordings belong to this game: 3 is the music of TANTOLL, 2 a theme for Jinza that the game itself does not
// have. The others are samples of other works.
struct Recording { int track, song; double seconds, gain; };        // gain: as loud as the game's own tune
constexpr Recording recordings[] = {{3, 13, 193.3, 0.55}};          // TANTOLL, played by a band
void takeMusic(const std::vector<Track> &all, const std::string &folder) {
    if (all.size() != 11) return;                             // another CD
    const std::string to = folder + "/cdmusic";
    std::error_code e;
    for (const Recording &r : recordings) {
        const Track &t = all[std::size_t(r.track - 1)];
        const double seconds = double(t.to - std::min(t.from, t.to)) / 176400;
        if (!t.sound || t.file.empty() || std::abs(seconds - r.seconds) > 3) return;
        std::vector<std::int16_t> s(std::size_t(t.to - t.from) / 4 * 2);
        const auto disc = openDisc(t.file);
        if (!disc || !disc->read(t.from, s.data(), s.size() * 2)) return;
        const auto loud = [](std::int16_t v) { return v > 40 || v < -40; };
        const std::size_t a = std::size_t(std::find_if(s.begin(), s.end(), loud) - s.begin()) / 2, z = std::size_t(s.rend() - std::find_if(s.rbegin(), s.rend(), loud)) / 2;
        if (a + 44100 >= z) return;
        for (std::int16_t &v : s) v = std::int16_t(v * r.gain);
        fs::create_directories(path(to), e);
        const std::string name = to + "/BGM" + (r.song < 10 ? "0" : "") + std::to_string(r.song) + ".wav";
        sound::saveWav(name + ".part", {s.begin() + long(a * 2), s.begin() + long(z * 2)}, 44100);
        if (fs::file_size(path(name + ".part"), e) >= (z - a) * 4) fs::rename(path(name + ".part"), path(name), e);
        else fs::remove(path(name + ".part"), e);
    }
}
}

std::string importCd(const std::string &from, const std::string &folder) {
    try {
        std::error_code e;
        Files files;
        std::vector<Track> all;
        if (fs::is_directory(path(from), e)) {
            for (fs::directory_iterator i(path(from), e), end; !e && i != end; i.increment(e)) {
                const auto u = i->path().filename().u8string();
                const std::string name = upper({u.begin(), u.end()});
                if (!ours(name) || i->file_size(e) > MostFile || e) continue;
                Bytes &b = files[name];
                b.resize(i->file_size(e));
                if (!std::ifstream(i->path(), std::ios::binary).read(reinterpret_cast<char *>(b.data()), std::streamsize(b.size()))) return "The file " + name + " cannot be read.";
            }
        } else {
            std::string cue;
            const bool chd = isChd(from);
            if (chd) { all = chdTracks(from); if (all.empty()) return "The image (.chd) is damaged, or it is not one of a CD."; }
            else if (upper(from).ends_with(".CUE")) cue = from;
            else for (const char *end : {".cue", ".CUE", ".Cue"}) if (const auto u = path(from).replace_extension(end).u8string(); cue.empty() && fs::exists(fs::path(u), e)) cue.assign(u.begin(), u.end());
            if (!cue.empty()) all = tracks(cue);
            const bool listed = !all.empty() && !all[0].sound && !all[0].file.empty();
            if (!chd && cue == from && !listed) return "The list of tracks (.cue) names a file that is not beside it.";
            Image cd(listed ? all[0].file : from, listed ? all[0].from : 0);
            if (cd.good()) files = cd.files();
        }
        if (!files.contains("BR3MAIN.KLB")) return "?";
        const std::string wrong = take(files, folder);
        if (wrong.empty()) takeMusic(all, folder);
        return wrong;
    } catch (const std::exception &) { return "The CD's files cannot be read."; }
}
}
