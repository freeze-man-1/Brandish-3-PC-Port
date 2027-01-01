// The player's own copy of CODEC BABEL's English translation (a BPS patch for the CD version) -> the table of English texts in the work folder.
// englishplaces.inc only knows where the lines stand in the game's files and in the patch; the texts come from the player's files.
#include "english.h"
#include "gamefolder.h"
#include "saves.h"
#include "../repo/port/gamefiles.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <filesystem>
#include <memory>
#include <optional>

namespace engine {
namespace {
namespace fs = std::filesystem;
using std::uint8_t, std::uint16_t, std::uint32_t, std::uint64_t, std::int64_t;
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
struct GameFile { const char *archive, *member; int stream, disk; uint32_t check; };
struct Resume { uint32_t at; int bits; unsigned flags; uint32_t to, stop; };     // unpacking can go on at `at`, with this rest of the flag word, writing to `to`
struct Lent { uint32_t to, size; int file; uint32_t from; };                     // some bytes the patch takes from the CD stand in another file, too
struct EnglishFile { int file; uint32_t sector, offset, size, unpacked; int asIs, resume, resumes, lent, lents; };
struct Piece { int file; uint32_t at, size; };
struct Line { int file; uint32_t at, size; int piece, pieces; const char *steps, *options, *order; };
struct OwnLine { int file; uint32_t at, size; const char *before, *behind, *text, *options; };
struct Shape { uint32_t check; char letter; };
#include "englishplaces.inc"
struct MadeFromCd { int file; uint32_t check; };      // the same pieces as plugin/cdimport.cpp makes them of the CD's: code that nothing reads is empty there
constexpr MadeFromCd madeFromCd[] = {
    {0, 0xBA62F5F0}, {3, 0x9AA13A7F}, {4, 0x113D3013}, {13, 0xEEF96EDE}, {18, 0x76737231}, {29, 0x70BBC707},
    {35, 0xDFAB66D3}, {57, 0x886F776D}, {61, 0x5CF5CF41}, {84, 0x7AB9A2EC}, {88, 0x47F89425}, {89, 0x6B15F1F1},
    {91, 0x06E31FC4}, {93, 0x0FA1B65B}, {95, 0x0A66FAE0}, {96, 0xCDE7D3BB}, {97, 0x44C80E60}, {99, 0x6C78F5DD},
    {100, 0xEA96CF86}, {102, 0xB3519428}, {103, 0x274DFA21}, {104, 0x8C3ECA6E}, {108, 0xC3D8D7CA}, {109, 0x5B702968},
    {110, 0xB619C1DD}, {115, 0x5FCD15B1}, {118, 0x8BDEA996}, {119, 0x814CA6FD}, {122, 0x718F559B}, {124, 0x56D818A7},
    {127, 0xEAA35F06}, {129, 0x1C0AA8C7}, {131, 0x049C316F}, {134, 0xE7CAF3C0}, {136, 0x85816F22},
};

constexpr uint32_t PatchCheck = 0x6278C285, PatchVersionBytes = 837713;          // version 1.0.2-beta
constexpr std::size_t Sector = 2352, SectorHead = 16, SectorData = 2048;
struct Broken {};

uint32_t check32(const uint8_t *p, std::size_t n) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; t[i] = c; }
        return t;
    }();
    uint32_t c = ~0u;
    while (n--) c = c >> 8 ^ table[(c ^ *p++) & 255];
    return ~c;
}

