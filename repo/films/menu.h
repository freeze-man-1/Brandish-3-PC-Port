// The menu before the game: heroes and settings.
#pragma once
#include "engine.h"
#include "program.h"

namespace films {

class Menu final : public Program, Engine {
public:
    explicit Menu(Machine &);
    void run(const Registers &start) override;
    void frame() override;

private:
    static constexpr u8 Cancelled = 0xFF;
    static constexpr u8 Highlight = 2;
    static constexpr u8 Off = 0x80, White = 7, NotChosen = 0x81;         // colour of an entry; Off: it cannot be chosen
    static constexpr u8 NoHero = 0xFF;

    // ---- fields that only this program has
    u8 &drive = d.byte(memory::StartDrive), &otherDrive = d.byte(memory::SecondDrive), &driveKind = d.byte(0x31FD), &otherKind = d.byte(0x31FE);
    u8 &quiet = d.byte(memory::Quiet);                    // 1: the resident program is not to ask for disks

    // ---- program
    void prepare(const Registers &);
    void leave();
    void mainMenu();
    void setWord(u16 at, u16 value) { code(at) = u8(value); code(u16(at + 1)) = u8(value >> 8); }
    u8 &code(u16 at) const { return machine.memory()[CodeSegment * 16 + at]; }
    void setNext(NextProgram);

    // ---- pointer
    void hidePointer() override;
    void showPointer() override;
    void erasePointer();
    void drawPointer();
    void setShape(u8 shape);
    void setPointer(int x, int y);

    // ---- entries: a list of addresses, each of place, colour, text
    u16 entry(u16 list, int n) const { return d.word(u16(list + n * 2)); }
    u8 &entryColour(u16 at) const { return d.byte(u16(at + 2)); }
    void printList(u16 list);
    void printEntry(u8 number, u8 colour);
    u8 choose(u16 list);                  // number of the entry, from 1; Cancelled with the right button

    // ---- drawing
    void fillBox(u8 colour, int left, int top, int right, int bottom);
    void lineInColour(u8 colour, int x, int y, int toX, int toY);
    void panel(int left, int top, int right, int bottom);
    void clearRowsHidden(u16 at, int words, int rows);
    void clearMessage();
    void saveArea(u16 at, int rows, int words);
    void drawArea(u16 offset, u16 at, int rows, int words);
    void button(int number);
    void clearScreen();
    void openWindow(std::initializer_list<const int *> panels);
    void fadeAway() { d.fadeStep = 24; fadeOutNow(); }
    void comeBack() { d.fadeStep = 24; fadeInNow(); }
    void blendNow(u16 colours);
    void loadPicture(u8 number, u8 archive, u16 block, u16 offset);
    void drawPictureFile(u8 number, u8 archive, u16 at);
    void drawPacked(u16 block, u16 at);
    void mainScreen();
    void backToMain();
    void song(u8 number);
    void fadeMusic(u8 speed);

    // ---- heroes
    void chooseHero();
    void chooseAnyHero();
    void takeHero(u8 hero);
    void heroChosen();
    void biography();
    void portraitIn();
    void textIn();
    void portraitOut();
    void textOut();
    void maskedRows(u16 &from, u16 at, u16 masks);

    // ---- settings
    void displaySettings();
    void showDisplay();
    void soundSettings();
    void showSound();
    void changeSound();

    // ---- saved games: saves.cpp
    void loadState(u8 slot);
    void saveState(u8 slot);
    u16 checksum(u16 at);
    void readMaps(u16 name);
    void writeMaps(u16 name);
    void toUserDisk();
    void ownDirectory();
    void prepareMaps();
    void changeTexts();
};
}
