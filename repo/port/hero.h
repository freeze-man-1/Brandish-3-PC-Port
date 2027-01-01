// Changes the hero of the running game (cheating). What the menu wants is kept until the game's main loop begins its next
// round: then nothing of the game is half done, and the changed values can be drawn by the game itself.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct HeroValue { const char *label, *help; uint16_t at; int bytes, low, high, times; };   // times: shown = stored * times
extern const std::vector<HeroValue> heroValues;

struct BagSlot { const char *label; uint16_t at; bool worn; };       // item, uses, bonus, uses at the last repair
extern const std::vector<BagSlot> bagSlots;

class HeroEditor {
public:
    bool inGame() const;                      // is there a hero to change?
    int hero() const;                         // program: 0 to 3 the four heroes, 4 to 10 what they can turn into
    int get(const HeroValue &) const;
    void set(const HeroValue &, int shown);
    int slotByte(const BagSlot &s, int i) const { return byte(uint16_t(s.at + i)); }
    void setSlot(const BagSlot &, int item, int uses, int bonus);     // item 255: empty
    bool waiting() const { return !wanted_.empty(); }
    void forget() { wanted_.clear(); drawing_ = 99; }        // another state has been loaded
    std::string lost;                         // what could not be done because the game had changed it meanwhile
private:
    struct Change { uint8_t before, after; };
    std::map<uint16_t, Change> wanted_;
    std::size_t drawing_ = 99;                // the next one, none if past the last
    int byte(uint16_t at) const;
    void write(uint16_t at, int value, int bytes);
    int word(uint16_t at) const { return byte(at) | byte(uint16_t(at + 1)) << 8; }
    static int loopBegins(void *self);
    static inline HeroEditor *asks_ = nullptr;
    friend bool cheatsAt(uint16_t, bool (*)(struct Who, void *), void *);
    void carryOut();
};