// ---- the patch: it describes a changed file by pieces of its own and pieces of the original (here: the CD's first track). No CD is needed: what
// would come from there stays marked as unknown.
constexpr std::size_t MostImage = 64u << 20;
uint32_t dword(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
struct PatchedImage {
    std::vector<uint8_t> bytes, known;
    enum Result { Good, NotBps, Damaged };
    Result read(const std::vector<uint8_t> &patch);
};
struct Numbers {                              // BPS: seven bits at a time, the last byte has bit 7
    const std::vector<uint8_t> &d;
    std::size_t at, end;
    uint8_t byte() { if (at >= end) throw Broken(); return d[at++]; }
    uint64_t number() {
        uint64_t v = 0, step = 1;
        for (int i = 0; i < 9; i++) { const uint8_t x = byte(); v += (x & 127) * step; if (x & 128) return v; step <<= 7; v += step; }
        throw Broken();
    }
    int64_t distance() { const uint64_t v = number(); return v & 1 ? -int64_t(v >> 1) : int64_t(v >> 1); }
};
PatchedImage::Result PatchedImage::read(const std::vector<uint8_t> &d) {
    if (d.size() < 19 || memcmp(d.data(), "BPS1", 4)) return NotBps;
    if (check32(d.data(), d.size() - 4) != dword(&d[d.size() - 4])) return Damaged;
    try {
        Numbers in{d, 4, d.size() - 12};
        in.number();                          // size of the CD image
        const uint64_t size = in.number(), remarks = in.number();
        if (size > MostImage || remarks > d.size()) return Damaged;
        in.at += std::size_t(remarks);
        bytes.assign(std::size_t(size), 0);
        known.assign(std::size_t(size), 0);
        std::size_t to = 0;
        int64_t from = 0;
        while (in.at < in.end) {
            const uint64_t x = in.number(), n = (x >> 2) + 1;
            if (n > size - to) throw Broken();
            switch (x & 3) {
            case 1:
                for (uint64_t i = 0; i < n; i++, to++) { bytes[to] = in.byte(); known[to] = 1; }
                break;
            case 3:
                from += in.distance();
                if (from < 0 || uint64_t(from) >= to) throw Broken();
                for (uint64_t i = 0; i < n; i++, to++, from++) { bytes[to] = bytes[std::size_t(from)]; known[to] = known[std::size_t(from)]; }
                break;
            case 2: in.distance(); [[fallthrough]];
            default: to += std::size_t(n);    // of the CD image: unknown
            }
        }
    } catch (...) { return Damaged; }
    return Good;
}

// ---- unpacking from the middle: like unpack() in gamefiles.cpp, with holes
void resume(const Resume &r, const Bytes &d, Bytes &out) {
    std::size_t at = r.at, to = r.to;
    unsigned flags = r.flags;
    int left = r.bits;
    auto next = [&] { if (at >= d.size()) throw Broken(); return d[at++]; };
    auto word = [&] { const unsigned l = next(); return l | unsigned(next()) << 8; };
    auto bit = [&] { if (!left) { flags = word(); left = 16; } const unsigned b = flags & 1; flags >>= 1; left--; return b; };
    auto bits = [&](int n) { unsigned v = 0; while (n--) v = v << 1 | bit(); return v; };
    auto put = [&](uint8_t v) { if (to < out.size()) out[to] = v; to++; };
    while (at < r.stop) {
        if (!bit()) { put(next()); continue; }
        std::size_t distance;
        if (bit()) {
            const unsigned high = bits(5);
            distance = next();
            if (high) distance |= high << 8;
            else if (distance == 0) {         // end of a chunk: a byte that is not 0 leads to the next one
                if (at >= r.stop || !d[at]) break;
                at += 3; flags = word() >> 8; left = 8;
                continue;
            } else if (distance == 1) {
                const bool longRun = bit();
                unsigned n = bits(4);
                if (longRun) n = n << 8 | next();
                const uint8_t v = next();
                for (n += 14; n--;) put(v);
                continue;
            }
        } else distance = next();
        unsigned n = 2, i = 0;
        for (; i < 4 && !bit(); i++) n++;
        if (i == 4) n = bit() ? bits(3) + 6 : next() + 14u;
        while (n--) put(distance <= to && to - distance < out.size() ? out[to - distance] : 0);
    }
}

// ---- text with the game's codes -> text of the table
void replaceAll(std::string &s, const std::string &a, const std::string &b) { for (std::size_t p = 0; (p = s.find(a, p)) != s.npos; p += b.size()) s.replace(p, a.size(), b); }
std::string strip(const std::string &s, bool front = true) {
    const std::size_t b = front ? s.find_first_not_of(' ') : 0, e = s.find_last_not_of(' ');
    return b == s.npos || e == s.npos ? "" : s.substr(b, e + 1 - b);
}
std::string latin(unsigned c) {               // two byte signs that have a Latin counterpart
    if (c >= 0x824F && c <= 0x8258) return std::string(1, char('0' + c - 0x824F));
    if (c >= 0x8260 && c <= 0x8279) return std::string(1, char('A' + c - 0x8260));
    static const std::map<unsigned, const char *> m = {{0x8140, " "}, {0x8143, ","}, {0x8145, "."}, {0x8148, "?"}, {0x8149, "!"}, {0x815E, "/"}, {0x8160, "~"}, {0x8163, "..."}, {0x8165, "'"}, {0x8166, "'"}, {0x8167, "\""}, {0x8168, "\""},
        {0x8179, "["}, {0x817A, "]"}, {0x8193, "%"}, {0x8199, "*"}, {0x819A, "*"}, {0x81F4, "*"}};
    const auto i = m.find(c);
    return i == m.end() ? "" : i->second;
}
std::string convert(const uint8_t *p, std::size_t n, char codes, const char *lineEnd) {
    std::string s;
    const uint8_t *const end = p + n;
    auto letter = [&] {
        const uint8_t c = *p++;
        if (c == '\\' || c == '{') s += '\\';
        if (c < 0x80) s += char(c);
        else if (c == 0xA5) s += '.';
        else if (((c >= 0x81 && c < 0xA0) || c >= 0xE0) && p < end) {
            const std::string l = latin(unsigned(c) << 8 | *p);
            s += l;           // others cannot be shown
            p++;
        }
    };
    while (p < end) {
        const uint8_t c = *p;
        if (c >= 0x20) { letter(); continue; }
        const bool film = codes == 'F', plain = codes == 'l';
        if (c == 0x0D || (c == 0x02 && !film && !plain) || (c == 0x01 && plain)) { s += lineEnd; p++; continue; }
        if (c >= 0x18 && !film) { s += "\\c"; s += char('0' + c - 0x18); p++; continue; }
        if (c == 0x0B && !film) { s += "{0B}"; p++; while (p < end && *p) letter(); s += "{00}"; p += p < end; continue; }
        int more = 0;
        if (film && !strchr("\3\4\5\10", c)) break;       // ends the text
        if (film) more = c == 5 ? 2 : c == 8 ? 1 : 0;
        else more = c == 0x0A ? 1 : c == 5 || c == 6 || c == 7 || c == 9 || (c >= 0x13 && c <= 0x17) ? 2 : 0;
        s += '{';
        for (int i = 0; i <= more && p < end; i++) { if (i) s += ' '; s += hex(p++, 1); }
        s += '}';
    }
    return s;
}

// ---- the steps that fit a line to its place on the screen
std::vector<std::string> split(const std::string &s, const std::string &by) {
    std::vector<std::string> v;
    std::size_t a = 0;
    for (std::size_t b; (b = s.find(by, a)) != s.npos; a = b + by.size()) v.push_back(s.substr(a, b - a));
    v.push_back(s.substr(a));
    return v;
}
std::string join(const std::vector<std::string> &v, const std::string &by) { std::string s; for (std::size_t i = 0; i < v.size(); i++) s += (i ? by : "") + v[i]; return s; }
std::size_t size(const std::string &s) {      // without codes in braces
    std::size_t n = 0;
    bool in = false;
    for (char c : s) if (c == '{') in = true; else if (c == '}') in = false; else n += !in;
    return n;
}
// a line that ends in the middle of a sentence goes on in the next: the port breaks lines itself
std::string flow(const std::string &s, bool quotesBreak) {
    std::string o;
    for (std::size_t i = 0; i < s.size();) {
        std::size_t e = i;
        while (e < s.size() && s[e] == ' ') e++;
        if (s.compare(e, 2, "\\n") == 0 && e + 2 < s.size() && s[e + 2] != ' ' && !(quotesBreak && s[e + 2] == '"') && (o.empty() || !strchr(".!?\"~*)] ", o.back()))) { o += ' '; i = e + 2; }
        else o += s[i++];
    }
    return o;
}
std::string dialogue(const std::string &s) {  // windows are 32 letters wide; passages between two pauses
    std::string o;
    for (std::size_t a = 0; a <= s.size();) {
        std::size_t b = std::min(s.find("{08}", a), s.find("{03}", a)), e = b == s.npos ? s.size() : b + 4;
        if (b == s.npos) b = s.size();
        else if (s[b + 2] == '8' && s.compare(e, 2, "\\n") == 0) e += 2;
        const std::string part = s.substr(a, b - a);
        bool wide = false;
        for (const std::string &l : split(part, "\\n")) wide |= size(strip(l, false)) > 32;
        o += (wide ? flow(part, false) : part) + s.substr(b, e - b);
        if (b == s.size()) break;
        a = e;
    }
    return o;
}
std::string inscription(const std::string &s, bool two) {
    std::vector<std::string> v = split(s, "\\n");
    if (two && v.size() == 1) if (const std::size_t p = s.rfind(' '); p != s.npos) v = {s.substr(0, p), s.substr(p + 1)};
    for (std::string &l : v) { l = strip(l); if (l.size() < 32) l.insert(0, (32 - l.size()) / 2, ' '); l = strip(l, false); }
    return join(v, "\\n");
}
std::string film(const std::string &s) {      // 42 letters a line; what goes on is as far in as the line before
    std::vector<std::string> o;
    for (std::string x : split(s, "\\n")) {
        std::size_t p = 0;
        while (p < x.size() && x[p] == '{') { const std::size_t e = x.find('}', p); if (e == x.npos) break; p = e + 1; }
        std::size_t in = 0;
        while (p + in < x.size() && x[p + in] == ' ') in++;
        const std::string lead(in + (p + in < x.size() && x[p + in] == '"' ? 2 : 0), ' ');
        while (size(x) > 41) {
            std::size_t cut = 0;
            for (std::size_t k = 0; k < x.size(); k++) if (x[k] == ' ' && size(x.substr(0, k)) <= 41 && !strip(x.substr(0, k)).empty() && std::count(x.begin(), x.begin() + long(k), '{') == std::count(x.begin(), x.begin() + long(k), '}')) cut = k;
            if (!cut || strip(x.substr(cut)).empty()) break;
            o.push_back(x.substr(0, cut));
            x = lead + x.substr(cut + 1);
        }
        o.push_back(x);
    }
    return join(o, "\\n");
}
std::vector<std::string> blanks(const std::string &s) { std::vector<std::string> v; for (std::string &w : split(s, " ")) if (!w.empty()) v.push_back(w); return v; }
// the lines of a sign on n lines of the board: its own if they fit, else the words as evenly as possible
std::size_t longest(const std::vector<std::string> &v) { std::size_t n = 0; for (const std::string &s : v) n = std::max(n, s.size()); return n; }
std::vector<std::string> evenly(const std::vector<std::string> &words, std::size_t n) {
    std::vector<std::string> v;
    for (std::size_t w = longest(words);; w++) {
        v.assign(1, "");
        for (const std::string &x : words) if (!v.back().empty() && v.back().size() + 1 + x.size() > w) v.push_back(x); else v.back() = strip(v.back() + " " + x);
        if (v.size() <= n) return v;
    }
}
// up to 42 of the narrow letters: whole lines of the patch stay together if possible, else the first (a title) by itself
std::string wideSignLine(const std::vector<std::string> &all, std::size_t i, std::size_t n) {
    constexpr std::size_t Room = 42;
    std::vector<std::string> v, best;
    for (const std::string &l : all) if (const std::string t = strip(l); !t.empty()) v.push_back(t);
    if (v.size() > n && v.size() < 12) {
        std::size_t least = 0;
        for (unsigned cuts = 0; cuts < 1u << (v.size() - 1); cuts++) {
            std::vector<std::string> o{v[0]};
            std::size_t cost = 0;             // better where a sentence goes on
            for (std::size_t k = 1; k < v.size(); k++) if (cuts >> (k - 1) & 1) o.push_back(v[k]); else { o.back() += " " + v[k]; cost += islower((unsigned char)v[k][0]) ? v[k].size() : 100; }
            cost += longest(o);
            if (o.size() == n && longest(o) <= Room && (best.empty() || cost < least)) { best = o; least = cost; }
        }
        if (best.empty() && n > 1) {
            best = evenly(blanks(join({v.begin() + 1, v.end()}, " ")), n - 1);
            best.insert(best.begin(), v[0]);
        }
        if (best.empty() || longest(best) > Room) best = evenly(blanks(join(v, " ")), n);
        v = best;
    }
    return i < v.size() ? v[i] : " ";
}
std::string signLine(const std::vector<std::string> &all, std::size_t i, std::size_t n) {
    std::vector<std::string> v;
    bool fits = true;
    for (const std::string &l : all) if (const std::string t = strip(l); !t.empty()) { v.push_back(t); fits &= t.size() <= 32; }
    if (v.size() > n || !fits) v = evenly(blanks(join(v, " ")), n);
    return i < v.size() ? v[i] : " ";
}
std::string shortName(std::string s) {        // the boxes have 14 letters, 18 of the narrow ones
    if (s.size() == 15) { if (const std::size_t p = s.find(' '); p != s.npos) s.erase(p, 1); return s; }
    for (const auto &[a, b] : {std::pair{"Right", "R."}, {"Left", "L."}, {"Middle", "Mid"}, {" of the", ""}, {" of", ""}}) if (s.size() > 18) replaceAll(s, a, b);
    while (s.size() > 18 && s.find(' ') != s.npos) s.erase(0, s.find(' ') + 1);
    return s;
}
// words of the line, in the order the port needs: ~! is the first, ~" the second ...; ~^ large and ~_ small first letter
std::string reorder(const std::string &s, const std::string &order) {
    std::vector<std::string> words;
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] == '\\') { i += s.compare(i, 2, "\\c") == 0 ? 3 : 2; continue; }
        if (s[i] == '{') { i = s.find('}', i); if (i == s.npos) break; continue; }
        if (s[i] == '@') { std::size_t e = i + 1; while (e < s.size() && isdigit((unsigned char)s[e])) e++; i = e + (e < s.size() && isalpha((unsigned char)s[e])); continue; }
        if (!isalpha((unsigned char)s[i])) { i++; continue; }
        std::size_t e = i;
        while (e < s.size() && (isalpha((unsigned char)s[e]) || ((s[e] == '\'' || s[e] == '-') && e + 1 < s.size() && isalpha((unsigned char)s[e + 1])))) e++;
        words.push_back(s.substr(i, e - i));
        i = e;
    }
    std::string o;
    for (std::size_t i = 0; i < order.size(); i++) {
        if (order[i] != '~' || i + 1 >= order.size()) { o += order[i]; continue; }
        const char c = order[++i];
        const bool change = (c == '^' || c == '_') && i + 1 < order.size();
        if (change) i++;
        const std::size_t w = std::size_t(order[i] - '!');
        if (w >= words.size()) throw Broken();
        std::string t = words[w];
        if (change) t[0] = char(c == '^' ? toupper(t[0]) : tolower(t[0]));
        o += t;
    }
    return o;
}

