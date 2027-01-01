// Saved games as files of their own. What the game itself writes (its saves, its settings) are files in memory, `own`; when they have changed
// they go into saves/game.b3save. The other saves hold that and the whole machine besides. A file is written under another name first and
// takes the place of the old one when it is complete; the old one stays as .bak. All writing happens in a thread: a slow drive must not hold up the game.
#include "dungeon.h"
#include "../repo/machine/state.h"
#include "saves.h"
#include "../repo/machine/machine.h"
#include "controls.h"
#include "engine.h"
#include "hudparts.h"
#include "../repo/draw/places.h"
#include "../repo/machine/files.h"
#include "gamefolder.h"
#include "../repo/rules/team.h"
#include "../repo/machine/memory.h"
#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <chrono>
#include <utility>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif


namespace engine {
bool restore(const std::function<bool()> &bring, const std::function<bool()> &floors);         // engine.cpp
bool restart();
namespace saves {
namespace {
namespace fs = std::filesystem;
namespace team = rules::team;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
enum : unsigned { GameData = 0x1E190 };            // the game's data
constexpr char Magic[] = "B3SAVE01";
constexpr unsigned Maps = 60, FirstEntry = 0x10, EntrySize = 0x20, Packed = 0x0D, Begin = 0x14, Length = 0x18, NoSavingMap = 0x18;
constexpr std::size_t MostFile = 8 << 20, MostPart = 2 << 20, MostParts = 40, MostInfo = 4096;
constexpr int Autos = 3, Slots = 20;

struct Part { std::string name; std::uint16_t date = 0, time = 0; Bytes bytes; };              // a file: its name in 11 letters
using Teams = std::map<u16, std::string>;
struct Game { std::map<std::string, std::string> info; std::vector<Part> files; Bytes machine; Teams teams = {}; };      // teams: rules::team::kept, those of the files go along

std::string workFolder, folder;
pc98::Files own;                                               // the player's files as the game sees them now
int unwritten;                                                 // frames until its changes are written; 0: there are none
std::vector<Save> known;
int lastMap = -1, arrived, played, sinceLoad;

fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
bool exists(const std::string &file) { std::error_code e; return fs::exists(path(file), e); }
std::string firstFile(const std::string &work) { return gameFolder(work) + "/start.b3save"; }     // the player's files as they came with the import
std::string untouchedFile(const std::string &work) { return gameFolder(work) + "/new.b3save"; }       // the same of a copy on which nobody has played, for new games
std::string fileOf(const std::string &id) { return folder + "/" + id + ".b3save"; }
void add(Bytes &b, u64 v, int bytes) { for (int i = 0; i < bytes; i++) b.push_back(u8(v >> 8 * i)); }
u64 number(const Bytes &b, std::size_t at, int bytes) { u64 v = 0; for (int i = 0; i < bytes; i++) v |= u64(b[at + std::size_t(i)]) << 8 * i; return v; }
u64 sum(const Bytes &b, std::size_t from) { u64 h = 0xCBF29CE484222325; for (std::size_t i = from; i < b.size(); i++) h = (h ^ b[i]) * 0x100000001B3; return h; }

// ---- writing, in the thread

struct Job { std::string file; std::function<Bytes()> make; bool backup; std::string what; };   // what: for the player, if it fails
std::mutex lock;
std::condition_variable changed;
std::deque<Job> jobs;
bool writing, ending, gameFailed;
std::thread writer;
std::string noteNow;                                           // under the lock, too
std::vector<std::string> logLines;

bool write(const std::string &file, const Bytes &b, bool backup, std::string &why) {
    const std::string fresh = file + ".new";
    std::error_code e;
    errno = 0;
    std::FILE *const f = std::fopen(fresh.c_str(), "wb");
    if (!f) { why = std::strerror(errno); return false; }
    bool good = !b.empty() && std::fwrite(b.data(), 1, b.size(), f) == b.size() && !std::fflush(f);
#ifdef _WIN32
    good = good && !_commit(_fileno(f));
#else
    good = good && !fsync(fileno(f));
#endif
    if (!good) why = std::strerror(errno);
    if (std::fclose(f) && good) { good = false; why = std::strerror(errno); }
    if (good && backup && fs::exists(path(file), e)) { fs::rename(path(file), path(file + ".bak"), e); if (e) { good = false; why = e.message(); } }
    if (good) { fs::rename(path(fresh), path(file), e); if (e) { good = false; why = e.message(); fs::rename(path(file + ".bak"), path(file), e); } }
    if (!good) fs::remove(path(fresh), e);
    return good;
}
void work() {
    std::unique_lock hold(lock);
    for (;;) {
        changed.wait(hold, [] { return ending || !jobs.empty(); });
        if (jobs.empty()) return;
        const Job job = std::move(jobs.front());
        jobs.pop_front();
        writing = true;
        hold.unlock();
        std::string why;
        bool good = false;
        try { good = write(job.file, job.make(), job.backup, why); } catch (const std::exception &x) { why = x.what(); }
        hold.lock();
        writing = false;
        if (!good) {
            noteNow = "!NOT SAVED: " + job.what + ". " + why;
            logLines.push_back("NOT SAVED: " + job.file + ": " + why);
            if (job.what == "the game's own save") gameFailed = true;
        }
        changed.notify_all();
    }
}
void hand(Job job) {
    {
        std::lock_guard hold(lock);
        std::erase_if(jobs, [&](const Job &j) { return j.file == job.file; });                 // the newer one holds all
        jobs.push_back(std::move(job));
        if (!writer.joinable()) writer = std::thread(work);
    }
    changed.notify_all();
}
void waitWritten() { std::unique_lock hold(lock); changed.wait(hold, [] { return jobs.empty() && !writing; }); }

// ---- the files

bool ofGame(const std::string &n) {                            // what the game changes: its saves, the hero's program, the settings
    if (n.size() != 11) return false;
    const std::string kind = n.substr(8);
    if (n.substr(0, 8) == "BR3CFG  ") return kind == "CFG";
    return (n.substr(0, 6) == "BR3SDT" || n.substr(0, 6) == "BR3PLY") && std::isalnum(u8(n[6])) && n[7] == ' ' && (kind == "KHD" || kind == "KLB");
}
std::vector<Part> partsOf(const pc98::Files &d) {
    std::vector<Part> all;
    pc98::Files::Entry e;
    u8 any[11];
    std::memset(any, '?', 11);
    for (int from = 0; d.find(any, e, from); from = e.slot + 1) {
        Part p{std::string(reinterpret_cast<const char *>(e.name), 11), e.date, e.time, Bytes(e.size)};
        if (!ofGame(p.name) || e.size > MostPart) continue;
        if (d.read(e, 0, p.bytes.data(), e.size) == e.size) all.push_back(std::move(p));
    }
    return all;
}
Bytes packed(const Game &g) {
    Bytes b(Magic, Magic + 8);
    add(b, 0, 8);
    std::string info;
    for (const auto &[k, v] : g.info) info += k + "=" + v + "\n";
    add(b, info.size(), 4);
    b.insert(b.end(), info.begin(), info.end());
    add(b, g.files.size() + !g.machine.empty(), 4);
    auto part = [&](const std::string &name, unsigned date, unsigned time, const Bytes &bytes) {
        b.insert(b.end(), name.begin(), name.end());
        add(b, date, 2);
        add(b, time, 2);
        add(b, bytes.size(), 4);
        b.insert(b.end(), bytes.begin(), bytes.end());
    };
    if (!g.machine.empty()) part("MACHINE    ", 0, 0, g.machine);
    for (const Part &p : g.files) part(p.name, p.date, p.time, p.bytes);
    const u64 s = sum(b, 16);
    for (int i = 0; i < 8; i++) b[std::size_t(8 + i)] = u8(s >> 8 * i);
    return b;
}
Bytes whole(const std::string &file, std::size_t most, bool cut = false) {                      // cut: the beginning of a longer one will do
    Bytes b;
    std::FILE *const f = std::fopen(file.c_str(), "rb");
    if (!f) return b;
    b.resize(most + 1);
    b.resize(std::fread(b.data(), 1, b.size(), f));
    std::fclose(f);
    if (b.size() > most && !cut) b.clear();
    return b;
}
bool infoOf(const Bytes &b, std::map<std::string, std::string> &info, std::size_t &at) {
    if (b.size() < 24 || std::memcmp(b.data(), Magic, 8)) return false;
    const std::size_t n = std::size_t(number(b, 16, 4));
    if (n > MostInfo || 20 + n > b.size()) return false;
    const std::string all(b.begin() + 20, b.begin() + 20 + std::ptrdiff_t(n));
    for (std::size_t from = 0; from < all.size();) {
        const std::size_t end = std::min(all.find('\n', from), all.size()), mid = all.find('=', from);
        if (mid < end) info[all.substr(from, mid - from)] = all.substr(mid + 1, end - mid - 1);
        from = end + 1;
    }
    at = 20 + n;
    return true;
}
bool unpacked(const std::string &file, Game &g) {              // false: damaged, or none
    const Bytes b = whole(file, MostFile);
    std::size_t at;
    g = {};
    if (!infoOf(b, g.info, at) || number(b, 8, 8) != sum(b, 16) || b.size() - at < 4) return false;
    std::size_t n = std::size_t(number(b, at, 4));
    if (n > MostParts) return false;
    for (at += 4; n; n--) {
        if (b.size() - at < 19) return false;
        Part p{std::string(b.begin() + std::ptrdiff_t(at), b.begin() + std::ptrdiff_t(at + 11)), std::uint16_t(number(b, at + 11, 2)), std::uint16_t(number(b, at + 13, 2)), {}};
        const std::size_t size = std::size_t(number(b, at + 15, 4));
        at += 19;
        if (size > MostPart || size > b.size() - at) return false;
        p.bytes.assign(b.begin() + std::ptrdiff_t(at), b.begin() + std::ptrdiff_t(at + size));
        at += size;
        if (p.name == "MACHINE    ") g.machine = std::move(p.bytes);
        else if (ofGame(p.name)) g.files.push_back(std::move(p));
        else return false;
    }
    return at == b.size() && (!g.files.empty() || !g.machine.empty());
}
bool either(const std::string &file, Game &g, bool &older) { older = false; if (unpacked(file, g)) return true; older = unpacked(file + ".bak", g); return older; }

// ---- the player's files in memory

void put(pc98::Files &d, const Part &p) {
    u8 name[11];
    std::memcpy(name, p.name.data(), 11);
    d.put(name, p.date, p.time, p.bytes);
}
pc98::Files filesOf(const std::vector<Part> &parts) {
    pc98::Files d;
    for (const Part &p : parts) put(d, p);
    return d;
}
void hasChanged() { unwritten = 30; }                          // a save of the game is several files: they are written together when it has done
std::map<std::string, std::string> stamp(const char *kind) { return {{"kind", kind}, {"time", std::to_string((long long)std::time(nullptr))}}; }
// The heroes who wait: "team" those of the game that is going on, with a number those of one of the game's own saves. The number stands in its hero record.
const std::string TeamKey = "team";
u16 teamOf(const Part &p) {
    constexpr std::size_t NumberAt = 0x16C, Record = 0x400;
    return p.name.substr(0, 6) == "BR3SDT" && p.name.substr(8) == "KLB" && p.bytes.size() >= Record ? u16(number(p.bytes, NumberAt, 2)) : u16(0);
}
Bytes withFiles(Game g, const pc98::Files &files) {
    g.files = partsOf(files);
    for (const Part &p : g.files) if (const auto t = g.teams.find(teamOf(p)); t != g.teams.end()) g.info[TeamKey + std::to_string(t->first)] = t->second;
    return packed(g);
}
void teamsOf(const std::map<std::string, std::string> &info) {
    for (const auto &[k, v] : info) if (k.size() > TeamKey.size() && !k.compare(0, TeamKey.size(), TeamKey)) if (const int n = std::atoi(k.c_str() + TeamKey.size()); n > 0 && n < 0x10000) team::kept[u16(n)] = v;
}
void writeOwn() {
    unwritten = 0;
    hand({fileOf("game"), [now = own, teams = team::kept] { return withFiles({stamp("game"), {}, {}, teams}, now); }, true, "the game's own save"});
}

// ---- the machine and the floors that belong to it

struct Archive { const Part *index = nullptr, *data = nullptr; };
Archive archive(const std::vector<Part> &files, int game) {
    const std::string name = std::string("BR3SDT") + char('0' + game) + " ";
    Archive a;
    for (const Part &p : files) { if (p.name == name + "KHD") a.index = &p; if (p.name == name + "KLB") a.data = &p; }
    return a.index && a.data ? a : Archive();
}
struct Floor { std::size_t from = 0, size = 0; bool packed = false; };
Floor floorIn(const Archive &a, unsigned map) {
    char name[14];
    std::snprintf(name, sizeof name, "MAP%02u   .SDT", map % 100);
    const Bytes &x = a.index->bytes;
    for (std::size_t at = FirstEntry; at + EntrySize <= x.size(); at += EntrySize) {
        if (std::memcmp(&x[at], name, 13)) continue;
        const Floor f{std::size_t(number(x, at + Begin, 4)), std::size_t(number(x, at + Length, 2)), x[at + Packed] != 0};
        return f.from <= a.data->bytes.size() && f.size <= a.data->bytes.size() - f.from ? f : Floor();
    }
    return {};
}
// The files for a saved machine. The game in progress (archive 0) is as it was then. A floor that he had not left since his last save in the game
// lay in that save; if it is another one now, the floor comes into the game in progress and the save in the game stays as it is.
// Another hero, or files of another kind: all of the game's files as they were then.
void filesFor(const Game &g, pc98::Files &made, std::vector<unsigned> &moved, bool &replaced) {
    made = own;
    const std::vector<Part> now = partsOf(own);
    const auto same = [&](const Part &p) { return std::any_of(now.begin(), now.end(), [&](const Part &q) { return q.name == p.name && q.bytes.size() == p.bytes.size() && (p.name[3] != 'P' || q.bytes == p.bytes); }); };
    const std::size_t at = 12 + std::size_t(number(g.machine, 8, 4)) + 28 + GameData;
    const int slot = g.machine[at + memory::SlotInUse];
    const Archive playing = archive(g.files, 0), then = archive(g.files, slot), here = archive(now, slot);
    bool merge = playing.index && std::all_of(g.files.begin(), g.files.end(), same);
    if (merge && slot && then.index && here.index) {
        Part index = *playing.index, data = *playing.data;
        for (unsigned m = 1; merge && m < Maps; m++) {
            if (g.machine[at + memory::MapsOnQuickDisk + m]) continue;
            const Floor a = floorIn(then, m), b = floorIn(here, m), to = floorIn(playing, m);
            if (!a.size) continue;
            if (a.size == b.size && a.packed == b.packed && !std::memcmp(&then.data->bytes[a.from], &here.data->bytes[b.from], a.size)) continue;
            if (to.size != a.size || to.packed != a.packed) { merge = false; break; }
            std::copy_n(&then.data->bytes[a.from], a.size, &data.bytes[to.from]);
            moved.push_back(m);
        }
        if (merge) { put(made, index); put(made, data); }
    } else if (merge) { put(made, *playing.index); put(made, *playing.data); }
    replaced = !merge;
    if (!merge) {
        moved.clear();
        made = filesOf(g.files);
    }
}
bool machineFits(const Bytes &m) {
    if (m.size() < 0x118000 + 128 * 64 + 520 || (std::memcmp(m.data(), "B3MACH04", 8) && std::memcmp(m.data(), "B3MACH03", 8))) return false;
    return number(m, 8, 4) < 0x10000;
}
bool playingNow() { const unsigned map = state::now().course.areaNumber; return map && map < Maps; }
bool snapshot(const char *kind, Game &g) {
    controls::beforeSave();
    if (!b3m_machine().save(g.machine)) return false;
    g.info = stamp(kind);
    g.teams = team::kept;
    if (const std::string t = team::written(); !t.empty()) g.info[TeamKey] = t;
    if (playingNow()) {
        std::string name;
        for (char c : hudparts::floorName()) if (c != ' ' || (!name.empty() && name.back() != ' ')) name += c;
        while (!name.empty() && name.back() == ' ') name.pop_back();
        g.info["where"] = name;
        g.info["level"] = std::to_string(*place(draw::at::Level));
    }
    return true;
}
void remember(const std::string &id, const Game &g);
void keepReplaced(const pc98::Files &files) {                         // the game's own save of another hero gives way: it goes into a file, too
    Game g{stamp("other"), {}, {}, team::kept};
    g.info["where"] = "own save";
    remember("other", g);
    hand({fileOf("other"), [g, files] { return withFiles(g, files); }, true, title("other")});
}
bool bringGame(const Game &g) {
    if (!machineFits(g.machine)) return false;
    pc98::Files made;
    std::vector<unsigned> moved;
    bool replaced = false;
    if (!g.files.empty()) filesFor(g, made, moved, replaced);
    const bool good = restore([&] { return b3m_machine().load(g.machine); }, [&] {
        if (made.empty()) return false;
        if (replaced) keepReplaced(own);
        own = std::move(made);
        hasChanged();
        for (unsigned m : moved) *place(memory::MapsOnQuickDisk + m) = 1;
        return true;
    });
    if (good) {
        lastMap = -1;
        arrived = sinceLoad = 0;
        teamsOf(g.info);
        const auto t = g.info.find(TeamKey);
        if (!team::read(t == g.info.end() ? "" : t->second)) controls::note("the heroes who waited are lost: this save is damaged there");
    }
    return good;
}

long long numberIn(const std::map<std::string, std::string> &i, const char *key) { const auto f = i.find(key); return f == i.end() ? 0 : std::strtoll(f->second.c_str(), nullptr, 10); }
void look() {
    known.clear();
    std::vector<std::string> ids = {"quick"};
    for (int i = 1; i <= Autos; i++) ids.push_back("auto" + std::to_string(i));
    for (int i = 1; i <= Slots; i++) ids.push_back("slot" + std::to_string(i));
    ids.push_back("before");
    ids.push_back("other");
    for (const std::string &id : ids) {
        std::string file = fileOf(id);
        if (!exists(file)) { file += ".bak"; if (!exists(file)) continue; }
        std::map<std::string, std::string> info;
        std::size_t at;
        Save s;
        s.id = id;
        s.title = title(id);
        s.good = infoOf(whole(file, MostInfo + 24, true), info, at);
        if (const auto w = info.find("where"); w != info.end()) for (char c : w->second.substr(0, 20)) s.where += c >= ' ' && c < 127 ? c : '?';
        s.level = int(numberIn(info, "level"));
        s.time = numberIn(info, "time");
        known.push_back(s);
    }
    std::sort(known.begin(), known.end(), [&](const Save &a, const Save &b) {                   // autosaves: the latest first
        const auto rank = [&](const Save &s) { return s.id[0] == 'a' ? 1u : std::size_t(std::find(ids.begin(), ids.end(), s.id) - ids.begin()) + (s.id == "quick" ? 0u : 10u); };
        return rank(a) != rank(b) ? rank(a) < rank(b) : a.time > b.time;
    });
}
void remember(const std::string &id, const Game &g) {          // the list, before the file is there
    std::erase_if(known, [&](const Save &s) { return s.id == id; });
    const auto w = g.info.find("where");
    known.push_back({id, title(id), w == g.info.end() ? "" : w->second.substr(0, 20), int(numberIn(g.info, "level")), numberIn(g.info, "time"), true});
    const auto rank = [](const std::string &i) { return i == "quick" ? 0 : i[0] == 'a' ? 1 : i == "before" ? 1000 : i == "other" ? 1001 : 10 + std::atoi(i.c_str() + 4); };
    std::sort(known.begin(), known.end(), [&](const Save &a, const Save &b) { return rank(a.id) != rank(b.id) ? rank(a.id) < rank(b.id) : a.time > b.time; });
}
void autosave() {
    std::string id;
    long long oldest = 0;
    for (int i = 1; i <= Autos; i++) {
        const std::string n = "auto" + std::to_string(i);
        const auto s = std::find_if(known.begin(), known.end(), [&](const Save &k) { return k.id == n; });
        if (s == known.end()) { id = n; break; }
        if (id.empty() || s->time < oldest) { id = n; oldest = s->time; }
    }
    controls::note(id + (keep(id) ? " made" : " NOT made"));
    played = 0;
}

// From before there were files for each save: the quick save lay beside the folder of saves, its floors in a second file.
void takeOldQuickSave() {
    const std::string old = workFolder + "/quick.st";
    if (exists(fileOf("quick")) || !exists(old)) return;
    Game g;
    g.machine = whole(old, 1 << 21);
    if (!machineFits(g.machine)) return;
    g.files = partsOf(own);
    const Bytes f = whole(old + ".floors", 1 << 21);
    if (f.size() > 24 && !std::memcmp(f.data(), "B3FLOOR1", 8) && number(f, 8, 8) == sum(g.machine, 0)) {
        const std::size_t index = std::size_t(number(f, 16, 4)), all = std::size_t(number(f, 20, 4));
        for (Part &p : g.files) {
            if (index + all + 24 != f.size()) break;
            if (p.name == "BR3SDT0 KHD" && p.bytes.size() == index) std::copy_n(&f[24], index, p.bytes.begin());
            if (p.name == "BR3SDT0 KLB" && p.bytes.size() == all) std::copy_n(&f[24 + index], all, p.bytes.begin());
        }
    }
    std::error_code e;
    const auto age = fs::file_time_type::clock::now() - fs::last_write_time(path(old), e);
    g.info = stamp("quick");
    if (!e) g.info["time"] = std::to_string((long long)std::time(nullptr) - std::chrono::duration_cast<std::chrono::seconds>(age).count());
    const std::size_t at = 12 + std::size_t(number(g.machine, 8, 4)) + 28 + GameData;
    g.info["level"] = std::to_string(g.machine[at + draw::at::Level]);
    std::string where;
    for (unsigned i = 0; i < 16 && g.machine[at + draw::at::saved::FloorName + i] >= 0x20; i++) if (const char c = char(g.machine[at + draw::at::saved::FloorName + i]); c != ' ' || (!where.empty() && where.back() != ' ')) where += c;
    g.info["where"] = where;
    hand({fileOf("quick"), [g] { return packed(g); }, true, "the old quick save"});
    waitWritten();
    controls::note("the quick save from before is now saves/quick.b3save");
}
}

std::string title(const std::string &id) {
    return id == "quick" ? "Quick save" : id == "before" ? "Before last load" : id == "other" ? "Replaced game" : id[0] == 'a' ? "Autosave" : "Slot " + id.substr(4);
}
void say(const std::string &text) { std::lock_guard hold(lock); noteNow = text; }
std::string takeNote() {
    std::vector<std::string> lines;
    std::string n;
    { std::lock_guard hold(lock); lines.swap(logLines); n.swap(noteNow); }
    for (const std::string &l : lines) controls::note(l);
    return n;
}

std::string start(const std::string &work_) {
    workFolder = work_;
    folder = work_ + "/saves";
    std::error_code e;
    fs::create_directories(path(folder), e);
    if (e) return "the folder for saved games cannot be made: " + e.message();
    Game g;
    bool older;
    const std::string file = fileOf("game");
    if (either(file, g, older)) {
        teamsOf(g.info);
        if (older && exists(file)) { fs::rename(path(file), path(file + ".bad"), e); say("!The game's own save was damaged. The one before it is used."); controls::note("saves/game.b3save is damaged: .bak is used, it is called .bad now"); }
    } else {
        if (exists(file)) { fs::rename(path(file), path(file + ".bad"), e); say("!The game's own save is damaged. The one you began with is used."); controls::note("saves/game.b3save is damaged and has no .bak: it is called .bad now"); }
        if (!unpacked(firstFile(workFolder), g)) return "game/start.b3save is missing or damaged. Delete the folder \"game\" and choose your disks or CD again";
        unwritten = 1;                                         // the first time: the saves that came with the game
    }
    own = filesOf(g.files);
    takeOldQuickSave();
    look();
    lookForFresh();
    return "";
}
void frame(bool playing) {
    { std::lock_guard hold(lock); if (std::exchange(gameFailed, false) && !unwritten) unwritten = 600; }          // again in ten seconds
    if (unwritten && !--unwritten) writeOwn();
    sinceLoad++;
    if (!playing || !playingNow() || !(*place(memory::Life) | *place(memory::Life + 1))) return;
    played++;
    const int map = state::now().course.areaNumber, when = setting("autosave");
    if (lastMap < 0) lastMap = map;
    if (map != lastMap) { lastMap = map; arrived = 1; }
    if (!when || map == NoSavingMap) { arrived = 0; return; }
    const bool floor = arrived && ++arrived > 60, time = when == 2 && played > int(FramesPerSecond * 300);
    if ((floor || time) && !busy()) { arrived = 0; autosave(); }
}
void stopWriter() {
    if (!writer.joinable()) return;
    waitWritten();
    { std::lock_guard hold(lock); ending = true; }
    changed.notify_all();
    writer.join();
    ending = false;
}
struct AtEnd { ~AtEnd() { stopWriter(); } } atEnd;             // however the program ends
void finish() {
    if (own.empty()) return;
    if (setting("autosave") && playingNow() && state::now().course.areaNumber != NoSavingMap && (*place(memory::Life) | *place(memory::Life + 1)) && played > 300 && !busy()) autosave();
    if (unwritten) writeOwn();
    stopWriter();
    takeNote();
}
const std::vector<Save> &list() { return known; }
std::string freeSlot() {
    for (int i = 1; i <= Slots; i++) if (const std::string id = "slot" + std::to_string(i); std::none_of(known.begin(), known.end(), [&](const Save &s) { return s.id == id; })) return id;
    return "";
}
bool keep(const std::string &id) {
    Game g;
    if (busy() || !playingNow() || !snapshot(id.c_str(), g)) return false;
    remember(id, g);
    hand({fileOf(id), [g = std::move(g), now = own] { return withFiles(g, now); }, true, title(id)});
    return true;
}
bool bring(const std::string &id) {
    waitWritten();
    Game g;
    bool older;
    if (!either(fileOf(id), g, older)) { say("!" + title(id) + (exists(fileOf(id)) ? " is damaged and cannot be loaded." : ": there is nothing to load.")); return false; }
    if (g.machine.empty()) {                                   // only what the game itself had saved
        if (id != "before" && playingNow() && !keep("before")) { say("!Not now: the game you play cannot be kept just now."); return false; }
        const pc98::Files before = std::exchange(own, filesOf(g.files));
        hasChanged();
        keepReplaced(before);
        teamsOf(g.info);
        lastMap = -1;
        arrived = sinceLoad = played = 0;
        if (!restart()) { say("!The game does not start again. Please close it and open it once more."); return false; }
        say("!" + title(id) + " is back: choose Game Start");
        return true;
    }
    if (id != "before" && playingNow() && !busy()) keep("before");
    if (!bringGame(g)) { say("!" + title(id) + " cannot be loaded."); return false; }
    say(title(id) + (older ? " was damaged: the one before it is loaded" : " loaded"));
    return true;
}

// ---- a new game

namespace {
constexpr std::size_t HeroSize = 0x400, HeroProgramAt = 2, MarkAt = 0x164, SumAt = 0x168, HeroPlaceAt = 0x3DA, SeenAt = 0xC00;           // of the archive's first file, and of a floor
bool canBeginNow;
u16 word(const Bytes &b, std::size_t at) { return u16(number(b, at, 2)); }
// The check that the title menu makes of a save (films/saves.cpp, Menu::checksum).
u16 sumOfHero(const u8 *h) {
    u16 mixed = 0x48B3, all = 0, key = 0x7654;
    for (std::size_t i = 0; i < HeroSize; i += 2, key = u16(key - 0x4D)) {
        const u16 v = i == SumAt ? u16(0x5555) : u16(h[i] | h[i + 1] << 8);
        mixed ^= v;
        all = u16(all + (v ^ key));
    }
    const u16 turned = u16(u16(mixed << 2 | mixed >> 14) ^ mixed);
    return u16(u16(mixed * 2 + (turned & 1)) ^ all);
}
bool untouched(const Archive &a) {                             // nobody has begun a game in it, and the floors lie as we know them
    if (!a.index || a.data->bytes.size() < HeroSize + std::size_t(randomize::Maps) * randomize::FloorSize) return false;
    const Bytes &d = a.data->bytes;
    if (d[HeroProgramAt] != 0xFF || word(d, SumAt) != sumOfHero(d.data())) return false;
    for (unsigned m = 1; m < Maps; m++) {
        const Floor f = floorIn(a, m);
        if (f.packed || f.size != randomize::FloorSize || f.from != HeroSize + (m - 1) * f.size || word(d, f.from + SeenAt)) return false;
    }
    return true;
}
bool untouched(const std::vector<Part> &files) { return untouched(archive(files, 0)) && untouched(archive(files, 1)); }
bool newFiles(const std::string &work, std::vector<Part> &files) {                     // as they were before anybody played; those of the import are often the same
    for (const std::string &file : {untouchedFile(work), firstFile(work)}) {
        Game g;
        if (!unpacked(file, g) || !untouched(g.files)) continue;
        files = std::move(g.files);
        return true;
    }
    return false;
}
}
bool hasFirst(const std::string &work) { return exists(firstFile(work)); }
bool hasUntouched(const std::string &work) { std::vector<Part> files; return newFiles(work, files); }       // looked at, not only there: a damaged one is taken anew
pc98::Files untouchedFloors(const std::string &work) {
    std::vector<Part> files;
    if (newFiles(work, files)) return filesOf(files);
    Game g;
    return unpacked(firstFile(work), g) ? filesOf(g.files) : pc98::Files{};
}
std::string takeFirst(const std::string &work, const pc98::Files &from) {
    Game g{stamp("import"), partsOf(from), {}};
    if (!archive(g.files, 0).index) return "Disk 0 is not complete: its saved games are missing or cannot be read.";
    std::string why;
    bool good = hasFirst(work) || write(firstFile(work), packed(g), false, why);
    Game kept;
    if (good && untouched(g.files) && !(unpacked(untouchedFile(work), kept) && untouched(kept.files))) good = write(untouchedFile(work), packed(g), false, why);
    return good ? "" : "The game's files could not be written: " + why;
}
pc98::Files floors() {
    std::vector<Part> files;
    return newFiles(workFolder, files) ? filesOf(files) : own;
}
pc98::Files &files() { return own; }
void written() { hasChanged(); }
bool canBegin() { return canBeginNow; }
void lookForFresh() { std::vector<Part> files; canBeginNow = newFiles(workFolder, files); }
bool begin(const randomize::Choice *choice, u32 dungeonSeed) {
    std::vector<Part> files;
    if (!newFiles(workFolder, files)) { say("!A new game needs your untouched disk 0 or 8, or the CD."); return false; }
    for (Part &p : files) {
        if ((!choice && !dungeonSeed) || p.name.substr(8) != "KLB" || p.name.substr(0, 6) != "BR3SDT") continue;
        u32 mark;
        if (dungeonSeed) {
            dungeon::Start at;
            if (!dungeon::build(&p.bytes[HeroSize], dungeonSeed, at)) { say("!No dungeon could be made of this seed. Try another one."); return false; }
            mark = dungeon::mark(dungeonSeed);
            p.bytes[0] = at.map;
            for (const std::size_t to : {HeroPlaceAt, HeroPlaceAt + 2}) { p.bytes[to] = u8(at.y * 4); p.bytes[to + 1] = u8(at.x * 4); }        // his place, and where he is going
            p.bytes[HeroPlaceAt + 4] = at.facing;
        } else {
            randomize::shuffle(&p.bytes[HeroSize], *choice);
            mark = randomize::mark(*choice);
        }
        for (std::size_t i = 0; i < 4; i++) p.bytes[MarkAt + i] = u8(mark >> 8 * i);
        const u16 check = sumOfHero(p.bytes.data());
        p.bytes[SumAt] = u8(check);
        p.bytes[SumAt + 1] = u8(check >> 8);
    }
    std::vector<Part> all;
    bool begun = false;
    for (Part &p : partsOf(own)) {
        const bool game = p.name.substr(0, 6) == "BR3SDT";
        if (game && p.name.substr(8) == "KLB") begun |= p.bytes.size() > HeroProgramAt && p.bytes[HeroProgramAt] != 0xFF;
        if (!game && p.name.substr(0, 6) != "BR3PLY") all.push_back(std::move(p));             // the settings stay
    }
    for (Part &p : all) if (p.name == "BR3CFG  CFG" && p.bytes.size() > 7) p.bytes[memory::SlotInUse - memory::Settings] = 1;      // the first of the game's own four places
    for (Part &p : files) if (p.name.substr(0, 7) == "BR3SDT0" || p.name.substr(0, 7) == "BR3SDT1") all.push_back(std::move(p));
    // what was played until now: as it is, or what the game itself had saved
    waitWritten();
    std::string kept;
    const bool now = playingNow() && (*place(memory::Life) | *place(memory::Life + 1));
    if (now || begun) {
        kept = freeSlot();
        if (kept.empty()) kept = now ? "before" : "other";
        if (now && !keep(kept)) { say("!No new game: the one you play cannot be saved just now. Try it again when this scene is over."); return false; }
        if (!now) {
            Game g{stamp(kept.c_str()), {}, {}, team::kept};
            g.info["where"] = "own save";
            remember(kept, g);
            hand({fileOf(kept), [g, old = own] { return withFiles(g, old); }, true, title(kept)});
        }
        waitWritten();
        if (!exists(fileOf(kept))) return false;               // the writer has said why
    }
    own = filesOf(all);
    hasChanged();
    lastMap = -1;
    arrived = sinceLoad = played = 0;
    if (!restart()) { say("!The game does not start again. Please close it and open it once more."); return false; }
    say(kept.empty() ? "!A new game: Character Select, then Game Start" : "!A new game: Character Select, then Game Start. The other one is in " + title(kept));
    return true;
}
void remove(const std::string &id) {
    waitWritten();
    std::error_code e;
    for (const char *kind : {"", ".bak"}) fs::remove(path(fileOf(id) + kind), e);
    look();
}
bool keepAt(const std::string &file) {
    Game g;
    if (busy() || !snapshot("cheats", g)) return false;
    hand({file, [g = std::move(g), now = own] { return withFiles(g, now); }, false, "the copy before cheating"});
    waitWritten();
    return exists(file);
}
bool bringFrom(const std::string &file) { Game g; return unpacked(file, g) && bringGame(g); }
}
}
