// Changing between the four heroes: a small window with all of them, and the wish that it hands to the rules (repo/rules/team). Whose clothes
// they wear is a setting for each.
#include "engine.h"
#include "hudparts.h"
#include "../repo/draw/places.h"
#include "../repo/machine/state.h"
#include "../repo/port/gamefiles.h"
#include "../repo/rules/team.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

namespace engine {
using namespace hudparts;
namespace team = rules::team;
namespace {
namespace at = draw::at;
constexpr int Heroes = team::Heroes, CellWide = 84, CellHigh = 104, Edges = 8, Side = 64, Patience = 90;
constexpr Colour Paper{16, 20, 44}, Lit{40, 48, 96}, Hole{8, 10, 24}, Edge{168, 152, 104}, Ink{232, 232, 224}, Dim{136, 140, 160};
constexpr const char *Keys[Heroes] = {"costume_ares", "costume_dela", "costume_amber", "costume_jinza"}, *Names[Heroes] = {"ARES", "DELA", "AMBER", "JINZA"};
constexpr const char *Looks[] = {"OWN LOOK", "SONIC MAN", "BLADEFANG", "E. SIMBA", "LEE TOMITOKU", "G. TODOROKI", "TROLL N.", "FRED"};
constexpr int LooksCount = int(std::size(Looks));

HudPart part{(Width - Heroes * CellWide - 2 * Edges) / 2, 72, Heroes * CellWide + 2 * Edges, CellHigh + 40, {}, 0};
bool open, playing, padUsed;
int cursor, pointX, pointY, asked, saidTime;
std::string said;

int walks() { return *place(at::HeroProgram); }
bool may() { return setting("heroes") == 1; }
int formOf(int hero) { const int v = setting(Keys[hero]); return v > 0 && v < LooksCount ? v + Heroes - 1 : 0; }

// How one of the eleven stands there, from behind: 64 x 64 numbers of colours, from the game's files.
const std::vector<u8> &standing(int who) {
    static std::map<int, std::vector<u8>> all;
    if (const auto k = all.find(who); k != all.end()) return k->second;
    std::vector<u8> &to = all[who];
    constexpr std::size_t TileSize = 128, Tiles = 0x180;
    const std::string wanted = std::string("C_CHR") + char('A' + who) + "0";
    for (const Member &m : archive(gameFiles(), std::string("BR3PLY") + (who == 10 ? 'A' : char('0' + who)))) {
        if (m.name.compare(0, wanted.size(), wanted)) continue;
        const std::vector<Bytes> parts = unpack(m.data);
        if (parts.size() < 2 || parts[0].size() < Tiles * TileSize || parts[1].size() < 32) return to;
        to.assign(Side * Side, 15);
        for (int c = 0; c < 16; c++) {
            const std::size_t n = std::size_t(parts[1][std::size_t(c * 2)] | parts[1][std::size_t(c * 2 + 1)] << 8);
            if (n >= Tiles) continue;
            const u8 *const t = &parts[0][n * TileSize];
            for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
                int v = 0;
                for (int p = 0; p < 4; p++) v |= (t[p * 32 + y * 2 + x / 8] >> (7 - x % 8) & 1) << p;
                to[std::size_t((c % 4 * 16 + y) * Side + c / 4 * 16 + x)] = u8(v);
            }
        }
        break;
    }
    return to;
}

void frameOf(int x, int y, int wide, int high, Colour c) { box(x, y, wide, 1, c); box(x, y + high - 1, wide, 1, c); box(x, y, 1, high, c); box(x + wide - 1, y, 1, high, c); }
void middle(int x, int y, const std::string &s, Colour c) { text(x - int(s.size()) * 4, y, s, c); }
void draw() {
    box(0, 0, part.wide, part.high, Paper);
    frameOf(0, 0, part.wide, part.high, Edge);
    text(Edges, 5, "WHO GOES ON", Gold);
    const int now = walks();
    for (int i = 0; i < Heroes; i++) {
        const int x = Edges + i * CellWide, y = 18, mid = x + CellWide / 2 - 1;
        box(x, y, CellWide - 2, CellHigh - 2, i == cursor ? Lit : Hole);
        frameOf(x, y, CellWide - 2, CellHigh - 2, i == cursor ? Gold : Colour{60, 64, 92});
        const int form = formOf(i);
        const std::vector<u8> &look = standing(form ? form : i);
        if (!look.empty()) for (int py = 0; py < Side; py++) for (int px = 0; px < Side; px++) if (const u8 v = look[std::size_t(py * Side + px)]; v != 15) dot(mid - Side / 2 + px, y + 3 + py, ofGame(v));
        middle(mid, y + 70, Names[i], i == now ? Gold : Ink);
        const team::Member &m = team::now.waiting[i];
        const auto &body = i == now ? state::now().creatures[0] : m.body;
        const bool known = i == now || (team::now.started && m.here);
        middle(mid, y + 84, i == now ? "WALKS" : known ? "HP " + std::to_string(body.life) + "-" + std::to_string(body.lifeMax) : "READY", i == now ? Gold : known && body.life * 4 < body.lifeMax ? Warning : Dim);
    }
    const std::string look = std::string("LOOKS LIKE ") + Looks[formOf(cursor) ? formOf(cursor) - Heroes + 1 : 0];
    text(Edges, part.high - 14, !said.empty() ? said : asked ? "ONE MOMENT" : padUsed ? "A GO  X COSTUME  B CLOSE" : "CLICK GO  RIGHT COSTUME", !said.empty() ? Warning : Dim);
    if (said.empty() && !asked && formOf(cursor)) textTo(part.wide - Edges, 5, look, Dim);
}
// Which things of the four are of the same kind stands in the title menu's program. Whoever loads a game before that menu has come gets it from the files.
void lookForSame() {
    static bool tried;
    if (team::sameKnown || std::exchange(tried, true)) return;
    constexpr unsigned Start = 0x6000, List = 0x8240;          // where the menu's data lie, and in them the three lists
    for (const Member &m : archive(gameFiles(), "BR3MAIN")) {
        if (m.name.compare(0, 4, "UTY.")) continue;
        const std::vector<Bytes> parts = unpack(m.data);
        if (parts.size() < 2) return;
        const Bytes &d = parts[1];
        for (int hero = 1; hero < Heroes; hero++) {
            const std::size_t at = List - Start + std::size_t(hero) * 2;
            if (at + 2 > d.size()) return;
            const std::size_t from = std::size_t(d[at] | d[at + 1] << 8);
            if (from < Start || from - Start + sizeof team::same[hero] > d.size()) return;
            std::memcpy(team::same[hero], &d[from - Start], sizeof team::same[hero]);
        }
        team::sameKnown = true;
        return;
    }
}
int cellAt(int x, int y) {
    x -= part.x + Edges; y -= part.y + 18;
    return x >= 0 && y >= 0 && x < Heroes * CellWide && y < CellHigh ? x / CellWide : -1;
}
void go(int hero) {
    if (hero < 0) return;
    cursor = hero;
    if (hero == walks()) { open = false; return; }
    said.clear();
    team::wanted = hero;
    team::answer = team::Answer::None;
    asked = Patience;
}
void dressNext(int hero) { if (hero >= 0) { cursor = hero; set(Keys[hero], (setting(Keys[hero]) + 1) % LooksCount); } }
}

