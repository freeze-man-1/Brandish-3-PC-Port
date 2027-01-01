// The projector of the opening and the endings: pictures from the disks, little animations, fades and scrolling that
// go on in the background, words on the screen. The films themselves are in opening.cpp and endings.cpp.
#pragma once
#include "engine.h"

namespace films {

// Fields of the data segment that only this program has.
struct FilmData {
    explicit FilmData(u8 *base) : base(base) {}
    u8 *const base;
    u8 &byte(u16 offset) const { return base[offset]; }
    Word &word(u16 offset) const { return *reinterpret_cast<Word *>(base + offset); }

    // ---- what goes on in the background, once a frame
    enum : u8 { FadeOut = 1, FadeIn = 2, Blend = 4, Special = 8, Flip = 0x10 };
    u8 &running = byte(0x6687);
    Word &flipPalette = word(0x6688);              // colours to be set with the change of the page, or 0
    Word &special = word(0x668A);                  // which special effect, a number of the original's
    u8 &gdcClock = byte(0x6425);

    // ---- colours of the picture loaded last, and copies
    static constexpr u16 Palette = 0x89E0, PaletteA = 0x668C, PaletteB = 0x66BC, PaletteC = 0x66EC;
    // ---- where the streams of changes to a picture begin
    Word &changesOffset = word(0x674E), &changesSegment = word(0x6750), &changes2Offset = word(0x6752), &changes2Segment = word(0x6754);

    // ---- rolling text
    Word &starsBlock = word(0x674C);
    Word &roll = word(0x6756), &rollBefore = word(0x6758), &rollText = word(0x675A), &rollCount = word(0x675C), &rollNew = word(0x675E);
    u8 &rollCue = byte(0x6760), &rollCueNumber = byte(0x6761);
    u8 *const rollWidths = base + 0x6762;          // 400 lines, how many words of 16 dots each has
    Word &skyLine = word(0x68F2), &skyLineBefore = word(0x68F4);
    Word &rollPlace = word(0x68F6), &rollPlaceBefore = word(0x68F8);
    Word &left = word(0x68FA), &turn = word(0x68FC);
    // ---- scrolling by the graphics chip: first word shown, lines (16ths) up to where it begins again at the top
    Word &scrollAt = word(0x68FE), &scrollLines = word(0x6900);
    u8 &scrollMode = byte(0x6902), &skySteps = byte(0x6904);

    // ---- colours that go round
    Word &glowAt = word(0x69BA), &glowWait = word(0x69BC), &glowPace = word(0x69BE);
    Word &wingAt = word(0x69A2), &wingWait = word(0x69A4), &wingPace = word(0x69A6);
    Word &blinkCount = word(0x69B8);

    // ---- words of the endings
    Word &wordsAt = word(0x76CE), &wordsLines = word(0x76D0);
    u8 &wordsAtOnce = byte(0x76D2);
    // two strips of the picture: start and lines of each, then the third
    struct Strip { Word start, lines; };
    Strip *const strips = reinterpret_cast<Strip *>(base + 0x76D4);
    Word &stripsLeft = word(0x76DA);
    // a line of words that appears in the dungeon scenes
    static constexpr u16 WordsBlock = 0xF100;      // 38 bytes a line, 16 lines
    Word &wordsPlace = word(0x773E), &wordsStep = word(0x7742);
    static constexpr u16 WordsPatterns = 0x6182;   // 16 steps of 16 lines: which dots to show already
};

class Film : public Engine {
public:
    explicit Film(Machine &);
    void frame();                                  // the frame interrupt

protected:
    FilmData f;

    // ---- background work
    void start(u8 what) { f.running |= what; }
    void stop(u8 what) { f.running &= u8(~what); }
    void done(u8 what) { waitWhile([&] { return (f.running & what) != 0; }); }
    void fadesEnd() { done(FilmData::FadeOut | FilmData::FadeIn); }
    void fadeOut(u8 step = 4) { d.fadeStep = step; start(FilmData::FadeOut); }
    void fadeIn(u8 step = 4) { d.fadeStep = step; start(FilmData::FadeIn); }
    void blendTo(u16 colours, u8 step) { d.fadeStep = step; blendTo(colours); }
    void blendTo(u16 colours) { beginBlend(colours); start(FilmData::Blend); }
    void blendEnds() { done(FilmData::Blend); }
    void startSpecial(u16 which) { f.special = which; start(FilmData::Special); }
    void coloursSent() { waitWhile([&] { return d.coloursChanged != 0; }); }
    void dark() { d.brightness = 0; }
    void bright() { d.brightness = 0xFF; }

