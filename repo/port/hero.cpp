#include "../machine/state.h"
#include "../machine/begins.h"
#include "hero.h"
#include "memory.h"
#include "who.h"
#include <algorithm>
#include <cstring>
#include <iterator>

namespace {
constexpr uint16_t Code = memory::CodeSegment, Data = memory::DataSegment;
constexpr uint16_t LoopHead = 0x13DA, LevelTable = 0xD711;
constexpr std::uint32_t LoopStart = 0xCE0B1EAC;
// the game's own drawing of life, magic, STR, INT, MGR, level and the bag
constexpr uint16_t Drawings[] = {0x339F, 0x33F2, 0x3409, 0x345F, 0x3478, 0x3491, 0x3951};
uint8_t *data() { return b3_ram(Data, 0); }
}

const std::vector<HeroValue> heroValues = {
    {"Life", "What is left now", memory::Life, 2, 1, 999, 1}, {"Life at most", "The next new level sets it anew", memory::MostLife, 2, 1, 999, 1},
    {"Magic", "What is left now", memory::Magic, 2, 0, 999, 1}, {"Magic at most", "The next new level sets it anew", memory::MostMagic, 2, 0, 999, 1},
    {"Strength (STR)", "1 to 99", memory::Strength, 1, 1, 99, 1}, {"Intellect (INT)", "1 to 99", memory::Intellect, 1, 1, 99, 1}, {"Resistance (MGR)", "1 to 99", memory::Resist, 1, 1, 99, 1},
    {"Level", "1 to 200. Life and magic at most follow the game's table", memory::Level, 1, 1, 200, 1}, {"Experience", "Hundredths of the way to the next level", memory::LevelPart, 1, 0, 99, 1},
    {"Gold", "In steps of 10", memory::Gold, 4, 0, 9999999, 10},
};
const std::vector<BagSlot> bagSlots = {
    {"Left hand", memory::LeftHand, true}, {"Body", memory::Body, true}, {"Right hand", memory::RightHand, true}, {"Magic", memory::MagicItem, true}, {"Other 1", memory::Charms, true}, {"Other 2", 0x854, true},
    {"Bag 1", memory::Bag, false}, {"Bag 2", 0x85C, false}, {"Bag 3", 0x860, false}, {"Bag 4", memory::BagBoxes, false}, {"Bag 5", 0x868, false}, {"Bag 6", 0x86C, false},
    {"Bag 7", 0x870, false}, {"Bag 8", 0x874, false}, {"Bag 9", 0x878, false}, {"Bag 10", 0x87C, false}, {"Bag 11", 0x880, false}, {"Bag 12", 0x884, false}, {"Bag 13", 0x888, false}, {"Bag 14", 0x88C, false}, {"Bag 15", 0x890, false},
};

bool HeroEditor::inGame() const {
    const auto d = [](uint16_t at) { return *state::now().find(data(), at); };
    return pc98::begins(b3_ram(Code, LoopHead), 8) == LoopStart && d(memory::HeroProgram) <= 10 && (d(memory::MostLife) || d(memory::MostLife + 1)) && !d(memory::Dying) && d(memory::Level) >= 1 && d(memory::Level) <= 200;
}
int HeroEditor::hero() const { return *state::now().find(data(), memory::HeroProgram); }
int HeroEditor::byte(uint16_t at) const { const auto w = wanted_.find(at); return w == wanted_.end() ? *state::now().find(data(), at) : w->second.after; }

void HeroEditor::write(uint16_t at, int value, int bytes) {
    for (int i = 0; i < bytes; i++) {
        const uint16_t a = uint16_t(at + i);
        const uint8_t now = *state::now().find(data(), a), next = uint8_t(value >> 8 * i);
        const auto w = wanted_.find(a);
        if (w != wanted_.end()) w->second.after = next; else if (now != next) wanted_[a] = {now, next};
    }
    asks_ = this;
}