void wantCostume(int hero, int form) { if (hero >= 0 && hero < Heroes) set(Keys[hero], form >= Heroes && form < team::Forms ? form - Heroes + 1 : 0); }
void wantHero(int number) { if (number >= 0 && number < Heroes) { open = playing; go(number); } }
void openHeroes() {
    if (open) { open = false; return; }
    if (!may() || !playing) return;
    if (bagOpen()) openBag();                                  // one after the other
    open = true;
    padUsed = false;
    said.clear();
    cursor = walks() < Heroes ? walks() : 0;
}
bool heroesOpen() { return open && playing; }
void heroesAllowed(bool now) { playing = now; if (!now) { asked = 0; team::wanted = -1; } }
void heroesForget() { open = false; asked = saidTime = 0; said.clear(); team::wanted = -1; }
void heroesFrame() {
    for (int i = 0; i < Heroes; i++) team::costume[i] = u8(formOf(i));
    if (team::now.started) lookForSame();
    if (saidTime && !--saidTime) said.clear();
    if (!asked) return;
    const auto a = std::exchange(team::answer, team::Answer::None);
    if (a == team::Answer::None && --asked) return;
    asked = 0;
    team::wanted = -1;
    if (a == team::Answer::Done) { open = false; return; }
    said = a == team::Answer::NotHere ? "NOBODY CAN CHANGE HERE" : "NOT AT THIS MOMENT";
    saidTime = Patience;
}
void heroesPointer(int x, int y) {
    if (x == pointX && y == pointY) return;
    pointX = x; pointY = y;
    padUsed = false;
    if (heroesOpen()) if (const int c = cellAt(x, y); c >= 0) cursor = c;
}
bool heroesClick(bool other) {
    if (!heroesOpen() || pointX < part.x || pointY < part.y || pointX >= part.x + part.wide || pointY >= part.y + part.high) return false;
    if (other) dressNext(cellAt(pointX, pointY)); else go(cellAt(pointX, pointY));
    return true;
}
void heroesKey(int what) {                                     // 0 left, 1 right, 2 this one, 3 close, 4 costume, 5 to 8 one of them
    if (!heroesOpen()) return;
    if (what < 2) cursor = (cursor + (what ? 1 : Heroes - 1)) % Heroes;
    else if (what == 2) go(cursor);
    else if (what == 3) open = false;
    else if (what == 4) dressNext(cursor);
    else if (what < 9) go(what - 5);
}
bool heroesButton(int button, bool down) {                     // PadButton
    enum { A = 0, B = 1, X = 2, Y = 3, Up = 10 };
    if (!heroesOpen() || (button > Y && (button < Up || button > Up + 3))) return false;
    if (!down) return true;
    padUsed = true;
    if (button == A) heroesKey(2);
    if (button == B) heroesKey(3);
    if (button == X) heroesKey(4);
    if (button == Up + 2) heroesKey(0);
    if (button == Up + 3) heroesKey(1);
    return true;
}
int lookAtHeroes() {
    static std::vector<int> seen;
    if (open && !may()) open = false;
    if (!heroesOpen()) return -1;
    std::vector<int> now{cursor, asked != 0, saidTime != 0, padUsed, walks(), team::now.started, state::now().creatures[0].life};
    for (int i = 0; i < Heroes; i++) now.insert(now.end(), {formOf(i), team::now.waiting[i].here, team::now.waiting[i].body.life});
    for (int i = 0; i < 45; i++) now.push_back(int(colours()[i] * 255));
    if (now != seen) {
        seen.swap(now);
        to = &part;
        part.dots.assign(std::size_t(part.wide * part.high * 4), 0);
        part.version++;
        light = std::max(*std::max_element(colours() + 21, colours() + 24), .01f);
        draw();
    }
    return int(part.version);
}
const HudPart &heroesPart() { return part; }
}
