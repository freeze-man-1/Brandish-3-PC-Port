// The big map: the whole floor, with what the player writes into it himself: stamps, notes and paths. The game stands still meanwhile.
// All of it is kept beside the settings in mapnotes.txt, for each hero and floor; the game's own saves know nothing of it.
#include "hudparts.h"
#include "../repo/draw/places.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>

namespace engine {
using namespace hudparts;
namespace {
namespace fs = std::filesystem;
constexpr int Cell = 12, MapX = 8, MapY = 8, Side = 32 * Cell, PanelX = 402, PanelWide = 230, Cells = 1024;
constexpr std::size_t MostNote = 32, MostNotes = 200, MostSteps = 400;
constexpr long MostFile = 4 << 20;
constexpr Colour Paper{16, 20, 44}, Bar{52, 64, 128}, Edge{168, 152, 104}, Ink{232, 232, 224}, Dim{136, 140, 160}, Night{26, 26, 40}, Grid{36, 36, 54};
constexpr Colour Lines[] = {Black, {250, 200, 70}, {90, 220, 110}, {100, 180, 255}, {255, 110, 200}};       // 0: no path
constexpr int Colours = 4;

constexpr Sign Stamps[] = {{"", {}},
    {"IMPORTANT", {"...ggg...", "...ggg...", "...ggg...", "...ggg...", "....g....", "....g....", ".........", "...ggg...", "...ggg..."}},
    {"QUESTION", {"..www....", ".ww.ww...", "....ww...", "...ww....", "...w.....", ".........", "...ww....", "...ww....", "........."}},
    {"NORTH", {"....n....", "...nnn...", "..nnnnn..", ".nn.n.nn.", "....n....", "....n....", "....n....", "....n....", "....n...."}},
    {"EAST", {".........", ".....n...", ".....nn..", "......nn.", "nnnnnnnnn", "......nn.", ".....nn..", ".....n...", "........."}},
    {"SOUTH", {"....n....", "....n....", "....n....", "....n....", "....n....", ".nn.n.nn.", "..nnnnn..", "...nnn...", "....n...."}},
    {"WEST", {".........", "...n.....", "..nn.....", ".nn......", "nnnnnnnnn", ".nn......", "..nn.....", "...n.....", "........."}},
    {"WAY UP", {"......www", "......w..", "....www..", "....w....", "..www....", "..w......", "www......", "w........", "........."}},
    {"WAY DOWN", {"www......", "..w......", "..www....", "....w....", "....www..", "......w..", "......www", "........w", "........."}},
    {"LEVER", {"......rr.", "......rr.", ".....s...", "....s....", "...s.....", "..s......", ".ooooooo.", ".ooooooo.", "........."}},
    {"KEY", {".........", ".ggg.....", "gg.gg....", "g...ggggg", "gg.gg.g.g", ".ggg..g.g", ".........", ".........", "........."}},
    {"CHEST", {".........", ".ooooooo.", "ooooooooo", "ooogggooo", "ggggwgggg", "ooogggooo", "ooooooooo", "ooooooooo", "........."}},
    {"TRAP", {"..wwwww..", ".wwwwwww.", ".w..w..w.", ".w..w..w.", ".wwwwwww.", "..ww.ww..", "..wwwww..", "..w.w.w..", "........."}},
    {"DOOR", {"..ooooo..", ".ooooooo.", ".oogoooo.", ".ooooooo.", ".ooooogo.", ".ooooooo.", ".oogoooo.", ".ooooooo.", ".ooooooo."}},
    {"NO", {"rr.....rr", "rrr...rrr", ".rrr.rrr.", "..rrrrr..", "...rrr...", "..rrrrr..", ".rrr.rrr.", "rrr...rrr", "rr.....rr"}},
    {"HERE", {"...bbb...", ".bbbbbbb.", ".bb...bb.", "bb.....bb", "bb.....bb", "bb.....bb", ".bb...bb.", ".bbbbbbb.", "...bbb..."}},
    {"FLAG", {".srrr....", ".srrrrr..", ".srrrrrr.", ".srrrrr..", ".srrr....", ".s.......", ".s.......", ".s.......", "sss......"}}};
constexpr int StampCount = int(std::size(Stamps)) - 1, North = 3, West = 6;
constexpr const char *Phrases[] = {"NEEDS A KEY", "COME BACK", "LEVER HERE", "TRAP HERE", "SHORTCUT", "SECRET?", "BOSS", "SAFE PLACE"};

struct Floor {
    std::array<u8, Cells> stamp{}, right{}, down{};            // paths: from this cell to the next one on the right, below
    std::map<int, std::string> notes;
    bool empty() const { auto none = [](const auto &a) { return std::all_of(a.begin(), a.end(), [](u8 v) { return !v; }); }; return notes.empty() && none(stamp) && none(right) && none(down); }
};
std::map<int, Floor> floors;                                   // hero * 256 + map
std::string file;
bool unsaved;

constexpr u16 Break = 0xFFFF;
std::map<int, std::vector<u16>> trails;                        // of each map, the cells one after the other
int trailMap = -1;

int floorKey() { return heroKey() * 256 + *place(memory::MapNumber); }
const Floor *floorHere() { const auto f = floors.find(floorKey()); return f == floors.end() ? nullptr : &f->second; }
Floor &floorToWrite() { unsaved = true; mapbook::version++; return floors[floorKey()]; }
bool known(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && std::strchr(" -.!?,'/+()", c)); }
std::string cleaned(const std::string &s) {
    std::string good;
    for (char c : s) { if (c >= 'a' && c <= 'z') c = char(c - 32); if (known(c) && good.size() < MostNote) good += c; }
    good.erase(0, good.find_first_not_of(' '));
    good.erase(good.find_last_not_of(' ') + 1);
    return good;
}
fs::path path(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

bool notSaved;
void write() {
    if (!unsaved) return;
    unsaved = false;
    const std::string next = file + ".new";
    std::FILE *const f = std::fopen(next.c_str(), "w");
    notSaved = !f;
    if (!f) return;
    std::fprintf(f, "; Own marks on the maps. hero map cell (x * 32 + y) and what is there\n");
    for (const auto &[key, floor] : floors) {
        const int hero = key / 256, map = key % 256;
        for (int c = 0; c < Cells; c++) {
            const std::size_t i = std::size_t(c);
            if (floor.stamp[i]) std::fprintf(f, "stamp %d %d %d %d\n", hero, map, c, floor.stamp[i]);
            if (floor.right[i]) std::fprintf(f, "right %d %d %d %d\n", hero, map, c, floor.right[i]);
            if (floor.down[i]) std::fprintf(f, "down %d %d %d %d\n", hero, map, c, floor.down[i]);
        }
        for (const auto &[c, s] : floor.notes) std::fprintf(f, "note %d %d %d %s\n", hero, map, c, s.c_str());
    }
    const bool bad = std::ferror(f);
    if (std::fclose(f) || bad) { notSaved = true; return; }    // the old file stays
    std::error_code e;
    fs::rename(path(next), path(file), e);
    notSaved = bool(e);
}
void read() {
    floors.clear();
    std::error_code e;
    const auto size = fs::file_size(path(file), e);
    if (e) return;
    std::FILE *const f = size > MostFile ? nullptr : std::fopen(file.c_str(), "r");
    if (!f) { fs::rename(path(file), path(file + ".bad"), e); return; }          // not to be written over
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        char what[8];
        int hero, map, c, from = 0;
        if (std::sscanf(line, "%7s %d %d %d %n", what, &hero, &map, &c, &from) != 4 || hero < 0 || hero >= MostHeroKeys || map < 0 || map > 255 || c < 0 || c >= Cells) continue;
        const std::string kind = what;
        const int key = hero * 256 + map;
        const std::size_t i = std::size_t(c);
        if (kind == "note") {
            const std::string s = cleaned(line + from);
            if (!s.empty() && floors[key].notes.size() < MostNotes) floors[key].notes[c] = s;
            continue;
        }
        const int n = std::atoi(line + from);
        if (kind == "stamp" && n > 0 && n <= StampCount) floors[key].stamp[i] = u8(n);
        if (kind == "right" && n > 0 && n <= Colours && c < Cells - 32) floors[key].right[i] = u8(n);
        if (kind == "down" && n > 0 && n <= Colours && (c & 31) < 31) floors[key].down[i] = u8(n);
    }
    std::fclose(f);
}

// ---- the screen

enum Tool { StampTool, PathTool, NoteTool, EraseTool, Tools };
struct Button { int x, y, wide, high; std::string label; bool chosen; std::function<void()> press; const Sign *sign = nullptr; int line = 0; };
std::vector<Button> buttons;
HudPart page{0, 0, Width, Height, {}, 0};
bool open, canOpen, dirty, writing, holding, erasing, mouseDown, mouseRight, onMap, sure;
enum class By { Keys, Pad, Mouse } by;
Tool tool;
int cursor, stampNow = 1, colourNow = 1, noteCell, choice, mouseX, mouseY;
std::string draft;
float stickX, stickY, untilNext;
int stepX, stepY;                                              // the direction held on the pad

void link(int a, int c, u8 colour) {                           // two cells side by side
    if (a > c) std::swap(a, c);
    Floor &f = floorToWrite();
    (c - a == 32 ? f.right : f.down)[std::size_t(a)] = colour;
}
void clear(int c) {
    const Floor *const f = floorHere();
    const std::size_t i = std::size_t(c);
    if (!f || !(f->stamp[i] || f->right[i] || f->down[i] || f->notes.count(c) || (c >= 32 && f->right[i - 32]) || ((c & 31) && f->down[i - 1]))) return;
    Floor &g = floorToWrite();
    g.stamp[i] = g.right[i] = g.down[i] = 0;
    if (c >= 32) g.right[i - 32] = 0;
    if (c & 31) g.down[i - 1] = 0;
    g.notes.erase(c);
}
void beginNote() {
    const Floor *const f = floorHere();
    writing = true;
    holding = erasing = false;
    noteCell = cursor;
    choice = 0;
    draft = f && f->notes.count(cursor) ? f->notes.at(cursor) : "";
}
void endNote(bool keep) {
    writing = false;
    if (!keep) return;
    const std::string s = cleaned(draft);
    const Floor *const f = floorHere();
    if (s.empty()) { if (f && f->notes.count(noteCell)) floorToWrite().notes.erase(noteCell); }
    else if (!f || f->notes.size() < MostNotes || f->notes.count(noteCell)) floorToWrite().notes[noteCell] = s;
    write();
}
void type(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 32);
    if (known(c) && draft.size() < MostNote) draft += c;
}
// The cursor goes there, and what is held is drawn on the way.
void go(int cell) {
    cell = std::clamp(cell, 0, Cells - 1);
    while (cursor != cell) {
        const int dx = (cell >> 5) - (cursor >> 5), dy = (cell & 31) - (cursor & 31), next = cursor + (std::abs(dx) >= std::abs(dy) ? dx > 0 ? 32 : -32 : dy > 0 ? 1 : -1);
        if (holding && tool == PathTool) link(cursor, next, u8(colourNow));
        cursor = next;
        if (erasing || (holding && tool == EraseTool)) clear(cursor);
        if (holding && tool == StampTool) floorToWrite().stamp[std::size_t(cursor)] = u8(stampNow);
    }
}
void press() {
    if (holding) return;
    if (tool == NoteTool) return beginNote();
    holding = true;
    if (tool == EraseTool) clear(cursor);
    if (tool == StampTool) {
        const Floor *const f = floorHere();
        const bool same = f && f->stamp[std::size_t(cursor)] == stampNow;
        floorToWrite().stamp[std::size_t(cursor)] = same ? u8(0) : u8(stampNow);
        if (same) holding = false;
    }
}
void letGo() { holding = erasing = false; write(); }
void choose(Tool t) { letGo(); tool = t; sure = false; }
void nextOne(int by_) {
    if (tool == StampTool) stampNow = (stampNow - 1 + by_ + StampCount) % StampCount + 1;
    if (tool == PathTool) colourNow = (colourNow - 1 + by_ + Colours) % Colours + 1;
}
void clearFloor() {                                            // asked twice
    if (!floorHere() || !sure) { sure = floorHere() != nullptr; return; }
    floors.erase(floorKey());
    unsaved = true;
    mapbook::version++;
    sure = false;
    write();
}
void move(int dx, int dy) {
    if (!writing) {
        const int x = std::clamp((cursor >> 5) + dx, 0, 31), y = std::clamp((cursor & 31) + dy, 0, 31);
        return go(x * 32 + y);
    }
    if (choice >= int(buttons.size())) return;
    const Button &from = buttons[std::size_t(choice)];         // the nearest button that way
    int best = -1, least = 1 << 20;
    for (int i = 0; i < int(buttons.size()); i++) {
        const Button &b = buttons[std::size_t(i)];
        const int ax = b.x * 2 + b.wide - from.x * 2 - from.wide, ay = b.y * 2 + b.high - from.y * 2 - from.high, ahead = ax * dx + ay * dy, aside = std::abs(ax * dy) + std::abs(ay * dx);
        if (ahead <= 4 || (dx && aside > 12)) continue;
        if (const int far = ahead * 4 + aside; far < least) { least = far; best = i; }
    }
    if (best >= 0) choice = best;
}

