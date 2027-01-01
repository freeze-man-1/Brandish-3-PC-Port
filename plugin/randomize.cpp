#include "randomize.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>
#include <vector>

namespace engine::randomize {
namespace {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr int Things = 0x872, OnGround = 32, All = 48, Size = 6, Slot = 4;       // of a floor: 32 things on the ground, 16 in chests: a slot and its place
constexpr u8 Nothing = 0x80, LifePotion = 0x58, MagicPotion = 0x5A, Elixir = 0x5C, Antidote = 0x5D, Revival = 0x4C, Gold = 0x7F;
constexpr int Tantoll = 2, LeverRuin = 16, DarkZone = 47, Labyrinth = 49, Ferry = 50, LastFortress = 56;
constexpr int Near = 5, Far = 12, FirstCaves = 4, WeaponsInFirstCaves = 2;
constexpr u32 Version = 1;

}
// The numbers are those of a new game, before its hero is chosen.
Kind kindOf(u8 item) {
    if (item <= 0x12 || (item >= 0x23 && item <= 0x28) || (item >= 0x30 && item <= 0x32) || (item >= 0x36 && item <= 0x38)) return Weapon;      // 1F-22: the four rods, 2D-2F: to throw
    if (item >= 0x19 && item <= 0x1E) return Shield;
    if ((item >= 0x13 && item <= 0x18) || (item >= 0x29 && item <= 0x2C) || (item >= 0x33 && item <= 0x35) || (item >= 0x39 && item <= 0x3B)) return Armour;
    if (item == LifePotion || item == MagicPotion || item == Antidote) return Potion;
    if (item == Elixir || item == Revival) return Rare;
    return item == Gold ? Money : Fixed;
}
namespace {
struct Thing { u8 slot[Slot]; Kind kind; int home; };          // home: the floor where it always was
struct Place { u8 *at; int map; bool chest; Thing thing; };

bool mayMove(Kind k, u8 item, int map, const Choice &c) {
    if (map <= Tantoll || map >= LastFortress) return false;
    if (item == LifePotion && map >= DarkZone && map <= Ferry) return false;     // there one is asked for
    if (item == MagicPotion && map == LeverRuin) return false;
    switch (k) {
    case Weapon: case Armour: case Shield: return c.weapons;
    case Potion: case Rare: return c.potions;
    case Money: return c.gold;
    default: return false;
    }
}
bool fits(const Thing &t, const Place &p, const Choice &c) {
    if (t.kind == Money && !p.chest) return false;             // gold on the ground cannot be picked up
    if (t.kind == Shield && t.home < Labyrinth && p.map >= Labyrinth) return false;      // a staircase there wants to see one
    const int way = std::abs(t.home - p.map);
    if (!c.everywhere) return way <= Near;
    return t.kind == Potion || way <= Far;    // no masterpiece, and no fortune, in the first cave
}
struct Dice {                                                  // SplitMix64
    u64 state;
    u32 below(u32 n) {
        u64 z = state += 0x9E3779B97F4A7C15;
        z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9;
        z = (z ^ z >> 27) * 0x94D049BB133111EB;
        return u32((z ^ z >> 31) % n);
    }
};
}

namespace {
// ---- monsters

constexpr int Creatures = 29, CreatureSize = 46, Ground = 0xE14, Files = 0x1513, MonsterFile = 0x1516;       // the creatures of the map come first; its ground, column after column
constexpr int FirstOwn = 20, FirstPicture = 0x18, PicturesInFile = 16;       // programs from 20 on belong to the floor's file of monsters
constexpr u8 Comes = 0x02, Drops = 0x01;                       // flags: it comes back some time after its death; it leaves something and does not
enum Field { Flags = 0, Home = 8, Facing = 12, Program = 13, Life = 16, LifeMost = 18, Strength = 24, Level = 34, HomeAgain = 36, Leaves = 42 };
u16 word(const u8 *p) { return u16(p[0] | p[1] << 8); }
void put(u8 *p, int v) { p[0] = u8(v); p[1] = u8(v >> 8); }
// Creatures that the program of their floor asks for by their number, a bit for each: they stay as they are.
struct Asked { u8 map; u32 which; };
constexpr Asked asked[] = {
    {3, 0x40}, {4, 0x20800}, {6, 0x8400000}, {7, 0x20800}, {11, 0x410000}, {14, 0x800}, {15, 0x10000}, {17, 0x400000}, {21, 0x400000}, {25, 0x20000}, {26,
    0x430820}, {27, 0x400840}, {28, 0x800}, {29, 0x40841}, {32, 0x800}, {34, 0x800}, {35, 0x400000}, {37, 0x400000}, {41, 0x400000}, {42, 0x402000}, {43,
    0x6000}, {44, 0x8000001}, {45, 0x821}, {49, 0x10000}, {51, 0x10000}, {54, 0x4000},
};
bool ordinary(const u8 *c, int map, int i) {
    if (c[Flags] != Comes || c[Program] < FirstOwn || c[Leaves] || c[Leaves + 1]) return false;
    for (const Asked &a : asked) if (a.map == map) return !(a.which >> i & 1);
    return true;
}
struct Type {                                                  // of monster: one program with one look
    u8 file, program, kind, pictures;
    int least, most;                                           // levels
    u64 stood;                                                 // the kinds of ground on which one lives
    std::vector<const u8 *> who;
    bool livesOn(const u8 *floor) const { return floor[MonsterFile] == file && floor[Files + bank()] == pictures; }
    int bank() const { return (kind - FirstPicture) / PicturesInFile; }
};
u8 groundBelow(const u8 *floor, const u8 *c) { return floor[Ground + (c[Home + 1] >> 2 & 31) * 32 + (c[Home] >> 2 & 31)] >> 2; }
constexpr u8 LastPlain = 1;                                    // kinds 0 and 1 are the plain floor: anybody may live there
struct Prey { u8 item, uses; int from; };                      // what leaders leave, and from which level on
constexpr Prey prey[] = {{LifePotion, 2, 0}, {LifePotion, 3, 0}, {Antidote, 2, 0}, {0x46, 5, 0}, {0x47, 5, 0}, {0x48, 5, 0}, {Elixir, 1, 8}, {0x49, 5, 20}, {MagicPotion, 2, 12}, {0x4A, 5, 25},
    {Revival, 1, 20}, {LifePotion, 5, 25}};
constexpr int OneLeaderIn = 8;

void mixMonsters(u8 *floors, const Choice &c) {
    const std::vector<u8> before(floors, floors + Maps * FloorSize);
    std::vector<Type> types;
    for (int map = 1; map <= Maps; map++) {
        const u8 *const floor = &before[std::size_t(map - 1) * FloorSize];
        for (int i = 0; i < Creatures; i++) {
            const u8 *const m = floor + i * CreatureSize;
            if (!ordinary(m, map, i)) continue;
            const Type t{floor[MonsterFile], m[Program], m[7], floor[Files + (m[7] - FirstPicture) / PicturesInFile], 0, 0, 0, {}};
            auto it = std::find_if(types.begin(), types.end(), [&](const Type &o) { return o.file == t.file && o.program == t.program && o.kind == t.kind && o.pictures == t.pictures; });
            if (it == types.end()) { types.push_back(t); it = types.end() - 1; it->least = it->most = m[Level]; }
            it->least = std::min<int>(it->least, m[Level]);
            it->most = std::max<int>(it->most, m[Level]);
            it->stood |= u64(1) << groundBelow(floor, m);
            it->who.push_back(m);
        }
    }
    Dice dice{c.seed * u64(0x9FB21C651E98DF25) + 1};           // the monsters of a seed do not depend on the other choices
    for (int map = 1; map <= Maps; map++) {
        const u8 *const floor = &before[std::size_t(map - 1) * FloorSize];
        std::vector<int> here;
        int least = 255, most = 0;
        for (int i = 0; i < Creatures; i++) if (const u8 *m = floor + i * CreatureSize; ordinary(m, map, i)) {
            here.push_back(i);
            least = std::min<int>(least, m[Level]);
            most = std::max<int>(most, m[Level]);
        }
        for (const int i : here) {
            const u8 *const m = floor + i * CreatureSize;
            const u8 ground = groundBelow(floor, m);
            std::vector<const Type *> may;
            for (const Type &t : types)
                if (t.livesOn(floor) && t.most <= most + 1 && t.least >= least - 1 && (ground <= LastPlain || t.stood >> ground & 1)) may.push_back(&t);
            if (may.empty()) continue;
            const Type &t = *may[dice.below(u32(may.size()))];
            u8 *const at = floors + (map - 1) * FloorSize + i * CreatureSize;
            std::memcpy(at, t.who[dice.below(u32(t.who.size()))], CreatureSize);
            std::memcpy(at + Home, m + Home, Facing + 1 - Home);                // place, target and the way it looks
            std::memcpy(at + HomeAgain, m + HomeAgain, 2);
        }
        for (int n = c.monsters == 2 ? (int(here.size()) + OneLeaderIn / 2) / OneLeaderIn : 0; n > 0; n--) {
            const std::size_t which = dice.below(u32(here.size()));
            u8 *const at = floors + (map - 1) * FloorSize + here[which] * CreatureSize;
            here.erase(here.begin() + std::ptrdiff_t(which));
            std::vector<const Prey *> may;
            for (const Prey &p : prey) if (at[Level] >= p.from) may.push_back(&p);
            const Prey &p = *may[dice.below(u32(may.size()))];
            put(at + Life, word(at + Life) * 2);
            put(at + LifeMost, word(at + LifeMost) * 2);
            at[Strength] = u8(std::min(250, at[Strength] + (at[Strength] + 3) / 4));
            at[Flags] |= Drops;
            at[Leaves] = p.item;
            at[Leaves + 1] = p.uses;
        }
    }
}
}

// ---- shops

int stock(Good *shelf, int goods, int map, int shop, const Choice &c, const Worth *items) {
    constexpr u32 Ratio = 8, Dream = 40;                       // so much dearer or cheaper than what lay there; and the best piece, to save up for
    constexpr u8 FirstGrade = 1, GradeBits = 15;
    if (!c.shops || goods <= 0 || goods > MostGoods) return goods;
    Dice dice{(c.seed + (u64(map) << 40) + (u64(shop) << 24)) * u64(0xD6E8FEB86659FD93)};
    for (int i = 0; i < goods; i++) {
        const u8 was = shelf[i].item;
        const Kind k = was < 0x80 ? kindOf(was) : Fixed;
        if (k != Weapon && k != Armour && k != Shield) continue;
        std::vector<u8> may;
        for (int n = 0; n < 0x60; n++) {
            const Worth &a = items[was], &b = items[n];
            if (kindOf(u8(n)) != k || b.kind != a.kind || !b.price || b.price > a.price * Ratio || b.price * Ratio < a.price) continue;
            bool there = false;                                // no shop has the same twice, unless it always had
            for (int o = 0; o < goods; o++) there |= o != i && shelf[o].item == n;
            if (!there || n == was) may.push_back(u8(n));
        }
        if (may.empty()) continue;
        shelf[i].item = may[dice.below(u32(may.size()))];
        if (shelf[i].item != was && k != Weapon && (shelf[i].bonus & GradeBits) > FirstGrade) shelf[i].bonus = FirstGrade;      // a better grade has a price of its own
    }
    std::vector<Good> better;
    for (int i = 0; i < goods; i++) {
        const Kind k = shelf[i].item < 0x80 ? kindOf(shelf[i].item) : Fixed;
        if (k != Weapon && k != Armour && k != Shield) continue;
        for (int n = 0; n < 0x60; n++) {
            const Worth &a = items[shelf[i].item], &b = items[n];
            if (kindOf(u8(n)) != k || b.kind != a.kind || b.price <= a.price || b.price > a.price * (k == Weapon ? Ratio : Dream)) continue;
            if (std::any_of(shelf, shelf + goods, [&](const Good &g) { return g.item == n; })) continue;
            better.push_back({u8(n), shelf[i].uses, u8(k == Weapon ? shelf[i].bonus : 0), shelf[i].extra});
        }
    }
    if (!better.empty() && goods < MostGoods) shelf[goods++] = better[dice.below(u32(better.size()))];
    constexpr Good offers[] = {{0x46, 10, 0, 0}, {0x47, 10, 0, 0}, {0x48, 10, 0, 0}, {0x49, 5, 0, 0}, {0x4A, 5, 0, 0}, {Revival, 1, 0, 0}, {LifePotion, 15, 0, 0}, {MagicPotion, 3, 0, 0}, {Elixir, 3, 0, 0},
        {Antidote, 5, 0, 0}, {0x2D, 1, 0, 0}, {0x2E, 1, 0, 0}, {0x3D, 1, 0, 0}, {0x50, 20, 0, 0}, {0x54, 1, 0, 0}};
    for (int n = 1 + int(dice.below(3)); n > 0 && goods < MostGoods; n--) {      // and something that it never had
        const Good &g = offers[dice.below(u32(std::size(offers)))];
        bool there = !items[g.item].price;
        for (int o = 0; o < goods; o++) there |= shelf[o].item == g.item;
        if (!there) shelf[goods++] = g;
    }
    return goods;
}

u32 mark(const Choice &c) { return Version << 28 | u32(c.monsters) << 24 | u32(c.shops) << 26 | u32(c.everywhere) << 20 | u32(c.weapons) << 21 | u32(c.potions) << 22 | u32(c.gold) << 23 | c.seed; }
bool read(u32 m, Choice &c) {
    c = {m & 0xFFFFF, bool(m >> 20 & 1), bool(m >> 21 & 1), bool(m >> 22 & 1), bool(m >> 23 & 1), int(m >> 24 & 3), bool(m >> 26 & 1)};
    return m >> 27 == Version << 1 && c.monsters <= 2 && c.seed && c.seed <= MostSeed;
}
std::string words(const Choice &c) {
    std::string s = "seed " + std::to_string(c.seed) + ", " + (c.everywhere ? "everywhere" : "nearby");
    if (!c.weapons) s += ", no weapons";
    if (!c.potions) s += ", no potions";
    if (!c.gold) s += ", no gold";
    if (c.monsters) s += c.monsters == 2 ? ", leaders" : ", monsters";
    if (c.shops) s += ", shops";
    return s;
}
namespace {
int mixThings(u8 *floors, const Choice &c) {
    std::vector<Place> places;
    int early = 0;                                             // weapons in the first caves
    for (int map = 1; map <= Maps; map++)
        for (int i = 0; i < All; i++) {
            u8 *const at = floors + (map - 1) * FloorSize + Things + i * Size;
            if (at[0] & Nothing) continue;
            const Kind k = kindOf(at[0]);
            if (!mayMove(k, at[0], map, c)) continue;
            places.push_back({at, map, i >= OnGround, {{at[0], at[1], at[2], at[3]}, k, map}});
            early += k == Weapon && map <= FirstCaves;
        }
    const u32 n = u32(places.size());
    if (n < 2) return 0;
    Choice loot = c;                                           // the things of a seed do not depend on monsters and shops
    loot.monsters = 0;
    loot.shops = false;
    Dice dice{mark(loot) * u64(0x2545F4914F6CDD1D)};
    for (u32 k = 0; k < n * 100; k++) {                        // from the order that everybody knows, one exchange after the other
        Place &a = places[dice.below(n)], &b = places[dice.below(n)];
        if (&a == &b || !fits(a.thing, b, c) || !fits(b.thing, a, c)) continue;
        const auto first = [](const Place &p) { return p.map <= FirstCaves; };
        const int change = (int(a.thing.kind == Weapon) - int(b.thing.kind == Weapon)) * (int(first(b)) - int(first(a)));
        if (change < 0 && early + change < WeaponsInFirstCaves) continue;
        early += change;
        std::swap(a.thing, b.thing);
    }
    int moved = 0;
    for (const Place &p : places) {
        moved += p.thing.home != p.map;
        for (int i = 0; i < Slot; i++) p.at[i] = p.thing.slot[i];
    }
    return moved;
}
}
int shuffle(u8 *floors, const Choice &c) {
    if (c.monsters) mixMonsters(floors, c);
    return mixThings(floors, c);
}
}
