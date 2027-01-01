#include "files.h"
#include "begins.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace pc98 {
namespace fs = std::filesystem;
using u8 = std::uint8_t; using u16 = std::uint16_t; using u32 = std::uint32_t;
static constexpr u32 Most = 4 << 20;                         // of one file
static constexpr u16 DateOfTheGame = 0x1D64;

bool Files::read(const std::string &folder) {
    files_.clear();
    std::error_code e;
    for (fs::directory_iterator i(fs::path(std::u8string(folder.begin(), folder.end())), e), end; !e && i != end; i.increment(e)) {
        std::error_code x;
        const auto u = i->path().filename().u8string();
        const std::string name(u.begin(), u.end());
        const auto dot = name.find('.');
        const auto size = i->file_size(x);
        u8 n[11];
        if (x || size > Most || dot == std::string::npos || dot > 8 || name.size() - dot > 4 || !toName(name.c_str(), n)) continue;
        std::vector<u8> b(static_cast<std::size_t>(size));
        if (std::ifstream(i->path(), std::ios::binary).read(reinterpret_cast<char *>(b.data()), std::streamsize(b.size()))) put(n, DateOfTheGame, 0, std::move(b));
    }
    return !empty();
}
bool Files::empty() const { return std::none_of(files_.begin(), files_.end(), [](const File &f) { return f.there; }); }

bool Files::toName(const char *p, u8 name[11]) {
    std::memset(name, ' ', 11);
    int i = 0;
    bool dot = false;
    for (; *p; p++) {
        if (*p == '.' && !dot) { dot = true; i = 8; continue; }
        if (*p == '\\' || *p == '/' || *p == ':' || u8(*p) <= ' ') return false;
        const int end = dot ? 11 : 8;
        if (*p == '*') { while (i < end) name[i++] = '?'; continue; }
        if (i < end) name[i++] = u8(std::toupper(u8(*p)));
    }
    return true;
}
bool Files::find(const u8 name[11], Entry &e, int from) const {
    for (std::size_t i = std::size_t(std::max(from, 0)); i < files_.size(); i++) {
        const File &f = files_[i];
        if (!f.there) continue;
        bool same = true;
        for (int k = 0; k < 11; k++) same &= name[k] == '?' || name[k] == f.name[k];
        if (!same) continue;
        e = {int(i), {}, f.time, f.date, u32(f.bytes.size())};
        std::memcpy(e.name, f.name, 11);
        return true;
    }
    return false;
}
void Files::put(const u8 name[11], u16 date, u16 time, std::vector<u8> bytes) {
    Entry e;
    std::size_t at;
    if (find(name, e)) at = std::size_t(e.slot);
    else {
        at = std::size_t(std::find_if(files_.begin(), files_.end(), [](const File &f) { return !f.there; }) - files_.begin());
        if (at == files_.size()) files_.emplace_back();
    }
    File &f = files_[at];
    f = {true, {}, time, date, std::move(bytes)};
    std::memcpy(f.name, name, 11);
}
Files::Entry Files::create(const u8 name[11], u16 date, u16 time) { Entry e; put(name, date, time, {}); find(name, e); return e; }
void Files::remove(const Entry &e) { if (File *const f = of(e)) *f = {}; }
void Files::stamp(const Entry &e, u16 date, u16 time) { if (File *const f = of(e)) { f->date = date; f->time = time; } }
void Files::resize(const Entry &e, u32 size) { if (File *const f = of(e); f && size < f->bytes.size()) f->bytes.resize(size); }
u32 Files::read(const Entry &e, u32 at, u8 *to, u32 n) const {
    const File *const f = of(e);
    if (!f || at >= f->bytes.size()) return 0;
    n = std::min(n, u32(f->bytes.size()) - at);
    std::copy_n(f->bytes.begin() + at, n, to);
    return n;
}
u32 Files::write(const Entry &e, u32 at, const u8 *from, u32 n) {
    File *const f = of(e);
    if (!f || at > Most) return 0;
    n = std::min(n, Most - at);
    if (f->bytes.size() < at + n) f->bytes.resize(at + n);
    std::copy_n(from, n, f->bytes.begin() + at);
    return n;
}
std::vector<std::string> Files::names() const {
    std::vector<std::string> all;
    for (const File &f : files_) {
        if (!f.there) continue;
        const auto part = [&](int at, int n) { std::string s(reinterpret_cast<const char *>(f.name) + at, std::size_t(n)); s.erase(s.find_last_not_of(' ') + 1); return s; };
        const std::string kind = part(8, 3);
        all.push_back(part(0, 8) + (kind.empty() ? "" : "." + kind));
    }
    std::sort(all.begin(), all.end());
    return all;
}
const std::vector<u8> *Files::bytes(const std::string &name) const {
    u8 n[11];
    Entry e;
    return name.find_first_of("?*") == std::string::npos && toName(name.c_str(), n) && find(n, e) ? &of(e)->bytes : nullptr;
}
bool Files::read(const std::string &name, std::vector<u8> &out) const {
    const auto *const b = bytes(name);
    if (b) out = *b; else out.clear();
    return b;
}

// BR3.EXE starts at 160h then, puts code of its own behind the services and calls it from there.
bool Files::foreignStart(const std::vector<u8> &exe, u32 head) {
    static constexpr std::uint32_t begin = 0xFFB9BC35;
    return exe.size() > head + 0x160 + 9 && exe[0x14] == 0x60 && exe[0x15] == 1 && begins(&exe[head + 0x160], 9) == begin;
}
void Files::ownCode(u8 *b, u32 n) {
    static constexpr std::uint32_t call = 0xEE9283BE;
    if (n < 0x1500) return;
    if (u8 *const at = findBegins(b, b + n, call, 8); at != b + n) { at[4] = 0x61; at[5] = 0x1F; at[6] = 0x07; }     // POPA, POP DS, POP ES; the RET follows
}
}  // namespace pc98
