// The menu's part for the game's own saved games.
#include "menu.h"
#include <initializer_list>

namespace films {

namespace {
constexpr u16 StateSize = 0x400, StateName = 0x6E6D;
constexpr u16 MapStates = 0x33DA;
constexpr u16 OwnDirectory = 0x32BE;
}

// The sum is mixed from the state itself and kept in it, with 5555h in its place meanwhile.
u16 Menu::checksum(u16 at) {
    Word &kept = d.word(u16(at + 0x168)), &seed = d.word(places.random);
    const u16 before = kept, oldSeed = seed;
    kept = 0x5555;
    u16 mixed = 0x48B3, sum = 0, key = 0x7654;
    for (int i = 0; i < 0x200; i++, key -= 0x4D) {
        const u16 v = d.word(u16(at + i * 2));
        mixed ^= v;
        sum += u16(v ^ key);
    }
    seed = mixed;
    const u16 result = u16(random() ^ sum);
    seed = oldSeed;
    kept = before;
    return result;
}

void Menu::loadState(u8 number) {
    for (;;) {
        d.byte(memory::ArchiveOfStates + 7) = u8('0' + number);
        service(Service::LoadFile, {.ax = DataSegment, .cx = StateSize, .dx = memory::ArchiveOfStates, .si = StateName, .di = memory::HeroRecord});
        if (quiet || d.word(memory::HeroRecord + 0x168) == checksum(memory::HeroRecord)) return;
        service(Service::ErrorBox, {.ax = 0xFFFF});
    }
}
void Menu::saveState(u8 number) {
    d.word(memory::HeroRecord + 0x16A) = random();
    d.word(memory::HeroRecord + 0x168) = checksum(memory::HeroRecord);
    d.byte(memory::ArchiveOfStates + 7) = u8('0' + number);
    service(Service::SaveGame, {.ax = DataSegment, .cx = StateSize, .dx = memory::ArchiveOfStates, .si = StateName, .di = memory::HeroRecord});
}

void Menu::ownDirectory() {                        // the resident program changes it when it works on another drive
    for (u16 i = 0; (d.byte(u16(memory::Root + i)) = d.byte(u16(OwnDirectory + i))); i++) {}
}

void Menu::readMaps(u16 name) {
    d.word(memory::FileSizeHigh) = 0xFFFF;
    d.word(memory::FileSize) = 0;
    d.byte(u16(name + 7)) = u8('0' + d.byte(memory::StateFrom));
    service(Service::ReadFile, {.ax = d.picture, .dx = name, .di = 0});
}
void Menu::writeMaps(u16 name) {
    d.byte(u16(name + 7)) = u8('0' + d.byte(memory::StateTo));
    service(Service::WriteFile, {.ax = d.picture, .cx = d.word(memory::FileSize), .dx = name, .di = 0, .bp = d.word(memory::FileSizeHigh)});
}

// The files of the hero go to the user disk; what was there of another one is deleted first.
void Menu::toUserDisk() {
    const u8 user = d.byte(0x6F0B), kind = d.byte(0x6F0D);
    d.byte(memory::WantedDrive) = user;
    d.byte(memory::WantedDisk) = kind;
    service(Service::NameSave, {.cx = 0, .dx = 0x6E7A});
    ownDirectory();
    if (d.hero == NoHero) return;
    const u8 letter = d.hero > 9 ? 'A' : u8('0' + d.hero);
    d.byte(0x6E8B) = d.byte(0x6E98) = letter;
    d.byte(0x6E84) = d.byte(0x6E91) = d.byte(0x6F0C);
    for (u16 name : {0x6E84, 0x6E91}) {
        d.word(memory::FileSizeHigh) = d.word(memory::FileSize) = 0xFFFF;
        service(Service::ReadFile, {.ax = d.picture, .dx = name, .di = 0});
        d.byte(memory::WantedDrive) = user;
        d.byte(memory::WantedDisk) = kind;
        service(Service::WriteFileOnDrive, {.ax = d.picture, .cx = d.word(memory::FileSize), .dx = name, .di = 0, .bp = d.word(memory::FileSizeHigh)});
        ownDirectory();
    }
}

// A new game: the maps as they are at the start, with words that fit the hero.
void Menu::prepareMaps() {
    if (d.hero < 1 || d.hero > 3) return;
    readMaps(MapStates);
    changeTexts();
    writeMaps(MapStates);
}
void Menu::changeTexts() {
    const u16 table = d.word(u16(0x8240 + d.hero * 2));
    u8 *map = segment(u16(d.picture + 0x40));
    for (int n = 0; n < 59; n++, map += 0x1800) {
        u8 *thing = map + 0x872;
        for (int i = 0; i < 48; i++, thing += 6) {
            u8 what = thing[0];
            if (what > 0x1E) continue;
            const bool worn = what >= 0x13;        // these know how good they are
            if (worn && what <= 0x18 && thing[2]) what = u8(what + (thing[2] & 15) - 1);
            const u16 entry = u16(table + (what & 0x7F) * 2);
            thing[0] = d.byte(entry);
            if (worn) thing[2] = u8((thing[2] & 0xF0) | d.byte(u16(entry + 1)));
        }
    }
}
}