int HeroEditor::get(const HeroValue &v) const {
    int n = byte(v.at);
    for (int i = 1; i < v.bytes; i++) n |= byte(uint16_t(v.at + i)) << 8 * i;
    return n * v.times;
}
void HeroEditor::set(const HeroValue &v, int shown) {
    const int n = std::clamp(shown / v.times, v.low, v.high);
    write(v.at, n, v.bytes);
    const uint8_t *row = b3_ram(Code, uint16_t(LevelTable + 4 * (byte(memory::Level) - 1)));
    if (v.at == memory::Level) { write(memory::MostLife, row[0] | row[1] << 8, 2); write(memory::MostMagic, row[2] | row[3] << 8, 2); }
    // never more than the most; whoever raises one raises the other
    if (v.at == memory::Life && word(memory::MostLife) < n) write(memory::MostLife, n, 2);
    if (v.at == memory::Magic && word(memory::MostMagic) < n) write(memory::MostMagic, n, 2);
    if (word(memory::Life) > word(memory::MostLife)) write(memory::Life, word(memory::MostLife), 2);
    if (word(memory::Magic) > word(memory::MostMagic)) write(memory::Magic, word(memory::MostMagic), 2);
}
void HeroEditor::setSlot(const BagSlot &s, int item, int uses, int bonus) {
    if (item == 0xFF) return write(s.at, 0xFFFF, 4);          // as the game leaves an empty place
    write(s.at, item | uses << 8 | bonus << 16 | std::max(uses, 1) << 24, 4);
}

// The game itself goes to the drawings, with the head of the loop as the place they return to, so that this comes
// again for the next one.
int HeroEditor::loopBegins(void *self) {
    auto &e = *static_cast<HeroEditor *>(self);
    if (b3_get(B3_SS) != Data || b3_get(B3_DS) != Data) return B3_NOTMINE;
    if (!e.wanted_.empty()) { e.carryOut(); e.drawing_ = 0; }
    if (e.drawing_ >= std::size(Drawings)) return B3_NOTMINE;
    const uint16_t sp = uint16_t(b3_get(B3_SP) - 2);
    b3_ww(Data, sp, LoopHead);
    b3_set(B3_SP, sp);
    b3_set(B3_IP, Drawings[e.drawing_++]);
    return B3_JUMPED;
}

void HeroEditor::carryOut() {
    uint8_t *const d = data();
    bool bag = false;
    // Values that belong together change together, or not at all if the game has changed one of them since the menu showed it.
    auto group = [](uint16_t at) -> unsigned { return at >= memory::LeftHand && at < memory::Boxes ? at & ~3u : at >= memory::Life && at < memory::Life + 4 ? memory::Life : at >= memory::Magic && at < memory::Magic + 4 ? memory::Magic : at >= 0x96E && at < 0x972 ? 0x96E : at; };
    for (auto w = wanted_.begin(); w != wanted_.end();) {
        const unsigned g = group(w->first);
        auto end = w;
        bool same = true;
        for (; end != wanted_.end() && group(end->first) == g; ++end) same = same && *state::now().find(d, end->first) == end->second.before;
        if (g == memory::Life || g == memory::Magic) same = true;             // they move by themselves (healing, poison)
        if (same) for (auto i = w; i != end; ++i) *state::now().find(d, i->first) = i->second.after;
        else { char t[48]; snprintf(t, sizeof t, "%04X", g); lost += (lost.empty() ? "" : " ") + std::string(t); }
        bag = bag || (g >= memory::LeftHand && g < memory::Boxes);
        w = end;
    }
    wanted_.clear();
    if (bag) state::now().course.equipmentChanged = 1;         // the game works out the powers and draws the bag
}
bool cheatsAt(uint16_t at, Take take, void *to) {
    HeroEditor *const e = at == LoopHead ? HeroEditor::asks_ : nullptr;
    return e && (!e->wanted_.empty() || e->drawing_ < std::size(Drawings)) && pc98::begins(b3_ram(Code, LoopHead), 8) == LoopStart && take({HeroEditor::loopBegins, e}, to);
}
