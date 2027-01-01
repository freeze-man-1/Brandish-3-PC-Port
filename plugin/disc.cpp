#include "disc.h"
#include <libchdr/chd.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace engine {
namespace {
namespace fs = std::filesystem;
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

class Plain : public Disc {
public:
    explicit Plain(const std::string &file) : in_(path(file), std::ios::binary) {}
    bool good() const { return bool(in_); }
    bool read(std::uint64_t at, void *to, std::size_t size) override {
        in_.clear();
        in_.seekg(std::streamoff(at));
        return bool(in_.read(static_cast<char *>(to), std::streamsize(size)));
    }
private:
    std::ifstream in_;
};

// In a .chd a sector takes 2448 bytes: 2352 as on the disc, then what the image says about the track beside it. Sound has the bytes of
// each value the other way round. Each track begins at a multiple of four sectors.
class Chd : public Disc {
public:
    static constexpr unsigned Sector = 2448, MostInAPiece = 256, MostSectors = 500000;       // (a CD has room for 450 000)
    explicit Chd(const std::string &file) {
        chd_header h{};
        if (chd_read_header(file.c_str(), &h) != CHDERR_NONE || h.version < 3 || h.version > 5) return;
        if (!h.hunkbytes || h.hunkbytes % Sector || h.hunkbytes > MostInAPiece * Sector || h.logicalbytes > std::uint64_t(MostSectors) * Sector
            || h.totalhunks > MostSectors) return;
        if (chd_open(file.c_str(), CHD_OPEN_READ, nullptr, &chd_) != CHDERR_NONE) { chd_ = nullptr; return; }
        inPiece_ = h.hunkbytes / Sector;
        sectors_ = std::min<std::uint64_t>(std::uint64_t(h.totalhunks) * inPiece_, MostSectors);
        piece_.resize(h.hunkbytes);
        findTracks(file);
    }
    ~Chd() override { if (chd_) chd_close(chd_); }
    Chd(const Chd &) = delete;
    Chd &operator=(const Chd &) = delete;
    bool good() const { return chd_ && !tracks.empty(); }
    bool read(std::uint64_t at, void *to, std::size_t size) override {
        for (auto *p = static_cast<std::uint8_t *>(to); size;) {
            const std::uint64_t sector = at / SoundSector;
            const std::size_t in = std::size_t(at % SoundSector), n = std::min<std::size_t>(size, SoundSector - in);
            if (sector >= sectors_) return false;
            const auto number = std::uint32_t(sector / inPiece_);
            if (number != there_) {
                there_ = None;
                if (chd_read(chd_, number, piece_.data()) != CHDERR_NONE) return false;
                there_ = number;
            }
            const std::uint8_t *const from = &piece_[std::size_t(sector % inPiece_) * Sector];
            if (soundAt(at)) for (std::size_t i = 0; i < n; i++) p[i] = from[(in + i) ^ 1];
            else std::memcpy(p, from + in, n);
            p += n; at += n; size -= n;
        }
        return true;
    }
    std::vector<Track> tracks;

private:
    static constexpr std::uint32_t None = 0xFFFFFFFF;
    chd_file *chd_ = nullptr;
    unsigned inPiece_ = 1;
    std::uint64_t sectors_ = 0;
    std::uint32_t there_ = None;                               // the piece that was unpacked last
    std::vector<std::uint8_t> piece_;

    bool soundAt(std::uint64_t at) const { for (const Track &t : tracks) if (at < t.to) return t.sound; return false; }
    void findTracks(const std::string &file) {
        std::uint64_t at = 0;
        for (unsigned i = 0; i < 99; i++) {
            char text[256] = {}, type[16] = {}, sub[16] = {}, gapType[16] = {}, gapSub[16] = {};
            std::uint32_t length = 0;
            int number = 0, frames = 0, gap = 0, after = 0;
            if (chd_get_metadata(chd_, CDROM_TRACK_METADATA2_TAG, i, text, sizeof text - 1, &length, nullptr, nullptr) == CHDERR_NONE) {
                if (std::sscanf(text, "TRACK:%d TYPE:%15s SUBTYPE:%15s FRAMES:%d PREGAP:%d PGTYPE:%15s PGSUB:%15s POSTGAP:%d", &number, type, sub, &frames, &gap, gapType, gapSub, &after) < 5) break;
            } else if (chd_get_metadata(chd_, CDROM_TRACK_METADATA_TAG, i, text, sizeof text - 1, &length, nullptr, nullptr) == CHDERR_NONE) {
                if (std::sscanf(text, "TRACK:%d TYPE:%15s SUBTYPE:%15s FRAMES:%d", &number, type, sub, &frames) != 4) break;
            } else break;
            if (number != int(i) + 1 || frames <= 0 || std::uint64_t(frames) > sectors_ || at + std::uint64_t(frames) > sectors_) { tracks.clear(); return; }
            const bool gapThere = gapType[0] == 'V' && gap > 0 && gap < frames;       // V: the pause before it is in the image
            tracks.push_back({number, file, !std::strcmp(type, "AUDIO"), (at + std::uint64_t(gapThere ? gap : 0)) * SoundSector, (at + std::uint64_t(frames)) * SoundSector});
            at += std::uint64_t((frames + 3) / 4 * 4);
        }
    }
};
}

bool isChd(const std::string &file) {
    char h[8] = {};
    return std::ifstream(path(file), std::ios::binary).read(h, 8) && !std::memcmp(h, "MComprHD", 8);
}
std::unique_ptr<Disc> openDisc(const std::string &file) {
    if (isChd(file)) { auto c = std::make_unique<Chd>(file); if (c->good()) return c; return nullptr; }
    auto p = std::make_unique<Plain>(file);
    if (p->good()) return p;
    return nullptr;
}
std::vector<Track> chdTracks(const std::string &file) { return Chd(file).tracks; }
}