// ---- its picture

void frame(int x, int y, int wide, int high, Colour c) { box(x, y, wide, 1, c); box(x, y + high - 1, wide, 1, c); box(x, y, 1, high, c); box(x + wide - 1, y, 1, high, c); }
void add(int x, int y, int wide, int high, std::string label, bool chosen, std::function<void()> press_, const Sign *sign = nullptr, int line = 0) { buttons.push_back({x, y, wide, high, std::move(label), chosen, std::move(press_), sign, line}); }
void drawButtons() {
    for (int i = 0; i < int(buttons.size()); i++) {
        const Button &b = buttons[std::size_t(i)];
        const bool under = by == By::Mouse ? mouseX >= b.x && mouseX < b.x + b.wide && mouseY >= b.y && mouseY < b.y + b.high : writing && i == choice;
        box(b.x, b.y, b.wide, b.high, b.chosen || (writing && under) ? Bar : Paper);
        frame(b.x, b.y, b.wide, b.high, b.chosen || under ? Gold : Dim);
        if (b.sign) drawSign(b.x + b.wide / 2, b.y + b.high / 2, *b.sign);
        else if (b.line) { box(b.x + 7, b.y + b.high / 2 - 2, b.wide - 14, 4, Black); box(b.x + 8, b.y + b.high / 2 - 1, b.wide - 16, 2, Lines[b.line]); }
        else text(b.x + (b.wide - int(b.label.size()) * 8) / 2, b.y + (b.high - 10) / 2, b.label, b.chosen || under ? Gold : Ink);
    }
}
void drawMap() {
    Colour inks[16];
    for (int i = 0; i < 16; i++) inks[i] = ofGame(i);
    box(MapX, MapY, Side, Side, Night);
    for (int c = 0; c < Cells; c++) {
        const int x = MapX + (c >> 5) * Cell, y = MapY + (c & 31) * Cell, what = seenAt(unsigned(c));
        if (what == Unseen) { frame(x, y, Cell + 1, Cell + 1, Grid); continue; }
        if (what < 8) { box(x, y, Cell, Cell, inks[what]); continue; }
        box(x, y, Cell, Cell, inks[what == 8 ? 8 : what & 7]);
        box(x + 3, y + 3, 6, 6, inks[what == 8 ? 2 : 0]);
    }
    for (const Found &f : finds()) findSign(MapX + (f.cell >> 5) * Cell + 2, MapY + (f.cell & 31) * Cell + 2, f.what);
    mapbook::drawMarks([](float x, float y, int &px, int &py) { px = MapX + int(x * Cell); py = MapY + int(y * Cell); return true; }, Cell, 0, setting("trail") > 0, true, true);
    for (const auto &[c, door] : locked()) lockSign(MapX + (c >> 5) * Cell + 2, MapY + (c & 31) * Cell + 2, door);
    for (const Place &p : places) drawSign(MapX + int((p.x + .5f) * Cell), MapY + int((p.y + .5f) * Cell), signOf(p.what));
    if (const unsigned h = heroCell(); h < Cells) {
        const int x = MapX + int(h >> 5) * Cell, y = MapY + int(h & 31) * Cell;
        box(x + 1, y + 1, 10, 10, Black);
        heroSign(x + 2, y + 2, view().facing);
    }
    frame(MapX - 2, MapY - 2, Side + 4, Side + 4, Edge);
    const int x = MapX + (cursor >> 5) * Cell, y = MapY + (cursor & 31) * Cell;
    frame(x - 2, y - 2, Cell + 4, Cell + 4, Black);
    frame(x - 1, y - 1, Cell + 2, Cell + 2, writing ? Gold : White);
}
std::string cellName(int c) { char s[12]; std::snprintf(s, sizeof s, "X%02d Y%02d", c >> 5, c & 31); return s; }
int wrapped(int x, int y, std::string s, int most, int lines, Colour c) {
    for (; lines-- && !s.empty(); y += 12) {
        std::size_t n = s.size();
        if (n > std::size_t(most)) { n = s.rfind(' ', std::size_t(most)); if (n == std::string::npos || !n) n = std::size_t(most); }
        text(x, y, s.substr(0, n), c);
        s.erase(0, n < s.size() && s[n] == ' ' ? n + 1 : n);
    }
    return y;
}
void drawWriting() {
    const int x = PanelX;
    text(x, 60, "NOTE AT " + cellName(noteCell), Gold);
    box(x, 74, PanelWide, 32, Black);
    frame(x, 74, PanelWide, 32, Edge);
    const std::string first = draft.substr(0, 26), second = draft.size() > 26 ? draft.substr(26) : "";
    text(x + 6, 78, first, White);
    text(x + 6, 91, second, White);
    const bool below = draft.size() >= 26;
    if (draft.size() < MostNote) box(x + 6 + int(below ? draft.size() - 26 : draft.size()) * 8, below ? 100 : 87, 7, 2, Gold);
    static constexpr const char Letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.!?";
    for (int i = 0; i < 40; i++) { const char c = Letters[i]; add(x + i % 10 * 23, 114 + i / 10 * 19, 21, 17, std::string(1, c), false, [c] { type(c); }); }
    add(x, 192, 67, 17, "SPACE", false, [] { type(' '); });
    add(x + 69, 192, 44, 17, "DEL", false, [] { if (!draft.empty()) draft.pop_back(); });
    add(x + 115, 192, 44, 17, "OK", false, [] { endNote(true); });
    add(x + 161, 192, 67, 17, "CANCEL", false, [] { endNote(false); });
    text(x, 220, "READY-MADE", Gold);
    for (int i = 0; i < int(std::size(Phrases)); i++) { const char *const p = Phrases[i]; add(x + i % 2 * 115, 234 + i / 2 * 19, 113, 17, p, false, [p] { draft = p; }); }
}
void drawPanel() {
    const int x = PanelX;
    std::string name = floorName();
    name.erase(0, name.find_first_not_of(' '));
    text(x, 10, name, Gold);
    text(x + PanelWide - 56, 10, cellName(cursor), White);
    box(x, 23, PanelWide, 1, Edge);
    if (writing) return drawWriting();
    const Floor *const f = floorHere();
    const std::size_t i = std::size_t(cursor);
    std::string here;                                          // what is under the cursor
    for (const Place &p : places) if (std::fabs(p.x - float(cursor >> 5)) < 1 && std::fabs(p.y - float(cursor & 31)) < 1) here = signOf(p.what).name;
    for (const auto &[c, door] : locked()) if (c == cursor) here = door ? "LOCKED DOOR" : "LOCKED CHEST";
    if (here.empty() && f && f->stamp[i]) here = Stamps[f->stamp[i]].name;
    if (here.empty()) for (const Found &p : finds()) if (p.cell == cursor) here = nameOf(p.what);
    if (here.empty() && unsigned(cursor) == heroCell()) here = "YOU ARE HERE";
    if (!here.empty()) text(x, 28, here, White);
    if (f && f->notes.count(cursor)) wrapped(x, 41, f->notes.at(cursor), 28, 2, Gold);

    static constexpr const char *Names[] = {"STAMP", "PATH", "NOTE", "ERASE"};
    for (int t = 0; t < Tools; t++) add(x + t * 58, 68, 55, 18, Names[t], tool == t, [t] { choose(Tool(t)); });
    if (tool == StampTool) {
        for (int s = 1; s <= StampCount; s++) add(x + (s - 1) % 8 * 29, 92 + (s - 1) / 8 * 22, 26, 20, "", stampNow == s, [s] { stampNow = s; }, &Stamps[s]);
        text(x, 138, Stamps[stampNow].name, Ink);
    } else if (tool == PathTool) for (int c = 1; c <= Colours; c++) add(x + (c - 1) * 58, 92, 55, 20, "", colourNow == c, [c] { colourNow = c; }, nullptr, c);
    else wrapped(x, 94, tool == NoteTool ? "CHOOSE A SQUARE AND WRITE SOMETHING ABOUT IT" : "TAKES YOUR STAMP, NOTE AND PATHS OFF A SQUARE", 28, 2, Dim);
    add(x, 154, PanelWide - 3, 18, sure ? "SURE? ONCE MORE CLEARS IT" : by == By::Pad ? "BACK - CLEAR THIS FLOOR" : by == By::Keys ? "C - CLEAR THIS FLOOR" : "CLEAR THIS FLOOR", sure, clearFloor);

    text(x, 182, "NOTES", Gold);
    int y = 196, more = 0;
    if (f) for (const auto &[c, s] : f->notes) {
        if (y > (notSaved ? 280 : 292)) { more++; continue; }
        const int at = c;
        const bool chosen = c == cursor;
        text(x, y, cellName(c), chosen ? White : Dim);
        text(x + 64, y, s.size() > 20 ? s.substr(0, 18) + ".." : s, chosen ? Gold : Ink);
        buttons.push_back({x, y - 1, PanelWide, 12, "", false, [at] { cursor = at; }, nullptr, -1});      // nothing is drawn for it
        y += 12;
    }
    if (more) text(x, y, "AND " + std::to_string(more) + " MORE", Dim);
    if (!f || f->notes.empty()) text(x, 196, "NONE ON THIS FLOOR YET", Dim);
}
void drawHelp() {
    struct Line { const char *key, *what; };
    static constexpr Line Keys[] = {{"ARROWS", "MOVE"}, {"ENTER", "USE, HOLD TO DRAW"}, {"Q  E", "NEXT TOOL"}, {"PAGE UP", "OTHER STAMP"}, {"DEL  N", "ERASE, NOTE"}, {"ESC", "BACK TO THE GAME"}},
        Pads[] = {{"CROSS", "MOVE"}, {"A", "USE, HOLD TO DRAW"}, {"L1 R1", "NEXT TOOL"}, {"L2 R2", "OTHER STAMP"}, {"X  Y", "ERASE, NOTE"}, {"B", "BACK TO THE GAME"}},
        Mice[] = {{"LEFT", "USE, HOLD TO DRAW"}, {"RIGHT", "ERASE"}, {"WHEEL", "OTHER STAMP"}, {"ESC", "BACK TO THE GAME"}},
        KeysNote[] = {{"TYPE", "YOUR NOTE"}, {"ENTER", "KEEP IT"}, {"ESC", "CANCEL"}}, PadsNote[] = {{"CROSS", "MOVE"}, {"A", "TAKE THE LETTER"}, {"X", "DELETE ONE"}, {"START", "KEEP IT"}, {"B", "CANCEL"}};
    const Line *l = writing ? by == By::Pad ? PadsNote : KeysNote : by == By::Pad ? Pads : by == By::Mouse ? Mice : Keys;
    const int n = writing ? by == By::Pad ? 5 : 3 : by == By::Mouse ? 4 : 6;
    box(PanelX, 316, PanelWide, 1, Edge);
    if (notSaved) text(PanelX, 304, "COULD NOT SAVE THE NOTES", Warning);
    for (int i = 0; i < n; i++, l++) { text(PanelX, 321 + i * 12, l->key, Gold); text(PanelX + 64, 321 + i * 12, l->what, Dim); }
}
void drawPointer() {
    static const char *const arrow[] = {"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.....####", "#..#..#", "#.# #..#", "##  #..#", "#    #..#", "     ##"};
    for (int l = 0; l < 16; l++) for (int c = 0; arrow[l][c]; c++) if (arrow[l][c] != ' ') dot(mouseX + c, mouseY + l, arrow[l][c] == '#' ? Black : White);
}
void drawAll() {
    to = &page;
    light = *std::max_element(colours() + 21, colours() + 24);
    const float before = light;
    page.dots.assign(std::size_t(Width * Height * 4), 0);
    light = 1;
    box(0, 0, Width, Height, Paper);
    light = before > 0 ? before : 1;
    drawMap();
    light = 1;
    buttons.clear();
    drawPanel();
    std::vector<Button> rows;                                  // the lines of the list of notes are only to be clicked
    std::erase_if(buttons, [&](const Button &b) { if (b.line >= 0) return false; rows.push_back(b); return true; });
    choice = std::clamp(choice, 0, std::max(0, int(buttons.size()) - 1));
    drawButtons();
    buttons.insert(buttons.end(), rows.begin(), rows.end());
    drawHelp();
    if (by == By::Mouse) drawPointer();
    page.version++;
}
}

