// The services of BIOS.SYS that programs call with a number in BX: files, archives, saving, music, program changes.
// Plain C++ on the game's memory; everything outside of it comes from a Host.
#pragma once
#include "resident.h"
#include "unpack.h"

namespace resident {
// What the services need from the machine: DOS files, the clock, the sound driver, and waiting.
class Host {
public:
    struct Result { u16 value; bool error; };           // error: value is the DOS error number

    // The disk whose files the next names mean. needed: the game goes on only with that one; else it only looks whether it is there.
    virtual void useDisk(u8 disk, u8 drive, bool needed) = 0;
    virtual Result open(const char *path, bool write) = 0;
    virtual Result create(const char *path) = 0;
    virtual Result close(u16 file) = 0;
    virtual Result read(u16 file, u8 *to, u16 size) = 0;
    virtual Result write(u16 file, const u8 *from, u16 size) = 0;
    virtual Result seek(u16 file, u32 position) = 0;
    virtual Result remove(const char *path) = 0;
    virtual void transferArea(u8 *at) = 0;              // where find() leaves DOS' record, the name at +1Eh
    virtual Result find(const char *pattern, u16 attributes) = 0;
    virtual void clock(u8 bcd[6]) = 0;                  // year, month (high half) and weekday, day, hour, minute, second

    enum Driver { DriverStart = 0x1882, DriverStop = 0x1884, DriverPlay = 0x1886, DriverEnd = 0x1888 };
    virtual void driver(Driver) = 0;
    virtual void waitMusicStopped() = 0;                // until bit 0 of 2E40 is set
    virtual void errorBox(u16 dosError) = 0;            // tells the player and waits for him
    virtual void emptyText() = 0;                       // no letters above the picture
    virtual void missingMember(const char *name) = 0;   // prints it and leaves to DOS; does not come back
protected:
    ~Host() = default;
};


struct Start { u16 ax, bx, cx, dx; };                   // registers a program begins with

class Services {
public:
    // The data segment and the segment of the services themselves (their first words name the segments, the sound driver lies behind).
    Services(const Memory &m, Host &host, u16 data = DataSegment, u16 own = ServiceSegment) : m_(m), host_(host), ds_(data), own_(own), d_(m.at(data, 0)) {}

    // An archive is named by its disk's number, its name and a 0; a member by 13 bytes ("MAP00   .SDT", 0).
    Start runProgram(u8 number);                        // 1 UTY, 2 MAIN, 3 DEMO
    void startSound(u8 kind);
    void stopSound();
    void music(u16 archive, u8 number);
    bool loadUnpacked(Address to, u16 archive, u16 member, u16 size);     // size 0: all of it. false: not found and Quiet
    bool loadStored(Address to, u16 archive, u16 member, u16 size);
    void unpackNext();                                  // the next stream of the last member, behind the last one
    void readFile(Address to, u16 file);                // file: the disk's number and a name. SizeHigh:Size bytes
    void writeFile(Address from, u16 file);
    void writeMember(Address from, u16 archive, u16 member, u16 size);
    void removeFile(u16 file);
    bool checkDisk(u8 drive, u8 disk);
    bool loadFromDrive(Address to, u16 archive, u16 member, u16 size);    // from Drive, which has Disk in it
    void copyStates();                                  // SlotFrom to SlotTo, the maps that have been seen
    void readFromDrive(Address to, u16 name);
    void writeToDrive(Address from, u16 name);
    void removeFromDrive(u16 pattern, u16 attributes);

private:
    using Result = Host::Result;

    const Memory &m_;
    Host &host_;
    u16 ds_, own_;
    u8 *d_;

    u8 &b(u16 o) const { return d_[o]; }
    u16 w(u16 o) const { return m_.word(ds_, o); }
    void w(u16 o, u16 v) const { m_.word(ds_, o, v); }
    char *text(u16 o) const { return reinterpret_cast<char *>(d_ + o); }
    Address pair(u16 o) const { return {w(o), w(o + 2)}; }
    void pair(u16 o, Address a) const { w(o, a.segment); w(o + 2, a.offset); }
    void digits(u16 to, u8 number) const { b(to) = u8('0' + number / 10); b(to + 1) = u8('0' + number % 10); }

    const char *path(u16 name, u16 extension = 0) const;
    void tell(Result r) { host_.errorBox(r.value); }
    bool finish(Result last);                           // closes File; false: that or the last step failed, and the player knows
    void selectDisk(u8 disk);
    Address unpack(Address from, Address to);
    bool readIndex(u16 archive, u16 member);
    void readMember(u16 archive);
    void loadPacked(u16 archive);
    bool step(Result r) { if (r.error) tell(r); return !r.error; }
    void updateIndex(u16 archive, u16 member);
    u16 append(u16 index, u16 member);
    void stamp(u16 index, u16 entry);
    void writeData(u16 archive);
    Result seekEntry(u16 index, u16 entry) { return host_.seek(w(at::File), u32(m_.word(index, entry + 0x16)) << 16 | m_.word(index, entry + 0x14)); }
    bool findMap(u8 number, u16 index, u16 &entry) const;
    template <class Move> bool moveFile(Result opened, Address place, Move move);
    void stateName(u16 slot) const { b(at::NameOfStates + 6) = u8('0' + b(slot)); }
    void readStateIndex(u16 slot, u16 to);
    void readStates();
    void writeStates();
    void writeStateIndex();
    void requestFade(u8 speed) const;
};
}
