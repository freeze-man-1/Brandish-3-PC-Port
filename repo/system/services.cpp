#include "services.h"
#include "../machine/state.h"
#include <cstring>

namespace resident {

namespace {
constexpr u16 IndexSize = 0x8000, FirstEntry = 0x10, EntrySize = 0x20, NameSize = 13;
constexpr u16 Count = 9, Stored = 0x0D, Date = 0x12, Time = 0x10, Begin = 0x14, Length = 0x18, Paragraphs = 0x1A;     // in the index
constexpr u8 Maps = 60;
constexpr u16 StateRoom = 0x180, StatesFrom = 0x100, SecondIndex = 0x80;       // paragraphs behind Scratch
constexpr u16 AnyFile = 7;
unsigned twoDigits(u8 bcd) { return (bcd >> 4) * 10u + (bcd & 15); }
}

// ---- names and disks

const char *Services::path(u16 name, u16 extension) const {
    char *const p = text(at::Path);
    strcpy(p, text(at::Root));
    strcat(p, text(name));
    if (extension) strcat(p, text(extension));
    return p;
}

void Services::selectDisk(u8 disk) {
    b(at::WantedDisk) = disk;
    const u8 drive = b(at::WantedDrive) = b(u16(at::DriveOfDisk + disk));
    host_.useDisk(disk, drive, true);
    if (b(at::OneDrive) == 1) return;
    b(at::Root) = u8('A' + drive);
    b(at::DiskLabel + 5) = u8('0' + disk);
    host_.transferArea(d_ + at::Found);
    path(at::DiskLabel);
    while (!step(host_.find(text(at::Path), AnyFile))) {}
}

bool Services::checkDisk(u8 drive, u8 disk) {
    for (;;) {
        b(at::WantedDrive) = drive;
        b(at::WantedDisk) = disk;
        host_.useDisk(disk, drive, !b(at::Quiet));
        b(at::Root) = u8('A' + drive);
        b(at::Root + 3) = 0;
        b(at::DiskLabel + 5) = u8('0' + disk);
        host_.transferArea(d_ + at::Found);
        const Result r = host_.find(path(at::DiskLabel), AnyFile);
        if (!r.error) return true;
        if (b(at::Quiet)) { w(at::Failure, 2); return false; }
        tell(r);
    }
}

bool Services::finish(Result last) {
    const Result closed = host_.close(w(at::File));
    return step(last.error ? last : closed);
}

// ---- archives

bool Services::readIndex(u16 archive, u16 member) {
    const u16 index = w(at::BufferSegment);
    for (;;) {
        w(at::Failure, 0);
        const Result opened = host_.open(path(archive + 1, at::IndexExtension), false);
        if (opened.error) {
            if (b(at::Quiet)) { w(at::Failure, 1); return false; }
            tell(opened);
            continue;
        }
        w(at::File, opened.value);
        if (!finish(host_.read(opened.value, m_.at(index, 0), IndexSize))) continue;
        u16 entry = FirstEntry;
        for (u16 n = m_.word(index, Count); n; n--, entry += EntrySize) {
            if (memcmp(m_.at(index, entry), d_ + member, NameSize)) continue;
            w(at::MemberDate, m_.word(index, entry + Date));
            w(at::MemberTime, m_.word(index, entry + Time));
            w(at::MemberSize, m_.word(index, entry + Length));
            w(at::MemberEntry, entry);
            return true;
        }
        if (b(at::Quiet)) { w(at::Failure, 1); return false; }
        host_.missingMember(text(member));
    }
}

void Services::readMember(u16 archive) {
    const u16 index = w(at::BufferSegment), entry = w(at::MemberEntry);
    for (;;) {
        const Result opened = host_.open(path(archive + 1, at::DataExtension), false);
        if (!step(opened)) continue;
        w(at::File, opened.value);
        const u16 size = w(at::FileSize) ? w(at::FileSize) : m_.word(index, entry + Length);
        Result r = seekEntry(index, entry);
        if (!r.error) r = host_.read(opened.value, m_.at(w(at::FileFrom), w(at::FileFrom + 2)), size);
        if (finish(r)) return;
    }
}

Address Services::unpack(Address from, Address to) {
    const Unpacked end = unpackStream(m_, from, to);
    pair(at::UnpackSegment, end.target);
    return end.source;
}

// The member is packed or not, as its entry says; packed ones come to PackedArea first.
void Services::loadPacked(u16 archive) {
    const Address to = pair(at::FileFrom), packed = pair(at::PackedArea);
    if (m_.byte(w(at::BufferSegment), w(at::MemberEntry) + Stored) == 0) { readMember(archive); return; }
    pair(at::FileFrom, packed);
    readMember(archive);
    pair(at::PackedSegment, unpack(pair(at::PackedArea), to));
}

bool Services::loadUnpacked(Address to, u16 archive, u16 member, u16 size) {
    pair(at::FileFrom, to);
    w(at::FileSizeHigh, 0);
    w(at::FileSize, size);
    selectDisk(b(archive));
    if (!readIndex(archive, member)) return false;
    loadPacked(archive);
    return true;
}

bool Services::loadStored(Address to, u16 archive, u16 member, u16 size) {
    pair(at::FileFrom, to);
    w(at::FileSizeHigh, 0);
    w(at::FileSize, size);
    selectDisk(b(archive));
    if (!readIndex(archive, member)) return false;
    readMember(archive);
    return true;
}

bool Services::loadFromDrive(Address to, u16 archive, u16 member, u16 size) {
    pair(at::FileFrom, to);
    w(at::FileSizeHigh, 0);
    w(at::FileSize, size);
    if (!checkDisk(b(at::WantedDrive), b(at::WantedDisk)) || !readIndex(archive, member)) return false;
    loadPacked(archive);
    return true;
}

void Services::unpackNext() { pair(at::PackedSegment, unpack(pair(at::PackedSegment), pair(at::UnpackSegment))); }

void Services::writeMember(Address from, u16 archive, u16 member, u16 size) {
    pair(at::FileFrom, from);
    w(at::FileSizeHigh, 0);
    w(at::FileSize, size);
    selectDisk(b(archive));
    updateIndex(archive, member);
    writeData(archive);
}

void Services::stamp(u16 index, u16 entry) {
    u8 *const now = d_ + at::ClockRead;
    host_.clock(now);
    const unsigned years = (twoDigits(now[0]) + 20) % 100;               // since 1980
    const unsigned date = years << 9 | (now[1] & 0xF0u) << 1 | twoDigits(now[2]);
    const unsigned time = twoDigits(now[3]) << 11 | twoDigits(now[4]) << 5 | twoDigits(now[5]) >> 1;
    m_.word(index, entry + Time, u16(time));
    m_.word(index, entry + Date, u16(date));
}

u16 Services::append(u16 index, u16 member) {
    const u16 count = m_.word(index, Count), last = u16(FirstEntry + (count - 1) * EntrySize), entry = last + EntrySize;
    memset(m_.at(index, entry), 0, EntrySize);
    memcpy(m_.at(index, entry), d_ + member, NameSize);
    m_.word(index, Count, count + 1);
    const u32 begin = (u32(m_.word(index, last + Begin + 2)) << 16 | m_.word(index, last + Begin)) + m_.word(index, last + Paragraphs) * 16u;
    m_.word(index, entry + Begin, u16(begin));
    m_.word(index, entry + Begin + 2, u16(begin >> 16));
    stamp(index, entry);
    m_.word(index, entry + Length, w(at::FileSize));
    m_.word(index, entry + Paragraphs, w(at::FileSize) >> 4);
    m_.byte(index, entry + Stored) = 0;
    return entry;
}

void Services::updateIndex(u16 archive, u16 member) {
    const u16 index = w(at::BufferSegment);
    u16 place;
    Result r;
    do {
        while (!step(r = host_.open(path(archive + 1, at::IndexExtension), true))) {}
        const u16 file = r.value;
        w(at::File, file);
        while (!step(host_.read(file, m_.at(index, 0), IndexSize))) {}
        u16 entry = FirstEntry, n = m_.word(index, Count);
        for (; n && memcmp(m_.at(index, entry), d_ + member, NameSize); n--) entry += EntrySize;
        if (n) stamp(index, entry); else entry = append(index, member);
        while (!step(host_.seek(file, 0)) || !step(host_.write(file, m_.at(index, 0), u16(m_.word(index, Count) * EntrySize + FirstEntry)))) {}
        place = entry;
    } while (!finish({}));
    w(at::MemberEntry, place);
}

void Services::writeData(u16 archive) {
    const u16 index = w(at::BufferSegment), entry = w(at::MemberEntry);
    Result r;
    do {
        while (!step(r = host_.open(path(archive + 1, at::DataExtension), true))) {}
        w(at::File, r.value);
        const u16 size = w(at::FileSize) ? w(at::FileSize) : m_.word(index, entry + Length);
        while (!step(seekEntry(index, entry)) || !step(host_.write(w(at::File), m_.at(w(at::FileFrom), w(at::FileFrom + 2)), size))) {}
    } while (!finish({}));
}

// ---- loose files

// Moves SizeHigh:Size bytes in pieces and counts them there again. false: failed, the player has been told.
template <class Move> bool Services::moveFile(Result opened, Address place, Move move) {
    constexpr u16 Piece = 0xC000;
    w(at::File, opened.value);
    pair(at::FileFrom, place);
    u32 left = u32(w(at::FileSizeHigh)) << 16 | w(at::FileSize), moved = 0;
    w(at::FileSizeHigh, 0);
    w(at::FileSize, 0);
    for (;;) {
        const u16 wanted = u16(left > Piece ? u32(Piece) : left);
        left -= wanted;
        const Result r = move(opened.value, m_.at(w(at::FileFrom), w(at::FileFrom + 2)), wanted);
        if (r.error) return finish(r);
        moved += r.value;
        w(at::FileSize, u16(moved));
        w(at::FileSizeHigh, u16(moved >> 16));
        w(at::FileFrom, w(at::FileFrom) + Piece / 16);
        if (!left || r.value != wanted) return finish({});
    }
}

void Services::readFile(Address to, u16 file) {
    for (;;) {
        pair(at::FileFrom, to);
        selectDisk(b(file));
        const Result r = host_.open(path(file + 1), false);
        if (r.error) { if (b(at::Quiet)) return; tell(r); continue; }
        if (moveFile(r, to, [this](u16 f, u8 *at, u16 n) { return host_.read(f, at, n); })) return;
    }
}

void Services::writeFile(Address from, u16 file) {
    for (;;) {
        pair(at::FileFrom, from);
        selectDisk(b(file));
        const Result r = host_.create(path(file + 1));
        if (r.error) { if (b(at::Quiet)) return; tell(r); continue; }
        if (moveFile(r, from, [this](u16 f, u8 *at, u16 n) { return host_.write(f, at, n); })) return;
    }
}

void Services::readFromDrive(Address to, u16 name) {
    for (;;) {
        pair(at::FileFrom, to);
        checkDisk(b(at::WantedDrive), b(at::WantedDisk));
        const Result r = host_.open(path(name + 1), false);
        if (r.error) { if (b(at::Quiet)) return; tell(r); continue; }
        if (moveFile(r, to, [this](u16 f, u8 *at, u16 n) { return host_.read(f, at, n); })) return;
    }
}

void Services::writeToDrive(Address from, u16 name) {
    for (;;) {
        pair(at::FileFrom, from);
        checkDisk(b(at::WantedDrive), b(at::WantedDisk));
        const Result r = host_.create(path(name + 1));
        if (r.error) { if (b(at::Quiet)) return; tell(r); continue; }
        if (moveFile(r, from, [this](u16 f, u8 *at, u16 n) { return host_.write(f, at, n); })) return;
    }
}

void Services::removeFile(u16 file) {
    for (;;) {
        selectDisk(b(file));
        const Result r = host_.remove(path(file + 1));
        if (!r.error || b(at::Quiet)) return;
        tell(r);
    }
}

void Services::removeFromDrive(u16 pattern, u16 attributes) {
    constexpr u16 NoFile = 2, NoMoreFiles = 0x12;
    for (;;) {
        checkDisk(b(at::WantedDrive), b(at::WantedDisk));
        const Result r = host_.find(path(pattern), attributes);
        if (r.error && (r.value == NoFile || r.value == NoMoreFiles)) return;
        if (step(r)) step(host_.remove(path(at::FoundName)));
    }
}

// ---- the states of the maps: one archive for each saved game

bool Services::findMap(u8 number, u16 index, u16 &entry) const {
    digits(at::MemberMap + 3, number);
    entry = FirstEntry;
    for (u16 n = m_.word(index, Count); n; n--, entry += EntrySize)
        if (!memcmp(m_.at(index, entry), d_ + at::MemberMap, NameSize)) return true;
    return false;
}

void Services::readStateIndex(u16 slot, u16 to) {
    stateName(slot);
    const Result opened = host_.open(path(at::NameOfStates, at::IndexExtension), false);
    if (!step(opened)) throw false;
    w(at::File, opened.value);
    if (!finish(host_.read(opened.value, m_.at(w(at::BufferSegment), to), 0x800))) throw false;
}

void Services::readStates() {
    const u16 index = w(at::BufferSegment);
    for (;;) {
        selectDisk(0);
        stateName(at::StateFrom);
        const Result opened = host_.open(path(at::NameOfStates, at::DataExtension), false);
        if (!step(opened)) continue;
        w(at::File, opened.value);
        u16 room = index + StatesFrom;
        Result r{};
        for (u8 map = 0; map < Maps && !r.error; map++) {
            if (!*state::now().find(d_, u16(at::MapsOnQuickDisk + map))) continue;
            u16 entry;
            if (!findMap(map, index, entry)) r = {map, true};
            else if (r = seekEntry(index, entry); !r.error) r = host_.read(opened.value, m_.at(room, 0), m_.word(index, entry + Length));
            if (!r.error) w(at::FirstDamaged, room += StateRoom);
        }
        if (finish(r)) return;
    }
}

void Services::writeStates() {
    const u16 index = w(at::BufferSegment) + SecondIndex;
    for (;;) {
        selectDisk(0);
        stateName(at::StateTo);
        const Result opened = host_.open(path(at::NameOfStates, at::DataExtension), true);
        if (!step(opened)) continue;
        w(at::File, opened.value);
        u16 room = w(at::BufferSegment) + StatesFrom;
        for (u8 map = 0; map < Maps; map++) {
            u16 entry;
            if (!*state::now().find(d_, u16(at::MapsOnQuickDisk + map))) continue;
            if (findMap(map, index, entry))
                while (!step(seekEntry(index, entry)) || !step(host_.write(opened.value, m_.at(room, 0), m_.word(index, entry + Length)))) {}
            room += StateRoom;
        }
        if (finish({})) return;
    }
}

void Services::writeStateIndex() {
    const u16 index = w(at::BufferSegment), second = index + SecondIndex;
    for (u8 map = 0; map < Maps; map++) {
        u16 from, to;
        if (!*state::now().find(d_, u16(at::MapsOnQuickDisk + map))) continue;
        findMap(map, index, from);
        findMap(map, second, to);
        memcpy(m_.at(second, to), m_.at(index, from), EntrySize);
    }
    for (;;) {
        w(at::Failure, 0);
        selectDisk(0);
        stateName(at::StateTo);
        const Result made = host_.create(path(at::NameOfStates, at::IndexExtension));
        if (!step(made)) continue;
        w(at::File, made.value);
        if (finish(host_.write(made.value, m_.at(second, 0), u16(m_.word(second, Count) * EntrySize + FirstEntry)))) return;
    }
}

void Services::copyStates() {
    for (;;) {
        w(at::Failure, 0);
        selectDisk(0);
        try { readStateIndex(at::StateFrom, 0); readStateIndex(at::StateTo, SecondIndex * 16); break; } catch (bool) {}
    }
    readStates();
    writeStates();
    writeStateIndex();
}

// ---- programs

Start Services::runProgram(u8 number) {
    constexpr u8 TheGame = 2;
    state::now().keep(d_);          // the program that comes now finds it where the original left it
    const u16 program = m_.word(own_, 2), scratch = w(at::BufferSegment);
    loadStored({scratch, 0}, at::ArchiveMain, u16(at::Programs + ((number > 3 ? 3 : number) - 1) * NameSize), 0);
    unpack(unpack({w(at::BufferSegment), 0}, {program, 0}), {ds_, 0x6000});
    state::now().bring(d_);                    // the first values that the program has for it
    state::now().here = number == TheGame;
    host_.emptyText();
    return {m_.word(own_, 4), program, m_.word(own_, 0), m_.word(own_, 0x0A)};
}

// ---- music. The driver is another program (BGM0-3), loaded behind the services.

void Services::startSound(u8 kind) {
    constexpr u16 DriverAt = 0x1880;
    b(at::SoundDriver) = kind;
    u8 chip = b(at::SoundChip);
    if (chip) {
        const u8 held = b(at::Keys + 0x0C);
        if (held & 4) b(at::SoundDriver) = chip = 0;
        else if (held & 8) b(at::SoundDriver) = chip = 1;
        else if (kind != 3) b(at::SoundDriver) = chip = chip < kind ? chip : kind;
    }
    b(at::DriverLoaded) = chip;
    b(at::MusicNow) = 0xFF;
    b(at::DriverName + 3) = u8('0' + chip);
    loadUnpacked({own_, DriverAt}, at::ArchiveMain, at::DriverName, 0);
    host_.driver(Host::DriverStart);
}

void Services::stopSound() {
    host_.driver(Host::DriverStop);
    host_.driver(Host::DriverEnd);
    b(at::DriverLoaded) = 0xFF;
}

void Services::requestFade(u8 speed) const {
    if (b(at::FadeRequest)) return;
    b(at::FadeSpeed) = speed;
    if (!b(at::MusicState)) b(at::FadeRequest) = 1;
}

void Services::music(u16 archive, u8 number) {
    if (number == b(at::MusicNow)) {                     // that is playing already, unless it has been faded
        if (!b(at::MusicState)) {
            if (!b(at::FadeRequest)) return;
            host_.driver(Host::DriverStop);
        }
    } else {
        b(at::MusicNow) = number;
        requestFade(20);
        digits(at::MusicName + 6, number);
        loadUnpacked({w(at::PictureSegment), 0}, archive, at::MusicName, 0);
        host_.waitMusicStopped();
        host_.driver(Host::DriverStop);
        memcpy(d_ + w(at::MusicAt), m_.at(w(at::PictureSegment), 0), w(at::MusicWords) * 2u);
    }
    if (b(at::MusicWanted)) host_.driver(Host::DriverPlay);
}
}
