// Runs the C++ services and front routines in the live game, see system_live.h.
//
// Front routines are short and never wait. Services may have to: for the music to fade, for the player to answer. So the C++
// runs on a stack of its own (Fiber) and pauses there until the next picture.
#include "system_live.h"
#include "../draw/job.h"
#include "../rules/live.h"
#include "../machine/clock.h"
#include "../machine/machine.h"
#include "../films/live_films.h"
#include "../sound/live_sound.h"
#include "errorbox.h"
#include "b3text.h"
#include "front.h"
#include "filestore.h"
#include "services.h"
#include "startup.h"
#include "b3game.h"
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
using namespace resident;

namespace {
void allowInterrupts() { constexpr u16 Interrupts = 0x200; b3_set(B3_FLAGS, b3_get(B3_FLAGS) | Interrupts); }

u8 *memory() { return b3_ram(0, 0); }
constexpr u32 Data = DataSegment * 16, Code = ProgramSegment * 16;

// ================ the player, and what is done with each picture

struct Player {
    u8 down[16]{}, since[16]{};                         // keys now, and those pressed since the last picture, however short it was
    Position at{};
    bool points = false;                                // at: a new place for the pointer
    u8 buttons = 0;
} player;

void takeInput(Front &f) {
    u8 keys[16];
    for (int i = 0; i < 16; i++) { keys[i] = player.down[i] | player.since[i]; player.since[i] = 0; }
    f.keyboard(keys);
    f.buttons(player.buttons);
    if (player.points) f.pointer(player.at);
    player.points = false;
}

// Which program runs, or that none does, the game notes at this place (and so in its saved games): the address of its work for each picture.
void picture() {
    constexpr u16 PictureWork = 0x28, BetweenPrograms = 0x127E;
    struct Own { u16 at; Program program; };
    static constexpr Own programs[] = {{0x0EC0, Program::Main}, {0x10B2, Program::Uty}, {0x0896, Program::Demo}};
    const u16 at = b3_rw(0, PictureWork), segment = b3_rw(0, PictureWork + 2);
    u8 *const data = memory() + Data;
    if (segment == ServiceSegment && at == BetweenPrograms) {
        Front f(data, b3m_screen(), Program::Uty);
        takeInput(f);
        return f.frameBetweenPrograms();
    }
    if (segment != ProgramSegment) return;
    for (const Own &p : programs) {
        if (p.at != at) continue;
        Front f(data, b3m_screen(), p.program);
        takeInput(f);
        if (b3_films_frame()) return;
        b3_set(B3_DS, DataSegment);
        b3_set(B3_ES, DataSegment);
        if (p.program == Program::Main && state::now().course.tinted) b3_rules_picture();
        if (p.program == Program::Demo) f.demoFrame([](void *) {}, nullptr); else f.frame();
    }
}

// ================ services

constexpr unsigned ServiceCount = 0x12;

// One service, on the stack of whoever asks for it.
class Answer final : public Host {
public:
    Answer(const draw::Registers &r, u16 sp) : number(r.bx), regs(r), sp_(sp) {}
    void run();
    void results(draw::Registers &) const;
    const unsigned number;
    const draw::Registers regs;

private:
    Start start{};                                      // of a program
    const u16 sp_;
    bool result_ = true;
    void untilNext() const {                            // until the picture, the music or an effect has had its turn
        b3_set(B3_DS, DataSegment);
        allowInterrupts();
        draw::pauseFor(draw::Pause::Sleep, sp_);
    }

    // The game's files, read where they lie. Their numbers lie above those of the store.
    static constexpr u16 FirstOwn = 0x4000;
    struct Own { const std::vector<u8> *bytes; u32 at; };
    std::vector<Own> own_;
    u8 *record_ = nullptr;                              // for find()
    int disk_ = -1;                                     // the part of the game that is wanted
    static bool isOwn(u16 file) { return file >= FirstOwn; }
    // Games in progress and settings change.
    static bool changes(const char *name) { return !strncmp(name, "BR3SDT", 6) || !strncmp(name, "BR3CFG", 6); }

