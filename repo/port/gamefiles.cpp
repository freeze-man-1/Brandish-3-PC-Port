#include "gamefiles.h"
#include <algorithm>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#else
#include <iconv.h>
#endif

namespace {
unsigned word(const Bytes &b, std::size_t at) { return at + 1 < b.size() ? b[at] | b[at + 1] << 8 : 0; }
uint32_t dword(const Bytes &b, std::size_t at) { return word(b, at) | uint32_t(word(b, at + 2)) << 16; }
std::string field(const Bytes &b, std::size_t at, int n) {
    std::string s(b.begin() + at, b.begin() + at + n);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
}

std::vector<Member> archive(const pc98::Files &files, const std::string &name) {
    std::vector<Member> all;
    Bytes index, data;
    if (!files.read(name + ".KHD", index) || !files.read(name + ".KLB", data) || index.size() < 16 || memcmp(index.data(), "KLIB 0.1", 8)) return all;
    const unsigned n = word(index, 9);
    for (unsigned i = 0; i < n && 48 + 32 * i <= index.size(); i++) {
        const std::size_t e = 16 + 32 * i;
        const std::size_t from = dword(index, e + 20);
        std::size_t size = word(index, e + 24);
        const std::size_t room = word(index, e + 26) * 16u;     // the size is kept modulo 64 K, the room is not
        if (room > size + 16) size += (room - size) & ~std::size_t(0xFFFF);
        if (from >= data.size()) continue;
        size = std::min(size, data.size() - from);
        all.push_back({field(index, e, 8) + field(index, e + 8, 4), Bytes(data.begin() + from, data.begin() + from + size)});
    }
    return all;
}

// ---- the two packings. Both: chunks of a word (size with itself) and data; a byte that is not 0 leads to the next chunk.

namespace {
constexpr std::size_t MostOut = 1 << 20;
struct Broken {};

struct Reader {
    const Bytes &d;
    std::size_t at;
    uint8_t next() { if (at >= d.size()) throw Broken(); return d[at++]; }
    unsigned word() { const unsigned l = next(); return l | next() << 8; }
};
void copyBack(Bytes &out, unsigned distance, unsigned n) {
    if (distance == 0 || distance > out.size() || out.size() + n > MostOut) throw Broken();
    while (n--) out.push_back(out[out.size() - distance]);
}
void fill(Bytes &out, uint8_t v, unsigned n) { if (out.size() + n > MostOut) throw Broken(); out.insert(out.end(), n, v); }

Bytes unpackBits(const Bytes &d, std::size_t &at) {
    Bytes out;
    Reader r{d, at};
    do {
        const std::size_t start = r.at, end = start + r.word();
        unsigned flags = r.word() >> 8, left = 8;
        auto bit = [&] { if (!left) { flags = r.word(); left = 16; } const unsigned b = flags & 1; flags >>= 1; left--; return b; };
        auto bits = [&](int n) { unsigned v = 0; while (n--) v = v << 1 | bit(); return v; };
        for (;;) {
            if (!bit()) { fill(out, r.next(), 1); continue; }
            unsigned distance;
            if (bit()) {
                const unsigned high = bits(5);
                distance = r.next();
                if (high) distance |= high << 8;
                else if (distance == 0) break;
                else if (distance == 1) {
                    const unsigned longRun = bit();
                    unsigned n = bits(4);
                    if (longRun) n = n << 8 | r.next();
                    fill(out, r.next(), n + 14);
                    continue;
                }
            } else distance = r.next();
            unsigned n = 2, i = 0;
            for (; i < 4 && !bit(); i++) n++;
            if (i == 4) n = bit() ? bits(3) + 6 : r.next() + 14u;
            copyBack(out, distance, n);
        }
        if (r.at + 1 < end || r.at > end + 1) throw Broken();
    } while (r.at < d.size() && r.next());
    at = r.at;
    return out;
}

Bytes unpackCodes(const Bytes &d, std::size_t &at) {
    Bytes out;
    Reader r{d, at};
    do {
        const std::size_t start = r.at, end = start + r.word();
        unsigned distance = 0;
        while (r.at < end) {
            const unsigned c = r.next();
            unsigned n;
            if (c < 0x40) { n = c & 31; if (c & 32) n = n << 8 | r.next(); while (n--) fill(out, r.next(), 1); }
            else if (c < 0x60) { n = c & 15; if (c & 16) n = n << 8 | r.next(); fill(out, r.next(), n + 4); }
            else {
                if (c < 0x80) n = c & 31; else { n = (c >> 5 & 3) + 4; distance = (c & 31) << 8 | r.next(); }
                copyBack(out, distance, n);
            }
        }
        if (r.at != end) throw Broken();
    } while (r.at < d.size() && r.next());
    at = r.at;
    return out;
}
}

std::vector<Bytes> unpack(const Bytes &d) {
    std::vector<Bytes> all;
    std::size_t at = 0;
    while (at < d.size()) {
        bool done = false;
        for (auto f : {unpackBits, unpackCodes}) {
            std::size_t next = at;
            try { Bytes b = f(d, next); if (b.size() < 8) continue; all.push_back(std::move(b)); at = next; done = true; break; } catch (const Broken &) {}
        }
        if (done) continue;
        if (d.size() - at > 2 || all.empty()) all.emplace_back(d.begin() + at, d.end());
        break;
    }
    return all;
}

// ---- texts

std::string hex(const uint8_t *p, std::size_t n) {
    std::string s;
    for (; n--; p++) { s += "0123456789ABCDEF"[*p >> 4]; s += "0123456789ABCDEF"[*p & 15]; }
    return s;
}

std::string utf8(const uint8_t *p, std::size_t n) {
#ifdef _WIN32
    std::wstring w(n + 1, 0);
    const int k = MultiByteToWideChar(932, 0, reinterpret_cast<const char *>(p), int(n), w.data(), int(w.size()));
    std::string s(std::size_t(k) * 3 + 1, 0);
    s.resize(std::size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), k, s.data(), int(s.size()), nullptr, nullptr)));
    return s;
#else
    static iconv_t c = iconv_open("UTF-8", "CP932");
    std::string s(n * 4 + 4, 0);
    char *in = reinterpret_cast<char *>(const_cast<uint8_t *>(p)), *out = s.data();
    std::size_t left = n, room = s.size();
    while (left && iconv(c, &in, &left, &out, &room) == std::size_t(-1) && left) { in++; left--; *out++ = '?'; room--; }
    s.resize(s.size() - room);
    return s;
#endif
}

bool ItemTable::load(const pc98::Files &files) {
    constexpr unsigned Start = 0x6000;        // where the second part of MAIN lies in the data segment
    rows.clear();
    names.clear();
    for (const Member &m : archive(files, "BR3MAIN")) {
        if (m.name != "MAIN.BZH") continue;
        const auto parts = unpack(m.data);
        if (parts.size() < 2 || parts[1].size() < At - Start + Count * 16) return false;
        const Bytes &d = parts[1];
        rows.resize(Count);
        memcpy(rows.data(), &d[At - Start], Count * 16);
        for (const ItemRow &r : rows) {
            Bytes name;
            for (unsigned a = r.bytes[14] | r.bytes[15] << 8; a >= Start && a - Start < d.size() && d[a - Start] && name.size() < 40; a++) name.push_back(d[a - Start]);
            names.push_back(name);
        }
        return true;
    }
    return false;
}
