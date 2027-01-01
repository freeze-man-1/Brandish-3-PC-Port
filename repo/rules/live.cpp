// Runs the C++ rules in the live game, see live.h.
//
// The C++ functions sometimes need the rest of the game: show a message, draw the map, wait for a frame. That takes many
// frames at times. What the game itself enters runs on a stack of its own (Root). Whatever that asks for is called directly, on
// the same stack; only to let time pass, or for the few things that need the machine, all of it pauses. See ../draw/job.h.
#include "../draw/layers.h"
#include "../machine/begins.h"
#include "../draw/drawlive.h"
#include "../draw/job.h"
#include "live.h"
#include "fiber.h"
#include "maps.h"
#include "places.h"
#include "routines.h"
#include "b3game.h"
#include "who.h"
#include "../machine/machine.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>
using namespace rules;

extern "C" void b3m_stop(const char *why);
namespace live {
namespace {
constexpr u32 Code = CodeSegment * 16, Data = DataSegment * 16;
constexpr u16 InterruptFlag = 0x0200, Hero_ = memory::Creatures;
constexpr u16 Trap_ = 0xFFF4;                 // return address for calls out of C++; nothing is ever loaded there

// ---- the rest of the game, as far as the rules call it

namespace address {
enum : u16 { Message = 0x2494, Flash = 0x2466, CloseWindow = 0x3F31, Palette = 0x037A, Inventory = 0x3951, Life = 0x339F, Magic = 0x33F2,
    Strength = 0x3409, Intellect = 0x345F, Resist = 0x3478, Level = 0x3491, TargetGauge = 0x359D, Hero = 0x1CCF, Map = 0x29B7, Frame = 0x6006,
    WaitFrame = 0x0FBF, ChangeMap = 0x1549, Restart = 0x15C8, MapFrame = 0xB709, MapTakes = 0xB703, MapLooks = 0xB706, MapTrap = 0xB71E, MapDeath = 0xB721, MapBlocks = 0xB724,
    Pointer = 0x022E, PointerShape = 0x02B6, Marker = 0x0304, Modes = 0x463B,
    MiniMap = 0x2A17,                         // the middle of a routine: it wants all registers on the stack, above them the return address
    ShopSays = 0xC9B4, ShopQuiet = 0xC9E8, Purse = 0xC95D, Unmark = 0xCF86, Shelf = 0x47A6,
    HealerSays = 0xC88F, HealerQuiet = 0xC8C3, HealerPurse = 0xC838, SceneProgram = MonsterCode };
}
// What only the programs of the maps ask for (their scenes). First the steps in the order of rules::Stage.
struct StageRoutine { u16 at; u16 Registers::*text; bool number, placed = false; };
constexpr StageRoutine StageRoutines[] = {
    {0x2491, &Registers::si, false},          // MapMessage
    {0x021C, nullptr, false},          // HidePointer
    {0x0209, nullptr, false},          // ShowPointer
    {0xAAC8, &Registers::si, false},          // PlayMoves
    {0xA9F6, &Registers::si, true},          // Speaker
    {0xAA97, nullptr, false},          // SpeakerLeaves
    {0x41E6, &Registers::si, false},          // Says
    {0x7EA2, &Registers::bx, false},          // TalkWindow
    {0x7F7A, &Registers::si, false},          // TalkText
    {0x7F9F, nullptr, true},          // LoadTalk
    {0x1D38, nullptr, true},          // Bank1
    {0x1DDA, nullptr, true},          // Bank2
    {0x1E1C, nullptr, true},          // Bank3
    {0x1AD7, nullptr, true},          // ShopPictures
    {0x1BC7, nullptr, true},          // Area
    {0x3E04, &Registers::ax, false},          // Background
    {0x5E97, nullptr, true},          // Unblank
    {0x25D5, nullptr, false},          // CloseMessage
    {0x4997, &Registers::si, false, true},          // Name
    {0x0FC8, nullptr, false},          // Pause
    {0x1B15, nullptr, true},          // HeroProgram
    {0x419A, nullptr, false},          // ForgetTarget
    {0x5D8C, &Registers::bx, false},          // Menu
    {0x12C6, nullptr, false},          // FadeIn
    {0x81F3, &Registers::si, false},          // ShopScene
    {0x8158, &Registers::si, false},          // DoorScene
    {address::SceneProgram, &Registers::si, false},          // SceneProgram, whichever it is
    {0x1F23, nullptr, true},          // Music
    {0x1298, nullptr, true},          // Fade
    {0x5E9C, nullptr, true},          // Blank
    {0x0269, nullptr, false},          // WaitClick
    {0x7E4A, &Registers::bx, false},          // Talk
    {0x4F45, nullptr, false},          // Water
    {address::MiniMap, nullptr, false},
    {0x95D0, nullptr, false},          // Creatures
    {0x53E2, &Registers::si, false},          // Ask
    {0x5DB7, &Registers::si, false},          // Choose
    {0x53CE, &Registers::si, false},          // AskInTheMiddle, the healer
    {0x48C9, &Registers::si, true},          // Sign
    {0xAAFB, &Registers::si, false},          // SceneStep
    {0x293E, nullptr, false},          // ShowNotes
    {0x3022, nullptr, false},          // HideNotes
    {0x275C, &Registers::si, false, true},          // SmallText
    {0x7020, nullptr, false},          // Route
    {0x70AB, nullptr, false},          // QuickLoad
    {0x7056, nullptr, false},          // QuickSave
    {0x55A1, nullptr, false},          // Status
    {0x711D, nullptr, false},          // PauseScreen
    {0x7960, nullptr, false},          // Sheet
    {0x8F3F, &Registers::si, false},          // LeapSpell
    {0x299A, nullptr, false},          // Field
    {0x1810, nullptr, false},          // LoadLast
    {0x8A0C, nullptr, false},          // Box, four of them
    {0x8A10, nullptr, false},
    {0x8A14, nullptr, false},
    {0x8A18, nullptr, false},
};
constexpr u16 MiddleX = 0x150, MiddleY = 0x164;                    // where the healer asks
enum : u8 { MusicStage = 27, FadeStage, BlankStage, WaitClickStage, TalkStage, WaterStage, MiniMapStage, CreaturesStage, AskStage, ChooseStage, AskInTheMiddleStage, SignStage, SceneStepStage,
    ShowNotesStage, HideNotesStage, SmallTextStage, RouteStage, QuickLoadStage, QuickSaveStage, StatusStage, PauseStage, SheetStage, LeapStage, FieldStage, LoadLastStage, BoxStage };          // after those of rules::Stage
constexpr int SavedRegisters = 16;           // pusha
// The box drops two return addresses and the registers of whoever used it.
bool isBox(u16 entry) { return entry >= 0x8A0C && entry <= 0x8A18; }
int pushedFor(u16 entry) { return entry == address::MiniMap ? SavedRegisters : isBox(entry) ? SavedRegisters + 2 : 0; }

constexpr std::uint32_t ShopStart = 0xD461A368;

// ---- the emulated machine

u8 *ram() { return b3_ram(0, 0); }

Registers readRegisters() {
    const u16 flags = b3_get(B3_FLAGS);
    return {b3_get(B3_AX), b3_get(B3_BX), b3_get(B3_CX), b3_get(B3_DX), b3_get(B3_SI), b3_get(B3_DI), b3_get(B3_BP), bool(flags & 1), bool(flags & 0x40)};
}
void writeRegisters(const Registers &r) {
    b3_set(B3_AX, r.ax); b3_set(B3_BX, r.bx); b3_set(B3_CX, r.cx); b3_set(B3_DX, r.dx);
    b3_set(B3_SI, r.si); b3_set(B3_DI, r.di); b3_set(B3_BP, r.bp);
}
void writeFlags(const Registers &r) { b3_set(B3_FLAGS, u16((b3_get(B3_FLAGS) & ~0x41) | r.carry | r.zero << 6)); }
Registers fromDrawing(const draw::Registers &r) { return {r.ax, r.bx, r.cx, r.dx, r.si, r.di, r.bp, r.carryBefore, r.zero}; }
draw::Registers forDrawing(const Registers &r, u16 sp) {
    draw::Registers d;
    d.ax = r.ax; d.bx = r.bx; d.cx = r.cx; d.dx = r.dx; d.si = r.si; d.di = r.di; d.bp = r.bp;
    d.carryBefore = r.carry; d.zero = r.zero;
    d.sp = sp;
    d.ds = d.es = DataSegment;
    return d;
}

// ---- state

// The routines of one program, and where they begin.
struct Entries : std::vector<Routine> {
    Beginnings beginnings;
    void set(std::span<const Routine> routines) { assign(routines.begin(), routines.end()); beginnings.of(*this); }
    void none() { clear(); beginnings.none(); }
    bool at(u16 place, b3_fn, Take, void *to) const;
} mainEntries, heroEntries, monsterEntries, mapEntries;
constexpr u16 TableSize = 42;                 // 14 jumps
u8 seenMap[48]; int seenMapNumber = -1; u16 seenMapFrame;            // the start of the map program looked at last
int program = -1, monsterFile = -1;           // hero program and file of monsters in memory
u8 seenTable[40]; int seenNumber = -1; u16 seenFrame;                // of that file, when it was looked at last

// The page about the hero has another place in each of his programs: behind the look whether he is still, there is the jump to it.
u16 heroPage(const u8 *code) {
    static constexpr std::uint32_t look = 0xF958120F;
    for (const u8 *p = code + HeroCode, *end = p + HeroCodeSize; (p = pc98::findBegins(p, end, look, 5)) != end; p++)
        if (p[6] == 0xE9) return throughJumps(code, u16(p + 6 - code));
    return 0;
}

// The map of the last fight puts its own damage rules over strike (A0B9) and castAt (A258): jumps into file 47.
bool damageRulesReplaced() {
    static constexpr std::uint32_t strikeStart = 0x8D8565B6, castStart = 0xD285D255;
    const u8 *const code = ram() + Code;
    return pc98::begins(code + 0xA0B9, 4) != strikeStart || pc98::begins(code + 0xA258, 4) != castStart;
}

// ---- one routine under way

[[noreturn]] void goOver(u16 sp, u16 at, draw::Registers);
// There is no C++ for this place of the game's code: say which, and stop.
void nobodyFor(u16 at) {
    static char what[48];
    std::snprintf(what, sizeof what, "no C++ for the place %04X", at);
    b3m_stop(what);
}
class Call : public Outside {
public:
    Call(const Routine &, u16 stack, const Registers &);
    u16 run();                                // the results are in `now`; where it goes on, 0: it returns

