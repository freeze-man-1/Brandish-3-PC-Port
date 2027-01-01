#include "team.h"
#include "bind.h"
#include <algorithm>
#include <cstring>
#include <random>
#include <utility>

namespace rules::team {
namespace {
constexpr u8 Arena = 0x18, ShieldCategory = 13, Bracelet = 0x54, FirstWorn = 0x13, Names = 4;
constexpr u16 NameOfFirst = 0x3405, NameSize = 16;
constexpr u8 LastWeapons[Heroes] = {0x09, 0x25, 0x0F, 0x0A};               // only these do any harm in the last fight
constexpr Slot Beginning[Heroes] = {{0x00, 10, 0, 10}, {0x26, 5, 0, 5}, {0xFF, 0xFF, 0xFF, 0xFF}, {0x00, 10, 0, 10}};       // what each brings along

// The first hero's things are the pattern: some are the same thing, better made.
std::pair<u8, u8> kindOf(int hero, int row) {
    if (hero) return {same[hero][row][0], u8(row < FirstWorn ? 0 : same[hero][row][1] & 15)};
    switch (row) {
    case 0x13: return {0x13, 1}; case 0x14: return {0x13, 2}; case 0x15: return {0x15, 1}; case 0x16: return {0x16, 1}; case 0x17: return {0x16, 2};
    default: return {u8(row), 0};
    }
}
bool has(int hero, u8 item) {
    if (item == LastWeapons[hero]) return true;
    for (u8 last : LastWeapons) if (item == last) return false;
    for (int row = 0; row < 0x1F; row++) if (kindOf(hero, row).first == item) return true;
    return false;
}
// The row of the pattern that a thing stands in, -1: none.
int rowOf(u8 item, int grade, int &better) {
    for (int i = 0; i < Heroes; i++) {
        const int hero = (now.story + i) % Heroes;
        int best = -1, least = 99;
        for (int row = 0; row < 0x1F; row++) {
            const auto [kind, good] = kindOf(hero, row);
            const int off = std::abs(grade - good);
            if (kind == item && off < least) { best = row; least = off; better = grade - good; }
        }
        if (best >= 0) return best;
    }
    return -1;
}

template <class To, class From> void bodyOf(To &to, const From &from) {
    to.life = from.life; to.lifeMax = from.lifeMax; to.magic = from.magic; to.magicMax = from.magicMax;
    to.strength = from.strength; to.strengthPart = from.strengthPart; to.intellect = from.intellect; to.intellectPart = from.intellectPart;
    to.resist = from.resist; to.resistPart = from.resistPart; to.level = from.level; to.levelPart = from.levelPart;
    to.condition = from.condition;
    to.state = from.state & (Hidden | Shielded);
}
void swapHero(Game &g, Member &out, Member &in) {
    state::Hero &h = g.own.hero;
    u8 *const cures[] = {&h.poisonCures, &h.silenceCures, &h.blindCures};
    out.here = 1;
    bodyOf(out.body, g.hero);
    std::memcpy(out.worn, g.own.items.own, sizeof out.worn);
    out.owed = h.owed;
    std::memcpy(out.times, &h.hiddenTime, sizeof out.times);
    for (int i = 0; i < 3; i++) out.cures[i] = *cures[i];

    const u16 owed = h.owed.experience;
    bodyOf(g.hero, in.body);
    std::memcpy(g.own.items.own, in.worn, sizeof in.worn);
    h.owed = in.owed;
    h.owed.experience = owed;                  // of that everybody has the same
    std::memcpy(&h.hiddenTime, in.times, sizeof in.times);
    for (int i = 0; i < 3; i++) *cures[i] = in.cures[i];
}
}

bool change(Game &g) {
    const int to = std::exchange(wanted, -1);
    if (to < 0 || to >= Heroes || to == g.heroProgram) return false;
    answer = Answer::NotHere;
    if (g.kind >= Heroes || g.heroProgram >= Heroes || g.areaNumber == Arena || g.lastFight) return true;
    answer = Answer::NotNow;
    if (g.struggles || g.dying || g.asleep || g.hero.life == 0 || g.hero.state & Frozen || g.own.course.heroFlies) return true;
    if (!now.started) { now = {}; now.started = true; now.story = g.heroProgram; }

    const Creature before = g.hero;
    Member &in = now.waiting[to];
    const bool first = !in.here;
    if (first) {                               // he has learned as much as the one who walks
        in = {};
        in.body = before;
        in.body.condition = in.body.state = 0;
        for (state::Thing &t : in.worn) t.clear();
        const Slot &brings = Beginning[to];
        in.worn[state::Items::RightHand] = {brings.item, brings.uses, brings.bonus, brings.extra};
    }
    for (Creature *c = g.companions; c < g.effects + 16; c++) c->flags |= Free;
    g.fury = g.combo = g.dodge = g.keepWeapon = 0;
    swapHero(g, now.waiting[g.heroProgram], in);
    in.here = 0;
    g.heroProgram = u8(to);
    g.hero.unknown2C = u16(NameOfFirst + to * NameSize);
    g.hero.picture = 0;
    g.out->stage(Stage::HeroProgram, 0, g.heroProgram);

    Game n = bindGame(g.memory - DataSegment * 16, g.out, to, g.own);      // his own rules and tables from here on
    Creature &h = n.hero;
    if (first || h.level != before.level) {
        h.level = before.level;
        const LevelRow &row = n.levels[u8(h.level - 1)];
        h.lifeMax = row.life;
        h.magicMax = row.magic;
        if (first) { h.life = h.lifeMax; h.magic = h.magicMax; }
        h.life = std::min(h.life, h.lifeMax);
        h.magic = std::min(h.magic, h.magicMax);
    }
    h.levelPart = before.levelPart;
    if (before.condition & Blind) g.out->palette(memory::GameAreas);
    n.equipmentChanged = 0;
    refreshEquipment(n);
    g.own.panel.forgetNumbers();
    g.out->drawLife(); g.out->drawMagic(); g.out->drawStrength(); g.out->drawIntellect(); g.out->drawResist(); g.out->drawLevel();
    g.out->drawInventory();
    playSound(n, 0x1D, 0);
    answer = Answer::Done;
    return true;
}

bool fit(const Game &g, Slot &s) {
    const int hero = g.kind;
    if (!now.started || !sameKnown || hero >= Heroes || s.empty() || s.item & 0x80 || has(hero, s.item)) return false;
    for (u8 last : LastWeapons) if (s.item == last) { s.item = LastWeapons[hero]; return true; }
    int better = 0;
    const int row = rowOf(s.item, s.bonus & 15, better);
    if (row < 0) return false;
    const auto [kind, good] = kindOf(hero, row);
    s.item = kind;
    s.bonus = u8((s.bonus & 0xF0) | std::clamp(good + better, 0, 15));
    return true;
}

Slot *carried(Game &g, u8 item) {
    if (!now.started) return nullptr;
    const auto look = [&](auto is) -> Slot * {
        for (Member &m : now.waiting) if (m.here) for (state::Thing &t : m.worn) if (is(t.item)) return reinterpret_cast<Slot *>(&t);
        return nullptr;
    };
    if (Slot *s = look([&](u8 i) { return i == item; })) return s;
    if (item & 0x80 || g.items[item].category > ShieldCategory || !sameKnown) return nullptr;
    const auto like = [&](u8 other) {          // one of the other heroes has it in place of this one
        if (other & 0x80) return false;
        int first = 0, second = 0;
        for (u8 a : LastWeapons) if (a == item) first = 1;
        for (u8 b : LastWeapons) if (b == other) second = 1;
        if (first || second) return first == second;
        for (int row = 0; row < 0x1F; row++) {
            bool a = false, b = false;
            for (int hero = 0; hero < Heroes; hero++) { const u8 kind = kindOf(hero, row).first; a |= kind == item; b |= kind == other; }
            if (a && b) return true;
        }
        return false;
    };
    for (state::Thing &t : g.own.items.own) if (like(t.item)) return reinterpret_cast<Slot *>(&t);
    return look(like);
}

// ---- in a saved game: letters and digits only

namespace {
constexpr char Digits[] = "0123456789abcdef";
}
std::string written() {
    if (!now.started) return "";
    std::string s = "1";
    s += char('0' + now.story);
    for (const Member &m : now.waiting) {
        s += m.here ? '1' : '0';
        if (!m.here) continue;
        const u8 *const b = reinterpret_cast<const u8 *>(&m);
        for (std::size_t i = 1; i < sizeof m; i++) { s += Digits[b[i] >> 4]; s += Digits[b[i] & 15]; }
    }
    return s;
}
bool read(const std::string &s) {
    now = {};
    wanted = -1;
    if (s.empty()) return true;
    Team t;
    std::size_t at = 2;
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    if (s.size() < 6 || s[0] != '1' || s[1] < '0' || s[1] > '3') return false;
    t.started = true;
    t.story = u8(s[1] - '0');
    for (Member &m : t.waiting) {
        if (at >= s.size()) return false;
        m.here = s[at++] == '1';
        if (!m.here) continue;
        if (s.size() - at < (sizeof m - 1) * 2) return false;
        u8 *const b = reinterpret_cast<u8 *>(&m);
        for (std::size_t i = 1; i < sizeof m; i++, at += 2) {
            const int high = digit(s[at]), low = digit(s[at + 1]);
            if (high < 0 || low < 0) return false;
            b[i] = u8(high << 4 | low);
        }
        if (!m.body.life || !m.body.level || !m.body.lifeMax) return false;
        for (state::Thing &w : m.worn) if (w.item & 0x80) w.clear();
    }
    if (at != s.size()) return false;
    now = t;
    return true;
}
u16 keep() {
    const std::string s = written();
    if (s.empty()) return 0;
    static std::random_device any;
    u16 n;
    do n = u16(any()); while (!n || kept.count(n));
    kept[n] = s;
    return n;
}
void bring(u16 number) {
    const auto k = kept.find(number);
    read(k == kept.end() ? "" : k->second);
}
}