    // ---- pages
    void clearBoth() { onBothPages([&] { clearPage(); }); }
    void flip(u16 colours = 0);                    // show what has been drawn, with the next frame
    void flipAndScroll();
    void pageZero();                               // draw and show the first page
    void scroll(u16 at, u16 lines) { f.scrollAt = at; f.scrollLines = lines; sendScroll(at); }
    void sendScroll(u16 at);
    void scrollEndless(int step);                  // one line further, round and round
    void noScroll() { scroll(0, 0x1900); }

    // ---- pictures
    void load(Archive, u8 number);                 // into the picture block, still packed
    void takePalette();                            // that of the picture loaded
    void takePalette(u16 to);
    void unpackPicture(u16 from, u16 offset, u16 over, u16 to);
    void unpackPicture(u16 over) { unpackPicture(d.picture, PaletteSize, over, d.picture); }
    void unpackPlanes(u16 from, u16 to);           // four of them, one behind the other
    void unpackPlanes(u16 from, u16 to, u16 apart);
    void drawPicture(u16 at) { drawPicture(d.picture, 0, at); }          // size in words and lines, then the planes
    void drawPicture(u16 block, u16 offset, u16 at);
    void drawFullPages(u16 block);                 // four planes of 32000 bytes
    void picture(Archive, u8 number, u16 over);    // load, take its colours, unpack
    void pictureOnPage(u16 at) { otherPage(); clearPage(); drawPicture(at); }
    void pictureOnPage(u16 block, u16 at) { otherPage(); clearPage(); drawPicture(block, 0, at); }
    void changeOver(u8 step = 4);                  // the old picture fades out, the one drawn meanwhile fades in
    // The upper part of a picture that is taller than the screen comes in by scrolling, four lines a time.
    void rollDown(int words, u16 planeApart, u16 from, u16 at, int steps, u8 frames);
    void drawBlock(u16 block, u16 planeApart, u16 from, u16 at, int words, int lines);
    // every plane straight on, without a frame
    void drawStraight(u16 block, u16 planeApart, u16 at, int words);

    // ---- moving pictures: streams that tell how the picture changes
    void rememberChanges() { f.changesOffset = d.unpacked.offset; f.changesSegment = d.unpacked.segment; }
    void rememberChanges2() { f.changes2Offset = d.unpacked.offset; f.changes2Segment = d.unpacked.segment; }
    struct Changes { u16 segment, offset; };
    Changes changes() const { return {f.changesSegment, f.changesOffset}; }
    Changes changes2() const { return {f.changes2Segment, f.changes2Offset}; }
    void applyChanges(Changes &, Screen::Plane, u16 at);
    void changePicture(Changes &, u16 at, u8 frames);                     // and show it for so long
    void changePictures(Changes &c, u16 at, u8 frames, int times) { while (times--) changePicture(c, at, frames); }

    // ---- text layer: black cells in front of the picture
    void coverNothing();
    void cover(u16 character, u16 cell, u16 rows, u16 pairs);
    void window(u16 cell, u16 rows, u16 pairs) { cover(1, 0, 25, 40); cover(0, cell, rows, pairs); }

    // ---- music
    void play(u8 song, u8 loop);
    void musicAt(u16 clock) { waitWhile([&] { return d.musicClock < clock; }); }
    void fadeMusic(u8 speed);

    // ---- words
    void narrate(u16 text);                        // text in the code of the program
    void rollLine(u16 &text, u16 at, u16 &width);
    void placeCharacter(u16 at);

    void click();                                  // waits for a button
    void stopFilm();                               // black, and nothing goes on in the background

private:
    u16 codeWord(u16 at) const { return u16(code(at) | code(u16(at + 1)) << 8); }
    void narrationAppears(u16 at, bool wide);
    void narrationAtOnce(u16 at, bool wide);
    void nextPageOfWords();
    void clearWords();
    void wordsAppear();
    void specialEffect();
    bool nextGlow(u16 phases);
    void glowOneColour(u16 table, u16 phases, u8 colour);
    void sendStrips();
    void moveBeyond(int step, int lines, u16 wrap);
protected:
    u8 &code(u16 at) const { return machine.memory()[CodeSegment * 16 + at]; }
};

// The special effects by the numbers that the original keeps for them: the places of its routines.
enum Special : u16 {
    Torches = 0x476E, SkyAndStars = 0x4E89, Clouds = 0x57B0, PictureUp = 0x6096, Wings = 0x62B3, Slide = 0x70DB, SlideOnce = 0x755B,
    Flicker = 0x78FD, PictureFalls = 0x7BAF, PictureRises = 0x7BDC, DownByLine = 0x7E24, Sideways = 0x819E, UpByLine = 0x837F, DownByLine2 = 0x88D1,
    Candles = 0x88FD, WordsAppear = 0x1978, WordsRoll = 0x1BF4, StopScroll = 0x0D57,
};
}
