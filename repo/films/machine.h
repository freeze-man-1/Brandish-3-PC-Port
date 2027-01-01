// What the programs around the game (menu, films) need from outside: memory, the picture, the time that passes,
// and the services of the resident program. An emulated machine or a port without one can provide it.
#pragma once
#include "screen.h"

namespace films {

struct Registers { u16 ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0, bp = 0, ds = 0, es = 0; bool carry = false; bool zero = false; };

// Numbers of the resident services as the original counts them.
enum class Service : u16 {
    Run = 0,                 // ax: next program; does not come back
    LoadSoundDriver = 1,     // al
    StopSound = 2,
    PlaySong = 3,            // dx: name of the file
    LoadFile = 4,            // si in archive dx, to ax:di, at most cx bytes
    LoadUnpacked = 5,
    Unpack = 6,              // from Data::packed to Data::unpacked, both go on
    ReadFile = 7, WriteFile = 8, SaveGame = 9, DriveReady = 11, ReadGameOnDrive = 12, ReadFileOnDrive = 14, WriteFileOnDrive = 15,
    NameSave = 16, ErrorBox = 17,
};

class Skip {};                                                 // thrown by a machine when the player wants to see no more

class Machine {
public:
    explicit Machine(Screen &screen) : screen(screen) {}
    virtual ~Machine() = default;

    Screen &screen;
    bool maySkip = false;                                      // set while a film is running that can be left with Skip
    virtual u8 *memory() = 0;                                  // the first 640 KB
    virtual Registers service(Service, Registers) = 0;         // of the resident program; may take a while
    // What the menu asks of them.
    virtual void pictureOn() = 0;
    // The menu asks which drives there are: number in 31FA, one byte each from 31E0 (90h-9Fh floppy, bit 3: the 1.44 MB kind),
    // the one the game was started from in 31FB, its kind in 31FD, 3200 = 1 if it is no floppy, its directory in 32BE.
    virtual void findDrives() = 0;
    // Waits until something has changed: a frame has gone by, the pointer has moved, the music has gone on.
    virtual void idle() = 0;
    // Another language. True: it has been drawn, and places and addresses stand behind it.
    enum class Text { MenuLine, FilmLine, Page };
    virtual bool printed(Text, u16 /*text*/, u16 & /*at*/, u16 & /*argument*/) { return false; }
    virtual bool rolled(u16 & /*text*/, u16 /*at*/, u16 & /*width*/) { return false; }
    virtual bool subtitled(u16 /*text*/) { return false; }
    virtual bool letter(u16 & /*text*/, u8 &, u16 /*at*/) { return false; }        // the next one of a narration; false: the game's own at text
};

}
