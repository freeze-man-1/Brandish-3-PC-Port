// The floors of the game in progress lie in its own files, not in memory: the game writes one whenever the hero leaves it. A quick save has
// to keep them too. Otherwise old memory meets newer floors after a quick load, and the game takes them for wrong ones: it
// compares how many squares of a floor have been seen, there and in memory.
#include "../repo/machine/state.h"
#include "engine.h"
#include "../repo/machine/files.h"
#include "../repo/machine/memory.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace engine {
namespace {
namespace fs = std::filesystem;
using u32 = std::uint32_t;
using Bytes = std::vector<u8>;
constexpr char Magic[] = "B3FLOOR1";
constexpr unsigned Maps = 60, FirstEntry = 0x10, EntrySize = 0x20, Packed = 0x0D, Begin = 0x14, Length = 0x18, SeenInMap = 0x0C00, Head = 8 + 8 + 4 + 4;
constexpr std::size_t MostIndex = 0x8000, MostFloors = 1 << 20;

fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
u32 number(const Bytes &b, std::size_t at, int bytes) { u32 v = 0; for (int i = 0; i < bytes; i++) v |= u32(b[at + std::size_t(i)]) << 8 * i; return v; }
void add(Bytes &b, std::uint64_t v, int bytes) { for (int i = 0; i < bytes; i++) b.push_back(u8(v >> 8 * i)); }

Bytes whole(const std::string &file, std::size_t most) {
    std::error_code e;
    const auto size = fs::file_size(path(file), e);
    if (e || size > most) return {};
    Bytes b(static_cast<std::size_t>(size));
    std::ifstream in(path(file), std::ios::binary);
    return in.read(reinterpret_cast<char *>(b.data()), std::streamsize(b.size())) ? b : Bytes();
}
std::uint64_t sum(const Bytes &b) { std::uint64_t h = 0xCBF29CE484222325; for (u8 v : b) h = (h ^ v) * 0x100000001B3; return h; }

// Games are the archives BR3SDT0 (the one in progress) to 4: an index and the data.
struct Archive { pc98::Files::Entry index, data; Bytes indexBytes, dataBytes; };
bool read(const pc98::Files &d, int game, Archive &a) {
    u8 name[11];
    std::memcpy(name, "BR3SDT0 KHD", 11);
    name[6] = u8('0' + game);
    if (!d.find(name, a.index) || a.index.size < FirstEntry || a.index.size > MostIndex) return false;
    std::memcpy(name + 8, "KLB", 3);
    if (!d.find(name, a.data) || !a.data.size || a.data.size > MostFloors) return false;
    a.indexBytes.resize(a.index.size);
    a.dataBytes.resize(a.data.size);
    return d.read(a.index, 0, a.indexBytes.data(), a.index.size) == a.index.size && d.read(a.data, 0, a.dataBytes.data(), a.data.size) == a.data.size;
}
int squaresSeen(const Archive &a, unsigned map) {              // -1: that floor is not there
    char name[14];
    std::snprintf(name, sizeof name, "MAP%02u   .SDT", map % 100);
    for (std::size_t at = FirstEntry; at + EntrySize <= a.indexBytes.size(); at += EntrySize) {
        if (std::memcmp(&a.indexBytes[at], name, 13)) continue;
        const std::size_t from = number(a.indexBytes, at + Begin, 4);
        if (a.indexBytes[at + Packed] || number(a.indexBytes, at + Length, 2) < SeenInMap + 2 || from + SeenInMap + 2 > a.dataBytes.size()) return -1;
        return int(number(a.dataBytes, from + SeenInMap, 2));
    }
    return -1;
}
}

// Beside the quick save, with its sum: they belong together or not at all.
bool keepFloors(const std::string &saved, const pc98::Files &own) {
    const std::string to = saved + ".floors";
    std::error_code e;
    Archive a;
    const Bytes state = whole(saved, 1 << 23);
    if (state.empty() || !read(own, 0, a)) { fs::remove(path(to), e); return false; }
    Bytes b(Magic, Magic + 8);
    add(b, sum(state), 8);
    add(b, a.indexBytes.size(), 4);
    add(b, a.dataBytes.size(), 4);
    b.insert(b.end(), a.indexBytes.begin(), a.indexBytes.end());
    b.insert(b.end(), a.dataBytes.begin(), a.dataBytes.end());
    {
        std::ofstream out(path(to + ".new"), std::ios::binary);
        out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
        out.close();
        if (!out) { fs::remove(path(to + ".new"), e); return false; }
    }
    fs::rename(path(to + ".new"), path(to), e);
    return !e;
}

// false: this quick save has no floors of its own, those of the files stay as they are.
bool bringFloors(const std::string &saved, pc98::Files &own) {
    const Bytes b = whole(saved + ".floors", Head + MostIndex + MostFloors);
    if (b.size() < Head || std::memcmp(b.data(), Magic, 8)) return false;
    const Bytes state = whole(saved, 1 << 23);
    const std::uint64_t of = number(b, 8, 4) | std::uint64_t(number(b, 12, 4)) << 32;
    const std::size_t index = number(b, 16, 4), data = number(b, 20, 4);
    Archive a;
    if (state.empty() || of != sum(state) || !read(own, 0, a)) return false;
    if (index != a.indexBytes.size() || data != a.dataBytes.size() || b.size() != Head + index + data) return false;
    if (own.write(a.index, 0, &b[Head], u32(index)) != index || own.write(a.data, 0, &b[Head + index], u32(data)) != data) return false;
    return true;
}

// Quick saves from before that, and games saved in the game since then: the numbers in memory follow the files. Says how many did.
int matchFloors(const pc98::Files &own) {
    u8 *const game = data();
    const unsigned map = state::now().course.areaNumber, slot = game[memory::SlotInUse];
    if (!map || map >= Maps) return 0;       // no game is being played
    Archive now, saved;
    const bool haveNow = read(own, 0, now), haveSaved = slot >= 1 && slot <= 4 && read(own, int(slot), saved);
    int changed = 0;
    for (unsigned m = 1; m < Maps; m++) {
        const bool quick = *place(memory::MapsOnQuickDisk + m);
        const int there = quick ? haveNow ? squaresSeen(now, m) : -1 : haveSaved ? squaresSeen(saved, m) : -1;
        u8 *const mine = place(memory::VisitedMaps + m * 2);
        if (there < 0 || there == (mine[0] | mine[1] << 8)) continue;
        mine[0] = u8(there);
        mine[1] = u8(there >> 8);
        changed++;
    }
    return changed;
}
}
