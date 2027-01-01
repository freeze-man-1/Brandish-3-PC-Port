// What the screens need besides drawing: time that goes by, and the rest of the game.
#pragma once
#include "screen.h"

namespace draw {
// How a routine ends that was called with all registers on the stack: instead of a place where the game goes on (`next`, `stop`).
namespace way {
enum : u16 { Back = 1, NoCarry, WithCarry,     // the registers from the stack, then back to the caller, the carry as it is or as told
    BackTwice,                                 // the same, but back to the one who called the caller (a box)
    Last = BackTwice };
}
struct Registers {
    static constexpr int Nobody = -1, AnyArguments = -2;
    bool carryBefore = false;                  // argument
    bool zero = false;                         // only the rules use it
    int carry = Nobody;                        // result: 0 or 1. For a call, AnyArguments: the routine takes none
    u16 next = 0;                              // result: not 0 = the original goes on there, the stack as it is
    u16 ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0, bp = 0, sp = 0, ds = 0, es = 0;
    u8 al() const { return u8(ax); }
    u8 cl() const { return u8(cx); }
    u8 bl() const { return u8(bx); }
    u8 ah() const { return u8(ax >> 8); }
    void al(u8 v) { ax = u16((ax & 0xFF00) | v); }
};

// Places where the game waits; the number is the start of the original's loop.
enum class Wait : u16 {
    Counter = 0x0FBF,                          // DS:30A6 counts down
    Frame = 0x6103,                            // the timer has come
    Released = 0x41F2, Letter = 0x4215, NextPage = 0x4584, PageReleased = 0x45AF,        // talk
    Narration = 0x49B0, ListAnswer = 0x5DBC, SignRead = 0x4925, Answer = 0x54DE, SheetRead = 0x7997, TalkOver = 0x7E77,
    SoundTaken = 0x18D2, StartFrame = 0x00C5, Walking = 0x0FD1,  FramesOver = 0x0FC8, Click = 0x026C,  MusicGone = 0x592F, GameFaded = 0x5BE0, 
    PauseShown = 0x7136, PauseOver = 0x7187,
    ShopSheet = 0xD059, PrizeSheet = 0xCC70, ReelsShown = 0xC7A5, TextBlinks = 0xCDFB, AreaShown = 0xC9FE, AreaHeld = 0xC8AD, AreaGoesOn = 0xC8C3,     // in the programs of parlours.h
};

class Host {
public:
    virtual ~Host() = default;
    virtual void wait(Wait) = 0;               // until something else in the game has had its turn; whoever waits looks again and again
    template <class Done> void until(Wait at, Done done) { while (!done()) wait(at); }
    static constexpr u16 Service = 0;          // instead of a routine: the resident services (BX tells which), which load from the disks
    virtual void call(u16 routine, Registers &) = 0;       // a routine that has stayed with the original (or may have)
    [[noreturn]] virtual void leave(u16 place, u16 stack, const Registers *with = nullptr) = 0;     // the original goes on there and never comes back
};

// Another language: draws its own words for a text and says where they and the text's arguments end.
class Translation {
public:
    virtual ~Translation() = default;
    virtual bool print(bool narrow, u16 text, u16 &place, u16 &arguments) = 0;     // false: nothing for this text
    // texts that run: letter by letter
    enum Running : u8 { Talk, Message, Narration };
    virtual bool letter(Running, u16 &text, u8 &c, u16 place) = 0;                 // false: the game's own letter at `text` comes next
    virtual bool drawn(Running, u16 place, u8 c) = 0;                              // false: c is drawn like the game's own
    virtual bool breaksLines(Running) = 0;                                         // has broken the lines already
};
}