    const Routine routine;
    Registers before, now;                    // registers at the start; of the C++ function
    const u16 stack;                          // stack pointer at the start: there is the return address
    Registers with;                           // for what the C++ function asks for, and the answer

    static u8 *data() { return ram() + Data; }

private:
    bool last = false;                        // the routine asked for is the last thing: nobody has to wait for its end
    bool heroGone = false;                    // a box came back to the one who used it
    bool looks = false;                       // nothing but the pointer has been asked for lately
    std::optional<Game> game_;

    void request(u16 what, Registers with);
    void elsewhere(draw::Pause);
    [[noreturn]] void over(u16 sp, u16 at);
    void sleep() {                            // until the picture, the music or an effect has had its turn
        b3_ww(DataSegment, u16(stack - 2), draw::Thread::current->trap);
        draw::pauseFor(draw::Pause::Sleep, u16(stack - 2));
    }
    bool question(u16 what, Registers &r);

    Registers ax(u16 v) const { Registers r = before; r.ax = v; return r; }
    Registers al(u8 v) const { Registers r = before; r.al(v); return r; }
    Registers si(u16 v) const { Registers r = before; r.si = v; return r; }
    void message(u16 text) override {
        // it is locked, will not open, wrong key, does not fit, not this one
        if (text == 0x73D2 || text == 0x73E5 || text == 0x747C || text == 0x74A6 || text == 0x74CE) { B3_LOCKED; }
        request(address::Message, si(text));
    }
    void flash(u8 times) override { request(address::Flash, al(times)); }
    void closeWindow(u8 window) override { request(address::CloseWindow, al(window)); }
    void palette(u16 which) override { request(address::Palette, si(which)); }
    void drawInventory() override { request(address::Inventory, before); }
    void drawLife() override { request(address::Life, before); }
    void drawMagic() override { request(address::Magic, before); }
    void drawStrength() override { request(address::Strength, before); }
    void drawIntellect() override { request(address::Intellect, before); }
    void drawResist() override { request(address::Resist, before); }
    void drawLevel() override { request(address::Level, before); }
    void drawTargetGauge() override { request(address::TargetGauge, before); }
    void drawHero(u16 programAndStyle) override { request(address::Hero, ax(programAndStyle)); }
    void drawMap() override { request(address::Map, before); }
    void drawFrame() override { request(address::Frame, before); }
    void waitFrame() override { request(address::WaitFrame, before); }
    void changeMap(u16 map, u16 place) override { Registers r = ax(map); r.dx = place; request(address::ChangeMap, r); }
    void mapDeath(u8 number) override { Registers r = al(number); r.bx = r.si; request(address::MapDeath, r); now.si = with.si; }     // some change it, and the list of creatures goes on from there
    bool mapTakes(Place &p, Slot *s) override { Registers r = before; r.dx = rules::word(p); r.bx = s ? game_->address(s) : 0; request(address::MapTakes, r); p = rules::place(with.dx); return with.carry; }
    bool mapLooks(Place p) override { Registers r = before; r.dx = rules::word(p); request(address::MapLooks, r); return with.carry; }
    // Asked again with nothing done in between, the pointer and the buttons are what they were until the next interrupt.
    Pointer readPointer() override { if (looks) sleep(); request(address::Pointer, before); looks = true; return {with.al(), with.ah()}; }
    void pointerShape(u8 shape) override { request(address::PointerShape, al(shape)); }
    void drawMarker(u8 mark) override { request(address::Marker, al(mark)); }
    void drawModes() override { request(address::Modes, before); }
    void shopSays(u8 line) override { request(line ? healer() ? address::HealerSays : address::ShopSays : healer() ? address::HealerQuiet : address::ShopQuiet, al(line)); }
    void drawPurse() override { request(healer() ? address::HealerPurse : address::Purse, before); }
    void drawShelf() override { request(address::Shelf, before); }
    // scenes of the maps
    bool stage(int which, u16 text, u16 number) {
        const StageRoutine &s = StageRoutines[which];
        Registers r = before;
        r.ax = u16(state::now().floor.disk << 8 | u8(number));              // AH: the disk for those that load something
        if (s.text) r.*s.text = text;
        if (s.placed) r.di = number;
        if (Stage(which) == Stage::HeroProgram) r.ax = number;
        if (which == AskInTheMiddleStage) { r.bx = MiddleX; r.cx = MiddleY; }
        if (s.at == address::SceneProgram && !text) r.si = before.si;       // this one reads nothing
        request(s.at, r);
        return with.carry;
    }
    bool stage(Stage s, u16 text, u16 number) override { return stage(int(s), text, number); }
    void music(u8 n) override { stage(MusicStage, 0, n); }
    void fadeMusic(u8 n) override { stage(FadeStage, 0, n); }
    void blankWindow(u8 n) override { stage(BlankStage, 0, n); }
    void waitClick() override { stage(WaitClickStage, 0, 0); }
    void talk(Creature &c) override { stage(TalkStage, game_->address(&c), 0); }
    void moveWater() override { stage(WaterStage, 0, 0); }
    void moveCreatures() override {
        const u16 kept = before.si;
        allCreatures(*game_);
        before.si = kept;
    }
    u16 sceneStep(u16 moves) override { stage(SceneStepStage, moves, 0); return with.si; }
    void waitFaded() override { while (!(data()[memory::MusicState] & 1)) sleep(); }
    // whole frames and the screens
    void turnOf(Creature &c) override { before.si = game_->address(&c); }
    void mapFrame() override { request(address::MapFrame, before); }
    void creatureProgram(Creature &) override;
    void companionProgram(Creature &) override;
    void pointerOnMap(bool on) override {
        constexpr u16 Title = memory::saved::FloorName, TitleAt = 0x4A63;
        stage(on ? ShowNotesStage : HideNotesStage, 0, 0);
        if (!on) stage(SmallTextStage, Title, TitleAt);
    }
    void screen(rules::Screen) override;
    // What the player opens in his turn ends the frame. So nothing of ours is pending while it is open, and the game can be saved.
    void endsFrame() { last = routine.entry == LoopHead; }
    void itemSheet(const Slot &) override { endsFrame(); stage(SheetStage, 0, 0); }
    void sign(u8 style, u16 text) override { stage(SignStage, text, style); }
    void openBox(u8 number, Slot &s) override {
        Registers r = before;
        r.si = Hero_;
        r.bx = game_->address(&s);
        heroGone = false;
        if (!state::now().shop.openBox) endsFrame();
        request(StageRoutines[BoxStage + number - 1].at, r);
        if (heroGone) wearItem(*game_, s);
    }
    Use specialEffect(u8 number) override {
        constexpr u8 Leap = 11, LastArea = 0x18, Tester = 1;
        if (number == Leap) return stage(LeapStage, Hero_, 0) ? Use::Kept : Use::Spent;
        // the other one shows the program of file 1 and brings the monsters back
        if (game_->areaNumber == LastArea) return Use::Spent;
        stage(Stage::ShopPictures, 0, Tester);
        stage(Stage::SceneProgram, 0, 0);
        stage(Stage::ShopPictures, 0, state::now().floor.monsters);
        return Use::Spent;
    }
    void drawMiniMap() override { stage(MiniMapStage, 0, 0); }
    void drawField() override { stage(FieldStage, 0, 0); }
    void loadLastSave() override { stage(LoadLastStage, 0, 0); }
    void restart() override { request(address::Restart, before); }
    u8 ask(u16 text) override { stage(healer() ? AskInTheMiddleStage : AskStage, text, 0); return with.al(); }
    u8 choose(u16 menu) override { stage(ChooseStage, menu, 0); return with.carry ? 0 : with.al(); }
    void unmarkShelf() override { request(address::Unmark, al(0xFF)); }
    bool healer() const { return monsterFile == HealerFile && routine.entry >= MonsterCode; }
    bool mapBlocks(u8 height, Place) override;
    bool mapTrap(const Creature &who, u16 height, u16 place, Trap &) override;
};

// The one the game has entered, with its stack. Those it calls are on that stack, too.
int onTrap(void *);
struct Root {
    Fiber fiber;
    draw::Thread thread{Trap_, onTrap};
    Routine routine;
    u16 stack = 0, next = 0;
    static void body(void *self) {
        Root &r = *static_cast<Root *>(self);
        Call call(r.routine, r.stack, readRegisters());
        r.next = call.run();
        if (r.routine.entry == LoopHead) r.play(call.now);
        writeRegisters(call.now);
        writeFlags(call.now);
    }
    [[noreturn]] void play(Registers);
};
std::vector<Root *> calls;                    // the ones under way, the innermost last
std::vector<std::unique_ptr<Root>> pool;
Root *innermost() { return calls.empty() ? nullptr : calls.back(); }

static_assert(std::is_trivially_destructible_v<Game>);           // a stack may be left as it is
Call::Call(const Routine &r, u16 sp, const Registers &given) : routine(r), before(given), stack(sp) {
    before.entry = routine.entry;
    if (routine.entry == LoopHead) before.si = Hero_;
    now = with = before;
    game_.emplace(bindGame(ram(), this, program));
    game_->lastFight = damageRulesReplaced();
}
u16 Call::run() {
    routine.run(*game_, now);
    if (!(routine.results & Carry)) now.carry = with.carry;
    if (!(routine.results & Zero)) now.zero = with.zero;
    if (now.returns || !routine.chooses) return now.returns ? 0 : routine.stop;
    // The program has a list of where its events begin; where that is stands behind the first 7 bytes there.
    constexpr u16 First = 0x2004, List = 7;
    const u8 *const code = ram() + Code;
    const auto word = [&](u16 at) { return u16(code[at] | code[u16(at + 1)] << 8); };
    now.di = u16(now.di - First);
    return throughJumps(code, word(u16(now.di + word(u16(routine.stop + List)))));
}

void Call::elsewhere(draw::Pause p) {
    draw::Registers d = forDrawing(with, 0);
    draw::elsewhere(p, d);
    with = fromDrawing(d);
}
// The machine goes on there, and nothing here comes back.
[[noreturn]] void goOver(u16 sp, u16 at, draw::Registers r) {
    if (r.carry < 0) r.carry = r.carryBefore;
    draw::setMachineRegisters(r);
    draw::Thread::current->pause = {draw::Pause::Over, sp, at, 0, bool(b3_known(CodeSegment, at))};
    for (;;) Fiber::pause();
}
void Call::over(u16 sp, u16 at) {
    goOver(sp, at, forDrawing(with, 0));
}
void Call::request(u16 what, Registers r) {
    with = r;
    looks &= what == address::Pointer || what == address::PointerShape;
    if (what == address::ChangeMap || what == address::Restart) {  // it starts the game loop anew
        over(routine.entry == LoopHead ? u16(stack - 2) : stack, what);              // the loop has nobody to return to; what begins it anew takes one return address off the stack
    }
    const u16 trap = draw::Thread::current->trap, to = throughJumps(ram() + Code, what), sp = u16(stack - 2 - pushedFor(what));
    b3_ww(DataSegment, stack - 2, last ? routine.stop : trap);
    if (!last && !isBox(what)) {
        draw::Registers d = forDrawing(with, sp);
        if (what == address::MiniMap ? draw::drawPiece(to, d) : draw::callDirectly(to, d)) { with = fromDrawing(d); return; }
    }
    if (isBox(what)) {
        const u16 saved[] = {with.di, with.si, with.bp, 0, with.bx, with.dx, with.cx, with.ax};
        for (u16 i = 0; i < 8; i++) b3_ww(DataSegment, u16(sp + 2 + 2 * i), saved[i]);
        b3_ww(DataSegment, sp, trap);
        with.bp = u16(sp + 2);
    }
    if (last) over(sp, to);
    const u16 gone = isBox(what) ? u16(stack - 2 - SavedRegisters) : u16(0);
    elsewhere({draw::Pause::Elsewhere, sp, to, stack, bool(b3_known(CodeSegment, to)), gone});
    heroGone = gone && b3_get(B3_SP) == gone;
}

// Some answers begin with comparisons of AL, the kind of question. `known` is asked at each place they lead to.
template <class Known> bool byQuestion(const u8 *code, u16 at, u8 al, Known known) {
    enum : u8 { Below = 0x72, NotBelow = 0x73, Equal = 0x74, NotEqual = 0x75, Above = 0x77, Negative = 0x78, Short = 0xEB, Long = 0xE9 };
    int with = -1;
    for (int i = 0; i < 16; i++) {
        if (known(at)) return true;
        const u8 *const c = code + at;
        if (c[0] == 0x84 && c[1] == 0xC0) { with = 0; at += 2; continue; }
        if (c[0] == 0x3C) { with = c[1]; at += 2; continue; }
        const u8 how = c[0];
        if (how == Long) { at = u16(at + 3 + (c[1] | c[2] << 8)); continue; }
        if (how != Short && (with < 0 || (how != Below && how != NotBelow && how != Equal && how != NotEqual && how != Above && how != Negative))) return false;
        const bool yes = how == Short || (how == Below ? al < with : how == NotBelow ? al >= with : how == Equal ? al == with : how == NotEqual ? al != with : how == Above ? al > with : u8(al - with) >= 0x80);
        at = u16(at + 2 + (yes ? int8_t(c[1]) : 0));
    }
    return false;
}
void lookForPrograms();
// Short questions to the map program, which only compares numbers: asked on the spot.
bool Call::question(u16 what, Registers &r) {
    const u16 at = throughJumps(ram() + Code, what);
    lookForPrograms();
    const u8 *const code = ram() + Code;
    if (byQuestion(code, at, r.al(), [&](u16 from) {
        if (nothingAt(code, from, r.carry)) return true;
        const auto e = std::find_if(mapEntries.begin(), mapEntries.end(), [&](const Routine &e) { return e.entry == from && !e.applies; });
        if (e == mapEntries.end()) return false;
        r.entry = from;
        e->run(*game_, r);
        return true;
    })) return r.carry;
    u16 next;
    draw::Registers d = forDrawing(r, u16(stack - 2));
    if (!callRule(at, u16(stack - 2), d, next)) nobodyFor(at);
    r = fromDrawing(d);
    return r.carry;
}
bool Call::mapBlocks(u8 height, Place p) {
    Registers r = ax(height);
    r.dx = rules::word(p);
    return question(address::MapBlocks, r);
}
bool Call::mapTrap(const Creature &who, u16 height, u16 place, Trap &trap) {
    Registers r = ax(height);
    r.dx = place;
    r.si = game_->address(&who);
    question(address::MapTrap, r);
    if (r.carry) trap = {0, r.ax, r.dx};
    return r.carry;
}

void lookForPrograms();
// Each creature's program is C++ as well.
void Call::creatureProgram(Creature &c) {
    constexpr u8 FirstMonster = 20, FirstOfMap = 11, LastOfMap = 16;
    lookForPrograms();
    const u8 *const code = ram() + Code, n = c.program;
    u16 entry;
    if (n >= FirstMonster) {
        if (monsterFile == state::now().floor.monsters && monsterKnown(*game_, c)) return void(monsterProgram(*game_, c, u8(monsterFile), u8(n - FirstMonster), with.al()));
        const u16 table = u16(MonsterCode + 2 * (n - FirstMonster));
        entry = u16(code[table] | code[table + 1] << 8);
    } else {
        if (n < FirstOfMap || n > LastOfMap) return;
        if (!mapEntries.empty() && mapCreatureWritten(game_->mapNumber, n)) return void(mapCreature(*game_, c, game_->mapNumber, n, with.dx));
        entry = throughJumps(code, u16(MapCode + 3 * (n - 7)));
    }
    if (bool unused; !nothingAt(code, entry, unused)) request(entry, before);
}
void Call::companionProgram(Creature &c) { rules::companionProgram(*game_, c); }
void Call::screen(rules::Screen s) {
    static constexpr u8 stages[] = {RouteStage, QuickLoadStage, QuickSaveStage, StatusStage, 0, PauseStage};
    endsFrame();
    if (s != rules::Screen::Hero) return void(stage(stages[int(s)], 0, 0));
    request(heroPage(ram() + Code), before);
}

// ---- the list of calls

Root &push(const Routine &routine) {
    if (pool.size() == calls.size()) pool.push_back(std::make_unique<Root>());
    Root &r = *pool[calls.size()];
    calls.push_back(&r);
    r.routine = routine;
    r.stack = b3_get(B3_SP);
    r.thread.pause = {};
    r.fiber.start(Root::body, &r);
    return r;
}
// The game may drop its stack (death, back to the menu). A native call is alive while its return address is still in place.
void forgetDead() {
    if (b3m_machine().aside()) return;        // what runs beside the game says nothing about it
    const bool ownStack = b3_get(B3_SS) == DataSegment;
    while (Root *c = innermost()) {
        const u16 sp = b3_get(B3_SP);
        if (c->thread.rests() && sp == c->stack && b3_get(B3_IP) == c->thread.pause.rest) return;
        // between two frames the CPU may stand just behind the return, before anybody has noticed it
        const u16 ip = b3_get(B3_IP);
        const bool back = ip == Trap_ && sp == c->stack, alive = !ownStack || sp < c->stack || back;
        // A game saved by build 8.4 or older may have been stopped with flags, segment and place where the return address was.
        const u16 below = b3_rw(DataSegment, c->stack - 2);
        const bool interrupted = sp < c->stack && b3_rw(DataSegment, c->stack - 4) == CodeSegment && b3_rw(DataSegment, c->stack - 6) == Trap_;
        if (alive && (back || below == Trap_ || interrupted)) return;
        calls.pop_back();
    }
}

int proceed(Root &r) {
    if (!draw::resume(r.fiber, r.thread)) {
        draw::carryOut(r.thread);
        if (r.thread.pause.what == draw::Pause::Over) calls.pop_back();
        return B3_JUMPED;
    }
    calls.pop_back();
    b3_set(B3_SP, r.stack);
    if (!r.next) return B3_RET;
    draw::goOn(r.next);
    return B3_JUMPED;
}
int onTrap(void *) {
    Root *r = innermost();
    return r && b3_get(B3_SS) == DataSegment && draw::arrived(r->thread) ? proceed(*r) : int(B3_NOTMINE);
}

// ---- entries

void lookForPrograms();

bool applies(const Routine &routine, Registers r) {
    if (!routine.applies) return true;
    const Game g = bindGame(ram(), nullptr, program);
    r.entry = routine.entry;
    return routine.applies(g, r);
}
int enter(const Routine &routine) {
    if (b3_get(B3_SS) != DataSegment || b3_get(B3_DS) != DataSegment) return B3_NOTMINE;
    forgetDead();
    return applies(routine, readRegisters()) ? proceed(push(routine)) : int(B3_NOTMINE);
}
// Programs come and go in the same memory. What is known of one may be out of date while another one is being loaded.
bool heroThere() { return program >= 0 && sameHeroProgram(ram() + Code, program); }
bool monstersThere() { return seenNumber == state::now().floor.monsters && !memcmp(ram() + Code + MonsterCode, seenTable, sizeof seenTable); }

int onMain(void *user) {
    lookForPrograms();
    return program < 0 ? int(B3_NOTMINE) : enter(mainEntries[reinterpret_cast<std::size_t>(user)]);
}
int onHero(void *user) { return heroThere() ? enter(heroEntries[reinterpret_cast<std::size_t>(user)]) : int(B3_NOTMINE); }
int onMonster(void *user) {
    lookForPrograms();
    const std::size_t i = reinterpret_cast<std::size_t>(user);
    return program >= 0 && monsterFile >= 0 && i < monsterEntries.size() ? enter(monsterEntries[i]) : int(B3_NOTMINE);
}

bool mapThere() { return seenMapNumber == *state::now().find(ram() + Data, memory::MapNumber) && !memcmp(ram() + Code + MapCode, seenMap, sizeof seenMap); }
int onMap(void *user) {
    const std::size_t i = reinterpret_cast<std::size_t>(user);
    return program >= 0 && mapThere() && i < mapEntries.size() ? enter(mapEntries[i]) : int(B3_NOTMINE);
}

bool Entries::at(u16 place, b3_fn fn, Take take, void *to) const {
    return beginnings.each(place, ram() + Code + place, [&](std::size_t i) { return take({fn, reinterpret_cast<void *>(i)}, to); });
}

void lookForPrograms() {
    const u8 *const code = ram() + Code;
    if (!heroThere()) {
        const int found = heroProgramIn(code);
        if (found != program) {
            heroEntries.none();
            program = found;
            if (program >= 0) heroEntries.set(heroRoutines(code, program));
        }
    }
    // What is not known yet may still be on its way: look again with each frame, but not more often.
    const u16 frame = state::now().console.frameCounter;
    if (!mapThere() || (mapEntries.empty() && frame != seenMapFrame)) {
        seenMapFrame = frame;
        seenMapNumber = *state::now().find(ram() + Data, memory::MapNumber);
        memcpy(seenMap, code + MapCode, sizeof seenMap);
        mapEntries.set(mapRoutines(code, u8(seenMapNumber)));
    }
    if (monstersThere() && (monsterFile >= 0 || frame == seenFrame)) return;
    seenFrame = frame;
    seenNumber = state::now().floor.monsters;
    memcpy(seenTable, code + MonsterCode, sizeof seenTable);
    const int found = monsterFileIn(code, u8(seenNumber));
    if (found == monsterFile) return;
    monsterEntries.none();
    monsterFile = found;
    if (monsterFile >= 0) monsterEntries.set(monsterRoutines(code, monsterFile));
}

// The shop program or the one of a new map begins; its first routine comes at once, even in the picture in which half of it was seen.
void lookNow() {
    const u16 frame = state::now().console.frameCounter;
    if (mapEntries.empty()) seenMapFrame = u16(~frame);
    if (monsterFile < 0) seenFrame = u16(~frame);
    lookForPrograms();
}
// Which rule would begin at this place now?
const Routine *ruleAt(u16 at) {
    void *user;
    const b3_fn fn = b3_who(CodeSegment, at, &user);
    const std::size_t i = reinterpret_cast<std::size_t>(user);
    const Entries *const list = fn == onMain ? &mainEntries : fn == onHero && heroThere() ? &heroEntries : fn == onMonster && monsterFile >= 0 ? &monsterEntries : fn == onMap && mapThere() ? &mapEntries : nullptr;
    return list && program >= 0 && i < list->size() ? &(*list)[i] : nullptr;
}
// ---- the course of the game: frame after frame. What a frame opens may take the machine away (Over); then this begins again when
// the machine comes back to the head of the loop.
void Root::play(Registers rules) {
    constexpr u16 DropMessage = 0x13FD, Pause = 0x1411;
    for (;;) {
        draw::Registers r = forDrawing(rules, u16(stack - 2));
        const draw::Routine *const pause = b3_draw_routine(Pause);
        if (!pause || !draw::drawPiece(DropMessage, r)) goOver(stack, DropMessage, r);
        r.sp = stack;
        draw::look(*pause, r);                // here the game rests until the next frame
        lookForPrograms();
        void *user;
        if (program < 0 || b3_who(CodeSegment, LoopHead, &user) != onMain) goOver(stack, LoopHead, r);       // somebody comes between two frames
        Call call(routine, stack, fromDrawing(r));
        call.run();
        rules = call.now;
    }
}
// With each picture the program of the map is asked whether colours change.
struct EveryPicture {
    Fiber fiber;
    draw::Thread thread{Trap_, nullptr};
} everyPicture;
void askMap(void *) {
    constexpr u16 MapScene = 0xB727;
    draw::Registers r = draw::machineRegisters();
    r.ax = 0;
    r.ds = r.es = DataSegment;
    r.sp = u16(r.sp - 2);
    if (!draw::callDirectly(MapScene, r)) nobodyFor(MapScene);
}
int onStart(void *) { lookNow(); return B3_NOTMINE; }
// The table of jumps a map's program begins with.
int onTable(void *user) {
    if (b3_get(B3_CS) != CodeSegment) return B3_NOTMINE;
    lookNow();
    const u16 at = u16(reinterpret_cast<std::size_t>(user)), to = throughJumps(ram() + Code, at);
    if (to == at) return B3_NOTMINE;
    draw::goOn(to);
    return B3_JUMPED;
}

}
}

