#include "dungeon.h"
#include "controls.h"
#include "engine.h"
#include "mapper.h"
#include "saves.h"
#include "../repo/draw/places.h"
#include "../repo/port/front.h"
#include "../repo/port/pad.h"
#include "../repo/sound/live_sound.h"
#include <cstring>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <iterator>
#include <utility>
#include <map>
#include <random>
namespace fs = std::filesystem;

extern "C" { int b3_text_load(const char *file); const uint8_t *b3_kanji(uint16_t jis); }

namespace engine {
unsigned settingsVersion;
namespace {
// Lines of settings.ini that only this program knows.
struct Own { const char *key, *label, *help; int standard; std::vector<const char *> words = {"off", "on"}; };      // words: of the values 0, 1, ...
const Own own[] = {
    {"wide", "Wide view", "The dungeon over the whole picture while you walk. Alt+V changes it, too", 0},
    {"hud", "Status over the wide view", "Life, strengths, map and equipment stand over the wide view, without a panel", 1},
    {"talks", "Large talks", "In the wide view: who speaks with a portrait fills the screen, without the panels. off = as in the original", 1},
    {"compass", "Compass map", "The map in a ring with N, E, S, W and your place below. turns = what is ahead of you is above. off = the square map", 2, {"off", "north up", "turns"}},
    {"places", "Places on the map", "Shops, healers, inns, springs and the like: a sign once you have seen them, their name when you are near", 1},
    {"finds", "Finds on the map", "Signs for cracked walls and switches that you came by, and for strange walls and floors that you looked at", 1},
    {"newdoors", "Doors not entered", "A door that you have seen gets a sign on the map until you know what lies behind it", 1},
    {"ownmarks", "Own stamps on small maps", "The stamps and notes that you put on the big map (key M, or the right stick pressed)", 1},
    {"ownpaths", "Own paths on small maps", "The lines that you draw on the big map", 1},
    {"trail", "Trail of your steps", "The way you came on this floor, as small dots, the last 400 squares", 2, {"off", "big map", "all maps"}},
    {"tips", "Item tips", "Point at a thing in the bag or a shop: what it does, what it would change, and what a weapon does to the enemy before you", 1},
    {"quickslots", "Quick slots", "Four things at the keys 1 to 4, to use or to put on at once. Shift and 1 to 4: the thing under the pointer lies there", 1},
    {"putopens", "Chests open for things", "Put a thing down before a shut chest: it opens first, what was in it is yours, and the thing goes in", 1},
    {"pagecross", "Cross in the inventory and shops", "On the game's own screens and in shops the cross goes from place to place. In the inventory the upper button (or Shift and a click) sends a thing: worn, bag, box", 1},
    {"smoothshelf", "Smooth shop lists", "Each click on an arrow, or turn of the wheel, moves a shop's list by one, and it slides. off = the original's way", 1},
    {"sloticons", "Icons in empty slots", "The bag shows in dim pictures what belongs on each empty place under WORN", 1},
    {"heroes", "Change heroes on the way", "The four heroes take turns: a key, a button or this page changes them. Each has gear of his own, the bag is for all", 0},
    {"costume_ares", "Costume of Ares", "Looks like one of the seven hidden characters. Everything else stays as it is", 0, {"own look", "Sonic Man", "Bladefang", "E. Simba", "Lee Tomitoku", "G. Todoroki", "Troll N.", "Fred"}},
    {"costume_dela", "Costume of Dela", "Looks like one of the seven hidden characters. Everything else stays as it is", 0, {"own look", "Sonic Man", "Bladefang", "E. Simba", "Lee Tomitoku", "G. Todoroki", "Troll N.", "Fred"}},
    {"costume_amber", "Costume of Amber", "Looks like one of the seven hidden characters. Everything else stays as it is", 0, {"own look", "Sonic Man", "Bladefang", "E. Simba", "Lee Tomitoku", "G. Todoroki", "Troll N.", "Fred"}},
    {"costume_jinza", "Costume of Jinza", "Looks like one of the seven hidden characters. Everything else stays as it is", 0, {"own look", "Sonic Man", "Bladefang", "E. Simba", "Lee Tomitoku", "G. Todoroki", "Troll N.", "Fred"}},
    {"harm", "Damage numbers", "What a blow has done rises from who was hit", 1},
    {"movies", "Movies fill the screen", "The small pictures of the films are enlarged, up to twice their size. off (0) = as in the original", 1},
    {"gliding", "Gliding", "on (1) = everything glides from step to step, off (0) = the original's steps. Alt+G changes it, too", 1},
    {"turning", "Turning", "quick = 90 degrees with a short swing. at once = as in the original", 1, {"at once", "quick"}},
    {"speed", "Show the speed", "Pictures a second and how long the slowest took. Shift+F10 changes it, too", 0},
    {"pause", "Wait in the background", "The game stands still, without a sound, while another window is in front", 1},
    {"padtype", "Kind of gamepad", "How its buttons are called and drawn", 0, {"automatic", "Xbox", "PlayStation", "Switch Pro", "other"}},
    {"cdmusic", "CD music", "TANTOLL played by a band, from your CD, in place of the sound chip's tune", 1},
    {"picture", "Smooth picture", "The dungeon: off (0) = the original's dots, smooth (1) = clean edges, painted (2) = softer still", 0, {"off", "smooth", "painted"}},
    {"fill", "Sharp scaling", "The picture fills a window of any size with crisp, even dots. off = only whole steps, with a black border", 0},
    {"scanlines", "Scanlines", "Fine dark lines between the rows of dots, as on an old screen. For windows from twice the original's size", 0, {"off", "soft", "strong"}},
    {"lamp", "Lamp light", "The hero carries a light, what is far from him is darker", 0},
    {"shadows", "Soft shadows", "Creatures and walls throw shadows", 0},
    {"autosave", "Autosave", "Keeps the last three. floors = when you come to another floor, and at the end. often = every five minutes, too", 1, {"off", "floors", "often"}},
    {"weather", "Better weather", "New rain, snow and mist where the original has them", 0},
};
constexpr const char *Used[] = {"english", "volume", "music_volume", "effects_volume", "fullscreen"};      // and all the rules know
constexpr std::uintmax_t MostSettings = 1 << 20, MostTexts = 16 << 20, MostMusic = 700 << 20;              // bytes of a file

Front &front() { static Front f; return f; }                   // made at first use: it needs the settings table to exist
Pad &pad() { static Pad p; return p; }
Settings &settings() { return front().settings; }
Menu &menu() { return front().menu; }
int ownValue(const Own &o, const std::string &t) {               // as somebody may have written it into the file
    for (int i = 0; i < int(o.words.size()); i++) if (t == o.words[std::size_t(i)] || t == std::to_string(i)) return i;
    return t == "yes" ? 1 : t == "no" ? 0 : o.standard;
}
std::string workFolder, musicFolder, modsFolder, soundFolders, backupFile;
std::FILE *logFile;
std::string saving, loading;                                   // names of saves, see saves.h
int waited;
enum NewGame { Story, Mixed, Dungeon };
int beginning;                                                 // a new game: 0 none, else one more than its kind
bool allowed;                                                  // the hero walks
bool undoing, leave, adding, soundNew, left, right, wasOpen;
float axes[6];
int pointerX = 320, pointerY = 200;
std::vector<u8> menuDots(Width * Height * 4);

void log(const char *text) { if (logFile) { std::fprintf(logFile, "%s\n", text); std::fflush(logFile); } }
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
const Own *find(const std::string &key) { for (const Own &o : own) if (key == o.key) return &o; return nullptr; }
bool tooLarge(const fs::path &file, std::uintmax_t most) { std::error_code e; const auto n = fs::file_size(file, e); return !e && n > most; }

bool cdMusic() { std::error_code e; return fs::exists(path(workFolder + "/cdmusic/BGM13.wav"), e); }
// Folders with the player's own music: later mods win, the one without a mod comes last.
std::string foldersOfSound() {
    std::string s;
    for (auto m = front().mods.all.rbegin(); m != front().mods.all.rend(); ++m) {
        if (!m->on) continue;
        const std::string folder = modsFolder + "/" + m->folder + "/music";
        bool good = true;
        std::error_code e;
        for (const char *part : {"", "/drums"})
            for (fs::directory_iterator i(path(folder + part), e), end; !e && i != end; i.increment(e)) good = good && !tooLarge(i->path(), MostMusic);
        if (good) s += folder + ";"; else log(("mod \"" + m->name + "\": its music is not used, a file is too large").c_str());
    }
    s += musicFolder;
    if (setting("cdmusic") && cdMusic()) s += ";" + workFolder + "/cdmusic";       // the player's own files come first
    return s;
}

void applied(int id) {
    const std::string key = settingsTable[std::size_t(id)].key;
    if (key == "english") english(settings().get(id));
    if (key == "music_volume" || key == "effects_volume") volume(settings().get("music_volume"), settings().get("effects_volume"));
    settingsVersion++;
}

// Before cheating: the machine and the files of the saved games, into a folder of their own.
std::string backup() {
    for (int i = 0; i < 600 && underWay(); i++) { frame(); sound().clear(); }
    char name[40];
    const std::time_t t = std::time(nullptr);
    std::strftime(name, sizeof name, "backup/%Y-%m-%d_%H-%M-%S", std::localtime(&t));
    const std::string to = workFolder + "/" + name + ".b3save";
    std::error_code e;
    fs::create_directories(path(workFolder + "/backup"), e);
    const bool good = !e && saves::keepAt(to);
    log((std::string("cheats: ") + name + (good ? " made" : " FAILED")).c_str());
    if (!good) return "";
    backupFile = to;
    return name;
}

Row line(std::string label, std::string help, std::function<void()> press) { Row r{std::move(label), "", std::move(help)}; r.press = std::move(press); return r; }

bool forHeroes(const Own &o) { return o.key == std::string("heroes") || !std::strncmp(o.key, "costume_", 8); }
std::vector<Row> heroesPage() {
    std::vector<Row> rows;
    for (const Own &o : own) if (forHeroes(o)) rows.push_back({o.label, o.words[std::size_t(setting(o.key))], o.help, [&o](int d) { const int n = int(o.words.size()); set(o.key, (setting(o.key) + (d < 0 ? n - 1 : 1)) % n); }});
    if (setting("heroes") != 1) return rows;
    rows.push_back(line("Choose who goes on", "Also with the key or button of \"change hero\", see Controls. Not in a talk, a shop, the arena or the last fight.", [] { menu().open = false; openHeroes(); }));
    return rows;
}
std::vector<Row> displayPage() {
    std::vector<Row> rows;
    auto add = [&](const char *key, const char *help) {
        const int id = settingId(key);
        if (key == std::string("english") && front().texts.lines.empty()) return;              // there is only Japanese
        rows.push_back({settingsTable[std::size_t(id)].label, settings().shown(id), help ? help : settingsTable[std::size_t(id)].help, [id](int d) { settings().step(id, d); front().change(id, settings().own(id)); }});
    };
    add("english", nullptr);
    add("volume", nullptr);
    add("music_volume", "Music alone");
    add("effects_volume", "Sound effects alone");
    add("fullscreen", nullptr);
    for (const Own &o : own) if (!forHeroes(o) && o.key != std::string("padtype") && o.key != std::string("autosave") && (o.key != std::string("cdmusic") || cdMusic())) rows.push_back({o.label, o.words[std::size_t(setting(o.key))], o.help, [&o](int d) { const int n = int(o.words.size()); set(o.key, ((setting(o.key) + d) % n + n) % n); }});
    rows.push_back({"", "", ""});
    rows.push_back(line("Open the big map", "Stamps, notes and paths of your own. Only while you walk in the dungeon.", [] { menu().open = false; openBook(); }));
    rows.push_back(line("Open the bag", "What you wear and carry, over the wide view.", [] { menu().open = false; set("wide", 1); openBag(); }));
    rows.push_back(line("The game's own menu", "Save, load, the whole map, message speed: the screen Utility of the original.", [] {
        menu().open = false;
        pad().act(PadDo::Status, true);
        pad().act(PadDo::Status, false);
    }));
    rows.push_back(line("Add the CD or English", "The CD of Brandish 3 Renewal (.chd, .cue or .zip) for its music, or the English translation (.zip or .bps, from romhacking.net).", [] { menu().open = false; adding = true; }));
    rows.push_back(line("Leave the game", "Closes the program. Saves are on the page Saves.", [] { menu().open = false; leave = true; }));
    return rows;
}

Row heading(const char *text) { Row r{text, "", ""}; r.look = Row::Heading; return r; }

// ---- the page with the saves: a list, or what can be done with one of them

std::string chosen, sure;                                      // sure: what the next press really does
int chosenRow;
std::string when(long long t) {
    const std::time_t at = std::time_t(t);
    char s[24] = "";
    if (t > 0) if (const std::tm *const l = std::localtime(&at)) std::strftime(s, sizeof s, "%d %b %Y %H:%M", l);
    return s;
}
std::string about(const saves::Save &s) { return s.title + (s.where.empty() ? "" : "  " + s.where) + (s.level ? "  LV " + std::to_string(s.level) : ""); }
void backToList() { chosen.clear(); sure.clear(); menu().choose(chosenRow); menu().refresh(); }
std::vector<Row> savesPage() {
    std::vector<Row> rows;
    if (!chosen.empty()) {
        const auto &all = saves::list();
        const auto s = std::find_if(all.begin(), all.end(), [](const saves::Save &k) { return k.id == chosen; });
        if (s != all.end()) {
            rows.push_back(heading(""));
            rows.back().label = about(*s);
            rows.back().value = when(s->time);
            const std::string id = s->id;
            rows.push_back(line("Load", "Goes on from there. What you play now is kept as \"Before last load\".", [id] { menu().open = false; chosen.clear(); loading = id; waited = 0; }));
            if (id == "quick" || id[0] == 's') rows.push_back(line(sure == "save" ? "Save here: press again" : "Save here", "Puts the game as it is now in its place.", [id] {
                if (sure != "save") { sure = "save"; return; }
                sure.clear(); chosen.clear(); menu().open = false; saving = id; waited = 0;
            }));
            rows.push_back(line(sure == "delete" ? "Delete: press again" : "Delete", "Removes this save for good.", [id] {
                if (sure != "delete") { sure = "delete"; return; }
                saves::remove(id); backToList(); menu().say("Deleted.");
            }));
            if (!sure.empty()) for (Row &r : rows) if (r.label.find("again") != std::string::npos) r.look = Row::Warning;
            rows.push_back(line("Back", "To the list of saves.", backToList));
            return rows;
        }
        chosen.clear();
    }
    const std::string free = saves::freeSlot();
    if (!free.empty()) rows.push_back(line("Save in a new slot", "Keeps the game exactly as it is now, wherever you are, as " + saves::title(free) + ".", [free] { menu().open = false; saving = free; waited = 0; }));
    rows.push_back(line("Quick save (Alt+S)", "A new one replaces the last one.", [] { menu().open = false; saving = "quick"; waited = 0; }));
    rows.push_back(line("Quick load (Alt+L)", "Back to the last quick save.", [] { menu().open = false; loading = "quick"; waited = 0; }));
    const Own &o = *find("autosave");
    rows.push_back({o.label, o.words[std::size_t(setting(o.key))], o.help, [&o](int d) { set(o.key, (setting(o.key) + d + 3) % 3); }});
    rows.push_back({"", "", ""});
    for (const saves::Save &s : saves::list()) {
        const int at = int(rows.size());
        rows.push_back(line(about(s), s.good ? "Enter or a click: load, save here or delete." : "This file is damaged.", [id = s.id, at] { chosen = id; chosenRow = at; sure.clear(); menu().choose(1); }));
        rows.back().value = when(s.time);
        if (!s.good) rows.back().look = Row::Warning;
    }
    return rows;
}

// ---- a new game

struct Loot { const char *key, *label, *help; };
constexpr Loot loots[] = {
    {"loot_weapons", "Weapons, armour, shields", "They change places with everything else that is mixed."},
    {"loot_potions", "Potions, elixirs, rings of life", "The red and blue potions, antidotes, elixirs and Revival Rings."},
    {"loot_gold", "Gold", "It goes from chest to chest."},
};
bool wants(const char *key, bool standard) { const std::string t = settings().text(key); return t.empty() ? standard : t == "1"; }
void remember(const char *key, long value, const char *what) { settings().setText(key, std::to_string(value), what); settings().save(); }
randomize::Choice wanted() {
    const long seed = std::strtol(settings().text("loot_seed").c_str(), nullptr, 10);
    return {std::uint32_t(std::clamp(seed, 0L, long(randomize::MostSeed))), wants("loot_far", false), wants(loots[0].key, true), wants(loots[1].key, true), wants(loots[2].key, true),
        int(std::clamp(std::strtol(settings().text("new_monsters").empty() ? "1" : settings().text("new_monsters").c_str(), nullptr, 10), 0L, 2L)), wants("new_shops", true)};
}
int kindOfGame() { return int(std::clamp(std::strtol(settings().text("new_random").c_str(), nullptr, 10), 0L, 2L)); }
constexpr const char *NewRandomHelp = "New game: 0 = the original, 1 = with other things on the floors, 2 = a dungeon made anew";
std::vector<Row> newGamePage() {
    std::vector<Row> rows;
    const int kind = kindOfGame();
    const bool mixed = kind == Mixed;
    const randomize::Choice c = wanted();
    const auto forget = [] { sure.clear(); };
    static constexpr const char *kinds[] = {"original", "randomized", "dungeon"}, *kindHelp[] = {"The story, with everything where it always was.",
        "Other things in chests and on the floors, other monsters, other goods in shops. Keys and what the story needs stay.", "No story: eight floors made anew for each game, each harder than the one before. Find the stairs down."};
    rows.push_back({"Kind of game", kinds[kind], kindHelp[kind], [kind, forget](int d) { forget(); remember("new_random", (kind + d + 3) % 3, NewRandomHelp); }});
    if (mixed) {
        rows.push_back({"How far things travel", c.everywhere ? "everywhere" : "nearby", "nearby = up to 5 floors. everywhere = potions over the whole game, weapons and gold up to 12 floors.",
            [c, forget](int) { forget(); remember("loot_far", !c.everywhere, "New game: 1 = things travel further"); }});
        for (const Loot &l : loots) rows.push_back({l.label, wants(l.key, true) ? "mixed" : "as always", l.help, [&l, forget](int) { forget(); remember(l.key, !wants(l.key, true), "New game: 1 = these are mixed"); }});
        static constexpr const char *how[] = {"as always", "mixed", "mixed, with leaders"};
        rows.push_back({"Monsters", how[c.monsters], "The ordinary ones of a floor and of floors like it. Leaders are twice as tough, leave something and stay dead.",
            [c, forget](int d) { forget(); remember("new_monsters", (c.monsters + d + 3) % 3, "New game: monsters, 0 = as always, 1 = mixed, 2 = with leaders"); }});
        rows.push_back({"Shops", c.shops ? "mixed" : "as always", "Other weapons and armour of like value, and an offer or two. All else that a shop has stays on sale.",
            [c, forget](int) { forget(); remember("new_shops", !c.shops, "New game: 1 = shops have other goods"); }});
    }
    if (kind != Story) {
        rows.push_back({"Seed", c.seed ? std::to_string(c.seed) : "a new one", "Type a number to play a certain game again, or a friend's. 0 = a new one each time.",
            [c, forget](int d) { forget(); remember("loot_seed", (long(c.seed) + d + randomize::MostSeed + 1) % (randomize::MostSeed + 1), "New game: 0 = a new one each time"); }});
        rows.back().type = [forget](long n) { forget(); remember("loot_seed", std::clamp(n, 0L, long(randomize::MostSeed)), "New game: 0 = a new one each time"); };
    }
    rows.push_back({"", "", ""});
    if (!saves::canBegin()) rows.push_back(line("Choose your disks or the CD ...", "The disk 0 you chose had a game on it. Once, this needs an untouched one: disk 0 or 8, a zip with them, or the CD.", [] { menu().open = false; adding = true; }));
    else {
        rows.push_back(line(sure == "new" ? "Begin the new game: press again" : "Begin the new game", "Goes to the title. What you have played until now is kept in a free slot, see the page Saves.", [kind] {
            if (sure != "new") { sure = "new"; return; }
            sure.clear();
            menu().open = false;
            beginning = kind + 1;
            waited = 0;
        }));
        if (sure == "new") rows.back().look = Row::Warning;
    }
    if (randomize::Choice now; randomize::read(gameMark(), now)) {
        rows.push_back({"", "", ""});
        rows.push_back(line("This game", "Press to choose the same again: a new game will have its things in the same places.", [now] {
            sure.clear();
            remember("new_random", 1, "New game: 1 = with other things on the floors");
            remember("loot_far", now.everywhere, "New game: 1 = things travel further");
            const bool each[] = {now.weapons, now.potions, now.gold};
            for (int i = 0; i < 3; i++) remember(loots[i].key, each[i], "New game: 1 = these are mixed");
            remember("new_monsters", now.monsters, "New game: monsters, 0 = as always, 1 = mixed, 2 = with leaders");
            remember("new_shops", now.shops, "New game: 1 = shops have other goods");
            remember("loot_seed", long(now.seed), "New game: 0 = a new one each time");
        }));
        rows.back().value = randomize::words(now);
    }
    if (std::uint32_t seed; dungeon::read(gameMark(), seed)) {
        rows.push_back({"", "", ""});
        rows.push_back(line("This dungeon", "Press to choose the same again.", [seed] {
            sure.clear();
            remember("new_random", Dungeon, NewRandomHelp);
            remember("loot_seed", long(seed), "New game: 0 = a new one each time");
        }));
        rows.back().value = "seed " + std::to_string(seed);
    }
    return rows;
}
void beginNow() {
    randomize::Choice c = wanted();
    if (!c.seed) c.seed = std::random_device{}() % randomize::MostSeed + 1;
    const int kind = std::exchange(beginning, 0) - 1;
    const std::string what = kind == Mixed ? "randomized, " + randomize::words(c) : kind == Dungeon ? "dungeon, seed " + std::to_string(c.seed) : "original";
    log(("new game: " + what + (saves::begin(kind == Mixed ? &c : nullptr, kind == Dungeon ? c.seed : 0) ? "" : " NOT begun")).c_str());
}

std::vector<Row> controlsPage() {
    std::vector<Row> rows;
    rows.push_back(line("Gamepad: buttons ...", "A picture of your gamepad: choose a button, or press it, and say what it does.", [] { mapper::open(0); }));
    rows.push_back(line("Keyboard: keys ...", "A picture of the keyboard: choose what you want to do and press the key for it.", [] { mapper::open(1); }));
    rows.push_back({"Kind of gamepad", mapper::kindOfPad(), "How its buttons are called and drawn. automatic = what the gamepad says about itself.", [](int d) { set("padtype", (setting("padtype") + d + 5) % 5); }});
    rows.push_back({"", "", ""});
    rows.push_back(heading("Always the same"));
    for (const char *t : {"F10  this menu         F11  whole screen", "Alt and S, L           quick save, quick load", "Alt and V, G, E        wide view, gliding, language", "Left stick             walks", "Right stick            moves the pointer"}) rows.push_back({t, "", ""});
    return rows;
}

std::vector<Row> toolsPage() {
    std::vector<Row> rows = {{"For people who make mods", "", ""}};
    rows[0].look = Row::Heading;
    rows.push_back(line("Write lists of items, monsters and texts", "From your own game into the folder \"lists\" beside your saves, as tables (.tsv) for a text editor or a spreadsheet.", [] {
        std::string said = front().writeLists();
        if (const auto at = said.find(workFolder + "/"); at != std::string::npos) said.erase(at, workFolder.size() + 1);
        menu().say(said);
    }));
    return rows;
}
}

namespace controls {
PadDo padDoes(PadButton b) { return pad().does(b); }
bool padGive(PadButton b, PadDo d) {
    int menus = 0;
    for (int k = 0; k < int(PadButton::Count); k++) menus += pad().does(PadButton(k)) == PadDo::Menu;
    if (pad().does(b) == PadDo::Menu && d != PadDo::Menu && menus == 1) return false;
    if (pad().does(b) != d) { pad().change(settings(), b, d); settings().save(); }
    return true;
}
std::string text(const std::string &key) { return settings().text(key); }
void setText(const std::string &key, const std::string &value, const std::string &help) { settings().setText(key, value, help); }
void saveSettings() { settings().save(); }
void note(const std::string &t) { log(t.c_str()); }
std::string start(const std::string &work, const std::string &texts, const std::string &music, const std::string &mods) {
    workFolder = work;
    musicFolder = music;
    modsFolder = mods;
    logFile = std::fopen((work + "/log.txt").c_str(), "w");
    const std::string file = work + "/settings.ini";
    std::error_code e;
    if (tooLarge(path(file), MostSettings)) { fs::rename(path(file), path(file + ".bad"), e); log("settings.ini is too large and not used, it is called settings.ini.bad now"); }
    const std::string table = tooLarge(path(texts), MostTexts) ? "" : texts;
    front().start({file, table, work + "/english-mods.tsv", mods, work + "/lists", &gameFiles(), saves::floors}, {applied,
        [](const std::string &from) { log(("English lines: " + std::to_string(b3_text_load(from.c_str()))).c_str()); english(setting("english")); },
        backup, [] { undoing = true; }, quickSave, quickLoad, [] { leave = true; }, log});
    for (std::size_t i = 0; i < settingsTable.size(); i++)     // the others say how the older program works, here they are always the standard
        if (!settingsTable[i].rule && std::none_of(std::begin(Used), std::end(Used), [&](const char *k) { return k == std::string(settingsTable[i].key); })) settings().set(int(i), settingsTable[i].standard);
    const bool noKeys = settings().text("key_forward").empty();                 // these came one after the other
    const bool noMap = noKeys && settings().text("mapkey").empty();
    const bool before = noKeys && settings().text("jumpkey").empty();    // a settings file from before jumping had a button of its own
    for (const Own &o : own) settings().setText(o.key, std::to_string(ownValue(o, lower(settings().text(o.key)))), o.help);
    pad().configure(settings(), log);
    if (before && pad().does(PadButton::L2) == PadDo::RightClick) pad().change(settings(), PadButton::L2, PadDo::Jump);        // B is a right click, too
    if (noMap && pad().does(PadButton::RightStick) == PadDo::Jump && pad().does(PadButton::L2) == PadDo::Jump) pad().change(settings(), PadButton::RightStick, PadDo::Map);      // two buttons jumped
    if (settings().text("padset").empty()) {                   // once: a button that did what others do already, if it was never given anything else
        if (pad().does(PadButton::Back) == PadDo::Status) pad().change(settings(), PadButton::Back, PadDo::Bag);
    }
    if (const std::string set = settings().text("padset"); (set.empty() || set == "2") && (pad().does(PadButton::R2) == PadDo::LeftClick || pad().does(PadButton::R2) == PadDo::Quick1))
        pad().change(settings(), PadButton::R2, PadDo::Status);          // standard 2 had a quick slot there: without slots the bag once more, and no button for the game's own menu
    if (settings().text("padset") != "4") {                    // standard 4: the bag at the trigger, quick slots at the cross. Only where nobody has chosen anything else
        const std::pair<PadButton, PadDo> were[] = {{PadButton::Back, PadDo::Bag}, {PadButton::R2, PadDo::Status}, {PadButton::Up, PadDo::Forward}, {PadButton::Down, PadDo::BackStep}, {PadButton::Left, PadDo::TurnLeft}, {PadButton::Right, PadDo::TurnRight}};
        const auto same = [&](int from, int to) { return std::all_of(were + from, were + to, [](const auto &w) { return pad().does(w.first) == w.second; }); };
        const bool triggers = same(0, 2), cross = same(2, 6);
        for (int i = 0; i < 6; i++) if (i < 2 ? triggers : cross) pad().change(settings(), were[i].first, Pad::standard(were[i].first));
        if (cross) settings().setText("quickslots", "1", find("quickslots")->help);
    }
    settings().setText("padset", "4", "Which standard the gamepad's buttons had last. Leave it as it is");
    mapper::start();
    settings().save();
    pad().key = [](int code, bool down) { key(code, down); };
    pad().mouse = [](bool r, bool down) { (r ? right : left) = down; };
    pad().menu = openMenu;
    pad().own = [](PadDo d) {
        if (d == PadDo::Map) openBook();
        else if (d == PadDo::Hero) openHeroes();
        else if (d == PadDo::Bag) {
            if (setting("wide") == 1) return openBag();
            pad().act(PadDo::Status, true);                    // the panel shows the bag all the time
            pad().act(PadDo::Status, false);
        }
        else if (!quickSlot(int(d) - int(PadDo::Quick1), false) && setting("quickslots") != 1) openBag();      // switched off: at least the bag
    };
    pad().facing = [] { return *place(draw::at::HeroFacing) & 3; };
    pad().listens = [] { return !data()[memory::CommandHeld] && !data()[0x315F]; };

    menu().tabs[0].rows = displayPage;
    menu().tabs[1].rows = [all = menu().tabs[1].rows] {
        std::vector<Row> rows = heroesPage(), rest = all();
        rows.push_back({"", "", ""});
        rows.insert(rows.end(), rest.begin(), rest.end());
        for (const char *key : {"rules", "drawing"}) std::erase_if(rows, [&](const Row &r) { return r.label == settingsTable[std::size_t(settingId(key))].label; });
        return rows;
    };
    menu().tabs[4].rows = toolsPage;
    menu().tabs.insert(menu().tabs.begin() + 1, {"Controls", controlsPage});
    menu().tabs.insert(menu().tabs.begin() + 1, {"New game", newGamePage});
    menu().tabs.insert(menu().tabs.begin() + 1, {"Saves", savesPage});
    menu().close = [all = menu().close] { if (!chosen.empty()) backToList(); else all(); };
    menu().left = [all = menu().left] { chosen.clear(); sure.clear(); all(); };
    menu().letter = [](char c) { return b3_kanji(std::uint16_t(0x2900 | c)); };
    soundFolders = foldersOfSound();
    settingsVersion++;
    return table.empty() ? "" : front().textFile();
}
void ready() {
    std::error_code e;
    fs::remove(path(workFolder + "/sound.log"), e);
    b3_sound_log((workFolder + "/sound.log").c_str());         // says which files of music are used, or why not
    b3_sound_folders(soundFolders.c_str());
    volume(settings().get("music_volume"), settings().get("effects_volume"));
}

void beforeFrame() {
    if ((wasOpen && !menu().open) || soundNew)                               // a mod went on or off
        if (const std::string now = foldersOfSound(); now != soundFolders) { soundFolders = now; b3_sound_folders(now.c_str()); }
    wasOpen = menu().open;
    soundNew = false;
    saves::frame(allowed);
    if (undoing) { undoing = false; saving.clear(); loading.clear(); log(saves::bringFrom(backupFile) ? "back before the cheats" : "the copy from before the cheats cannot be read"); }
    if (beginning && (!underWay() || ++waited > 180)) { loading.clear(); saving.clear(); beginNow(); }
    if (!loading.empty() && (!underWay() || ++waited > 180)) {     // a step in progress comes to its end first, but not for ever
        const std::string id = std::exchange(loading, "");
        saving.clear();
        log((saves::title(id) + (saves::bring(id) ? " loaded" : " NOT loaded")).c_str());
    }
    if (!saving.empty()) {
        if (!busy()) {
            const std::string id = std::exchange(saving, "");
            const bool good = saves::keep(id);
            saves::say(good ? saves::title(id) + (id == "quick" ? " made" : ": saved") : std::string("!There is no game to be saved now."));
            log((saves::title(id) + (good ? " made" : " FAILED")).c_str());
        } else if (++waited == 300) saves::say("It will be saved as soon as this scene is over.");
    }
    front().liveItems.frame(data());
    if (std::string &lost = front().hero.lost; !lost.empty()) { log(("cheats: not changed, the game had changed it meanwhile (address): " + lost).c_str()); lost.clear(); }
}
void beforeSave() { front().liveItems.takeOut(data()); }
void loaded() { front().hero.forget(); }
bool leftHeld() { return left; }
bool rightHeld() { return right; }
bool leaving() { return leave; }
std::string itemName(int item) { return ::itemName(front().items, front().texts, item); }
std::string nameInEnglish(const unsigned char *ja) {
    std::size_t n = 0;
    while (n < 32 && ja[n]) n++;
    const std::string *const e = front().texts.english(Bytes(ja, ja + n));
    return e ? trimmed(*e) : "";
}
}

int setting(const std::string &key) {
    if (const Own *o = find(key)) return ownValue(*o, settings().text(key));
    const int id = settingId(key);
    return id < 0 ? -1 : settings().get(id);
}
void set(const std::string &key, int value) {
    if (const Own *o = find(key)) { settings().setText(key, std::to_string(std::clamp(value, 0, int(o->words.size()) - 1)), o->help); settings().save(); settingsVersion++; soundNew |= key == "cdmusic"; }
    else if (const int id = settingId(key); id >= 0) front().change(id, value);
}
bool wantsFiles() { const bool was = adding; adding = false; return was; }
void filesAdded() { soundNew = true; saves::lookForFresh(); }
void quickSave() { saving = "quick"; waited = 0; }
void quickLoad() { loading = "quick"; waited = 0; }
void finish() {
    for (int i = 0; i < 60 && allowed && underWay(); i++) { frame(); sound().clear(); }      // a step in progress comes to its end
    if (*whyEnded()) log((std::string("The game had to stop: ") + whyEnded()).c_str());
    saves::finish();
}
std::string takeNote() { return saves::takeNote(); }

// ---- menu

void openMenu() {
    shutBook();
    padLetGo();
    menu().pointer(pointerX, pointerY);
    menu().show();
}
void shutMenu() { mapper::shut(); menu().shut(); }
bool menuOpen() { return menu().open; }
void menuKey(int k, int times) { if (!menu().open || k < 0 || k > int(MenuKey::Last)) return; if (mapper::isOpen()) mapper::key(MenuKey(k)); else menu().key(MenuKey(k), times); }
void menuPointer(int x, int y) { menu().pointer(x, y); if (mapper::isOpen()) mapper::pointer(x, y); }
void menuClick(bool other) { if (mapper::isOpen()) mapper::click(other); else if (menu().open) menu().click(other); }
void menuWheel(int lines) { if (mapper::isOpen()) mapper::wheel(lines); else if (menu().open) menu().wheel(lines); }

bool drawMenu() {
    static std::vector<u16> dots(Width * Height), before;
    if (mapper::isOpen()) { if (!mapper::draw()) return false; before.clear(); menuDots = mapper::picture(); return true; }
    std::fill(dots.begin(), dots.end(), u16(0xFFFF));          // white: the menu makes it half as bright, a colour it does not use itself
    menu().draw(dots.data());
    if (dots == before) return false;
    before = dots;
    for (std::size_t i = 0; i < dots.size(); i++) {
        const u16 d = dots[i];
        const bool through = d == 0x7BEF;
        u8 *const to = &menuDots[i * 4];
        to[0] = through ? 0 : u8((d >> 11) * 255 / 31);
        to[1] = through ? 0 : u8((d >> 5 & 63) * 255 / 63);
        to[2] = through ? 0 : u8((d & 31) * 255 / 31);
        to[3] = through ? 128 : 255;
    }
    return true;
}
const std::vector<u8> &menuPicture() { return menuDots; }

// ---- gamepad

namespace {
void bookButton(PadButton b, bool down) {
    static bool held[4];                                       // the cross
    if (b >= PadButton::Up && b <= PadButton::Right) {
        held[int(b) - int(PadButton::Up)] = down;
        return bookCross(int(held[3]) - int(held[2]), held[2] || held[3] ? 0 : int(held[1]) - int(held[0]));
    }
    static const std::map<PadButton, BookKey> keys = {{PadButton::A, BookKey::Use}, {PadButton::X, BookKey::Erase}, {PadButton::Y, BookKey::Note}, {PadButton::B, BookKey::Close}, {PadButton::Start, BookKey::Accept},
        {PadButton::Back, BookKey::Clear}, {PadButton::L1, BookKey::LastTool}, {PadButton::R1, BookKey::NextTool}, {PadButton::L2, BookKey::Last}, {PadButton::R2, BookKey::Next}};
    if (down && pad().does(b) == PadDo::Map && !bookWriting() && keys.find(b) == keys.end()) return shutBook();
    if (const auto k = keys.find(b); k != keys.end()) bookKey(k->second, down, true);
}
}
void padButton(int button, bool down) {
    if (button < 0 || button >= int(PadButton::Count)) return;
    const PadButton b = PadButton(button);
    if (bookOpen()) return bookButton(b, down);
    if (!menu().open) { if ((!heroesButton(button, down) && !bagButton(button, down) && !pageButton(button, down)) || !down) pad().button(b, down); return; }
    if (mapper::isOpen()) return mapper::button(b, down);
    if (!down) return;
    static const std::map<PadButton, MenuKey> keys = {{PadButton::Up, MenuKey::Up}, {PadButton::Down, MenuKey::Down}, {PadButton::Left, MenuKey::Left}, {PadButton::Right, MenuKey::Right},
        {PadButton::A, MenuKey::Enter}, {PadButton::B, MenuKey::Close}, {PadButton::L1, MenuKey::LastTab}, {PadButton::R1, MenuKey::NextTab}};
    if (b == PadButton::Start) menu().shut();
    else if (b == PadButton::X || b == PadButton::Y) menu().key(b == PadButton::X ? MenuKey::Left : MenuKey::Right, 10);
    else if (const auto k = keys.find(b); k != keys.end()) menu().key(k->second);
}
void padAxis(int axis, float value) {
    enum { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };
    if (axis < 0 || axis > RightTrigger || !std::isfinite(value)) return;
    const float was = axes[axis];
    axes[axis] = value;
    if (axis >= LeftTrigger) { if ((was > .4f) != (value > .4f)) padButton(int(axis == LeftTrigger ? PadButton::L2 : PadButton::R2), value > .4f); }
    else if (bookOpen()) bookStick(axes[LeftX], axes[LeftY]);
    else if (!menu().open) { pad().leftStick(axes[LeftX], axes[LeftY]); pad().rightStick(axes[RightX], axes[RightY]); }
    else if (mapper::isOpen()) mapper::axis(axis, value);
    else if (axis <= LeftY && std::fabs(was) <= .5f && std::fabs(value) > .5f) menu().key(axis == LeftY ? value > 0 ? MenuKey::Down : MenuKey::Up : value > 0 ? MenuKey::Right : MenuKey::Left);
}
void padLetGo() { pad().letGo(); left = right = false; }
void act(int what, bool down) { if (what > 0 && what < int(PadDo::Count)) pad().act(PadDo(what), down); }
void padMouse() { pad().mouseMoved(); }
void padFrame(float &x, float &y, bool playing) {
    int gameX, gameY;
    gamePointer(gameX, gameY);
    const bool page = pageOpen();                              // a click there is for the pointer, not for the hero
    pageFrame(x, y, playing);
    bookAllowed(playing);
    bagAllowed(playing && !page);
    heroesAllowed(playing && !page);
    allowed = playing;
    pad().frame(x, y, gameX, gameY, playing && !page);
    pointerX = int(x);
    pointerY = int(y);
}
}
