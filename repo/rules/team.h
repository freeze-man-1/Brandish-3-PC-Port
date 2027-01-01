// Only for a front end that lets the player change between the four heroes on the way. The one who walks is the hero of the rules, as ever; the
// others wait here with what is their own: life, magic, strengths, and what they wear. Bag, boxes, gold and the map belong to all.
// The story stays the one of the hero that the game was begun with: the programs of the maps ask for him.
#pragma once
#include "rules.h"
#include "../machine/state.h"
#include <map>
#include <string>

namespace rules::team {
constexpr int Heroes = 4, Worn = 6;
#pragma pack(push, 1)
struct Member {
    u8 here = 0;                               // he has been on the way before
    state::Creature body{};                    // of it only what is his own, see bodyOf() in team.cpp
    state::Thing worn[Worn]{};
    state::Growth owed{};
    u8 times[8]{}, cures[3]{};
};
#pragma pack(pop)
struct Team {
    bool started = false;                      // somebody has changed places in this game
    u8 story = 0;
    Member waiting[Heroes];
};
inline Team now;

inline u8 whose(u8 program) { return now.started && program < Heroes ? now.story : program; }     // whose story it is

inline int wanted = -1;                        // the player's wish, until the hero listens
enum class Answer : u8 { None, Done, NotHere, NotNow };
inline Answer answer = Answer::None;
bool change(Game &);                           // does what is wanted; false: nothing was

// How they look: 0 as they are, 4 to 10 like one of the seven other characters.
constexpr int Forms = 11;
inline u8 costume[Heroes]{};
inline u8 look(u8 program) { return u8(program < Heroes ? program | costume[program] << 4 : program); }

// The things of the four are of the same kinds, as the game itself knows: at the beginning it puts others for the hero in place of all that lies about.
inline u8 same[Heroes][0x1F][2]{};             // from the title menu: what it becomes, and how good that is
inline bool sameKnown = false;
bool fit(const Game &, Slot &);                // what this hero cannot use becomes what he has instead of it. false: it stays what it is
Slot *carried(Game &, u8 item);                // by one of those who wait, or what it has become

std::string written();                         // for a saved game, empty: nobody has changed places
bool read(const std::string &);                // false: damaged; nobody waits then
// The game's own saves have no room for them. Their hero record has two bytes that nobody uses: the number under which those who wait are kept.
inline std::map<u16, std::string> kept;
u16 keep();                                    // 0: nobody waits
void bring(u16 number);
}