namespace mapbook {
unsigned version;

void drawMarks(const At &at_, float perSquare, int turned, bool steps, bool paths, bool stamps) {
    const int half = perSquare > 10 ? 2 : 1;                   // of a path's width
    auto along = [&](float x0, float y0, float x1, float y1, auto draw) {
        const int n = std::max(1, int(std::hypot(x1 - x0, y1 - y0) * perSquare));
        for (int i = 0; i <= n; i++) if (int px, py; at_(x0 + (x1 - x0) * float(i) / float(n), y0 + (y1 - y0) * float(i) / float(n), px, py)) draw(px, py);
    };
    auto middle = [](int c) { return std::pair{float(c >> 5) + .5f, float(c & 31) + .5f}; };
    const Floor *const f = floorHere();
    if (paths && f) for (const bool edge : {true, false})
        for (int c = 0; c < Cells; c++)
            for (const bool right : {true, false}) {
                const u8 colour = (right ? f->right : f->down)[std::size_t(c)];
                if (!colour) continue;
                const auto [x, y] = middle(c);
                along(x, y, x + float(right), y + float(!right), [&](int px, int py) { const int w = half + int(edge); box(px - w, py - w, w * 2, w * 2, edge ? Black : Lines[colour]); });
            }
    if (const auto t = trails.find(*place(memory::MapNumber)); steps && t != trails.end()) {
        const auto &way = t->second;
        for (std::size_t i = 0; i < way.size(); i++) {         // the newest on top, and the brightest
            if (way[i] == Break) continue;
            const float young = 1 - float(way.size() - 1 - i) / float(MostSteps);
            const Colour c{int(90 + 110 * young), int(150 + 105 * young), int(150 + 90 * young)};
            const auto [x, y] = middle(way[i]);
            auto spot = [&](float sx, float sy) { if (int px, py; at_(sx, sy, px, py)) { box(px - 2, py - 2, 4, 4, Black); box(px - 1, py - 1, 2, 2, c); } };
            if (i && way[i - 1] != Break) {
                const auto [bx, by_] = middle(way[i - 1]);
                if (std::fabs(bx - x) + std::fabs(by_ - y) < 2.5f) spot((x + bx) / 2, (y + by_) / 2);
            }
            spot(x, y);
        }
    }
    if (stamps && f) {
        for (int c = 0; c < Cells; c++) {
            int s = f->stamp[std::size_t(c)];
            const auto [x, y] = middle(c);
            int px, py;
            if (!s || !at_(x, y, px, py)) continue;
            if (s >= North && s <= West) s = North + ((s - North - turned) % 4 + 4) % 4;        // an arrow goes on pointing to the same side
            drawSign(px, py, Stamps[s]);
        }
        for (const auto &[c, s] : f->notes) {                  // a little flag at the corner: something is written here
            const auto [x, y] = middle(c);
            int px, py;
            if (!at_(x, y, px, py)) continue;
            if (!f->stamp[std::size_t(c)]) { box(px - 4, py - 4, 8, 8, Black); box(px - 3, py - 3, 6, 6, Gold); for (int l : {-2, 0, 2}) box(px - 2, py + l, l == 2 ? 2 : 4, 1, Black); }
            else { box(px + 2, py - 6, 5, 5, Black); box(px + 3, py - 5, 3, 3, Gold); }
        }
    }
}
std::string noteAt(unsigned cell) {
    const Floor *const f = floorHere();
    if (!f || cell >= Cells) return "";
    const int c = int(cell);
    if (const auto n = f->notes.find(c); n != f->notes.end()) return n->second;
    for (const auto &[at_, s] : f->notes) if (std::abs((at_ >> 5) - (c >> 5)) + std::abs((at_ & 31) - (c & 31)) == 1) return s;
    return "";
}
}

