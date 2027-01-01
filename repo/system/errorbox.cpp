#include "../machine/state.h"
#include "errorbox.h"
#include <cstring>
#include <initializer_list>

namespace resident {
namespace {
enum : u16 {
    Top = 0x34C5, Empty = 0x34F8, PathRow = 0x352B, DriveRow = 0x355E, AnyDriveRow = 0x3591, HowTo = 0x35C4, Escape = 0x35F7, Bottom = 0x362A,
    WriteFailed = 0x365D, ReadFailed = 0x3690, Protected = 0x36C3, NotReady = 0x36F6, WrongDisk = 0x3729, DiskError = 0x375C, KeyDisk = 0x378F,
};
constexpr int FirstRow = 33, Column = 62, Width = 34, PathLength = 46;
constexpr u16 HiddenPart = 0x800;
constexpr u8 White = 0xE1;
}

u16 jisOf(u8 first, u8 second) {
    u8 high = u8((first < 0xA0 ? first - 0x71 : first - 0xB1) * 2 + 1), low = u8(second >= 0x80 ? second - 1 : second);
    low -= 0x1F;
    if (low >= 0x7F) { low -= 0x5E; high++; }
    return u16(high << 8 | low);
}

void ErrorBox::row(int number, u16 text) const {
    const u16 start = u16((FirstRow + number) * Screen::Columns + Column);
    u16 to = start;
    const auto put = [&](u16 v) { screen_.text(to++, v); };
    if (!translated || !translated(ds_, text, FirstRow + number, Column)) while (const u8 c = b(text++)) {
        if (c < 0x20) continue;
        if (c < 0x80 || (c >= 0xA0 && c < 0xE0)) { put(c); continue; }
        const u16 jis = jisOf(c, b(text++));            // the screen takes the two bytes the other way round, less 20h, for each half
        const u16 code = u16((((jis >> 8) - 0x20) & 0x7F) | (jis & 0xFF) << 8);
        put(code);
        put(code | 0x80);
    }
    for (int i = 0; i < Width; i++) screen_.textAttribute(u16(start + i), White);
}

void ErrorBox::open(u16 error) {
    enum { FileNotFound = 2, KeyDiskWanted = 0x0E, NoMoreFiles = 0x12, WriteProtected = 0x13, DriveNotReady = 0x15, WriteFault = 0x1D, ReadFault = 0x1E };
    const auto wide = [this](u16 at, u8 first, u8 second) { b(at) = first; b(at + 1) = second; };
    wide(DriveRow + 14, 0x82, u8(0x60 + b(at::WantedDrive)));     // full width letter and digit
    wide(DriveRow + 29, 0x82, u8(0x4F + b(at::WantedDisk)));
    wide(AnyDriveRow + 30, 0x82, u8(0x4F + b(at::WantedDisk)));
    memset(&b(PathRow + 4), ' ', 44);
    for (u16 i = 0; i < PathLength && b(at::Path + i); i++) b(PathRow + 4 + i) = b(at::Path + i);

    u16 reason = DiskError;
    switch (error) {
    case WriteFault: reason = WriteFailed; break;
    case ReadFault: reason = ReadFailed; break;
    case WriteProtected: reason = Protected; break;
    case DriveNotReady: reason = NotReady; break;
    case FileNotFound: case NoMoreFiles: reason = WrongDisk; break;
    case KeyDiskWanted: reason = KeyDisk; break;
    }
    const bool noPath = error == NoMoreFiles || error == DriveNotReady || error == KeyDiskWanted;
    int n = 0;
    for (u16 text : {u16(Top), u16(Empty), reason, u16(noPath ? Empty : PathRow), u16(Empty), u16(b(at::AskAnyDrive) ? AnyDriveRow : DriveRow), u16(HowTo), u16(Escape), u16(Bottom)})
        row(n++, text);
    state::now().console.blink = b(at::Digital) ? 0 : 0x40;                     // the picture behind it gets dark
    screen_.textFrom(HiddenPart);
}

ErrorBox::Answer ErrorBox::answer(u8 buttons) const {
    if (b(at::Keys + 3) & 0x10) return Answer::Again;       // Return
    if (b(at::Keys) & 1) return Answer::Leave;              // Esc
    return !(buttons & 0x0C) && buttons & 3 ? Answer::Again : Answer::None;
}

void ErrorBox::close() {
    screen_.textFrom(0);
    state::now().console.blink = 0xFF;
    state::now().console.coloursChanged++;
    state::now().console.counter = 10;
}
}