// ---- for the front end

using namespace live;

uint16_t b3_rules_place(uint16_t at) {
    if (at >= MapCode) lookNow(); else lookForPrograms();
    return throughJumps(ram() + Code, at);
}
bool live::callRule(u16 at, u16 sp, draw::Registers &r, u16 &next) {
    const Routine *const routine = ruleAt(at);
    const Registers given = fromDrawing(r);
    if (!routine || at == LoopHead || r.ds != DataSegment || !applies(*routine, given)) return false;
    Call call(*routine, sp, given);
    next = call.run();
    const u16 es = r.es;
    r = forDrawing(call.now, sp);
    r.es = es;
    return true;
}
bool live::nothingAt(const u8 *code, u16 at, bool &carry) {
    constexpr u8 Return = 0xC3, ClearCarry = 0xF8, SetCarry = 0xF9;
    const u8 first = code[at];
    if (first == Return) return true;
    if ((first != ClearCarry && first != SetCarry) || code[u16(at + 1)] != Return) return false;
    carry = first == SetCarry;
    return true;
}

void b3_rules_start(void) { mainEntries.set(mainRoutines()); lookForPrograms(); }
void b3_rules_arrived(void) { if (b3_get(B3_IP) == MonsterCode || b3_get(B3_IP) >= HeroCode) lookForPrograms(); }
int b3_rules_busy(void) {
    forgetDead();
    return calls.size() > (innermost() && innermost()->thread.rests() ? 1u : 0u);
}
void b3_rules_picture(void) {
    everyPicture.thread.pause = {};
    everyPicture.fiber.start(askMap, nullptr);
    if (!draw::resume(everyPicture.fiber, everyPicture.thread)) nobodyFor(everyPicture.thread.pause.at);
}
void b3_rules_loaded(void) { calls.clear(); }                     // they belonged to the game before

bool rulesAt(u16 at, Take take, void *to) {
    if (at == Trap_) return take({onTrap, nullptr}, to);
    if (at == MonsterCode && pc98::begins(ram() + Code + MonsterCode, 5) == ShopStart && take({onStart, nullptr}, to)) return true;
    if (at >= MapCode && at < MapCode + TableSize && (at - MapCode) % 3 == 0 && take({onTable, reinterpret_cast<void *>(std::size_t(at))}, to)) return true;
    return at != LoopHead && mainEntries.at(at, onMain, take, to);
}
// They may be asked for the head of the loop, too, but others leave the loop there, or come between two frames: so the loop itself is the last.
bool programsAt(u16 at, Take take, void *to) {
    return heroEntries.at(at, onHero, take, to) || mapEntries.at(at, onMap, take, to) || monsterEntries.at(at, onMonster, take, to) ||
        (at == LoopHead && mainEntries.at(at, onMain, take, to));
}