struct Importer {
    const pc98::Files &game_, &floors;
    const PatchedImage &image;
    std::map<int, std::optional<Bytes>> game, english;
    std::map<std::string, std::vector<Member>> archives;

    const std::optional<Bytes> &gameFile(int f) {
        const auto [i, fresh] = game.try_emplace(f);
        if (!fresh) return i->second;
        const GameFile &g = gameFiles[f];
        const std::string key = g.archive;
        if (!archives.count(key)) archives[key] = archive(key.starts_with("BR3SDT") ? floors : game_, key);
        const auto known = [&](const Bytes &b) {
            const uint32_t sum = check32(b.data(), b.size());
            return sum == g.check || std::any_of(std::begin(madeFromCd), std::end(madeFromCd), [&](const MadeFromCd &m) { return m.file == f && m.check == sum; });
        };
        for (const Member &m : archives[key]) if (m.name == g.member) {
            std::vector<Bytes> parts = unpack(m.data);
            for (const Bytes *b : std::initializer_list<const Bytes *>{g.stream < int(parts.size()) ? &parts[std::size_t(g.stream)] : nullptr, &m.data})
                if (b && known(*b)) { i->second = *b; return i->second; }
        }
        return i->second;
    }
    const std::optional<Bytes> &englishFile(int f) {
        const auto [i, fresh] = english.try_emplace(f);
        if (!fresh) return i->second;
        for (const EnglishFile &e : englishFiles) {
            if (e.file != f) continue;
            const auto &base = gameFile(f);
            if (!base) break;
            Bytes packed(e.size), here(e.size);
            for (uint32_t k = 0; k < e.size; k++) {
                const std::size_t a = (e.sector + (e.offset + k) / SectorData) * Sector + SectorHead + (e.offset + k) % SectorData;
                if (a < image.bytes.size()) { packed[k] = image.bytes[a]; here[k] = image.known[a]; }
            }
            Bytes out = *base;
            out.resize(e.unpacked);
            if (e.asIs) { for (uint32_t k = 0; k < e.size && k < e.unpacked; k++) if (here[k]) out[k] = packed[k]; }
            else {
                for (int k = e.lent; k < e.lent + e.lents; k++) {
                    const auto &from = englishFile(lent[k].file);
                    if (from) std::copy_n(from->begin() + lent[k].from, lent[k].size, out.begin() + lent[k].to);
                }
                try { for (int k = e.resume; k < e.resume + e.resumes; k++) resume(resumes[k], packed, out); } catch (const Broken &) { break; }
            }
            english[f] = std::move(out);
            break;
        }
        return english[f];
    }
    std::string narrowName(const Line &l) {   // drawn as tiles of 16 x 16 dots in the patch: read by the shape of its letters
        std::vector<unsigned> columns;
        for (int p = l.piece; p < l.piece + l.pieces; p++) {
            const auto &f = englishFile(pieces[p].file);
            if (!f) throw Broken();
            for (int x = 0; x < 16; x++) {
                unsigned c = 0;
                for (unsigned y = 0; y < 16; y++) { const std::size_t a = pieces[p].at + 2 * y + unsigned(x) / 8; if (a < f->size() && (*f)[a] >> (7 - x % 8) & 1) c |= 0x8000u >> y; }
                columns.push_back(c);
            }
        }
        columns.push_back(0);
        std::string s;
        uint32_t check = 0;
        int gap = 0;
        for (unsigned c : columns) {
            if (c) {
                if (!check) { check = 0x811C9DC5; if (gap >= 3 && !s.empty()) s += ' '; }
                for (unsigned v : {c >> 8, c & 255}) check = (check ^ v) * 0x01000193;
                gap = 0;
            } else {
                if (check) {
                    const auto i = std::find_if(std::begin(shapes), std::end(shapes), [&](const Shape &q) { return q.check == check; });
                    if (i == std::end(shapes)) throw Broken();
                    s += i->letter; check = 0;
                }
                gap++;
            }
        }
        return s;
    }
    std::string text(const Line &l) {
        std::string head = l.steps, options = l.options, s;
        const std::size_t colon = head.find(':');
        const std::string steps = head.substr(colon + 1);
        head.resize(colon);
        const char codes = head.find('F') != head.npos ? 'F' : head.find('l') != head.npos ? 'l' : 'W';
        const auto &ja = gameFile(l.file);
        std::string lineEnd = "\\n";
        if (head.find('N') != head.npos && ja) for (uint32_t k = 0; k < l.size; k++) if (const uint8_t c = (*ja)[l.at + k]; c == 1 || c == 2) { lineEnd = "{" + hex(&c, 1) + "}"; break; }
        if (head[0] == 'G') s = narrowName(l);
        else {
            std::vector<std::string> v;
            for (int p = l.piece; p < l.piece + l.pieces; p++) {
                const auto &f = englishFile(pieces[p].file);
                if (!f || pieces[p].at + pieces[p].size > f->size()) throw Broken();
                v.push_back(convert(f->data() + pieces[p].at, pieces[p].size, codes, lineEnd.c_str()));
            }
            unsigned i = 0, n = 0;
            if (sscanf(head.c_str() + 1, "%u/%u", &i, &n) == 2) s = head[0] == 'h' ? wideSignLine(v, i, n) : signLine(v, i, n);
            else s = join(v, head[0] == 'j' ? " " : "");
        }
        if (l.order) s = reorder(s, l.order);
        for (char c : steps) switch (c) {
            case 's': s = strip(s); break;
            case 'r': s = strip(s, false); break;
            case 'x': while (s[0] == '{' && s.find('}') != s.npos) s.erase(0, s.find('}') + 1); s = strip(s, false); break;
            case 'n': for (std::size_t k = 0; k + 2 < s.size(); k++) if (s[k] == '@' && isdigit((unsigned char)s[k + 1]) && strchr("lfg", s[k + 2])) s[k + 1] = '0'; break;
            case 'L': s = dialogue(s); break;
            case 'J': s = flow(s, true); break;
            case 'I': case 'i': s = inscription(s, c == 'i'); break;
            case 'F': if (s.find("{01}") == s.npos && options.find("w=") == options.npos) s = film(s); break;
            case 'C': if (s.compare(0, 5, "     ") == 0) s = "    " + strip(s); break;
            case 'W': s = shortName(strip(s)); break;
            }
        if (options.find("w=14") != options.npos && s.size() > 18 && s.find('{') == s.npos) s = shortName(s);
        if (options[0] == 'c' && options.find("v=") == options.npos && s.find("\\n") == s.npos) { s = strip(s); if (s.empty()) s = " "; }
        return s;
    }
    std::string key(int file, uint32_t at, uint32_t n) {
        const auto &f = gameFile(file);
        if (!f || at + n > f->size()) throw Broken();
        return hex(f->data() + at, n);
    }
};
}

