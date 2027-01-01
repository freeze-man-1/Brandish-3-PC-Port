// The box that tells what is wrong with a disk. It stands in the part of the text screen that is not shown otherwise.
#pragma once
#include "resident.h"
#include "../draw/screen.h"

namespace resident {
class ErrorBox {
public:
    ErrorBox(const Memory &m, Screen &screen, u16 data = DataSegment) : m_(m), screen_(screen), ds_(data) {}
    int (*translated)(unsigned short data, unsigned short text, int row, int column) = nullptr;      // draws a row in another language, 0: has none
    void open(u16 dosError);
    enum class Answer { None, Again, Leave };
    Answer answer(u8 pointerButtons) const;             // buttons as of Front::readPointer(); asked again and again
    void close();                                       // then wait until 30A6 has counted down to 0
private:
    const Memory &m_;
    Screen &screen_;
    u16 ds_;
    u8 &b(u16 o) const { return m_.byte(ds_, o); }
    void row(int number, u16 text) const;
};
u16 jisOf(u8 first, u8 second);                         // from shift JIS
}
