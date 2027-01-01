#include "../machine/state.h"
#include "../machine/begins.h"
#include "startup.h"
#include "filestore.h"
#include "original.h"
#include "system_live.h"
#include "../draw/job.h"
#include "../films/live_films.h"
#include "../machine/machine.h"
#include "who.h"
#include <initializer_list>

namespace resident {
namespace {
constexpr u16 Interrupts = 0x200, Backwards = 0x400;

void allowInterrupts(bool on) { const u16 f = b3_get(B3_FLAGS); b3_set(B3_FLAGS, on ? f | Interrupts : f & ~Interrupts); }
void segments(u16 s) { b3_set(B3_DS, s); b3_set(B3_ES, s); }
void stackAt(u16 segment, u16 offset) { b3_set(B3_SS, segment); b3_set(B3_SP, offset); }
void copy(Address to, Address from, u16 n) {            // byte by byte, as the places may overlap
    for (u16 i = 0; i < n; i++) b3_wb(to.segment, u16(to.offset + i), b3_rb(from.segment, u16(from.offset + i)));
}

// The first words of each program: the segments of the resident part, the program and the data, and how to call the services.
namespace head {
enum : u16 { Resident = 0, Program = 2, DataAt = 4, Psp = 6, Environment = 8, Next = 0x0A, Services = 0x0C, Entry = 0x10 };
constexpr u16 Start = 0x40;
void fill(u16 where, u16 resident, u16 program, u16 data, u16 next) {
    b3_ww(where, Resident, resident); b3_ww(where, Program, program); b3_ww(where, DataAt, data); b3_ww(where, Next, next);
    b3_ww(where, Services, Start); b3_ww(where, Services + 2, resident);
    b3_ww(where, Entry, Start); b3_ww(where, Entry + 2, program);
}
}

// ================ BR3.EXE

namespace starter {
constexpr u16 Segment = ServiceSegment, OwnSize = 0x292, Aside = 0x3280, ProgramFrom = 0x280, DataFrom = 0x1000;
enum : u16 { EntryAt = 0x0158, First = 0x015C, Psp = 0x015E, Stack = 0x0288, Offset = 0x028C, Own = 0x028E, SecondPart = 0x81 };
constexpr Original whole{Segment, 0x0000, 0x0108, 0xECD5B76A}, ofTheCd{Segment, 0x0000, 0x0108, 0x2747F44E};     // they differ in one word: how much of the archive is read
constexpr u16 SizeAt = 0x00BD;

// "BR3 n" begins with program n, 1 without a number or with SHIFT held.
u16 firstProgram(u16 psp) {
    u8 c = '1';
    if (b3_rb(psp, 0x80)) {
        u16 at = 0x81;
        do c = b3_rb(psp, at++); while (c == ' ' || c == '\t');
        if (!c || c == '\r') c = '1';
    }
    return u8(c - '0');
}

// Takes the resident part, the first program and the data out of the archive.
bool load(u16 own) {
    std::vector<u8> all;
    if (!direct->start("BR3MAIN.KLB", b3_rw(own, SizeAt), all)) return false;
    std::size_t at = 0;
    for (const Address to : {Address{own, 0}, Address{u16(own + ProgramFrom), 0}, Address{u16(own + ProgramFrom + DataFrom), 0x2400}}) {
        const std::size_t size = at + 2 <= all.size() ? all[at] | all[at + 1] << 8 : 0;
        if (!size) return false;
        for (std::size_t i = 0; i < size; i++) b3_wb(to.segment, u16(to.offset + i), at + 2 + i < all.size() ? all[at + 2 + i] : 0);      // (it uses a little more than it reads)
        at += 2 + size;
    }
    state::now().bring(b3_ram(DataSegment, 0));           // the first values of the console
    return true;
}

bool run() {
    const u16 own = b3_get(B3_CS), psp = b3_get(B3_ES), aside = u16(own + Aside);
    b3_set(B3_FLAGS, u16(b3_get(B3_FLAGS) & ~Backwards));
    segments(own);
    b3_ww(own, Own, own);
    b3_ww(own, Offset, 0);
    b3_ww(own, Psp, psp);
    b3_ww(own, Stack + 2, aside);
    b3_ww(own, Stack, SecondPart);
    stackAt(aside, Stack);
    allowInterrupts(true);
    b3_ww(own, First, firstProgram(psp));
    // What it loads goes where it lies itself: it moves out of the way.
    copy({aside, 0}, {own, 0}, OwnSize);
    segments(aside);
    stackAt(aside, Stack + 4);
    // (Here the original makes sure that the processor is at least an 80286. This one is.)
    if (!load(own)) { direct->stop("the game's program is missing"); return false; }
    b3_ww(aside, EntryAt, head::Start);
    b3_ww(aside, EntryAt + 2, u16(own + ProgramFrom));
    b3_set(B3_DX, b3_rw(aside, First));
    b3_set(B3_BP, b3_rw(aside, Psp));
    b3_set(B3_AX, u16(own + ProgramFrom));
    b3_set(B3_BX, u16(own + ProgramFrom + DataFrom));
    b3_set(B3_CS, u16(own + ProgramFrom));
    return true;
}
}

// ================ the first program: gets the machine ready and calls the menu

namespace first {
constexpr Original whole{ProgramSegment, 0x0040, 0x02F6, 0x49BBEC54};
enum Shared : u16 {
    ChipPort = 0x2E4A, OldVectors = 0x2FF2, OldMouse = 0x3065,
    Setting = 0x33E7,
};

// Four file names get the ending that the environment may ask for.
void nameEndings(u16 environment, u16 data) {
    constexpr u16 Length = 7;
    for (u16 at = 0;; ) {
        u16 same = 0;
        while (same < Length && b3_rb(environment, u16(at + same)) == b3_rb(data, u16(Setting + same))) same++;
        if (same == Length) {
            for (u16 to : {0x33C5, 0x33D1, 0x33DE, 0x332E}) copy({data, to}, {environment, u16(at + Length)}, 3);
            return;
        }
        while (b3_rb(environment, at++)) {}
        if (!b3_rb(environment, at)) return;
    }
}

void setVectors(u16 resident) {
    struct { u8 number; u16 at; } constexpr own[] = {{0x00, 0x126A}, {0x09, 0x12D5}, {0x0A, 0x127E}, {0x15, 0x1357}, {0x24, 0x0CB6}};
    for (const auto &v : own) { b3_ww(0, u16(v.number * 4), v.at); b3_ww(0, u16(v.number * 4 + 2), resident); }
}

void emptyText() {
    for (u16 i = 0; i < Screen::Cells; i++) { b3m_screen().text(i, 0); b3m_screen().textAttribute(i, 0xE1); }
}

void run() {
    const u16 program = b3_get(B3_CS), resident = u16(program - 0x280), data = u16(program + 0x1000), next = b3_get(B3_DX), psp = b3_get(B3_BP);
    b3_set(B3_FLAGS, u16(b3_get(B3_FLAGS) & ~Backwards));
    const u16 environment = b3_rw(psp, 0x2C);
    for (const u16 where : {program, resident}) {
        head::fill(where, resident, program, data, next);
        b3_ww(where, head::Psp, psp);
        b3_ww(where, head::Environment, environment);
    }
    segments(data);
    stackAt(data, 0x0800);
    allowInterrupts(true);
    u16 at = at::BufferSegment, block = u16(data + 0x1000);      // the blocks of memory for pictures, shapes, tiles ...
    b3_ww(data, at, block);
    for (const u16 step : {0x800, 0, 0x800, 0xC00, 0xC00, 0x800, 0x800, 0x800, 0xC00, 0xC00}) b3_ww(data, at += 2, block += step);
    b3_ww(data, at::PackedArea, b3_rw(data, at::BufferSegment));
    b3_ww(data, at::PackedArea + 2, 0);
    nameEndings(environment, data);
    b3_wb(data, at::SlowPages, b3_rb(0, 0x45B) >> 7);

    allowInterrupts(false);
    copy({data, OldVectors}, {0, 0}, 0x70);
    copy({data, OldMouse}, {0, 0x90}, 4);
    setVectors(resident);
    b3_wb(data, at::SoundChip, 2);                          // the better one of the two the game knows
    b3_ww(data, ChipPort, 0x0188);

    emptyText();
    allowInterrupts(true);

    for (const u16 to : {at::StartDrive, at::DriveOfDisk, at::DriveOfMasterDisk}) b3_wb(data, to, 0);
    b3_wb(data, at::OneDrive, 1);
}
}

// ================ the game itself

namespace game {
constexpr u16 Code = ProgramSegment, Data = DataSegment, FrameVector = 0x28, OldFrame = 0x3069, Stack = 0x0800;
enum : u16 { FrameInterrupt = 0x0EC0, PrepareScreen = 0x00BD, BeginGame = 0x1370, BeginPlay = 0x13AC, EndAt = 0x1432 };
enum Service : u16 { StartSound = 1, StopSound = 2 };
constexpr Original start{Code, 0x0040, 0x00BD, 0xD1A36733}, end{Code, 0x1432, 0x1466, 0x687172C9};
constexpr std::uint32_t EndBytes = 0x039082AF;

bool piece(u16 entry) {                                 // of its drawing
    draw::Registers r = draw::machineRegisters();
    r.sp = Stack - 2;
    const bool there = draw::drawPiece(entry, r);
    draw::setMachineRegisters(r);
    return there;
}
void service(u16 ax, u16 number) {
    draw::Registers r = draw::machineRegisters();
    r.ax = ax;
    r.bx = number;
    draw::service(r, Stack - 4);
    draw::setMachineRegisters(r);
}
// Returns the place at which the game goes on.
u16 begin() {
    const u16 data = b3_get(B3_AX), program = b3_get(B3_BX), resident = b3_get(B3_CX), next = b3_get(B3_DX);
    b3_set(B3_FLAGS, u16(b3_get(B3_FLAGS) & ~Backwards));
    segments(data);
    stackAt(data, Stack);
    head::fill(Code, resident, program, data, next);
    copy({data, OldFrame}, {0, FrameVector}, 4);
    b3_ww(0, FrameVector, FrameInterrupt);
    b3_ww(0, FrameVector + 2, Code);
    state::now().console.pageDrawn = state::now().console.pageShown = 0;      // both pages: the first
    b3m_screen().drawPage(0);
    b3m_screen().showPage(0);
    allowInterrupts(true);
    b3_wb(data, 0x8275, 0);                             // the clock of the picture chip
    if (!piece(PrepareScreen)) return PrepareScreen;
    service(b3_rb(Data, at::SoundDriver), StartSound);
    if (!piece(BeginGame)) return BeginGame;
    return BeginPlay;
}
// Back to the menu, or to an ending: the number of the next program.
u8 leave() {
    allowInterrupts(false);
    service(b3_get(B3_AX), StopSound);
    b3_ww(Data, at::MusicWords, 0x1000);
    copy({0, FrameVector}, {Data, OldFrame}, 4);
    allowInterrupts(true);
    return u8(b3_rw(Code, head::Next));
}
}

// ================ from one program to the next

// What happens between them, on a stack of its own, as files are loaded and the player may be asked for a disk.
constexpr u16 Trap = 0xFFF8, Head = 0x0040;             // nothing is ever loaded at Trap
int onTrap(void *);
struct Course {
    enum Part { Start, Load, Begin, Leave } part = Start;
    live::Fiber fiber;
    draw::Thread thread{Trap, onTrap};
    bool runs = false;
    u8 next = 1;                                        // the program to be loaded
    u16 at = 0;                                         // where the game goes on; 0: a program has been loaded
} course;

void load() {
    if (!course.next) return direct->stop("ended");     // the player leaves the game
    draw::Registers r = draw::machineRegisters();
    r.ax = course.next;
    r.bx = 0;
    draw::service(r, r.sp);
    draw::setMachineRegisters(r);                       // the program begins with them
    b3_set(B3_CS, ProgramSegment);
    b3_set(B3_IP, Head);
}
void body(void *) {
    course.at = 0;
    switch (course.part) {
    case Course::Start:
        if (!(starter::whole.there() || starter::ofTheCd.there()) || !starter::run()) return;
        if (!first::whole.there()) return;
        first::run();
        course.next = 1;                                // the menu
        return load();
    case Course::Leave: course.next = game::leave(); return load();
    case Course::Load: return load();
    case Course::Begin: course.at = game::begin(); return;
    }
}
int proceed() {
    for (;;) {
        if (!draw::resume(course.fiber, course.thread)) {
            b3_set(B3_CS, ProgramSegment);
            draw::carryOut(course.thread);
            return B3_JUMPED;
        }
        course.runs = false;
        if (course.at) {
            b3_set(B3_SP, game::Stack);
            b3_set(B3_IP, course.at);
            return B3_JUMPED;
        }
        if (b3_get(B3_CS) != ProgramSegment || b3_get(B3_IP) != Head) return B3_JUMPED;       // nothing came of it: the machine says so
        if (b3_films_begin()) return B3_JUMPED;
        if (!game::start.there()) return B3_JUMPED;
        course.runs = true;
        course.part = Course::Begin;
        course.thread.pause = {};
        course.fiber.start(body, nullptr);
    }
}
int run(Course::Part part) {
    course.part = part;
    course.runs = true;
    course.thread.pause = {};
    course.fiber.start(body, nullptr);
    return proceed();
}
int onTrap(void *) { return course.runs && draw::arrived(course.thread) ? proceed() : int(B3_NOTMINE); }
int onBegin(void *) { return run(Course::Start); }
int onEnd(void *) { return b3_get(B3_CS) == game::Code && game::end.there() ? run(Course::Leave) : int(B3_NOTMINE); }
}

void readyToStart() {
    b3m_machine().begins = onBegin;
    b3_wake(onBegin);
}
void runProgram(u8 number) {
    course.next = number;
    run(Course::Load);
}
bool startupRuns() { return course.runs; }
void forgetStartup() { course.runs = false; }
}
bool startupAt(u16 at, Take take, void *to) {
    using namespace resident;
    if (at == Trap) return take({onTrap, nullptr}, to);
    return at == game::EndAt && pc98::begins(b3_ram(ProgramSegment, at), 6) == game::EndBytes && take({onEnd, nullptr}, to);
}
