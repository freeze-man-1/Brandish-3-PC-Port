// The seven other characters as costumes: a hero looks like one of them and stays who he is. Their pictures stand at the same numbers as
// the heroes' up to the raised hand; the blows differ and are put together from the four pictures of the other's own blow. What is not the
// hero himself but his spell, a weapon's end or a shadow stays as it was.
#include "painter.h"
#include "../rules/team.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace draw {
namespace {
constexpr int Pictures = 96, Cells = 16, Tiles = 0x180, TileSize = 128;
constexpr u16 FirstTile = 0x280, List = 0x4000, ListWords = Pictures * Cells;
constexpr u8 DiskOfHeroes = 5, ArmsUp = 9, FirstBlow = 0x2C, FirstEffect = 0x40;
constexpr int LeastBody = 330;                 // dots; less is a piece of a weapon

constexpr u8 Alike[][2] = {{0x23, 0x21}, {0x22, 0x20}, {0x2F, 0x2D}, {0x26, 0x25}, {0x2E, 0x2C}, {0x29, 0x28}};
constexpr int Fewest = sizeof Alike / sizeof *Alike;

struct Set {
    std::vector<u8> dots = std::vector<u8>(Tiles * TileSize);
    u16 list[ListWords];
    const u8 *tile(int picture, int cell) const { const int n = list[picture * Cells + cell] - FirstTile; return n >= 0 && n < Tiles ? &dots[std::size_t(n * TileSize)] : nullptr; }
    int size(int picture) const {              // how many dots are not see-through
        int n = 0;
        for (int c = 0; c < Cells; c++)
            if (const u8 *t = tile(picture, c)) for (int i = 0; i < 32; i++) n += __builtin_popcount(u8(~(t[i] & t[i + 32] & t[i + 64] & t[i + 96])));
        return n;
    }
};
bool effect(u8 hero, u8 style, int p) {
    if (p >= FirstEffect) return !(hero == 3 && style & 1 && p < 0x4C);        // the fourth hero's whirl is himself
    if (hero == 1) return style == 3 && p >= 0x3E;
    if (hero == 3) return !(style & 1) && p >= 0x39 && p <= 0x3B;
    return false;
}
// The other's picture for one of the hero's own.
int instead(u8 hero, u8 style, int p) {
    if (p < 0x2A) return p;
    if (hero == 1 && p >= 0x38 && p <= 0x3C) return p == 0x38 || p == 0x3C ? 0x28 : 0x29;                // she calls something
    if (hero == 3 && !(style & 1) && p == 0x38) return 0x1C;
    if (hero == 3 && !(style & 1) && p == 0x3C) return 0x24;
    if (hero == 2 && (p == 0x2A || p == 0x2B || (p == 0x33 && !(style & 1)) || (style == 2 && p >= 0x3C) || (style == 3 && p >= 0x34 && p <= 0x37))) return 0x15;        // in the air
    return FirstBlow + (p & 3);
}
int blow(u8 form, int p) {                     // some have the last picture elsewhere
    if (p != FirstBlow + 3) return p == FirstBlow + 2 && form == 5 ? 0x31 : p;
    return form == 5 ? 0x2D : form == 8 ? 0x32 : form == 10 ? 0x32 : p;
}
}

void Painter::dress(u8 style, u8 hero, u8 form) {
    static Set own, other;
    u8 *const dots = tileDots(FirstTile), *const list = segment(w(at::ShapeSegment)) + List;
    const auto take = [&](Set &s) { memcpy(s.dots.data(), dots, s.dots.size()); memcpy(s.list, list, sizeof s.list); };
    take(own);
    const u8 disk = b(at::ArchiveOfHeroes);
    const u16 archive = b(at::ArchiveOfHeroes + 7);
    b(at::ArchiveOfHeroes) = DiskOfHeroes;
    b(at::ArchiveOfHeroes + 7) = form == 10 ? 'A' : u8(form + '0');
    b(at::MemberShapes + 5) = u8(form + 'A');
    b(at::MemberShapes + 6) = style == ArmsUp ? '9' : '0';
    shapes(w(at::SegmentA), at::ArchiveOfHeroes, at::MemberShapes, List, ListWords, FirstTile, Tiles);
    b(at::ArchiveOfHeroes) = disk;
    b(at::ArchiveOfHeroes + 7) = u8(archive);
    b(at::MemberShapes + 5) = u8(hero + 'A');
    b(at::MemberShapes + 6) = u8(style + '0');
    if (style == ArmsUp) return;
    take(other);

    std::vector<u8> tiles;
    std::map<std::string, u16> known;
    u16 now[ListWords];
    const auto put = [&](int picture, const Set &from, int source) {
        for (int c = 0; c < Cells; c++) {
            u16 n = 0;
            if (const u8 *const t = from.tile(source, c)) {
                const auto [k, added] = known.try_emplace(std::string(reinterpret_cast<const char *>(t), TileSize), u16(known.size()));
                n = k->second;
                if (added) tiles.insert(tiles.end(), t, t + TileSize);
            }
            now[picture * Cells + c] = u16(FirstTile + n);
        }
    };
    bool fits = false;
    for (int fewer = 0; !fits && fewer <= Fewest; fewer++) {   // the largest of them beside the largest spells: some pictures do for two
        known = {{std::string(TileSize, char(0xFF)), 0}};      // the first one is empty
        tiles.assign(TileSize, 0xFF);
        for (int p = 0; p < Pictures; p++) {
            const int size = own.size(p);
            if (!size || effect(hero, style, p) || (p >= FirstBlow && size < LeastBody)) { put(p, own, p); continue; }
            int source = blow(form, instead(hero, style, p));
            for (int i = 0; i < fewer; i++) if (source == Alike[i][0]) source = Alike[i][1];
            put(p, other, other.size(source) ? source : source == 0x26 || source == 0x27 ? 0x25 : 0);
        }
        costumeTiles = int(known.size());
        fits = costumeTiles <= Tiles;
    }
    if (fits) {                                // else the hero's own pictures again
        memset(dots, 0xFF, Tiles * TileSize);
        memcpy(dots, tiles.data(), tiles.size());
        memcpy(list, now, sizeof now);
    } else {
        memcpy(dots, own.dots.data(), own.dots.size());
        memcpy(list, own.list, sizeof own.list);
    }
    tileKinds(FirstTile, Tiles);
}
}
