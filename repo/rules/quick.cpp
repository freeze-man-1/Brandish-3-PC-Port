#include "quick.h"
#include "places.h"
#include "team.h"
#include <algorithm>
#include <utility>

namespace rules::quick {
namespace {
constexpr u8 LastWeapon = 8, FirstArmour = 9, LastArmour_ = 12, Shield = 13, Scroll = 14, MagicOrRing = 15, Thing = 17, ChestShut = 0x21, ChestOpen = 0x22, ForMagic = 4, ForCharm = 8;
enum { Left, Body, Right, Magic, Charm, OtherCharm };
Slot &at(Game &g, int place) { return (&g.leftHand)[place]; }
const Slot &at(const Game &g, int place) { return (&g.leftHand)[place]; }
struct Before {                               // all as it was, if it does not fit
    Slot slots[All];
    explicit Before(const Game &g) { for (int i = 0; i < All; i++) slots[i] = at(g, i); }
    void back(Game &g) const { for (int i = 0; i < All; i++) at(g, i) = slots[i]; updateEquipment(g); }
};
}

int freePlace(const Game &g) {
    for (int i = Worn; i < All; i++) if (at(g, i).empty()) return i;
    return -1;
}
int placeFor(const Game &g, u8 item) {
    Slot like{u8(item & 0x7F), 0, 0, 0};
    if (g.items[like.item].category <= Shield) team::fit(g, like);         // a shield is a charm for some of them
    const ItemType &t = g.items[like.item];
    if (t.category <= LastWeapon) return Right;
    if (t.category >= FirstArmour && t.category <= LastArmour_) return Body;
    if (t.category == Shield) return Left;
    if (t.category == Scroll || t.flags & ForMagic) return Magic;
    if (t.flags & ForCharm) return g.charms[0].empty() || !g.charms[1].empty() ? Charm : OtherCharm;
    return -1;
}
Do doing(const Game &g, u8 item) {
    const ItemType &t = g.items[item & 0x7F];
    if (t.category <= Scroll || (t.category == Thing && t.flags & ForCharm)) return Do::Wear;
    return Do::Use;
}

bool wear(Game &g, int from) {
    if (from < Worn || from >= All || at(g, from).empty()) return false;
    const int to = placeFor(g, at(g, from).item);
    if (to < 0) return false;
    const Before before(g);
    std::swap(at(g, from), at(g, to));
    if (updateEquipment(g)) return true;
    if (to == Right || to == Left) {          // perhaps with the other hand empty
        Slot &other = at(g, to == Right ? Left : Right);
        const int room = freePlace(g);
        if (!other.empty() && room >= 0) {
            std::swap(other, at(g, room));
            if (updateEquipment(g)) return true;
        }
    }
    before.back(g);
    return false;
}
bool takeOff(Game &g, int from) {
    const int room = freePlace(g);
    if (from < 0 || from >= Worn || room < 0 || at(g, from).empty()) return false;
    const Before before(g);
    std::swap(at(g, from), at(g, room));
    if (updateEquipment(g)) return true;
    before.back(g);
    return false;
}

Hits tryBlows(Game &g, const Creature &like, int side) {
    constexpr int Times = 48, Longest = 40, Middle = 16;
    constexpr u16 Plenty = 60000;
    Creature hero = g.hero, other = like;
    hero.place = hero.target = {Middle * 4, Middle * 4};
    hero.facing = 0;
    hero.action &= 0xC0;
    hero.state &= ~(Posing | Guarding | WasHit | HitHard | Frozen);
    hero.condition = 0;
    hero.flags &= ~Free;
    const u8 floor = g.ground[cellOf(g.hero.place)];
    for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) g.ground[(Middle + x) * 32 + Middle + y] = floor;
    for (int i = 1; i < 48; i++) g.creatures[i].flags |= Free;
    if (!squareAhead(g, hero, 0, other.place)) return {};
    other.target = other.place;
    other.facing = u8(-side & 3);
    other.action &= 0xC0;
    other.picture = 0;
    other.state &= ~(Posing | Guarding | WasHit | HitHard);
    other.flags &= ~(Free | Object);
    const Before things(g);
    const u16 luck = g.random;
    Creature &victim = g.creatures[1];
    Hits hits;
    for (int i = 0; i < Times; i++) {
        things.back(g);
        g.hero = hero;
        victim = other;
        victim.life = victim.lifeMax = Plenty;
        for (int e = 0; e < 16; e++) g.effects[e].flags |= Free;
        g.random = u16(luck + i * 0x9E37) | 1;
        g.button = 1;
        g.fury = g.equipmentChanged = 0;
        g.swingExtra = 0;
        lookAhead(g, g.hero);
        startAttack(g, g.hero);
        for (int f = 0; f < Longest && rules::doing(g.hero) == Striking; f++) {
            const u16 before = victim.life;
            blowFrame(g);
            victim.state &= ~(WasHit | HitHard);
            if (victim.life >= before) continue;
            const u16 lost = before - victim.life;
            hits.least = hits.any() ? std::min(hits.least, lost) : lost;
            hits.most = std::max(hits.most, lost);
        }
    }
    return hits;
}

bool work(Game &g) {
    const Wish w = std::exchange(wish, {});
    if (w.what == Do::Nothing || w.place >= All || at(g, w.place).empty() || at(g, w.place).item != w.item) return false;
    if (w.what == Do::Use) {
        answer = Answer::Done;
        useSlot(g, at(g, w.place));
        return true;
    }
    const auto chest = [&] { lookAhead(g, g.hero); return u8(g.aheadTile >> 8); };
    if (w.what == Do::IntoChest && chest() != ChestOpen) return false;
    if (w.what == Do::OpenAndPut && w.place >= Worn && !g.aheadItem && !g.aheadThing && chest() == ChestShut) {
        takeFront(g, Pointer{});              // as his hand does it, and what lies in it is his
        answer = chest() == ChestOpen ? Answer::Opened : Answer::Done;
        return true;
    }
    if (w.what >= Do::PutDown) {              // before his feet, or into the open chest there
        answer = Answer::Done;
        if (w.place >= Worn) putDown(g, at(g, w.place));
        return true;
    }
    if (w.what == Do::TakeOff && freePlace(g) < 0) answer = Answer::NoRoom;
    else answer = (w.what == Do::Wear ? wear(g, w.place) : takeOff(g, w.place)) ? Answer::Done : Answer::Refused;
    if (answer != Answer::Done) playSound(g, 0x24, 0);
    refreshEquipment(g);
    g.out->drawInventory();
    return true;
}
}
