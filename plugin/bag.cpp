// The bag over the wide view, quick slots, a sheet with what a thing does beside the pointer, and the harm that blows have done.
// All numbers come from the game's own rules, tried out on a copy of its memory.
#include "controls.h"
#include "hudparts.h"
#include "../repo/draw/layers.h"
#include "../repo/draw/places.h"
#include "../repo/rules/bind.h"
#include "../repo/rules/quick.h"
#include "../repo/rules/tuning.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

extern "C" std::uint8_t mem[];

namespace engine {
using namespace hudparts;
namespace quick = rules::quick;
namespace {
namespace at = draw::at;
constexpr int Quicks = 4, CellWide = 40, CellHigh = 38, WornX = 8, BagX = 100, CellsY = 18, Empty = -1;
constexpr Colour Paper{16, 20, 44}, Lit{40, 48, 96}, Hole{8, 10, 24}, Edge{168, 152, 104}, Ink{232, 232, 224}, Dim{136, 140, 160}, Better{120, 230, 130};
constexpr std::size_t Letters = 26;                            // in a line of the sheet

HudPart windowPart{8, 76, BagX + 5 * CellWide + 8, CellsY + 3 * CellHigh + 16, {}, 0}, sheetPart{0, 0, 8, 8, {}, 0}, barPart{8, 352, Quicks * CellWide, 40, {}, 0};
bool open, playing, padUsed;
int cursor = quick::Worn, pointX, pointY, wishTime, saidTime;
std::string said;

std::map<int, std::array<int, Quicks>> chosen;                 // for each hero, the number of the thing
std::array<int, Quicks> replaced{Empty, Empty, Empty, Empty};  // what it has taken the place of, to go back
std::string file;

u8 b(unsigned a) { return *place(a); }
u16 w(unsigned a) { return u16(b(a) | b(a + 1) << 8); }
bool wideNow() { return playing && setting("wide") == 1; }
int hero() { return b(at::HeroProgram); }
unsigned address(int place) { return unsigned(at::LeftHand + place * 4); }
bool nothing(unsigned slot) { return b(slot) == 0xFF || b(slot) & 0x80; }
int itemAt(int place) { return nothing(address(place)) ? Empty : b(address(place)); }
std::array<int, Quicks> &quicks() { return chosen.try_emplace(hero(), std::array<int, Quicks>{Empty, Empty, Empty, Empty}).first->second; }
rules::Game gameNow() { return bindGame(mem, nullptr, hero()); }

std::string capitals(std::string s) {                          // only what the small letters have; empty: a name in Japanese without a translation
    for (char &c : s) { if (c >= 'a' && c <= 'z') c = char(c - 32); if (static_cast<unsigned char>(c) >= 0x80) return ""; }
    return s;
}
void write() {
    std::FILE *const f = std::fopen(file.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "; Quick slots: hero, slot, number of the thing\n");
    for (const auto &[h, all] : chosen) for (int i = 0; i < Quicks; i++) if (all[std::size_t(i)] >= 0) std::fprintf(f, "%d %d %d\n", h, i + 1, all[std::size_t(i)]);
    std::fclose(f);
}

// ---- what would be, if

// Nobody hears or sees what is only tried out.
struct Silent final : rules::Outside {
    void message(u16) override {} void flash(u8) override {} void closeWindow(u8) override {} void palette(u16) override {}
    void drawInventory() override {} void drawLife() override {} void drawMagic() override {} void drawStrength() override {} void drawIntellect() override {}
    void drawResist() override {} void drawLevel() override {} void drawTargetGauge() override {} void drawHero(u16) override {} void drawMap() override {}
    void drawFrame() override {} void waitFrame() override {} void changeMap(u16, u16) override {} void mapDeath(u8) override {} void mapFrame() override {}
    bool mapBlocks(u8, rules::Place) override { return false; }
    bool mapTrap(const rules::Creature &, u16, u16, rules::Trap &) override { return false; }
    bool mapTakes(rules::Place &, rules::Slot *) override { return false; }
    bool mapLooks(rules::Place) override { return false; }
    void creatureProgram(rules::Creature &) override {} void companionProgram(rules::Creature &) override {}
    rules::Pointer readPointer() override { return {}; }
    void pointerShape(u8) override {} void pointerOnMap(bool) override {} void screen(rules::Screen) override {} void itemSheet(const rules::Slot &) override {}
    void talk(rules::Creature &) override {} void sign(u8, u16) override {} void openBox(u8, rules::Slot &) override {}
    rules::Use specialEffect(u8) override { return rules::Use::Kept; }
    void drawModes() override {} void drawMiniMap() override {} void drawMarker(u8) override {} void drawField() override {} void moveWater() override {}
    void blankWindow(u8) override {} void music(u8) override {} void fadeMusic(u8) override {} void loadLastSave() override {} void restart() override {}
    void shopSays(u8) override {} u8 ask(u16) override { return 2; } u8 choose(u16) override { return 0; } void waitClick() override {}
    void drawPurse() override {} void drawShelf() override {} void unmarkShelf() override {} void waitFaded() override {}
    bool stage(rules::Stage, u16, u16) override { return false; }
    void moveCreatures() override {} u16 sceneStep(u16 moves) override { return moves; }
} silent;

struct Sum { int left, right, defence, magic, resist; bool allowed; };
Sum trial(int wearFrom, unsigned foreign = 0) {                // foreign: address of a thing that does not lie in the bag
    static std::vector<u8> copy(DataSegment * 16 + 0x10000);
    std::memcpy(copy.data() + CodeSegment * 16, mem + CodeSegment * 16, copy.size() - CodeSegment * 16);
    state::Now own = state::now();
    rules::Game g = bindGame(copy.data(), &silent, hero(), own);
    bool allowed = true;
    if (foreign) {
        wearFrom = quick::Worn;
        (&g.leftHand)[wearFrom] = g.slotAt(u16(foreign));
    }
    if (wearFrom >= 0) allowed = quick::wear(g, wearFrom); else rules::updateEquipment(g);
    rules::shownPowers(g, g.hero);
    return {g.shownLeft, g.shownRight, g.shownDefence, std::int16_t(g.magicBonus), std::int16_t(g.resistBonus), allowed};
}
struct Harm { std::string name; std::array<quick::Hits, 3> hits; bool none = false, somebody = false; };   // from behind, from the side, from the front
// Against the enemy before him, or the one hit last; without one, against somebody without any defence. The game's own code does the fighting.
const Harm &harmWith(int wearFrom, unsigned foreign) {
    static Harm last;
    static std::vector<u8> seen, copy(DataSegment * 16 + 0x10000);
    unsigned who = w(at::AheadCreature);
    if (!who && state::now().panel.targetFrames && state::now().panel.target != 0xFFFF) who = state::now().panel.target;
    rules::Creature enemy{};
    bool somebody = false;
    if (who >= at::Creatures + at::CreatureSize && who < at::Effects) {
        enemy = state::now().creatureAt(data(), u16(who));
        somebody = !(enemy.flags & (rules::Free | rules::Object)) && enemy.life;
        if (!somebody) enemy = {};
    }
    const rules::Game now = gameNow();
    std::vector<u8> key;                                       // what it depends on; where everybody stands does not matter
    auto add = [&](const auto &v) { const auto *const p = reinterpret_cast<const u8 *>(&v); key.insert(key.end(), p, p + sizeof v); };
    for (int i = 0; i < quick::All; i++) add((&now.leftHand)[i]);
    for (u16 v : {u16(now.hero.strength), u16(now.hero.intellect), u16(now.hero.level), u16(now.powerTime != 0), u16(enemy.defence), u16(enemy.traits), u16(enemy.condition), u16(enemy.state & rules::Shielded),
                  u16(enemy.flags), u16(who), u16(wearFrom), u16(foreign), u16(hero()), u16(rules::chosenTuning.dealt), u16(rules::chosenTuning.weaponsWear)}) add(v);
    if (foreign) add(now.slotAt(u16(foreign)));
    if (key == seen) return last;
    seen.swap(key);
    last = {};
    last.somebody = somebody;
    if (somebody) {
        last.name = capitals(controls::nameInEnglish(data() + enemy.unknown2C));
        if (last.name.empty()) last.name = "ENEMY";
        if (enemy.traits & rules::Untouchable || enemy.defence >= 999) { last.none = true; return last; }
    }
    for (int side = 0; side < 3; side++) {
        std::memcpy(copy.data() + CodeSegment * 16, mem + CodeSegment * 16, copy.size() - CodeSegment * 16);
        state::Now own = state::now();
        rules::Game g = bindGame(copy.data(), &silent, hero(), own);
        if (foreign) (&g.leftHand)[quick::Worn] = g.slotAt(u16(foreign));
        if (foreign || wearFrom >= 0) quick::wear(g, foreign ? quick::Worn : wearFrom); else rules::updateEquipment(g);
        last.hits[std::size_t(side)] = quick::tryBlows(g, enemy, side);
    }
    return last;
}
// For each place where something is worn, a thing that this hero may wear there, as a picture for the empty place; -1: none.
const std::array<int, quick::Worn> &examples() {
    static std::array<int, quick::Worn> found;
    static int of = -1;
    if (of == hero()) return found;
    of = hero();
    found.fill(-1);
    std::vector<u8> copy(mem, mem + DataSegment * 16 + 0x10000);
    state::Now own = state::now();
    rules::Game g = bindGame(copy.data(), &silent, of, own);
    rules::Slot *const slots = &g.leftHand;
    const auto may = [&](int place, int item) {
        for (int i = 0; i < quick::Worn; i++) slots[i].clear();
        slots[place].item = u8(item);
        slots[place].uses = 1;
        slots[place].bonus = 0;
        return rules::updateEquipment(g) && slots[place].item == item;
    };
    constexpr int Shield = 13, Amulet = 83, Boots = 86, LastThing = 0x77;     // these two are the easiest to make out
    const auto look = [&](int place, int from, auto fits) { for (int i = from; i <= LastThing && found[std::size_t(place)] < 0; i++) if (fits(g.items[i]) && may(place, i)) found[std::size_t(place)] = i; };
    const auto weapon = [](const rules::ItemType &t) { return t.category <= 8; };
    look(0, 0, [](const rules::ItemType &t) { return t.category == Shield; });
    for (int right = 0; right <= LastThing && found[0] < 0; right++) {        // perhaps only beside something in the other hand
        if (!weapon(g.items[right])) continue;
        for (int left = 0; left <= LastThing && found[0] < 0; left++) {
            if (!weapon(g.items[left]) && g.items[left].category != Shield) continue;
            for (int i = 0; i < quick::Worn; i++) slots[i].clear();
            slots[0] = slots[2] = {u8(right), 1, 0, 0};
            slots[0].item = u8(left);
            if (rules::updateEquipment(g) && slots[0].item == left && slots[2].item == right) found[0] = left;
        }
    }
    look(1, 0, [](const rules::ItemType &t) { return t.category >= 9 && t.category <= 12; });
    static constexpr int Usual[] = {0, 4, 1, 0};                      // sword, staff, knuckles, sword
    look(2, 0, [](const rules::ItemType &t) { return t.category == Usual[of & 3]; });
    look(2, 0, weapon);
    look(3, 0, [](const rules::ItemType &t) { return t.category == 14 || t.flags & 4; });
    look(4, Amulet, [](const rules::ItemType &t) { return t.flags & 8; });
    look(5, Boots, [](const rules::ItemType &t) { return t.flags & 8; });
    return found;
}
std::string range(const quick::Hits &h) { return !h.any() ? "0" : h.least == h.most ? std::to_string(h.least) : std::to_string(h.least) + "-" + std::to_string(h.most); }

// ---- the sheet

struct Piece { std::string text; Colour colour; };
using Line = std::vector<Piece>;
std::string number(int n) { return std::to_string(n); }
std::string more(int n) { return (n < 0 ? "-" : "+") + number(std::abs(n)); }
int signedOf(u8 v) { return v < 0x8C ? v : v - 256; }

void words(std::vector<Line> &to_, std::string s, Colour c) {  // broken between words
    while (!s.empty()) {
        std::size_t n = s.size();
        if (n > Letters) { n = s.rfind(' ', Letters); if (n == std::string::npos || !n) n = Letters; }
        to_.push_back({{s.substr(0, n), c}});
        s.erase(0, n < s.size() && s[n] == ' ' ? n + 1 : n);
    }
}
std::string effectOf(const rules::Game &g, const rules::ItemType &t) {
    const auto &h = g.hero;
    auto costs = [](const char *what, int n) { return std::string(what) + " COSTS " + number(n) + " MAGIC."; };
    switch (t.useEffect) {
    case 1: case 2: case 3: case 4: return "A BOX. HOLDS TWELVE THINGS.";
    case 5: return costs("A BALL OF FIRE STRAIGHT AHEAD.", (h.intellect >> 3) + 1);
    case 6: return costs("ICE STRAIGHT AHEAD. WHO IS HIT CANNOT MOVE FOR A WHILE.", h.intellect >> 2);
    case 7: return costs("BLASTS ON ALL FOUR SIDES.", h.intellect >> 2);
    case 8: return costs("DEFENCE AND RESISTANCE UP BY HALF FOR A WHILE.", h.level >> 2);
    case 9: return costs("STRENGTH UP BY HALF FOR A WHILE.", h.strength >> 1);
    case 10: return costs("GIVES BACK YOUR LIFE, LITTLE BY LITTLE.", h.lifeMax >> 3);
    case 11: return "TAKES YOU TO ANOTHER PLACE.";
    case 12: return "A BALL OF FIRE. NEEDS NO MAGIC.";
    case 13: return "FREEZES WHO IS AHEAD. NEEDS NO MAGIC.";
    case 14: return "BLASTS ON ALL FOUR SIDES. NEEDS NO MAGIC.";
    case 15: return "DEFENCE AND RESISTANCE UP BY HALF FOR A WHILE.";
    case 16: return "STRENGTH UP BY HALF FOR A WHILE.";
    case 17: return "LIGHT FOR A WHILE.";
    case 18: return "WEAR IT: IT BRINGS YOU BACK WHEN YOU DIE.";
    case 19: return "FILLS YOUR LIFE AT ONCE.";
    case 20: return "TAKES HALF YOUR LIFE, BUT CURES BLINDNESS.";
    case 21: return "FILLS YOUR MAGIC.";
    case 22: return "TAKES HALF YOUR MAGIC, BUT CURES SILENCE.";
    case 23: return "HIDES YOU FOR A WHILE.";
    case 24: return "CURES POISON.";
    case 25: return "ROLL IT AHEAD: IT SHOWS WHETHER THERE IS A TRAP.";
    case 26: return "BREAKS A WEAK WALL IN FRONT OF YOU.";
    case 27: return "LAY IT DOWN AHEAD AND STEP AWAY.";
    case 28: return "HEADS OR TAILS.";
    case 29: return "THROW IT AHEAD.";
    case 30: return "THROW IT AHEAD. ONLY FOR THE NINJA.";
    case 32: return "IT RINGS.";
    default: return "";
    }
}
const char *kindOf(u8 category) {
    static constexpr const char *Names[] = {"SWORD", "KNUCKLES", "AXE", "WEAPON", "STAFF", "WHIP", "THROWING WEAPON", "HAMMER", "SICKLE", "ARMOUR", "ROBE", "FIGHTING SUIT", "NINJA SUIT", "SHIELD", "SCROLL", "MAGIC", "THING", "THING", "KEY", "QUEST ITEM"};
    return category < std::size(Names) ? Names[category] : "THING";
}
void change(std::vector<Line> &lines, const char *name, int now, int then) {
    if (now == then) lines.push_back({{std::string(name) + " ", Dim}, {number(then), Ink}});
    else lines.push_back({{std::string(name) + " ", Dim}, {number(now) + " TO ", Ink}, {number(then), then > now ? Better : Warning}, {" (" + more(then - now) + ")", then > now ? Better : Warning}});
}
// slot: where it lies in the game's memory; place: which of the hero's 21, or -1
std::vector<Line> sheetOf(unsigned slot, int place, bool forSale) {
    std::vector<Line> lines;
    const rules::Game g = gameNow();
    const auto &s = g.slotAt(u16(slot));
    const u8 item = s.item & 0x7F;
    const rules::ItemType &t = g.items[item];
    const std::string name = capitals(controls::itemName(item));
    words(lines, name.empty() ? kindOf(t.category) : name, Gold);
    const int grade = s.bonus & 15;
    std::string what = t.category == 15 && !(t.flags & 2) ? "RING" : kindOf(t.category);
    if (grade && t.category <= 13) what += ", GRADE " + number(grade);
    lines.push_back({{what, Dim}});
    std::string gives;
    auto give = [&](const char *label, int n) { if (n) gives += (gives.empty() ? "" : "  ") + std::string(label) + " " + more(n); };
    give("ATT", signedOf(t.attack) + (t.category <= 8 && g.kind != 1 ? grade : 0));
    give("DEF", std::int16_t(rules::armourOf(g, item, s.bonus)));
    give("INT", signedOf(t.magicPower));
    give("MGR", signedOf(t.resist));
    if (!gives.empty()) words(lines, gives, Ink);
    if (t.power & 4 || (t.category <= 13 && s.bonus & 0x10)) lines.push_back({{"VENOMOUS", Ink}});
    if (t.power & 8) lines.push_back({{"THROWS MAGIC BACK", Ink}});
    if (t.power & 0x40) lines.push_back({{"HALVES FIRE", Ink}});
    if (t.power & 0x10) lines.push_back({{"HALVES ICE", Ink}});

    if (quick::doing(g, item) == quick::Do::Wear && quick::placeFor(g, item) >= 0) {
        const bool worn = place >= 0 && place < quick::Worn;
        const Sum now = trial(-1), then = worn ? now : trial(place, place < 0 ? slot : 0);
        if (!then.allowed) lines.push_back({{"NOT FOR YOU", Warning}});
        else {
            const bool weapon = t.category <= 8;
            const bool left = worn && place == 0;
            if (weapon || now.right != then.right) change(lines, "POWER", left ? now.left : now.right, left ? then.left : then.right);
            if ((!weapon && t.defence) || now.defence != then.defence) change(lines, "DEFENCE", now.defence, then.defence);
            if (weapon && !gameNow().lastFight && b(at::MapNumber) == view().map) {
                const Harm &h = harmWith(worn ? -1 : place, place < 0 ? slot : 0);
                if (h.somebody) words(lines, "HITS ON " + h.name, Gold); else lines.push_back({{"HITS", Gold}, {" BEFORE DEFENCE", Dim}});
                if (h.none) lines.push_back({{"NO WEAPON HARMS IT", Warning}});
                else for (int side = 2; side >= 0; side--) lines.push_back({{side == 2 ? "FRONT " : side == 1 ? "SIDE  " : "BACK  ", Dim}, {range(h.hits[std::size_t(side)]), White}});
            }
        }
    }
    if (const std::string e = effectOf(g, t); !e.empty()) words(lines, e, Ink);
    else if (t.category == 18) words(lines, "USE IT AT WHAT IS LOCKED.", Ink);
    if (s.uses != 0x7F && t.durability < 0xFE) lines.push_back({{"USES ", Dim}, {number(s.uses), s.uses <= 3 && t.category != 17 ? Warning : Ink}});
    if (forSale) {
        if (!state::now().shop.mode) {
            u32 price = rules::unitPrice(g, item, s.bonus);
            if (t.durability != 0xFF) price *= s.uses;
            lines.push_back({{"PRICE ", Dim}, {std::to_string(price * 10) + " G", price > g.gold ? Warning : White}});
        }
    } else if (!(t.flags & 0x20)) {
        u32 worth = rules::unitPrice(g, item, s.bonus);
        if (t.durability != 0xFF) worth *= s.uses == 0x7F ? 1 : s.uses;
        const u32 half = (worth + 1) >> 1;
        if (worth) lines.push_back({{"SELLS FOR ", Dim}, {std::to_string((half + (half >> 1)) * 10) + " G", Ink}});
    }
    if (setting("quickslots") == 1 && place >= 0) for (int i = 0; i < Quicks; i++) if (quicks()[std::size_t(i)] == item) lines.push_back({{"QUICK SLOT " + number(i + 1), Better}});
    return lines;
}

struct Under { unsigned slot = 0; int place = -1; bool forSale = false; };
constexpr unsigned HeightAhead = 0xD457;                       // of the square before him
constexpr u8 ChestShut = 0x21, ChestOpen = 0x22;
bool chestAhead() { return b(HeightAhead) == ChestOpen || (b(HeightAhead) == ChestShut && setting("putopens") == 1); }
bool windowShown() { return open && wideNow(); }
bool barShown() { return wideNow() && setting("quickslots") == 1 && (open || std::any_of(quicks().begin(), quicks().end(), [](int i) { return i >= 0; })); }
int cellAt(int x, int y) {                                     // of the window: one of the 21 places
    x -= windowPart.x;
    y -= windowPart.y + CellsY;
    if (x < 0 || y < 0 || y >= 3 * CellHigh) return -1;
    if (x >= WornX && x < WornX + 2 * CellWide) return y / CellHigh * 2 + (x - WornX) / CellWide;
    if (x >= BagX && x < BagX + 5 * CellWide) return quick::Worn + y / CellHigh * 5 + (x - BagX) / CellWide;
    return -1;
}
int placeOf(int item) {                                        // what is worn comes first
    for (int i = 0; i < quick::All; i++) if (itemAt(i) == item) return i;
    return -1;
}
int barAt(int x, int y) { return barShown() && x >= barPart.x && y >= barPart.y && x < barPart.x + barPart.wide && y < barPart.y + barPart.high ? (x - barPart.x) / CellWide : -1; }
Under under() {
    Under u;
    auto of = [&](int place) { if (place >= 0 && itemAt(place) >= 0) u = {address(place), place, false}; };
    if (windowShown() && padUsed) { of(cursor); return u; }
    if (windowShown()) if (const int c = cellAt(pointX, pointY); c >= 0) { of(c); return u; }
    if (const int q = barAt(pointX, pointY); q >= 0) { if (quicks()[std::size_t(q)] >= 0) of(placeOf(quicks()[std::size_t(q)])); return u; }
    if (wideNow()) {                                           // the things in use, at the lower edge
        const HudPart &p = hud(2);
        if (setting("hud") == 1 && pointX >= p.x && pointY >= p.y && pointX < p.x + p.wide && pointY < p.y + p.high) of((pointX - p.x) / CellWide);
        return u;
    }
    if (!playing && !layers::room && !b(at::WindowOpen)) return u;
    const u8 area = b(at::Areas + unsigned(pointY >> 3) * 80 + unsigned(pointX >> 3));
    if (layers::room && layers::shelf && area >= 0x20 && area <= 0x2A) { if (!nothing(layers::shelf)) u = {layers::shelf, -1, true}; return u; }
    if (area < 0x80 || area >= 0xA1) return u;
    int n = area - 0x80;
    if (n < quick::All) of(n);
    else if (const u8 box = state::now().items.hand.box; box <= 3) {
        n += box == 1 ? 12 : box == 2 ? 24 : box == 3 ? 36 : 0;               // as in travel.cpp
        if (!nothing(address(n))) u = {address(n), -1, false};
    }
    return u;
}

// ---- pictures

void frame(int x, int y, int wide, int high, Colour c) { box(x, y, wide, 1, c); box(x, y + high - 1, wide, 1, c); box(x, y, 1, high, c); box(x + wide - 1, y, 1, high, c); }
void cell(int x, int y, int item, int uses, int most, bool chosen_, bool here, bool usable) {
    box(x, y, CellWide - 2, CellHigh - 2, chosen_ ? Lit : Hole);
    frame(x, y, CellWide - 2, CellHigh - 2, chosen_ ? Gold : Colour{60, 64, 92});
    if (item < 0) return;
    if (here) thing(b(unsigned(at::Items + item * 16 + 1)), x + 3, y + 2);
    if (here && uses != 0x7F && most < 0xFE) textTo(x + CellWide - 3, y + CellHigh - 13, number(uses), uses <= 3 && b(unsigned(at::Items + item * 16 + 3)) != 17 ? Warning : White);
    if (!usable) textTo(x + CellWide - 3, y + CellHigh - 13, "0", Warning);
}
void example(int x, int y, int item) {                         // dim and without colour, as if cut into the ground
    thing(b(unsigned(at::Items + item * 16 + 1)), x + 3, y + 2);
    for (int k = y + 1; k < y + CellHigh - 3; k++)
        for (int i = x + 1; i < x + CellWide - 3; i++) {
            const u8 *const d = &to->dots[std::size_t((k * to->wide + i) * 4)];
            const float grey = std::min(255.f, float(d[0] * 3 + d[1] * 6 + d[2]) / 10 / light);
            if (grey > 24) dot(i, k, {u8(20 + grey * .27f), u8(23 + grey * .28f), u8(40 + grey * .33f)});
        }
}
void drawWindow() {
    box(0, 0, to->wide, to->high, Paper);
    frame(0, 0, to->wide, to->high, Edge);
    text(WornX, 4, "WORN", Gold);
    text(BagX, 4, "BAG", Gold);
    textTo(to->wide - 8, 4, std::to_string(gameNow().gold * 10) + " G", White);
    const int hover = padUsed ? cursor : cellAt(pointX, pointY);
    for (int i = 0; i < quick::All; i++) {
        const bool worn = i < quick::Worn;
        const int n = worn ? i : i - quick::Worn, across = worn ? 2 : 5, x = (worn ? WornX : BagX) + n % across * CellWide, y = CellsY + n / across * CellHigh, item = itemAt(i);
        cell(x, y, item, b(address(i) + 1), item < 0 ? 0 : b(unsigned(at::Items + item * 16 + 2)), i == hover, true, true);
        if (worn && item < 0 && i != hover && setting("sloticons") == 1 && examples()[std::size_t(i)] >= 0) example(x, y, examples()[std::size_t(i)]);
        if (item >= 0 && setting("quickslots") == 1) for (int q = 0; q < Quicks; q++) if (quicks()[std::size_t(q)] == item) text(x + 2, y + 1, number(q + 1), Better);
    }
    const bool four = setting("quickslots") == 1;
    const std::string put = chestAhead() ? "INTO CHEST" : "PUT DOWN";
    text(WornX, to->high - 13, !said.empty() ? said : padUsed ? four ? "A USE  X SLOT  Y " + put + "  B CLOSE" : "A USE  Y " + put + "  B CLOSE" : four ? "CLICK USE  RIGHT SLOT  SHIFT " + put : "CLICK USE  SHIFT+CLICK " + put, Dim);
}
void drawBar() {
    for (int q = 0; q < Quicks; q++) {
        const int item = quicks()[std::size_t(q)], place = item < 0 ? -1 : placeOf(item);
        if (item < 0 && !open) continue;
        cell(q * CellWide, 1, item, place < 0 ? 0 : b(address(place) + 1), item < 0 ? 0 : b(unsigned(at::Items + item * 16 + 2)), place >= 0 && place < quick::Worn, true, place >= 0);
        text(q * CellWide + 2, 1, number(q + 1), Gold);
    }
}
void drawSheet(const std::vector<Line> &lines) {
    int y = 5;
    box(0, 0, to->wide, to->high, Paper);
    frame(0, 0, to->wide, to->high, Edge);
    for (const Line &l : lines) {
        int x = 7;
        for (const Piece &p : l) { text(x, y, p.text, p.colour); x += int(p.text.size()) * 8; }
        y += 12;
    }
}
void begin(HudPart &p) { to = &p; p.dots.assign(std::size_t(p.wide * p.high * 4), 0); p.version++; }

// ---- wishes

void say(const char *what) { said = what; saidTime = 90; }
void wish(quick::Do what, int place) { quick::wish = {what, u8(place), u8(itemAt(place))}; quick::answer = quick::Answer::None; wishTime = 60; }
int follows = -1, followsItem, followsIn;                      // the chest opens first
void putDown(int place) {
    if (place < 0 || itemAt(place) < 0) return;
    if (place < quick::Worn) return say("TAKE IT OFF FIRST");
    wish(setting("putopens") == 1 ? quick::Do::OpenAndPut : quick::Do::PutDown, place);
    follows = place;
    followsItem = itemAt(place);
}
void useOrWear(int place) {
    if (place < 0 || itemAt(place) < 0) return;
    wish(place < quick::Worn ? quick::Do::TakeOff : quick::doing(gameNow(), u8(itemAt(place))), place);
}
void assign(int q, int item) {
    auto &all = quicks();
    for (int &i : all) if (i == item) i = Empty;
    if (q >= 0) all[std::size_t(q)] = item;
    replaced = {Empty, Empty, Empty, Empty};
    write();
}
void nextQuick(int place) {                                    // the first empty one, then one after the other, then none
    if (place < 0 || itemAt(place) < 0 || setting("quickslots") != 1) return;
    const auto all = quicks();
    const int item = itemAt(place);
    const auto here = std::find(all.begin(), all.end(), item);
    int next = here == all.end() ? 0 : int(here - all.begin()) + 1;
    if (here == all.end()) if (const auto free = std::find(all.begin(), all.end(), Empty); free != all.end()) next = int(free - all.begin());
    assign(next < Quicks ? next : -1, item);
}

// ---- the harm done, for numbers over the heads

struct Life { u16 life = 0; u8 kind = 0; bool there = false; };
std::array<Life, 48> lives;
int livesMap = -1;
std::vector<int> harms;                                        // five each: record, x, y, how much, 1: to the hero
void watchLives() {
    const bool same = livesMap == view().map && playing && view().map == b(at::MapNumber);
    livesMap = view().map;
    for (int i = 0; i < draw::at::SolidCreatures; i++) {
        const unsigned record = unsigned(at::Creatures + i * at::CreatureSize);
        const auto &c = state::now().creatureAt(data(), u16(record));
        const Life now{c.life, c.kind, !(c.flags & rules::Free)}, before = std::exchange(lives[std::size_t(i)], now);
        if (!same || !before.there || before.kind != c.kind || c.life >= before.life || c.flags & rules::Object || harms.size() > 100) continue;
        harms.insert(harms.end(), {int(record), c.place.x, c.place.y, before.life - c.life, i == 0});
    }
}
}

void startBag(const std::string &where) {
    file = where;
    std::FILE *const f = std::fopen(file.c_str(), "r");
    if (!f) return;
    char line[128];
    for (int n = 0; n < 2000 && std::fgets(line, sizeof line, f); n++) {
        int h, q, item;
        if (std::sscanf(line, "%d %d %d", &h, &q, &item) != 3 || h < 0 || h > 255 || q < 1 || q > Quicks || item < 0 || item > 0x7F) continue;
        chosen.try_emplace(h, std::array<int, Quicks>{Empty, Empty, Empty, Empty}).first->second[std::size_t(q - 1)] = item;
    }
    std::fclose(f);
}
void bagForget() {                                             // another state of the machine
    quick::wish = {};
    followsIn = 0;
    pageForget();
    livesMap = -1;
    harms.clear();
    layers::room = false;
    layers::speaker = 0;
    layers::shelf = 0;
    replaced = {Empty, Empty, Empty, Empty};
}
void bagAllowed(bool now) { playing = now; if (!now) quick::wish = {}; }
void bagFrame() {
    watchLives();
    if (wishTime && !--wishTime) quick::wish = {};             // he was busy for too long
    if (saidTime && !--saidTime) said.clear();
    if (const auto a = std::exchange(quick::answer, quick::Answer::None); a == quick::Answer::Refused) say("THAT CANNOT BE WORN NOW");
    else if (a == quick::Answer::NoRoom) say("THE BAG IS FULL");
    else if (a == quick::Answer::Opened) followsIn = 45;       // what was in it can be read meanwhile
    if (followsIn && !--followsIn && playing && follows >= 0 && itemAt(follows) == followsItem) wish(quick::Do::IntoChest, follows);
}
std::vector<int> takeHarms() { return std::exchange(harms, {}); }
bool bagOpen() { return windowShown(); }
void openBag() {
    if (open) { open = false; return; }
    if (pageOpen()) return bagInstead();
    if (!playing) return;
    if (setting("wide") != 1) return;                          // the panel shows it all the time
    open = true;
    padUsed = false;
}
void bagPointer(int x, int y) { if (x != pointX || y != pointY) padUsed = false; pointX = std::clamp(x, 0, Width - 1); pointY = std::clamp(y, 0, Height - 1); }
bool bagClick(bool other, bool shift) {                                    // true: the click was for the window
    if (const int q = barAt(pointX, pointY); q >= 0) { if (other) { if (quicks()[std::size_t(q)] >= 0) assign(-1, quicks()[std::size_t(q)]); } else quickSlot(q, false); return true; }
    if (shift && !other && pageSend(pointX, pointY)) return true;
    if (!windowShown() || pointX < windowPart.x || pointY < windowPart.y || pointX >= windowPart.x + windowPart.wide || pointY >= windowPart.y + windowPart.high) return false;
    padUsed = false;
    const int c = cellAt(pointX, pointY);
    if (other) nextQuick(c); else if (shift) putDown(c); else useOrWear(c);
    return true;
}
bool hiddenPanel(int x, int y) {                               // the wide view covers the bag and the small map of the panel, which would still take clicks and change the pointer
    if (!wideNow() || b(at::WindowOpen) || layers::room) return false;
    const u8 area = b(at::Areas + unsigned(std::clamp(y, 0, Height - 1) >> 3) * 80 + unsigned(std::clamp(x, 0, Width - 1) >> 3));
    return (area >= 0x80 && area <= 0xA1) || area == 0x12 || area == 0x13;
}
bool quickSlot(int q, bool choose) {
    if (q < 0 || q >= Quicks || setting("quickslots") != 1 || (!playing && !choose)) return false;
    if (choose) {
        const Under u = under();
        if (!u.slot || u.forSale || u.place < 0) return false;
        assign(q, itemAt(u.place));
        return true;
    }
    const int item = quicks()[std::size_t(q)], place = item < 0 ? -1 : placeOf(item);
    if (item < 0 && !open) openBag();                          // nothing lies there yet: here it can be chosen
    if (place < 0) return true;
    const rules::Game g = gameNow();
    if (quick::doing(g, u8(item)) == quick::Do::Use) wish(quick::Do::Use, place);
    else if (place >= quick::Worn) {
        const int target = quick::placeFor(g, u8(item));
        replaced[std::size_t(q)] = target >= 0 ? itemAt(target) : Empty;
        wish(quick::Do::Wear, place);
    } else if (const int back = replaced[std::size_t(q)]; back >= 0) {        // once more: what was there before
        const int from = placeOf(back);
        if (from >= quick::Worn) wish(quick::Do::Wear, from);
    }
    return true;
}
bool bagButton(int button, bool down) {                        // PadButton; true: it is for the window
    enum { A = 0, B = 1, X = 2, Y = 3, Up = 10 };
    if (!windowShown()) return false;
    if (button > Y && (button < Up || button > Up + 3)) return false;
    if (!down) return true;
    padUsed = true;
    if (button == B) open = false;
    if (button == A) useOrWear(cursor);
    if (button == X) nextQuick(cursor);
    if (button == Y) putDown(cursor);
    if (button < Up) return true;
    const bool worn = cursor < quick::Worn;                    // 7 across: two worn, five in the bag
    const int n = worn ? cursor : cursor - quick::Worn;
    int x = worn ? n % 2 : 2 + n % 5, y = worn ? n / 2 : n / 5;
    x = (x + (button == Up + 3) - (button == Up + 2) + 7) % 7;
    y = (y + (button == Up + 1) - (button == Up) + 3) % 3;
    cursor = x < 2 ? y * 2 + x : quick::Worn + y * 5 + x - 2;
    return true;
}

// 0 the window, 1 the bar, 2 the sheet: their versions, -1: not to be seen
std::array<int, 3> lookAtBag() {
    static std::vector<u8> windowSeen, barSeen;
    static std::vector<Line> lines;
    static unsigned hovered;
    static int rest, again;
    std::array<int, 3> v{-1, -1, -1};
    if (open && playing && setting("wide") != 1) open = false;
    std::vector<u8> now;
    auto take = [&](unsigned from, unsigned bytes) { for (unsigned i = 0; i < bytes; i++) now.push_back(b(from + i)); };
    const float bright = *std::max_element(colours() + 21, colours() + 24);
    auto common = [&] {
        now.clear();
        take(at::LeftHand, quick::All * 4);
        take(at::ShapeSegment, 2);
        take(at::TileSegment, 2);
        const auto *const c = reinterpret_cast<const u8 *>(colours());
        now.insert(now.end(), c, c + 15 * 12);
        for (int i : quicks()) now.push_back(u8(i));
        now.push_back(u8(open));
        now.push_back(u8(setting("quickslots")));
        now.push_back(u8(setting("sloticons")));
        now.push_back(u8(hero()));
    };
    light = std::max(bright, .01f);
    if (windowShown()) {
        common();
        take(0x096E, 4);
        now.insert(now.end(), {u8(padUsed), u8(padUsed ? cursor : cellAt(pointX, pointY)), u8(saidTime != 0), u8(chestAhead())});
        if (now != windowSeen) { windowSeen.swap(now); begin(windowPart); drawWindow(); }
        v[0] = int(windowPart.version);
    }
    if (barShown()) {
        common();
        if (now != barSeen) { barSeen.swap(now); begin(barPart); drawBar(); }
        v[1] = int(barPart.version);
    }
    const bool wanted = setting("tips") == 1;
    const Under u = wanted ? under() : Under{};
    if (!u.slot) { hovered = 0; rest = 0; lines.clear(); return v; }
    if (u.slot != hovered) { hovered = u.slot; rest = lines.empty() ? 14 : 1; again = 0; }       // the first one waits a moment
    if (rest && --rest) return v;
    if (!again--) {
        again = 5;
        auto next = sheetOf(u.slot, u.place, u.forSale);
        auto same = [&] {
            if (next.size() != lines.size()) return false;
            for (std::size_t i = 0; i < next.size(); i++) {
                if (next[i].size() != lines[i].size()) return false;
                for (std::size_t k = 0; k < next[i].size(); k++) if (next[i][k].text != lines[i][k].text || next[i][k].colour != lines[i][k].colour) return false;
            }
            return true;
        };
        if (!same()) {
            lines.swap(next);
            std::size_t most = 0;
            for (const Line &l : lines) { std::size_t n = 0; for (const Piece &p : l) n += p.text.size(); most = std::max(most, n); }
            sheetPart.wide = int(most) * 8 + 14;
            sheetPart.high = int(lines.size()) * 12 + 8;
            begin(sheetPart);
            light = 1;
            drawSheet(lines);
        }
    }
    if (windowShown() && (padUsed || cellAt(pointX, pointY) >= 0)) {
        sheetPart.x = windowPart.x + windowPart.wide + 4;
        sheetPart.y = windowPart.y;
    } else {
        sheetPart.x = pointX + 18 + sheetPart.wide < Width ? pointX + 18 : pointX - sheetPart.wide - 8;
        sheetPart.y = pointY + 12;
    }
    sheetPart.x = std::clamp(sheetPart.x, 0, std::max(0, Width - sheetPart.wide));
    sheetPart.y = std::clamp(sheetPart.y, 0, std::max(0, Height - sheetPart.high));
    v[2] = int(sheetPart.version);
    return v;
}
const HudPart &bagPart(int i) { return i == 0 ? windowPart : i == 1 ? barPart : sheetPart; }
HudPart numberPicture(int n, bool toHero) {
    const std::string s = number(n);
    HudPart p{0, 0, int(s.size()) * 8 + 2, 12, {}, 0};
    begin(p);
    light = 1;
    text(1, 1, s, toHero ? Warning : White);
    return p;
}
}
