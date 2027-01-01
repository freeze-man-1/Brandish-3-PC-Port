// The program DEMO: the opening, or the ending of the hero who has come through, then back to the game.
#include "opening.h"
#include "endings.h"
#include "program.h"

namespace films {

namespace {
constexpr u16 FrameInterrupt = 0x0896;             // where the original has its own; the bridge catches it there

class FilmProgram final : public Program, Film {
public:
    explicit FilmProgram(Machine &m) : Film(m), opening_(m), endings_(m) {}
    void run(const Registers &start) override;
    void frame() override { Film::frame(); }

private:
    Opening opening_;
    Endings endings_;

    void setWord(u16 at, u16 value) { code(at) = u8(value); code(u16(at + 1)) = u8(value >> 8); }
    void prepare(const Registers &);
    void checkDrives();
    void makeLetters(u8 set);
    void leave(NextProgram);
};

void FilmProgram::prepare(const Registers &start) {
    const u16 resident = start.cx;
    setWord(0x04, start.ax);
    setWord(0x02, start.bx);
    setWord(0x00, resident);
    setWord(0x0A, start.dx);
    setWord(0x0C, 0x40);
    setWord(0x0E, resident);
    setWord(0x10, 0x40);
    setWord(0x12, start.bx);
    u8 *const vector = machine.memory() + 0x28;
    memcpy(d.at(0x3069), vector, 4);
    const u8 own[] = {u8(FrameInterrupt), u8(FrameInterrupt >> 8), u8(CodeSegment), u8(CodeSegment >> 8)};
    memcpy(vector, own, 4);
    d.drawnPage = d.shownPage = 0;
    screen.drawPage(0);
    screen.showPage(0);
    f.gdcClock = 0;
    clearBoth();
    coverNothing();
    d.byte(0x640E) = 7;
    // the areas that mean something to the pointer: here only one, the whole screen
    markRegions(0x6282);
    memset(d.at(0xA638), 1, 0x540 * 2);
    memset(d.at(0x9AA8), 0xFF, 0x3C8 * 2);
    d.byte(0xC482) = 0;
    for (int i = 0; i < 0x1E4; i++) d.word(u16(0xC0B8 + i * 2)) = 0xFF;
    d.word(0xC484) = 0;
    d.word(memory::MusicAt) = 0xC888;                       // where songs go, and how long they may be
    d.word(memory::MusicWords) = 0x1400;
    service(Service::LoadSoundDriver, {.ax = d.soundDriver, .bx = 1});
}

void FilmProgram::run(const Registers &start) {
    wordsBelow = false;
    prepare(start);
    d.byte(memory::Settings) = 0xFF;
    u8 *const wanted = segment(start.cx) + 0x0A;   // where the resident program keeps what the next one is to do
    bool wantsOpening = (wanted[0] | wanted[1] << 8) == 3;
    bool skipped = false;
    if (wantsOpening) {
        checkDrives();
        makeLetters(1);
        dark();
        const u16 before = d.frame;
        waitWhile([&] { return d.frame == before; });
        machine.maySkip = true;
        try {
        for (int number = 0; wantsOpening && number < Opening::Scenes; number++) {
            wantsOpening = opening_.scene(number);
        }
        } catch (Skip) { stopFilm(); skipped = true; }
        machine.maySkip = false;
    }
    if (wantsOpening) {
        if (!skipped) click();
        d.fadeStep = 4;
        fadeOutNow();
        noScroll();
        clearBoth();
    } else {
        wordsBelow = true;
        machine.maySkip = true;
        try { endings_.play(d.hero); }
        catch (Skip) { stopFilm(); endings_.onlyNumbers(d.hero); }
        machine.maySkip = false;
        fadeMusic(4);
        d.fadeStep = 3;
        fadeOutNow();
        clearBoth();
        musicEnds();
    }
    setWord(0x0A, 1);
    wanted[0] = 1;
    wanted[1] = 0;
    leave(NextProgram::Menu);
}

// With two drives the disks for the opening have to be asked for.
void FilmProgram::checkDrives() {
    if (d.byte(memory::OneDrive) || d.byte(memory::StartDrive) == d.byte(memory::SecondDrive)) return;
    d.byte(0x3228) = d.byte(memory::StartDrive);
    service(Service::DriveReady, {.ax = u16(6 << 8 | d.byte(memory::StartDrive))});
    service(Service::DriveReady, {.ax = u16(5 << 8 | d.byte(memory::SecondDrive))});
}

// 64 characters of its own for the text layer: edges in 16 heights and so on.
void FilmProgram::makeLetters(u8 set) {
    if (d.byte(0x648F) == set) return;
    d.byte(0x648F) = set;
    d.byte(memory::ArchiveOfPictures) = 5;
    d.byte(0x3328) = '5';
    d.byte(0x63BF + 7) = u8('0' + set);
    service(Service::LoadFile, {.ax = d.font, .cx = 0x800, .dx = 0x3321, .si = 0x63BF, .di = 0});
    for (u16 i = 0; i < 64; i++) screen.ownCharacter(u16(0x7620 + i), segment(d.font) + i * 32);
}

void FilmProgram::leave(NextProgram next) {
    service(Service::StopSound);
    d.word(memory::MusicWords) = 0x1000;
    restoreInterrupt();
    service(Service::Run, {.ax = u16(next)});
}
}

bool wordsBelow;
Program *makeFilms(Machine &m) { return new FilmProgram(m); }
}
