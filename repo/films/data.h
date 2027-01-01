// The data segment that the resident program, the menu and the films share. Numbers are the original's offsets.
#pragma once
#include "screen.h"
#include "../machine/memory.h"
#include "../machine/state.h"
#include <cstring>

namespace films {

struct Word {                                      // two bytes, low one first, at any address
    u8 low, high;
    operator u16() const { return u16(low | high << 8); }
    Word &operator=(u16 v) { low = u8(v); high = u8(v >> 8); return *this; }
    Word &operator=(const Word &w) { return *this = u16(w); }
    Word &operator+=(int v) { return *this = u16(*this + v); }
    Word &operator-=(int v) { return *this = u16(*this - v); }
    Word &operator++() { return *this += 1; }
    Word &operator--() { return *this -= 1; }
};
struct Pointer { Word segment, offset; };          // the other way round than usual

using memory::CodeSegment, memory::DataSegment;
constexpr int PaletteSize = 48;                    // 16 colours of blue, red, green

class Data {
public:
    explicit Data(u8 *memory) : base(memory + DataSegment * 16) {}
    u8 *const base;
    u8 *at(u16 offset) const { return base + offset; }
    u8 &byte(u16 offset) const { return base[offset]; }
    Word &word(u16 offset) const { return *reinterpret_cast<Word *>(base + offset); }

    u8 &hero = byte(memory::HeroProgram);

    // ---- settings of the player
    u8 &eightColours = byte(memory::Digital);
    u8 &soundDriver = byte(memory::SoundDriver);
    u8 &disketteOptions = byte(memory::DisketteOptions);
    u8 &saveFile = byte(memory::SlotInUse);

    // ---- sound
    u8 &musicState = byte(memory::MusicState);                 // bit 0: silent
    Word &musicClock = word(memory::MusicClock);
    u8 &fadeMusicNow = byte(memory::FadeRequest);
    u8 &fadeMusicSpeed = byte(memory::FadeSpeed);
    Word &effect = word(memory::SoundWanted);                   // low byte importance, high byte number
    u8 &effectsOff = byte(memory::SoundOff);

    // ---- memory blocks, as segments
    Word &picture = word(memory::BufferSegment), &tiles = word(memory::TileSegment), &font = word(memory::PictureSegment), &frames = word(memory::FrameSegment), &blockA = word(memory::SegmentA),
        &blockB = word(memory::SegmentB), &blockC = word(memory::SegmentC), &blockD = word(memory::SegmentD), &blockE = word(memory::SegmentE), &stage = word(memory::ShapeSegment);
    Pointer &packed = *reinterpret_cast<Pointer *>(base + 0x2FEA);
    Pointer &unpacked = *reinterpret_cast<Pointer *>(base + 0x2FEE);

    // ---- pointer, counters, pages and colours: these go on from one program to the next
    state::Console &console = state::now().console;
    u16 &pointerUnder = console.pointerUnder;                    // where the dots below it have been taken from; FFFF: it is not on the screen
    u16 &pointerLeft = console.pointerLimits[0], &pointerTop = console.pointerLimits[1], &pointerRight = console.pointerLimits[2], &pointerBottom = console.pointerLimits[3];
    u16 &pointerHidden = console.pointerHidden;
    u8 &buttons = console.buttons, &buttonsBefore = console.buttonsBefore;
    u16 &pointerX = console.pointerX, &pointerY = console.pointerY, &pointerDrawnX = console.shownX, &pointerDrawnY = console.shownY;
    u16 &polled = console.readArea, &polledX = console.readX, &polledY = console.readY;      // polled: the place, and in the high byte the buttons
    u8 &pointerFrozen = console.flipping, &pointerFixed = console.pointerLeft, &pointerShape = console.pointerShape;
    u16 &timer = console.frameTimer, &frame = console.frameCounter;                          // the frames go round and round
    u8 &shortTimer = console.counter;
    u16 &onePage = console.onePageOnly;                          // not 0: draw on this page only
    u8 &brightness = console.brightness, &brightness2 = console.blink, &fadeStep = console.fadeStep, &blend = console.crossFade, &coloursChanged = console.coloursChanged;
    u16 &blendTo = console.fadeTo;
    u8 &glowPhase = console.cyclePlace, &glowOff = console.cycleOff;
    u8 *const palette = console.allColours, *const paletteDifference = console.colourSteps;
    u8 &drawnPage = console.pageDrawn, &shownPage = console.pageShown;

    // ---- keyboard, one bit a key
    u8 *const keys = at(memory::Keys);

    u8 *const regions = at(memory::Areas);                // for every 8x8 dots: what the pointer means there
};
}