std::string importEnglish(const std::vector<std::uint8_t> &patch, const std::string &work) {
    auto image = std::make_unique<PatchedImage>();
    const auto read = image->read(patch);
    if (read == PatchedImage::NotBps) return "This is not a patch (.bps).";
    if (read == PatchedImage::Damaged) return "The patch (.bps) is damaged. Please download it again.";
    if (patch.size() != PatchVersionBytes || check32(patch.data(), patch.size() - 4) != PatchCheck) return "This is another patch than the one known here: \"Brandish3SpiritOfBalcan_EN_v1.0.2-beta\" by CODEC BABEL.";
    if (!missingParts(work).empty()) return "The English patch needs the game's own files first: your disks or your CD.";
    pc98::Files files;
    if (!files.read(gameFolder(work))) return "The game's files cannot be read.";
    const pc98::Files floors = saves::untouchedFloors(work);
    Importer in{files, floors, *image, {}, {}, {}};
    int good = 0, missed = 0;
    std::string all = "# Made on this computer from your disks and your copy of the English patch by CODEC BABEL.\n# The translation belongs to its authors: please don't pass this file on.\n";
    for (const Line &l : lines) {
        try { const std::string k = in.key(l.file, l.at, l.size), t = in.text(l); all += k + "\t" + t + "\t" + l.options + "\n"; good++; }
        catch (const Broken &) { missed++; }
    }
    if (good < missed) return "The game's files are not the ones this translation was made for.";
    for (const OwnLine &l : ownLines) try {
        std::string k = in.key(l.file, l.at, l.size);
        const std::string before = l.before;
        k += hex(reinterpret_cast<const uint8_t *>(l.behind), strlen(l.behind));
        for (char drive = 'A'; drive <= 'P'; drive++) {      // $ in front: the game writes the letter of the drive there
            std::string b = before, t = l.text;
            if (!b.empty()) { b[0] = drive; t[0] = drive; }
            all += hex(reinterpret_cast<const uint8_t *>(b.data()), b.size()) + k + "\t" + t + "\t" + l.options + "\n"; good++;
            if (b.empty()) break;
        }
    } catch (const Broken &) { missed++; }
    const std::string file = work + "/english.tsv", part = file + ".part";
    std::error_code error;
    { std::ofstream out(path(part), std::ios::binary); out.write(all.data(), std::streamsize(all.size())); out.close(); if (!out) { fs::remove(path(part), error); return "The English texts could not be written. Is there room on the drive?"; } }
    fs::rename(path(part), path(file), error);
    return error ? "The English texts could not be written." : "";
}
}
