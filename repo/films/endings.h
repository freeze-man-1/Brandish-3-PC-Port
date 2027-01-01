#pragma once
#include "memories.h"

namespace films {

class Endings : public Memories {
public:
    using Memories::Memories;
    void play(u8 hero);
    void onlyNumbers(u8 hero);                     // the last page, for those who have skipped the rest

private:
    void ares();
    void second();
    void third();
    void fourth();
    void others(u8 hero);

    void farewell();
    void tell(u8 number, u16 before, u16 after, u16 text);     // a picture and the words below it
    void showNow();                                // takes the picture loaded, fades over to it
    void lastPicture(u8 number, u16 after, u16 text);
    struct MemoryAt { u16 clock, stage; };
    void memories(u16 first, const MemoryAt (&later)[4]);
    void memory();
    void makeLetters();
    void changeOverTurned();
    void farewellToGirl();
    void sheRunsAfter();
    void ship();
    void drawShip(u16 from);
    void towers();
    void halvesPart();
    void pageOfBook(u8 number, u16 at, bool second);
    void secret(u8 number);

    // ---- the page of numbers
    void statistics(u8 number, u16 at, bool waits = true);
    void countUp();
    u32 worth(u16 item);
    void printPage(u16 text, u16 at);
};
}
