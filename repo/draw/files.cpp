// What comes from the files and goes back (a number of a disk only tells which of them): the hero, the state of each map, programs, pictures. The files themselves are read, written,
// packed and unpacked by the resident services; a request names a record {disk, name of the archive} and a record {name of the member}.
#include "../rules/ownfloor.h"
#include "painter.h"
#include "../rules/team.h"
#include "../system/filestore.h"
#include <cstring>

namespace draw {
namespace {
enum : u16 {
    HeroSize = 0x0400,
    NameEffect = 0x60F0,
};
enum Service : u16 { Music = 3, Load = 4, UnpackNext = 6, StoreAlone = 8, Store = 9, CopyStates = 0x0D, ErrorBox = 0x11 };
constexpr u8 None = 0xFF;
constexpr u8 DiskOfHeroes = 5;                 // has them all; the user disk has the one that the game was begun with
bool onUserDisk(u8 hero) {
    char name[] = "A:\\BR3PLY0.KLB";
    name[9] = hero >= 10 ? char('A' + hero - 10) : char('0' + hero);
    std::uint8_t record[64]{};
    return !resident::direct || !resident::direct->find(name, record).error;
}
constexpr u16 Digits(u8 n) { return u16(('0' + n / 10) | ('0' + n % 10) << 8); }
}

void Painter::service(u16 which, u16 ax, u16 archive, u16 member, u16 at, u16 bytes) {
    Registers r = forCall(ax);
    r.bx = which;
    r.dx = archive;
    r.si = member;
    r.di = at;
    r.cx = bytes;
    host->call(Host::Service, r);
}
void Painter::unpackTo(u16 number, u16 at) {
    w(at::UnpackSegment) = number;
    w(at::UnpackAt) = at;
    service(UnpackNext, number, 0, 0, at, 0);
}
void Painter::archive(u16 record, u8 disk) {
    b(record) = disk;
    b(record + 7) = u8(disk + '0');
}

static u16 nextRandom(u16 v) { return u16(v << 1 | ((v >> 14 ^ v) & 1)); }      // see rules.cpp
u16 Painter::random() { return course.random = nextRandom(course.random); }

// A sum over a record of 1 KB. The word at +168h is where the sum is kept, it counts as 5555h; the number that begins it is chance.
u16 Painter::checksum(u16 number, u16 at) {
    u8 *const base = segment(number);
    Word kept(base + u16(at + 0x168));
    s.hold();
    const u16 was = kept;
    kept = 0x5555;
    u16 mixed = 0x48B3, sum = 0, key = 0x7654;
    for (int i = 0; i < 0x200; i++, key -= 0x4D) {
        const u16 v = Word(base + u16(at + i * 2));
        mixed ^= v;
        sum += u16(v ^ key);
    }
    sum ^= nextRandom(mixed);
    kept = was;
    s.release();
    return sum;
}

// ---- the hero

// The time he has played, his steps, his victories, how often he died: with his story in his file.
void Painter::clocksOf(state::Story &story, state::Course &course, bool keep) {
    u8 *at = story.time;
    const auto one = [&](auto &v) { if (keep) memcpy(at, &v, sizeof v); else memcpy(&v, at, sizeof v); at += sizeof v; };
    one(course.playTime); one(course.stepsTaken); one(course.kills); one(course.deaths); one(course.clockUnused);
}

void Painter::loadGame() {                     // the rest of a load by scroll is wanted if two keys are held
    course.loadedByScroll = b(0x596D) & 0x20 && b(at::KeysDown) & 0x10;
    loadHero();
}
void Painter::loadHero() {
    course.overlayOn = course.tinted = course.ghost = 0;
    for (;;) {
        b(at::ArchiveOfStates + 7) = u8('0' + b(at::QuickSlot));
        service(Load, dataSegment_, at::ArchiveOfStates, at::MemberHero, at::HeroRecord, HeroSize);
        if (Word(data_ + at::SeenSum) == checksum(dataSegment_, at::HeroRecord)) break;
        service(ErrorBox, 2, at::ArchiveOfStates, at::HeroRecord, at::HeroRecord, HeroSize);
    }
    state::now().bring(data_, at::HeroRecord, HeroSize);
    if (!creatures[0].life) creatures[0].life = 1;
    rules::team::bring(Word(story.savedRandom + 2));
    const u32 saved = Word(story.time) | u32(Word(story.time + 2)) << 16;
    if (saved > course.playTime) clocksOf(story, course, false);
    loadHeroProgram(self.program, 0);
    course.heroShapes = 0xFFFF;
    refreshHero();
    enterMap(self.map);
    allGauges();
    inventory();
}
void Painter::storeHero() {
    clocksOf(story, course, true);
    Word(story.savedRandom) = random();
    Word(story.savedRandom + 2) = rules::team::keep();
    state::now().keep(data_, at::HeroRecord, HeroSize);
    w(at::SeenSum) = story.seenSum = checksum(dataSegment_, at::HeroRecord);
    b(at::ArchiveOfStates + 7) = u8('0' + b(at::QuickSlot));
    service(Store, dataSegment_, at::ArchiveOfStates, at::MemberHero, at::HeroRecord, HeroSize);
}
void Painter::loadHeroProgram(u8 number, u8 disk) {
    w(at::MemberHeroProgram + 3) = Digits(number);
    if (!disk && !onUserDisk(number)) disk = DiskOfHeroes;
    b(at::ArchiveOfHeroes) = disk;
    b(at::ArchiveOfHeroes + 7) = u8('0' + number % 10 + (number >= 10 ? 0x11 : 0));
    service(Load, codeSegment_, at::ArchiveOfHeroes, at::MemberHeroProgram, 0xD700, 0);
}
void Painter::refreshHero() {                  // things worn, then the pictures for the way he fights
    Registers r = forCall(0);
    host->call(word(code(0xD702), code(0xD703)), r);
    loadHeroShapes(low(course.fightStyle), self.program);
}
void Painter::loadHeroShapes(u8 style, u8 hero) {
    const u16 wanted = word(style, rules::team::look(hero));
    if (wanted == course.heroShapes) return;
    b(at::ArchiveOfHeroes + 7) = hero == 10 ? 'A' : u8(hero + '0');
    b(at::MemberShapes + 5) = u8(hero + 'A');
    b(at::MemberShapes + 6) = u8(style + '0');
    shapes(w(at::SegmentA), at::ArchiveOfHeroes, at::MemberShapes, 0x4000, 0x600, 0x280, 0x180);
    if (const u8 form = rules::team::look(hero) >> 4) dress(style, hero, form);
    course.heroShapes = wanted;
}

// ---- pictures: tiles, unpacked by the service to where they belong, and lists of tile numbers that are counted on from there

void Painter::shapes(u16 number, u16 archiveRecord, u16 member, u16 list, u16 words, u16 firstTile, u16 tiles) {
    service(Load, number, archiveRecord, member, 0, 0);
    unpackTo(w(at::ShapeSegment), list);
    renumber(w(at::ShapeSegment), list, words, firstTile);
    tileKinds(firstTile, tiles);
}
// The three groups of creatures of a map lie one behind the other; a large one runs into the next.
u16 Painter::creatureShapes(u8 number, u8 disk, u16 to, u16 list, u16 firstTile) {
    archive(at::ArchiveOfPictures, disk);
    w(at::MemberShapes + 5) = Digits(number);
    service(Load, to, at::ArchiveOfPictures, at::MemberShapes, 0, 0);
    const u16 from = w(at::PackedAt);
    const u8 *const packed = segment(w(at::PackedSegment)) + from;
    const u16 words = u16(word(packed[1], packed[0]) * 2);     // the size stands in front, high byte first
    course.shapeSizes = words;
    w(at::PackedAt) = u16(from + 2);
    unpackTo(w(at::ShapeSegment), list);
    renumber(w(at::ShapeSegment), list, words, firstTile);
    tileKinds(firstTile, words >> 1);
    return words;
}
void Painter::creaturesA(u8 number, u8 disk) {
    if (number == course.shapesA) return;
    const u16 words = creatureShapes(number, disk, w(at::SegmentB), 0x4C00, 0x400);
    if (words > 0x800) course.shapesC = None;
    if (words > 0x400) course.shapesB = None;
    course.shapesA = number;
}
void Painter::creaturesB(u8 number, u8 disk) {
    if (number == course.shapesB) return;
    if (creatureShapes(number, disk, w(at::SegmentC), 0x5400, 0x500) > 0x400) course.shapesC = None;
    course.shapesB = number;
}
void Painter::creaturesC(u8 number, u8 disk) {
    if (number == course.shapesC) return;
    creatureShapes(number, disk, w(0x2FDE), 0x5C00, 0x600);
    course.shapesC = number;
}
void Painter::thingShapes() { w(at::MemberShapes + 5) = 0x305A; shapes(w(at::SegmentD), at::ArchiveMain, at::MemberShapes, 0x6400, 0x800, 0x700, 0x180); }
// The game's own characters go into the machine's character generator.
void Painter::ownCharacters(u8 set) {
    if (set == course.lettersLoaded) return;
    course.lettersLoaded = set;
    b(at::MemberLetters + 7) = u8('0' + set);
    const u16 number = w(at::PictureSegment);
    service(Load, number, at::ArchiveMain, at::MemberLetters, 0, 0x800);
    for (u16 i = 0; i < 0x40; i++) s.ownCharacter(u16(0x7620 + i), segment(number) + i * 32);
}
void Painter::effectShapes() { w(at::MemberShapes + 5) = 0x315A; shapes(w(at::SegmentE), at::ArchiveMain, at::MemberShapes, 0x7400, 0x600, 0x880, 0x180); }

// Ground and walls. The first bytes of the pictures are no tile numbers but tell where walls begin and which pictures are water.
void Painter::land(u8 number, u8 disk) {
    if (number == course.landLoaded) return;
    archive(at::ArchiveOfPictures, disk);
    w(at::MemberLand + 6) = Digits(number);
    service(Load, w(at::FrameSegment), at::ArchiveOfPictures, at::MemberLand, 0, 0);
    unpackTo(w(at::ShapeSegment), 0);
    unpackTo(dataSegment_, at::WaterPictures);
    memcpy(data_ + at::MapColours, segment(w(at::PackedSegment)) + w(at::PackedAt), 0x30);
    newColours(at::MapColours);
    renumber(w(at::ShapeSegment), 0, 0x2000, 0x100);
    renumber(dataSegment_, at::WaterPictures, 0x800, 0x100);
    tileKinds(0x100, 0x180);
    course.landLoaded = number;

    u8 *const first = segment(w(at::ShapeSegment));
    course.walkHeight = first[0];
    course.flyHeight = u8(first[1] - 1);
    course.wallsEnd = u16(first[2] + 0x100);
    course.waterTiles[0] = first[4];
    course.waterTiles[1] = u8(first[5] - 1);
    course.waterTiles[2] = first[6];
    course.waterTiles[3] = u8(first[7] - 1);
    static constexpr u8 AsBefore[] = {0xFF, 1, 0xFF};
    memcpy(first, AsBefore, 3);
    first[4] = first[6] = 0xFF;
    first[5] = first[7] = 1;
}
void Painter::talkPicture(u16 member, u8 number) {
    w(member + 6) = Digits(number);
    archive(at::ArchiveOfPictures, floor.disk);
    service(Load, w(at::PictureSegment), at::ArchiveOfPictures, member, 0, 0xFFFF);
    memcpy(data_ + at::SceneColours, segment(w(at::PackedSegment)) + w(at::PackedAt), 0x30);
}

// ---- maps

void Painter::music(u8 number, u8 leftover) {
    if (number == None) return;
    u16 record = at::ArchiveMain;
    if (number >= 10) archive(record = at::ArchiveOfMaps, floor.disk);
    service(Music, word(number, leftover), record, 0, 0, 0);
}
void Painter::fadeMusic(u8 pace) {
    b(at::FadeSpeed) = pace;
    if (!(b(at::MusicState) & 1)) b(at::FadeRequest) = 0xFF;       // bit 0: silence
}
void Painter::monsterProgram(u8 number) {
    if (number == course.monstersLoaded) return;
    course.monstersLoaded = number;
    w(at::MemberMonsters) = Digits(number);
    archive(at::ArchiveOfMaps, floor.disk);
    service(Load, codeSegment_, at::ArchiveOfMaps, at::MemberMonsters, 0xC700, 0);
}

// The state of the map: from the saved game if it has been there, else as the game begins. Then the map's program.
void Painter::loadMap() {
    const u8 map = course.areaNumber;
    if (map == None) return;
    w(at::MemberMap + 3) = w(at::MemberMapProgram + 3) = Digits(map);
    b(at::ArchiveOfStates + 7) = u8('0' + (story.onQuickDisk[map] ? b(at::QuickSlot) : b(at::SlotInUse)));
    service(Load, dataSegment_, at::ArchiveOfStates, at::MemberMap, at::CreaturesOfMap, 0x1800);
    state::now().bring(data_, at::CreaturesOfMap, 0x1800);
    archive(at::ArchiveOfMaps, floor.disk);
    service(Load, codeSegment_, at::ArchiveOfMaps, at::MemberMapProgram, 0xB700, 0);
    if (rules::ownfloor::marked(story.unknown64)) rules::ownfloor::program(code_ + 0xB700, 0x1000);
    // The map before may have put its own rules over those for blows and magic.
    static constexpr u16 Places[] = {0xA0B9, 0xA0BB, 0xA258, 0xA25A};
    for (int i = 0; i < 4; i++) {
        const u16 original = course.damageRules[i];
        course.damageRules[i] = 0;
        if (original) Word(code_ + Places[i]) = original;
    }
}
void Painter::enterMap(u8 map) {
    course.areaNumber = map;
    course.overlayOn = course.tinted = 0;
    sound(0x0063);
    host->until(Wait::SoundTaken, [&] { return !b(at::SoundWanted); });
    w(NameEffect) = w(NameEffect + 2) = 0x6180;
    for (;;) {
        loadMap();
        if (story.visited[course.areaNumber] == floor.squaresSeen) break;
        service(ErrorBox, 2, 0, 0, 0, 0);
    }
    const u8 disk = floor.disk;
    if (floor.music != b(at::MusicNow) && floor.music != None) fadeMusic(2);
    if (floor.land != None) land(floor.land, disk);
    if (floor.creatures[0] != None) creaturesA(floor.creatures[0], disk);
    if (floor.creatures[1] != None) creaturesB(floor.creatures[1], disk);
    if (floor.creatures[2] != None) creaturesC(floor.creatures[2], disk);
    if (floor.monsters != None) monsterProgram(floor.monsters);
    music(floor.music, disk);
    Registers r = forCall(0);
    host->call(0xB700, r);
    hideMarkers();
    printSmall(at::saved::FloorName, 0x4A63);
}
// How much of the map has been seen; it also serves as a check of the file.
void Painter::countSeen() {
    const u8 walk = course.walkHeight, fly = course.flyHeight;
    u16 squares = 0;
    for (u16 i = 0; i < 0x400; i++) {
        const u8 seen = floor.seen[i], height = floor.ground[i] >> 2;
        if (seen == 7) continue;
        const bool plain = height < walk ? seen == 8 : height < fly ? !seen || seen == 8 : !seen;
        squares += !plain;
    }
    story.visited[course.areaNumber] = floor.squaresSeen = squares;
}
void Painter::storeMap() {
    const u8 map = course.areaNumber;
    if (map == None) return;
    b(at::ArchiveOfStates + 7) = u8('0' + (story.onQuickDisk[map] ? b(at::QuickSlot) : b(at::SlotInUse)));
    w(at::MemberMap + 3) = Digits(map);
    for (;;) {                                 // the file that will be replaced has to be the right one
        const u16 number = w(at::PictureSegment);
        service(Load, number, at::ArchiveOfStates, at::MemberMap, at::CreaturesOfMap, 0x1800);
        const u8 *const loaded = segment(w(at::PictureSegment)) + at::saved::SquaresSeen;
        if (word(loaded[0], loaded[1]) == story.visited[course.areaNumber]) break;
        service(ErrorBox, 2, 0, 0, 0, 0);
    }
    const u16 hero = course.mapRedraw;         // his arrow is not part of the map
    if (hero != 0xFFFF) seen(hero) = course.mapUnder;
    countSeen();
    b(at::ArchiveOfStates + 7) = u8('0' + b(at::QuickSlot));
    state::now().keep(data_, at::CreaturesOfMap, 0x1800);
    service(Store, dataSegment_, at::ArchiveOfStates, at::MemberMap, at::CreaturesOfMap, 0x1800);
    story.onQuickDisk[course.areaNumber] = 1;
    if (hero != 0xFFFF) seen(hero) = u8(creatures[0].facing + 0x10);
}

// ---- whole states: 0 is the one that is played on, the others are saved ones

void Painter::copyHero() {
    const u16 buffer = w(at::BufferSegment);
    b(at::ArchiveOfStates + 7) = u8('0' + b(at::StateFrom));
    service(Load, buffer, at::ArchiveOfStates, at::MemberHero, at::HeroRecord, HeroSize);
    u8 *const record = segment(w(at::BufferSegment));
    memset(record + at::MapsOnQuickDisk, 0, 0x40);
    Word(story.savedRandom) = random();
    Word(record + at::SeenSum) = checksum(w(at::BufferSegment), at::HeroRecord);
    b(at::ArchiveOfStates + 7) = u8('0' + b(at::StateTo));
    service(Store, w(at::BufferSegment), at::ArchiveOfStates, at::MemberHero, at::HeroRecord, HeroSize);
}
// Copying uses the memory from the end of the picture stores down; what it has covered is loaded again.
void Painter::copyMaps() {
    b(at::StateFrom) = 0;
    b(at::StateTo) = b(at::SlotInUse);
    service(CopyStates, word(b(at::SlotInUse), 0), 0, 0, 0, 0);
    const u16 covered = w(at::FirstDamaged);
    int from = 0;
    while (from < 7 && w(u16(0x2FE2 - from * 2)) >= covered) from++;
    if (from == 7) return;
    if (from <= 0) effectShapes();
    if (from <= 1) thingShapes();
    if (from <= 2) course.shapesC = None;
    if (from <= 3) course.shapesB = None;
    if (from <= 4) course.shapesA = None;
    if (from <= 5) course.heroShapes = 0xFFFF;
    course.landLoaded = None;
    refreshHero();
    const u8 disk = floor.disk;
    if (floor.land != None) land(floor.land, disk);
    if (floor.creatures[0] != None) creaturesA(floor.creatures[0], disk);
    if (floor.creatures[1] != None) creaturesB(floor.creatures[1], disk);
    if (floor.creatures[2] != None) creaturesC(floor.creatures[2], disk);
}
// The played state becomes a saved one. The settings are a file of their own.
void Painter::saveGame() {
    b(at::QuickSlot) = 0;
    storeMap();
    copyMaps();
    b(at::QuickSlot) = b(at::SlotInUse);
}
void Painter::saveHero() {
    storeHero();
    b(at::StateFrom) = b(at::SlotInUse);
    b(at::StateTo) = 0;
    copyHero();
    w(at::FileSizeHigh) = 0;
    w(at::FileSize) = w(at::SettingsSize);
    service(StoreAlone, dataSegment_, at::FileOfSettings, 0, at::Settings, w(at::SettingsSize));
    course.saved = 1;
}
}
