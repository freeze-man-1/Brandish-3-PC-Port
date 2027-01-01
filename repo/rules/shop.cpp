// The shops: prices, buying and selling, repairs, and the store room every shop keeps for the hero.
#include "../machine/memory.h"
#include "places.h"

namespace rules {
namespace {
// what the shopkeeper says
enum Line : u8 {
    Offer = 0x03, Thanks = 0x04, TooPoor = 0x05, NoRoom = 0x06, Stored = 0x0A, WillNotStore = 0x0B, StoreFull = 0x0C, StorageFee = 0x0D, Returned = 0x0E,
    ReclaimFee = 0x10, Reclaimed = 0x11, NeedsNoRepair = 0x14, RepairPrice = 0x15, SharpeningNow = 0x16, Done = 0x17, HammeringNow = 0x1A, EngravingNow = 0x1E, AsYouLike = 0x1F,
};
enum : u8 { PerPiece = 0xFF, Endless = 0x7F };              // durability, uses
constexpr u8 LastWeapon = 8, LastArmourWithGrades = 0x3B, GradedCharm = 0x54, NotForStore = 0xA0, Engraved = 0x10;
constexpr u32 EngravingPrice = 1000, FullPurse = 9999999;

bool canPay(const Game &g) { return g.gold >= g.shop.price; }
void pay(Game &g) { g.gold -= g.shop.price; }
bool agrees(Game &g) { const bool yes = g.out->ask(memory::ShelfText) != 2; g.out->shopSays(0); return yes; }

Slot *freeSlot(Game &g) {
    Slot *s = &g.leftHand + 6, *end = s + 15;
    if (g.shop.openBox) s += 3;               // the bag shows the box and its twelve places
    while (s < end && !s->empty()) s++;
    return s < end ? s : nullptr;
}

void closeGaps(Slot *shelf, int size, u8 &count) {
    count = 0;
    for (int i = 0; i < size; i++) if (!(shelf[i].bonus == 0xFF && shelf[i].extra == 0xFF)) shelf[count++] = shelf[i];
    for (int i = count; i < size; i++) shelf[i].clear();
}

void showShelf(Game &g, u8 count) { g.shop.shown = count; g.out->drawShelf(); }
}

// Armour of a better grade has its own price; the first grade is ordinary.
u32 unitPrice(const Game &g, u8 item, u8 bonus) {
    const ItemType &t = g.items[item];
    if (bonus && t.category > LastWeapon) {
        if (item == GradedCharm) return g.gradePrices[bonus];
        if (item <= LastArmourWithGrades && (bonus & 15) != 1) return g.gradePrices[item];
    }
    return t.price | t.priceHigh << 16;
}

void buyingPrice(Game &g, const Slot &s) {
    g.shop.price = unitPrice(g, s.item, s.bonus) * (g.items[s.item].durability == PerPiece ? 1 : s.uses);
}

// Three quarters of what it costs, by the uses left.
void sellingPrice(Game &g, const Slot &s) {
    u32 value = unitPrice(g, s.item, s.bonus);
    if (g.items[s.item].durability != PerPiece) value *= s.uses == Endless ? 1 : s.uses;
    const u32 half = (value + 1) >> 1;
    g.shop.price = half + (half >> 1);
}

void sell(Game &g, Slot &s) {
    if (s.empty()) return;
    s.clear();
    g.out->shopSays(Thanks);
    g.gold = g.gold + g.shop.price > FullPurse ? FullPurse : g.gold + g.shop.price;
    refreshEquipment(g);
    g.out->drawInventory();
    g.out->drawPurse();
}

void buy(Game &g, const Slot &wanted) {
    if (!canPay(g)) return g.out->shopSays(TooPoor);
    Slot *s = freeSlot(g);
    if (!s) return g.out->shopSays(NoRoom);
    *s = wanted;
    g.out->shopSays(Thanks);
    pay(g);
    g.out->drawInventory();
    g.out->drawPurse();
}

// ---- the smith

// Up to five uses more than after the last repair, a hundred at the most, an eighth cheaper than new ones.
bool repairPrice(Game &g, const Slot &s) {
    g.shop.usesBefore = s.uses;
    if (s.extra <= s.uses) return false;
    const u8 upTo = u8(s.extra + 5) <= 100 ? s.extra + 5 : 100;
    g.shop.newUses = upTo - s.uses;
    const u32 price = unitPrice(g, s.item, s.bonus) * g.shop.newUses;
    g.shop.price = price - (price >> 3);
    return true;
}

namespace {
bool agreedAndPaid(Game &g, u8 line, u8 work) {
    g.out->shopSays(line);
    if (!agrees(g)) { g.out->shopSays(AsYouLike); return false; }
    if (!canPay(g)) { g.out->shopSays(TooPoor); return false; }
    g.out->shopSays(work);
    g.out->waitClick();
    return true;
}
void finishWork(Game &g) {
    updateEquipment(g);
    g.out->drawInventory();
    g.out->drawPurse();
    g.out->shopSays(Done);
}
}

// Every four uses added make it better by one, up to ten. A weapon that is better already stays as it is.
void repair(Game &g, Slot &s, bool armour) {
    if (!repairPrice(g, s)) return g.out->shopSays(NeedsNoRepair);
    if (!agreedAndPaid(g, RepairPrice, armour ? HammeringNow : SharpeningNow)) return;
    s.uses = s.extra = s.uses + g.shop.newUses;
    u8 grade = s.bonus & 15;
    if (armour || grade < 10) grade = grade + g.shop.newUses / 4 > 10 ? 10 : grade + g.shop.newUses / 4;
    s.bonus = (s.bonus & 0xF0) | grade;
    pay(g);
    finishWork(g);
}

void engrave(Game &g, Slot &s) {
    g.shop.price = EngravingPrice;
    if (!agreedAndPaid(g, Offer, EngravingNow)) return;
    s.bonus |= Engraved;
    pay(g);
    // Its picture is to be drawn anew. The original halves the distance once too often and marks another place.
    *reinterpret_cast<u16 *>(g.shop.shownBag + (g.address(&s) - g.address(&g.leftHand)) / 2) = 0xFFFE;
    finishWork(g);
}

// ---- the store room. All shops share one list; each entry knows the shop where it lies.

void openStore(Game &g, u8 shop) {
    Shop &p = g.shop;
    for (int i = 0; i < 0xEC; i++) p.shelves[i] = 0xFF;
    p.storedHere = p.storedElsewhere = 0;
    for (int i = 0; i < p.storeCount; i++) {
        const u8 owner = p.storeOwners[i];
        if (owner == shop) p.here[p.storedHere++] = p.store[i];
        else if (owner != 0xFF) { p.elsewhereOwners[p.storedElsewhere] = owner; p.elsewhere[p.storedElsewhere++] = p.store[i]; }
    }
}
void closeStore(Game &g, u8 shop) {
    Shop &p = g.shop;
    p.storeCount = 0;
    auto put = [&](const Slot &s, u8 owner) { p.storeOwners[p.storeCount] = owner; p.store[p.storeCount++] = s; };
    for (int i = 0; i < p.storedHere; i++) put(p.here[i], shop);
    for (int i = 0; i < p.storedElsewhere; i++) put(p.elsewhere[i], p.elsewhereOwners[i]);
}
void tidyStore(Game &g) {
    closeGaps(g.shop.here, 10, g.shop.storedHere);
    closeGaps(g.shop.elsewhere, 20, g.shop.storedElsewhere);
}

void deposit(Game &g, Slot &s) {
    Shop &p = g.shop;
    if (g.items[s.item].flags & NotForStore) return g.out->shopSays(WillNotStore);
    p.here[p.storedHere] = s;
    s.clear();
    showShelf(g, ++p.storedHere);
    g.out->drawInventory();
    g.out->shopSays(Stored);
}

// Ten for what lies here; two hundred for what another shop has to send.
void storageFee(Game &g, const Slot &s) {
    if (g.shop.mode == 1) g.shop.price = 10;
    else if (g.shop.mode == 2) g.shop.price = 200;
    else buyingPrice(g, s);
}

void withdraw(Game &g, Slot &s) {
    Slot *to = freeSlot(g);
    if (!to) return g.out->shopSays(NoRoom);
    storageFee(g, s);
    g.out->shopSays(StorageFee);
    if (!agrees(g)) return;
    if (!canPay(g)) return g.out->shopSays(TooPoor);
    pay(g);
    *to = s;
    s.clear();
    g.out->stage(Stage::HidePointer, 0, 0);
    g.out->unmarkShelf();
    tidyStore(g);
    showShelf(g, g.shop.storedHere);
    g.out->drawInventory();
    g.out->drawPurse();
    g.out->stage(Stage::ShowPointer, 0, 0);
    g.out->shopSays(Returned);
}

// It is laid down outside the shop.
void reclaim(Game &g, Slot &s) {
    storageFee(g, s);
    g.out->shopSays(ReclaimFee);
    if (!agrees(g)) return;
    if (!canPay(g)) return g.out->shopSays(TooPoor);
    pay(g);
    GroundItem &i = groundPlace(g);
    i.slot = s;
    i.slot.item &= 0x7F;
    s.clear();
    i.place = g.shop.outside;
    g.out->stage(Stage::HidePointer, 0, 0);
    g.out->unmarkShelf();
    g.shop.shownHere = g.shop.shownElsewhere = 0xFE;
    tidyStore(g);
    showShelf(g, g.shop.storedElsewhere);
    g.out->drawPurse();
    g.out->stage(Stage::ShowPointer, 0, 0);
    g.out->shopSays(Reclaimed);
}

// ---- the healer: fills up the stock of cures, which gets room for one more each time, and heals for nothing

namespace {
enum HealerLine : u8 { NothingMissing = 0x01, CureOffer = 0x02, Finished = 0x05, Another = 0x06, NoMoney = 0x07, HealOffer = 0x09, CureQuestion = 0x0A, YouAreWell = 0x0B };
constexpr u16 HealerQuestion = 0x754C;
constexpr u8 CurePrice = 20, MostCures = 20;
void finished(Game &g) { g.out->shopSays(Finished); playSound(g, 0x30, 5); }
bool agreesToHealer(Game &g) {
    const bool yes = g.out->ask(HealerQuestion) != 2;
    g.out->shopSays(0);
    if (!yes) g.out->shopSays(Another);
    return yes;
}
}

void refillCures(Game &g, Cure kind) {
    u8 &stock = kind == Cure::Silence ? g.silenceCures : kind == Cure::Poison ? g.poisonCures : g.blindCures;
    u8 &room = *(&stock + 1);                 // how many there were after the last visit
    u8 wanted = room - stock, total = room;
    if (!wanted) return g.out->shopSays(NothingMissing);
    if (total + 1 <= MostCures) wanted++, total++;
    else total = MostCures;
    g.shop.newUses = total;
    g.shop.price = wanted * CurePrice;
    g.out->shopSays(CureOffer + int(kind));
    g.out->waitClick();
    g.out->shopSays(CureQuestion);
    if (!agreesToHealer(g)) return;
    if (!canPay(g)) return g.out->shopSays(NoMoney);
    pay(g);
    g.out->drawPurse();
    stock = room = g.shop.newUses;
    u8 &timer = kind == Cure::Silence ? g.silenceTime : kind == Cure::Poison ? g.poisonTime : g.blindTime;
    g.hero.condition &= ~(kind == Cure::Silence ? Silenced : kind == Cure::Poison ? Poisoned : Blind);
    timer = 0;
    finished(g);
}

void healAll(Game &g) {
    Creature &h = g.hero;
    if (h.life == h.lifeMax && h.magic == h.magicMax) return g.out->shopSays(YouAreWell);
    g.out->shopSays(HealOffer);
    if (!agreesToHealer(g)) return;
    h.life = h.lifeMax;
    h.magic = h.magicMax;
    finished(g);
}
}