    void useDisk(u8 disk, u8 drive, bool needed) override {
        disk_ = needed && disk < 8 && (disk || drive == 0) ? disk : -1;
        if (disk_ >= 0 && drive == 1) direct->second(disk);
    }
    Result open(const char *path, bool write) override {
        const char *const name = path + 3;
        if (disk_ >= 1 && !write && !changes(name))
            if (const auto *const bytes = direct->whole(name)) { own_.push_back({bytes, 0}); return {u16(FirstOwn + own_.size() - 1), false}; }
        return direct->open(path, write);
    }
    Result create(const char *path) override { return direct->create(path); }
    Result close(u16 file) override { return isOwn(file) ? Result{} : direct->close(file); }
    Result read(u16 file, u8 *to, u16 size) override {
        if (!isOwn(file)) return direct->read(file, to, size);
        Own &o = own_[file - FirstOwn];
        const u32 left = o.at < o.bytes->size() ? u32(o.bytes->size()) - o.at : 0, n = left < size ? left : size;
        memcpy(to, o.bytes->data() + o.at, n);
        o.at += n;
        return {u16(n), false};
    }
    Result write(u16 file, const u8 *from, u16 size) override { return direct->write(file, from, size); }
    Result seek(u16 file, u32 position) override {
        if (!isOwn(file)) return direct->seek(file, position);
        own_[file - FirstOwn].at = position;
        return {};
    }
    Result remove(const char *path) override { return direct->remove(path); }
    void transferArea(u8 *to) override { record_ = to; }
    Result find(const char *pattern, u16) override { return disk_ >= 0 && !strncmp(pattern + 3, "DISK-", 5) ? Result{} : direct->find(pattern, record_); }
    void clock(u8 bcd[6]) override { pc98::clockRead(bcd); }
    void driver(Driver d) override { if (!b3_sound_order(b3_rw(ServiceSegment, d))) forGood("the sound driver is not the game's own"); }
    void emptyText() override {
        constexpr u8 White = 0xE1;
        for (u16 i = 0; i < Screen::Columns * Screen::Rows; i++) { b3m_screen().text(i, 0); b3m_screen().textAttribute(i, White); }
    }
    void waitMusicStopped() override {
        while (!(memory()[Data + at::MusicState] & 1)) untilNext();
    }
    void errorBox(u16 code) override {
        const Memory m(memory());
        ErrorBox box(m, b3m_screen());
        box.translated = b3_text_box;
        box.open(code);
        for (;; untilNext()) {
            const ErrorBox::Answer a = box.answer(Front(memory() + Data, b3m_screen(), Program::Uty).readPointer().buttons);
            if (a == ErrorBox::Answer::Again) break;
            if (a == ErrorBox::Answer::Leave) forGood("ended");
        }
        box.close();
        while (state::now().console.counter) untilNext();
    }
    void forGood(const char *why) { direct->stop(why); for (;;) untilNext(); }
    void missingMember(const char *name) override { static std::string why; why = std::string("a part of the game's files is missing: ") + name; forGood(why.c_str()); }
};

void Answer::run() {
    const Memory m(memory());
    Services s(m, *this);
    const Address place{regs.ax, regs.di};
    switch (number) {
    case 0x00: start = s.runProgram(u8(regs.ax)); break;
    case 0x01: s.startSound(u8(regs.ax)); break;
    case 0x02: s.stopSound(); break;
    case 0x03: s.music(regs.dx, u8(regs.ax)); break;
    case 0x04: result_ = s.loadUnpacked(place, regs.dx, regs.si, regs.cx); break;
    case 0x05: result_ = s.loadStored(place, regs.dx, regs.si, regs.cx); break;
    case 0x06: s.unpackNext(); break;
    case 0x07: s.readFile(place, regs.dx); break;
    case 0x08: s.writeFile(place, regs.dx); break;
    case 0x09: s.writeMember(place, regs.dx, regs.si, regs.cx); break;
    case 0x0A: s.removeFile(regs.dx); break;
    case 0x0B: result_ = s.checkDisk(u8(regs.ax), u8(regs.ax >> 8)); break;
    case 0x0C: result_ = s.loadFromDrive(place, regs.dx, regs.si, regs.cx); break;
    case 0x0D: s.copyStates(); break;
    case 0x0E: s.readFromDrive(place, regs.dx); break;
    case 0x0F: s.writeToDrive(place, regs.dx); break;
    case 0x10: s.removeFromDrive(regs.dx, regs.cx); break;
    case 0x11: errorBox(regs.ax); break;
    }
}

void Answer::results(draw::Registers &r) const {
    r.ds = DataSegment;
    b3_set(B3_DS, DataSegment);                         // (the work with each picture finds it there)
    if (number == 0) {
        r.ax = start.ax; r.bx = start.bx; r.cx = start.cx; r.dx = start.dx;
        return;
    }
    r.bx = u16(number * 2);
    r.carry = r.carryBefore = !result_;
    allowInterrupts();
}

}

extern "C" {
void b3_system_start(void) {
    b3m_machine().jobs = {picture, b3_sound_effects_tick, b3_sound_music_tick};
    readyToStart();
}
int b3_system_busy(void) { return startupRuns(); }
void b3_system_loaded(void) { forgetStartup(); }

void b3_key(int code, int down) {
    const u8 bit = u8(1 << (code & 7));
    u8 &group = player.down[(code & 0x7F) >> 3];
    if (down && !(group & bit)) player.since[(code & 0x7F) >> 3] |= bit;
    group = u8(down ? group | bit : group & ~bit);
}
void b3_buttons(int left, int right) { player.buttons = u8((left ? 1 : 0) | (right ? 2 : 0)); }
void b3_pointer(int x, int y) { player.at = {u16(x), u16(y)}; player.points = true; }
}
extern "C" void b3m_stop(const char *why);
void b3_system_files(pc98::Files &own, const pc98::Files &game, void (*changed)()) {
    direct = fileStore(own, game, changed);
    direct->stop = b3m_stop;
}
void b3_system_service(draw::Registers &r, u16 sp) {
    if (r.bx >= ServiceCount) return b3m_stop("a service that the game does not have");
    Answer answer(r, sp);
    answer.run();
    answer.results(r);
}