// ---- for the engine and the front end

void startBook(const std::string &where) { file = where; read(); }
void forgetTrail() { trails.clear(); trailMap = -1; mapbook::version++; }
void followHero() {
    const View &v = view();
    if (!viewSeen() || v.x < 0 || v.y < 0 || v.x > 127 || v.y > 127 || v.map != *place(memory::MapNumber)) return;
    std::vector<u16> &way = trails[v.map];
    const u16 c = u16((v.x >> 2) * 32 + (v.y >> 2));
    if (v.map != trailMap && !way.empty()) way.push_back(Break);
    trailMap = v.map;
    if (!way.empty() && way.back() == c) return;
    way.push_back(c);
    if (way.size() > MostSteps) way.erase(way.begin());
    mapbook::version++;
}

void bookAllowed(bool playing) { canOpen = playing; }
bool bookOpen() { return open; }
bool bookWriting() { return open && writing; }
void openBook() {
    if (open || !canOpen) return;
    padLetGo();
    lookForPlaces();
    open = dirty = true;
    writing = holding = erasing = mouseDown = mouseRight = sure = false;
    stickX = stickY = 0;
    stepX = stepY = 0;
    if (const unsigned h = heroCell(); h < Cells) cursor = int(h);
}
void shutBook() {
    if (!open) return;
    if (writing) endNote(true);
    letGo();
    open = false;
}
void bookKey(BookKey k, bool down, bool pad) {
    if (!open) return;
    dirty = true;
    by = pad ? By::Pad : By::Keys;
    if (!down) {
        if (k == BookKey::Use || k == BookKey::Erase) letGo();
        return;
    }
    if (k != BookKey::Clear) sure = false;
    if (writing) switch (k) {
        case BookKey::Left: return move(-1, 0);
        case BookKey::Right: return move(1, 0);
        case BookKey::Up: return move(0, -1);
        case BookKey::Down: return move(0, 1);
        case BookKey::Use: if (!pad) return endNote(true); if (choice < int(buttons.size())) { const auto act = buttons[std::size_t(choice)].press; act(); } return;
        case BookKey::Accept: return endNote(true);
        case BookKey::Erase: if (!draft.empty()) draft.pop_back(); return;
        case BookKey::Close: return endNote(false);
        default: return;
    }
    switch (k) {
    case BookKey::Left: return move(-1, 0);
    case BookKey::Right: return move(1, 0);
    case BookKey::Up: return move(0, -1);
    case BookKey::Down: return move(0, 1);
    case BookKey::Use: return press();
    case BookKey::Erase: erasing = true; return clear(cursor);
    case BookKey::Note: return beginNote();
    case BookKey::NextTool: return choose(Tool((tool + 1) % Tools));
    case BookKey::LastTool: return choose(Tool((tool + Tools - 1) % Tools));
    case BookKey::Next: return nextOne(1);
    case BookKey::Last: return nextOne(-1);
    case BookKey::Clear: return clearFloor();
    case BookKey::Accept: case BookKey::Close: return shutBook();
    }
}
void bookType(int letter) { if (open && writing && letter > 0 && letter < 128) { by = By::Keys; dirty = true; type(char(letter)); } }
void bookStick(float x, float y) { stickX = x; stickY = y; }
void bookCross(int dx, int dy) { if (open) { stepX = dx; stepY = dy; } }
void bookTime(float delta) {                                   // a direction that is held goes on
    if (!open) return;
    int dx = stepX, dy = stepY;
    if (!dx && !dy && std::max(std::fabs(stickX), std::fabs(stickY)) > .5f) (std::fabs(stickX) > std::fabs(stickY) ? dx : dy) = (std::fabs(stickX) > std::fabs(stickY) ? stickX : stickY) > 0 ? 1 : -1;
    static int beforeX, beforeY;
    const bool same = dx == beforeX && dy == beforeY;
    beforeX = dx;
    beforeY = dy;
    if (!dx && !dy) return;
    untilNext = same ? untilNext - delta : 0;
    if (untilNext > 0) return;
    untilNext = same ? .07f : .28f;
    bookKey(dx ? dx > 0 ? BookKey::Right : BookKey::Left : dy > 0 ? BookKey::Down : BookKey::Up, true, true);
}
void bookMouse(int x, int y, bool leftDown, bool rightDown) {
    if (!open) return;
    const bool pressed = leftDown && !mouseDown, erased = rightDown && !mouseRight, freed = (!leftDown && mouseDown) || (!rightDown && mouseRight);
    if (x == mouseX && y == mouseY && !pressed && !erased && !freed) return;
    by = By::Mouse;
    dirty = true;
    mouseX = x;
    mouseY = y;
    mouseDown = leftDown;
    mouseRight = rightDown;
    if (freed) { letGo(); onMap = false; }
    const bool inside = x >= MapX && y >= MapY && x < MapX + Side && y < MapY + Side;
    const int cell = inside ? (x - MapX) / Cell * 32 + (y - MapY) / Cell : cursor;
    if (pressed) {
        for (const Button &b : buttons) if (x >= b.x && x < b.x + b.wide && y >= b.y && y < b.y + b.high) {
            const auto act = b.press;
            const bool was = sure;
            act();
            if (was) sure = false;
            return;
        }
        sure = false;
    }
    if (writing || !inside) return;
    if (pressed || erased) { holding = erasing = false; go(cell); onMap = true; }
    if (pressed) return press();
    if (erased) { erasing = true; return clear(cursor); }
    if (!(leftDown || rightDown) || onMap) go(cell);
}
void bookWheel(int lines) { if (open && !writing) { dirty = true; by = By::Mouse; nextOne(lines > 0 ? -1 : 1); } }
bool drawBook() {                                              // false: it looks as before
    if (!open || !dirty) return false;
    dirty = false;
    drawAll();
    return true;
}
const std::vector<u8> &bookPicture() { return page.dots; }
}
