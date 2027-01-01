#include "gamefolder.h"
#include "diskimage.h"
#include "saves.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace engine {
namespace {
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;
constexpr const char *Parts[8][12] = {
    {"BR3MAIN"}, {"BR3DAT1", "BR3PRG1"}, {"BR3DAT2", "BR3PRG2"}, {"BR3DAT3", "BR3PRG3"}, {"BR3DAT4", "BR3PRG4"},
    {"BR3DAT5", "BR3PLY0", "BR3PLY1", "BR3PLY2", "BR3PLY3", "BR3PLY4", "BR3PLY5", "BR3PLY6", "BR3PLY7", "BR3PLY8", "BR3PLY9", "BR3PLYA"}, {"BR3DAT6"}, {"BR3DAT7"},
};
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
std::vector<std::string> namesOf(int number) {
    std::vector<std::string> all;
    if (!number) all.push_back("BR3.EXE");
    for (const char *a : Parts[number]) if (a) for (const char *kind : {".KHD", ".KLB"}) all.push_back(std::string(a) + kind);
    return all;
}
bool there(const std::string &file) { std::error_code e; const auto n = fs::file_size(path(file), e); return !e && n; }
bool complete(const std::string &work, int number) {
    const auto all = namesOf(number);
    return std::all_of(all.begin(), all.end(), [&](const std::string &n) { return there(gameFolder(work) + "/" + n); }) && (number || saves::hasFirst(work));
}
// An archive: its index, and everything it speaks of lies in the data.
bool sound(const Bytes &index, const Bytes &data) {
    if (index.size() < 16 || std::memcmp(index.data(), "KLIB 0.1", 8)) return false;
    const unsigned n = index[9] | index[10] << 8;
    if (16 + std::size_t(n) * 32 > index.size()) return false;
    for (unsigned i = 0; i < n; i++) {
        const std::uint8_t *const e = &index[16 + i * 32];
        const std::uint64_t from = e[20] | e[21] << 8 | std::uint64_t(e[22]) << 16 | std::uint64_t(e[23]) << 24;
        if (from + (e[24] | e[25] << 8) > data.size()) return false;
    }
    return n != 0;
}
bool write(const std::string &file, const Bytes &b) {          // so that a full drive leaves no half file
    const std::string part = file + ".part";
    std::error_code e;
    bool good;
    { std::ofstream out(path(part), std::ios::binary); out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())); out.close(); good = bool(out); }
    if (good) { fs::rename(path(part), path(file), e); good = !e; }
    if (!good) fs::remove(path(part), e);
    return good;
}
}

std::string gameFolder(const std::string &work) { return work + "/game"; }
std::vector<int> missingParts(const std::string &work) {
    std::vector<int> none;
    for (int n = 0; n < 8; n++) if (!complete(work, n)) none.push_back(n);
    return none;
}
bool wantsPart(const std::string &work, int number) { return !complete(work, number) || (!number && !saves::hasUntouched(work)); }

std::string takePart(const std::string &work, int number, const pc98::Files &from) {
    if (number == 8) number = 0;
    if (number < 0 || number > 7 || !wantsPart(work, number)) return "";
    const std::string folder = gameFolder(work), which = number ? "Disk " + std::to_string(number) : "Disk 0";
    std::error_code e;
    fs::create_directories(path(folder), e);
    if (!complete(work, number)) {
        const auto names = namesOf(number);
        for (const std::string &n : names) {                   // first everything is looked at, then written
            const Bytes *const b = from.bytes(n);
            if (!b || b->empty()) return which + " is not complete: " + n + " is missing or cannot be read.";
            if (n.ends_with(".KLB") && !sound(*from.bytes(n.substr(0, n.size() - 3) + "KHD"), *b)) return which + " is damaged: " + n + ".";
        }
        for (const std::string &n : names) if (!there(folder + "/" + n) && !write(folder + "/" + n, *from.bytes(n))) return "The game's files could not be written. Is there room on the drive?";
    }
    return number ? "" : saves::takeFirst(work, from);
}
std::string importDisk(const Bytes &image, const std::string &work, int &number) {
    const pc98::Files files = filesOnDisk(image, number);
    return number < 0 || work.empty() ? "" : takePart(work, number, files);
}
}
