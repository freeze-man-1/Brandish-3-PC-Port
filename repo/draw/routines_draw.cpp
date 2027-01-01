#include "routines_draw.h"
#include "parlours.h"
#include "services.h"

namespace draw {
namespace {
using P = Painter;
using R = Registers;
constexpr auto W = Routine::Waits, U = Routine::Player, L = Routine::Look;
constexpr unsigned All = AX | BX | CX | DX | SI | DI | BP;      // nobody looks at any
Painter::Box box(const R &r) { return {r.bx, r.cx, r.si, r.di}; }

#define HERO(N, AT, OPENS, LOOKS, CARRIED) \
    {"hero page " #N, AT, OPENS, [](P &p, R &r) { p.heroPage(r, AT + 0x2A); }, 0, 0, false, W}, \
    {"hero page look " #N, AT + 0x2A, LOOKS, [](P &p, R &r) { r.next = p.heroPageLook(r, AT + 0x2A, AT + 0x83, way::Back); }, All, way::Back, false, L}, \
    {"hero page again " #N, AT + 0x83, CARRIED, [](P &p, R &r) { p.hidePointer(); p.flipDrawn(); p.heroSheet(); p.flipShown(); p.showPointer(); r.next = AT + 0x2A; }, All, 0, false, W},

const Routine list[] = {
    // pages, pointer, colours
    {"hidePointer", 0x021C, 0x4482B049, [](P &p, R &) { p.hidePointer(); }},
    {"showPointer", 0x0209, 0x1D81C74D, [](P &p, R &) { p.showPointer(); }},
    {"choosePointer", 0x02B6, 0x07B60208, [](P &p, R &r) {
        const bool marker = r.al() >= 0x10 && r.al() != p.console.pointerShape;
        p.choosePointer(r.al());
        if (marker) r.ax = word(p.self.marker, r.ah());
    }},
    {"markerPointer", 0x0304, 0xA50185A0, [](P &p, R &r) { p.markerPointer(r.al()); }},
    {"shiftPointer", 0x03F1, 0x8D75B7AB, [](P &p, R &) { p.shiftPointer(); }},
    {"setArea", 0x037A, 0x05E8B0A5, [](P &p, R &r) { p.setArea(r.si); }},
    {"drawPointer", 0x0431, 0xA6C75C34, [](P &p, R &) { p.drawPointer(); }},
    {"drawPointerOnNext", 0x06C3, 0xA6C75C34, [](P &p, R &) { p.drawPointerOnNext(); }},
    {"erasePointer", 0x0954, 0x1EB0209A, [](P &p, R &) { p.erasePointer(); }},
    {"pointerMoved", 0x0A8D, 0x7702E180, [](P &p, R &) { p.pointerMoved(); }, AX | CX | SI | DI},
    {"flipDrawn", 0x1014, 0x3B9E9FD4, [](P &p, R &) { p.flipDrawn(); }},
    {"flipShown", 0x1048, 0xBBD16FCC, [](P &p, R &) { p.flipShown(); }},
    {"pen", 0x0FDA, 0x65013F52, [](P &p, R &r) { p.pen(r.ah(), r.al()); }},
    {"penDone", 0x100C, 0xC90379AD, [](P &p, R &) { p.penDone(); }},
    {"sendColours", 0x11A7, 0x58EBAB15, [](P &p, R &) { p.sendColours(); }},
    {"newColours", 0x1360, 0x72FE873A, [](P &p, R &r) { p.newColours(r.si); }},
    {"clear", 0x20AE, 0x0835FD74, [](P &p, R &) { p.clear(); }},
    {"clearPage", 0x20CF, 0xAB60950C, [](P &p, R &) { p.clearPage(); }},
    {"copyPages", 0x2425, 0xCD99CCE8, [](P &p, R &) { p.copyPages(); }},
    {"clearText", 0x5E6C, 0xCAC6E945, [](P &p, R &) { p.clearText(0); }},

    // text
    {"print", 0x20F9, 0x157B6112, [](P &p, R &r) { r.si = p.print(r.si, r.di).next; }},
    {"printFromCode", 0x20F6, 0xA39AFBD7, [](P &p, R &r) { p.copyFromCode(r.si); r.si = p.print(0xF300, r.di).next; }},
    {"printSmall", 0x275C, 0x157B6112, [](P &p, R &r) { r.si = p.printSmall(r.si, r.di).next; }},
    {"printNarrow", 0x400B, 0x157B6112, [](P &p, R &r) { r.si = p.printNarrow(r.si, r.di).next; }},
    {"copyFromCode", 0x4622, 0x422E6FDB, [](P &p, R &r) { p.copyFromCode(r.si); r.si = 0xF300; }},
    {"wideGlyph", 0x1057, 0x8AEDB2A3, [](P &p, R &r) { p.wideGlyph(r.ax); }},
    {"narrowGlyph", 0x10DD, 0x8AEDB2A3, [](P &p, R &r) { p.narrowGlyph(r.ax); }},
    {"printWide", 0x2300, 0x0835FD74, [](P &p, R &r) { p.printWide(r.di); }},
    {"printHalf", 0x2345, 0x8105B853, [](P &p, R &r) { p.printHalf(r.di); }},
    {"smallCharacter", 0x286F, 0x0835FD74, [](P &p, R &r) { p.smallCharacter(r.al(), r.di); }},
    {"jisOf", 0x22E0, 0x82A14876, [](P &p, R &r) { r.ax = p.jisOf(r.ax); }},
    {"decimalsOfByte", 0x4B33, 0xEF1FCC23, [](P &p, R &r) { p.decimals(r.al()); }},
    {"decimals", 0x4B38, 0x377EC6D9, [](P &p, R &r) { p.decimals(r.ax); }},

    // boxes, windows
    {"frame", 0x313D, 0x89AAE42A, [](P &p, R &r) { p.frame(box(r), r.ah(), r.al()); }},
    {"frame on both", 0x311C, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.frame(box(r), r.ah(), r.al()); }); }},
    {"frameSized", 0x31E3, 0x28AA4B77, [](P &p, R &r) { p.frameSized(r.di, r.si, r.bx, r.cx, r.ah(), r.al()); }},
    {"frameSized on both", 0x31C2, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.frameSized(r.di, r.si, r.bx, r.cx, r.ah(), r.al()); }); }},
    {"block", 0x3264, 0x38ABAF32, [](P &p, R &r) { p.block(box(r), r.ah(), r.al()); }},
    {"block on both", 0x3243, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.block(box(r), r.ah(), r.al()); }); }},
    {"line", 0x305A, 0x89AAE42A, [](P &p, R &r) { p.line(box(r), r.ah(), r.al()); }},
    {"line on both", 0x3039, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.line(box(r), r.ah(), r.al()); }); }},
    {"blockOfWords", 0x330E, 0x0FFCA5D7, [](P &p, R &r) { p.blockOfWords(r.di, r.dx, r.cx, r.ah(), r.al()); }},
    {"blockOfWords on both", 0x32ED, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.blockOfWords(r.di, r.dx, r.cx, r.ah(), r.al()); }); }},
    {"window", 0x3FF0, 0xB0B41C66, [](P &p, R &r) { p.window(box(r)); }},
    {"titledWindow", 0x3F7B, 0x48E07D6B, [](P &p, R &r) { p.titledWindow(box(r), r.dx); }},
    {"keep", 0x3E8D, 0x19CF519F, [](P &p, R &r) { p.keep(r.si, r.dx, r.cx); }},
    {"bringBack", 0x3EDC, 0x6ECCACC7, [](P &p, R &) { p.bringBack(); }},
    {"putPicture", 0x3EF3, 0x3E20162D, [](P &p, R &r) { p.putPicture(r.ds, r.si, r.di, r.dx, r.cx); }},
    {"slideButton", 0x3F31, 0x4B152110, [](P &p, R &r) { p.slideButton(r.al()); }},
    {"clearMessage", 0x25D5, 0x0835FD74, [](P &p, R &) { p.clearMessage(); }},
    {"clearMessagePage", 0x25F6, 0xDE25FFD4, [](P &p, R &) { p.clearMessagePage(); }},
    {"scrollMessage", 0x2667, 0x0835FD74, [](P &p, R &) { p.scrollMessage(); }},

    // panel
    {"allGauges", 0x338C, 0x500E3361, [](P &p, R &) { p.allGauges(); }},
    {"drawLife", 0x339F, 0xB9FEBCC7, [](P &p, R &) { p.drawLife(); }},
    {"drawMagic", 0x33F2, 0xA4D533BA, [](P &p, R &) { p.drawMagic(); }},
    {"drawStrength", 0x3409, 0xEF97E7F3, [](P &p, R &) { p.drawStrength(); }},
    {"drawIntellect", 0x345F, 0x93CCCA32, [](P &p, R &) { p.drawIntellect(); }},
    {"drawResist", 0x3478, 0x93CCCA32, [](P &p, R &) { p.drawResist(); }},
    {"drawLevel", 0x3491, 0x26CDB19B, [](P &p, R &) { p.drawLevel(); }},
    {"drawTarget", 0x359D, 0x5861F8D5, [](P &p, R &) { p.drawTarget(); }, AX | BX | CX | DX | SI | DI},
    {"forgetTarget", 0x419A, 0xA33C4A6C, [](P &p, R &) { p.forgetTarget(); }, AX | DI},
    {"clearTarget", 0x413B, 0x5F019F33, [](P &p, R &) { p.clearTarget(); }},
    {"number", 0x36B4, 0x0976FCF3, [](P &p, R &r) { p.number(r.si, r.di); }},
    {"clearSmall", 0x374E, 0x52018ABC, [](P &p, R &r) { p.clearSmall(r.di); }},
    {"gauge", 0x37B4, 0xC8DEE2E1, [](P &p, R &r) { p.gauge(r.al(), r.ah(), r.di); }},
    {"inventory", 0x3951, 0x6B5C947F, [](P &p, R &) { p.inventory(); }},
    {"item", 0x3A0F, 0x6A391017, [](P &p, R &r) { p.item(r.si, r.al(), r.ah(), r.di); }},
    {"emptySlot", 0x3A76, 0x0835FD74, [](P &p, R &r) { p.emptySlot(r.di, 7); }},
    {"blackSlot", 0x3AB9, 0x0835FD74, [](P &p, R &r) { p.emptySlot(r.di, 0); }},
    {"itemPicture", 0x3AE1, 0xB2DEDDDB, [](P &p, R &r) { p.itemPicture(r.ax, r.di); }},
    {"count", 0x3B1E, 0xF2082516, [](P &p, R &r) { p.count(r.al(), r.di); }},
    {"bigDigit", 0x3B6A, 0x0835FD74, [](P &p, R &r) { p.bigDigit(r.si, r.di, r.ax, r.bx); }},
    {"solidTile", 0x3C71, 0x0835FD74, [](P &p, R &r) { p.solidTile(r.ax, r.di, r.dx); r.ds = u16(r.ax * 8 + p.w(at::TileSegment)); }, 0, 0, true},
    {"tile", 0x3D18, 0xC39E964E, [](P &p, R &r) { p.tile(r.ax, r.di, r.dx); r.ds = u16(r.ax * 8 + p.w(at::TileSegment)); }, 0, 0, true},
    {"tile on both", 0x3CF7, 0x0835FD74, [](P &p, R &r) { p.tileOnBoth(r.ax, r.di, r.dx); r.ds = u16(r.ax * 8 + p.w(at::TileSegment)); }, 0, 0, true},
    {"modes", 0x463B, 0x4721DDC5, [](P &p, R &) { p.modes(); }},

    // dungeon
    {"composeView", 0x6458, 0x87689B84, [](P &p, R &r) { p.stack = r.sp; p.composeView(); }, AX | BX | CX | DX | SI | DI | BP},
    {"overlay", 0x6EB7, 0x1D11D411, [](P &p, R &) { p.overlay(); }, AX | BX | CX | DX | SI | DI | BP},
    {"sendView", 0x6049, 0xF8B3F12C, [](P &p, R &) { p.sendView(); }, AX | BX | CX | DX | SI | DI | BP, 0x60DD},
    {"tileAndDown", 0x615B, 0x3A545811, [](P &p, R &r) { p.tile(r.ax, r.di, r.dx); r.di += 0x500; }, AX | SI | DS | ES, 0, true},
    {"darken", 0x3E04, 0x4385BB49, [](P &p, R &r) { p.darken(r.ax); }},
    {"coverView", 0x3E3A, 0xEE8B0A2E, [](P &p, R &r) { p.coverView(r.ax); }},
    {"smallFrames", 0x6DA6, 0x81CE7FFF, [](P &p, R &) { p.smallFrames(); }},
    {"moveWater", 0x4F45, 0x9025DD0B, [](P &p, R &) { p.moveWater(); }},
    {"tileKinds", 0x4BB3, 0x9EBBABF4, [](P &p, R &r) { p.tileKinds(r.ax, r.cx); }},
    {"renumber", 0x4BFD, 0xC07F1DB2, [](P &p, R &r) { p.renumber(r.bx, r.si, r.cx, r.dx); }},
    {"heroOnMap", 0x29B7, 0x2992B6F9, [](P &p, R &) { p.heroOnMap(); }},
    {"smallMap", 0x2A17, 0x38D2C726, [](P &p, R &) { p.smallMap(); }, AX | BX | CX | DX | SI | DI | BP, way::Back},          // all registers are on the stack
    {"heroOffMap", 0x299A, 0x956CB8CF, [](P &p, R &) { p.heroOffMap(); }},
    {"wholeMap", 0x2CDB, 0xD0A314C3, [](P &p, R &) { p.wholeMap(); }},
    {"marker", 0x2F46, 0x4717C0E5, [](P &p, R &) { p.marker(); }},
    {"bigMarker", 0x2FAB, 0x87688D06, [](P &p, R &) { p.bigMarker(); }},
    {"showMarkers", 0x293E, 0x235616DB, [](P &p, R &) { p.showMarkers(); }},
    {"hideMarkers", 0x3022, 0x114EF5DC, [](P &p, R &) { p.hideMarkers(); }},
    {"keepMarkers", 0x333A, 0xB6E014C3, [](P &p, R &) { p.keepMarkers(); }},

    // the view step by step, the curtain
    {"frameOfGame", 0x6006, 0x89D0BCF0, [](P &p, R &) { p.frameOfGame(); }, 0, 0, false, W},
    {"flash", 0x2466, 0xB15D7FAA, [](P &p, R &r) { p.flash(r.al()); }, 0, 0, false, W},
    {"openCover", 0x5E97, 0x443F244C, [](P &p, R &r) { p.openCover(r.al()); }, 0, 0, false, W},
    {"closeCover", 0x5E9C, 0xD0D7D670, [](P &p, R &r) { p.closeCover(r.al()); }, 0, 0, false, W},
    {"finishCover", 0x5ED0, 0x9F6B1D49, [](P &p, R &) { p.finishCover(); }, 0, 0, false, W},
    {"printText", 0x5F77, 0xDD5A69B8, [](P &p, R &r) { r.si = p.printText(r.si, u8(r.dx), high(r.dx)); }},
    {"textAttributes 21", 0x5FC3, 0xF4D8BBB9, [](P &p, R &r) { p.textAttributes(u8(r.dx), high(r.dx), r.cx, 0x21); }},
    {"textAttributes E5", 0x5FC9, 0xDEE17117, [](P &p, R &r) { p.textAttributes(u8(r.dx), high(r.dx), r.cx, 0xE5); }},
    {"textAttributes E1", 0x5FCF, 0x1DF2FA30, [](P &p, R &r) { p.textAttributes(u8(r.dx), high(r.dx), r.cx, 0xE1); }},

    // windows with text
    {"readPointer", 0x022E, 0xA4EC585F, [](P &p, R &r) { const auto v = p.readPointer(); r.ax = word(v.area, v.buttons); r.bx = v.x; r.cx = v.y; }},
    {"sound", 0x1282, 0xFAA7E629, [](P &p, R &r) { p.sound(r.ax); }},
    {"message", 0x2494, 0xF414261E, [](P &p, R &r) { p.message(r.si); }, 0, 0, false, W},
    {"messageFromCode", 0x2491, 0x39371747, [](P &p, R &r) { p.messageFromCode(r.si); r.si = 0xF300; }, 0, 0, false, W},
    {"talk", 0x41E6, 0x7C1944C5, [](P &p, R &r) { p.talk(r.si); }, 0, 0, false, U},
    {"question", 0x53E2, 0xD9B83628, [](P &p, R &r) { r.ax = word(p.question(r.si), high(r.ax)); }, 0, 0, false, U},
    {"narration", 0x4997, 0x914B06B7, [](P &p, R &r) { p.narration(r.si, r.di); }, 0, 0, false, U},
    {"blinkMessage", 0x26E5, 0x70E315C0, [](P &p, R &r) { p.blinkMessage(r.al() & 1); }},
    {"talkInWindow", 0x7F7A, 0x4989E4C9, [](P &p, R &r) { p.talkInWindow(r.si); }, 0, 0, false, U},
    {"questionInTheMiddle", 0x53CE, 0x5D3E073F, [](P &p, R &r) { r.ax = word(p.questionInTheMiddle(r.si, r.bx, r.cx), high(r.ax)); }, 0, 0, false, U},
    {"chooseFromList", 0x5DB7, 0x7A067E02, [](P &p, R &r) { u8 n = 0; r.carry = !p.chooseFromList(r.si, n); r.ax = n; }, 0, 0, false, U},
    {"bar", 0x3C0A, 0x0835FD74, [](P &p, R &r) { p.onBothPages([&] { p.bar(r.di, r.ah(), r.al()); }); }},
    {"showView 0", 0x5FF6, 0x5DC6033A, [](P &p, R &r) { p.showView(0); r.ax = word(0, r.ah()); }, 0, 0, false, W},
    {"showView 4", 0x5FFE, 0xF51355FE, [](P &p, R &r) { p.showView(4); r.ax = word(4, r.ah()); }, 0, 0, false, W},
    {"listOfTexts", 0x5D8C, 0xE91B6B18, [](P &p, R &r) { p.listOfTexts(r.bx); }},

    // screens
    {"sign", 0x48C9, 0x7E141F54, [](P &p, R &r) { p.sign(r.al(), r.si); }, 0, 0, false, U},
    {"openTalk", 0x7EA2, 0x82D76333, [](P &p, R &r) { p.openTalk(r.bx); }, AX | CX | SI | DI, 0, false, W},
    {"statusFrames", 0x5600, 0xCDAF8F76, [](P &p, R &) { p.statusFrames(); }, AX | BX | CX | DX | SI | DI, 0, false, W},
    {"switches", 0x56F5, 0xC7CA4650, [](P &p, R &) { p.switches(); }},
    {"pointerSpeed", 0x5742, 0x30B7428B, [](P &p, R &) { p.pointerSpeed(); }},
    {"talkSpeed", 0x5778, 0xC3EA871F, [](P &p, R &) { p.talkSpeed(); }},
    {"gameSpeed", 0x57AA, 0x884EFF75, [](P &p, R &) { p.gameSpeed(); }},
    {"routeSwitches", 0x57E3, 0x324EDD1A, [](P &p, R &) { p.routeSwitches(); }},
    {"mapScreen", 0x2E61, 0xE9846C66, [](P &p, R &) { p.mapScreen(); }},
    {"markScreen", 0x2EC7, 0x7E876ACD, [](P &p, R &) { p.markScreen(); }},
    {"talkTo", 0x7E4A, 0x1A0CD2A2, [](P &p, R &r) { p.talkTo(r.bx); }, 0, 0, false, U},
    {"loadTalk", 0x7F9F, 0x4659788B, [](P &p, R &r) { p.loadTalk(r.al()); }, 0, 0, false, W},
    {"itemSheet", 0x7960, 0xFB738417, [](P &p, R &) { p.itemSheet(); }, 0, 0, false, U},
    {"itemSheetText", 0x79BC, 0xD7B7445D, [](P &p, R &) { p.itemSheetText(); }, AX | BX | CX | DX | SI | DI},
    {"defenceOf", 0x534E, 0x1923135E, [](P &p, R &r) { r.ax = p.defenceOf(u8(r.dx), high(r.dx)); }, DX},
    {"priceOf", 0x538E, 0x4A251D9E, [](P &p, R &r) { const u32 v = p.priceOf(u8(r.dx), high(r.dx)); r.ax = u16(v); r.dx = u16(v >> 16); }},
    {"boxContents", 0x86A1, 0xE04ABE7B, [](P &p, R &) { p.boxContents(); }},
    {"shelf", 0x47A6, 0x3CEFD5FA, [](P &p, R &) { p.shelf(); }, AX | BX | CX | DX | SI | DI},
    {"clearShelfItem", 0x4898, 0x369DBA95, [](P &p, R &r) { p.clearShelfItem(r.di); }},
    {"portrait", 0xAA0B, 0xAB43D110, [](P &p, R &r) { p.portrait(r.al(), r.si); }, 0, 0, false, W},
    {"picture", 0x1744, 0x69FED5BA, [](P &p, R &r) { p.picture(r.al(), r.di); }, 0, 0, false, W},
    {"nothingShown", 0x4725, 0xB9435C68, [](P &p, R &) { p.nothingShown(); }},
    {"drawAll", 0x4737, 0x2E8CF34C, [](P &p, R &) { p.drawAll(); }, 0, 0, false, W},
    {"markSmallMap", 0x7CA6, 0x9AD27724, [](P &p, R &) { p.markSmallMap(); }, AX | BX | DX},
    {"markWholeMap", 0x7D02, 0xA27BC3B4, [](P &p, R &) { p.markWholeMap(); }, AX | BX | DX},
    {"markOfSmallMap", 0x7D5B, 0x34599460, [](P &p, R &r) { const u8 v = p.markOfSmallMap(); r.ax = word(v & 0x7F, v); }},
    {"markOfWholeMap", 0x7D93, 0x3C5523CA, [](P &p, R &r) { const u8 v = p.markOfWholeMap(); r.ax = word(v & 0x7F, v); }},
    {"chooseMarker", 0x7DBB, 0x8FB9ADD0, [](P &p, R &) { p.chooseMarker(); }, AX},
    {"pointerOverMap", 0x5C00, 0x940E412C, [](P &p, R &r) { p.pointerOverMap(r.al() == 0x24 || r.al() == 0x25, true); }},
    {"pointerOverMarks", 0x5D26, 0x3227C614, [](P &p, R &r) {
        const u8 a = r.al();
        p.overMarks(a);
    }},
    {"keepUnderThing", 0x87C6, 0x6ED82B81, [](P &p, R &r) { p.keepUnderThing(r.bx, r.cx); }},
    {"bringBackUnderThing", 0x87EF, 0xECDCD410, [](P &p, R &) { p.bringBackUnderThing(); }},
    {"thingAt", 0x8797, 0x35773FE8, [](P &p, R &r) { p.thingAt(r.bx, r.cx); }},
    {"endPortrait", 0xAA97, 0x39A51FD7, [](P &p, R &) { p.endPortrait(); }, 0, 0, false, W},

    // the loops that wait
    {"dropMessage", 0x13FD, 0x17F75D08, [](P &p, R &r) { p.dropMessage(); r.ax = 0; }, 0, 0x1411},
    {"pauseOfLoop", 0x1411, 0x049E9FA7, [](P &p, R &r) { r.next = p.pauseOfLoop() ? 0 : 0x1411; }, AX, 0x13DA, false, Routine::Poll},
    {"playersInput", 0x6F3C, 0x34016A6E, [](P &p, R &r) {
        Painter::Pointer v{};
        r.next = p.playersInput(v) ? 0 : 0x6F3C;
        r.ax = word(v.area, v.buttons); r.bx = v.x; r.cx = v.y;
    }, 0, 0, false, Routine::Poll},
    {"boxInput", 0x8752, 0xDD54396F, [](P &p, R &r) {          // a click in the box: a thing is carried, and then it looks again
        const auto v = p.readPointer();
        r.ax = word(v.area, v.buttons); r.bx = v.x; r.cx = v.y;
        r.next = v.still() || !v.pressed() ? 0x8752 : 0;
        if (!r.next && !(v.buttons & 2)) p.goOnWith(0x83AA, 0x8752, &r);
    }, 0, 0, false, Routine::Poll},

    // the player's screens
    {"optionScreen", 0x55A1, 0x77D308E9, [](P &p, R &r) { p.optionScreen(r); }, 0, 0, false, W},
    {"optionScreenDone", 0x55DB, 0xA49F36C9, [](P &p, R &) { p.optionScreenDone(); }, All, way::Back, false, W},
    {"options", 0x5811, 0x16A4C45D, [](P &p, R &r) { if (p.options(r)) r.next = 0x5811; }, AX | BX | CX | DX | SI | DI, 0, false, L},
    {"chooseMarks", 0x5C57, 0x2A92635B, [](P &p, R &r) { p.chooseMarks(r); }, 0, 0, false, W},
    {"marksLook", 0x5C87, 0xF1C90897, [](P &p, R &r) { r.next = p.marksLook() ? 0x5C87 : way::Back; }, All, way::Back, false, L},
    {"routeChosen", 0x58E9, 0x9644972F, [](P &p, R &r) { p.routeChosen(r.carryBefore); if (r.carryBefore) r.next = 0x5811; }, All, 0, false, W},
    {"routeWindow", 0x7020, 0x1E3E1FE6, [](P &p, R &) { p.routeWindow(); }, All, 0, false, W},
    {"routeWindowDone", 0x7038, 0x0F0065B1, [](P &p, R &) { p.routeWindowDone(); }, All, 0, false, W},
    {"saveWindow", 0x7056, 0x849E9412, [](P &p, R &) { p.saveWindow(); }, All, 0, false, W},
    {"loadWindow", 0x70AB, 0xB655ECAD, [](P &p, R &) { p.loadWindow(); }, All, 0, false, W},
    {"pauseWindow", 0x711D, 0x3E6561B6, [](P &p, R &) { p.pauseWindow(); }, All, 0x7164, false, W},
    {"pause, key held", 0x7164, 0x788A9BB7, [](P &p, R &r) { r.next = p.b(0x5974) & 1 ? 0x7164 : 0x716B; }, All, 0x716B, false, Routine::Poll},
    {"pause, key free", 0x716B, 0xB6A2BA1A, [](P &p, R &r) { r.next = p.b(0x5974) & 1 ? 0x7172 : 0x716B; }, All, 0x7172, false, Routine::Poll},
    {"pause, key held again", 0x7192, 0xA38ADF68, [](P &p, R &r) { r.next = p.b(0x5974) & 1 ? 0x7192 : 0; }, All, 0, false, Routine::Poll},
    {"pauseWindowDone", 0x7172, 0xF58C1AA3, [](P &p, R &) { p.pauseWindowDone(); }, All, 0x7192, false, W},

    // from map to map, things in the hand
    {"changeMap", 0x1549, 0x71136C55, [](P &p, R &r) { p.changeMap(r.al(), r.ah(), r.dx); }, 0, 0, false, W},
    {"playMap", 0x15C8, 0x54D852F3, [](P &p, R &) { p.playMap(); }, 0, 0, false, W},
    {"leaveMap", 0x1667, 0x85E09594, [](P &p, R &r) { p.leaveMap(r.al()); }, 0, 0, false, W},
    {"sceneBetween", 0x1698, 0x62A24445, [](P &p, R &) { p.sceneBetween(); }, 0, 0, false, U},
    {"showMap", 0x1725, 0xAF763179, [](P &p, R &) { p.showMap(); }, AX, 0, false, W},
    {"finishDoor", 0x1620, 0x3440F9B3, [](P &p, R &r) { p.finishDoor(r.bl()); }},
    {"freeCompanions", 0x508D, 0x77C13D14, [](P &p, R &) { p.freeCompanions(); }},
    {"carryThing", 0x83AA, 0x96AA7261, [](P &p, R &r) { p.carryThing(r); }, 0, 0, false, W},
    {"carryLook", 0x840E, 0xFDBE8BF3, [](P &p, R &r) { r.next = p.carryLook(); }, All, 0, false, L},
    {"ringBreaks", 0x865E, 0x77061EF7, [](P &p, R &r) { p.ringBreaks(p.b(r.si)); }, AX, 0, false, W},
    {"flashMessage", 0x8649, 0x8B4F27CF, [](P &p, R &r) { p.flashMessage(r.si); r.al(1); }, 0, 0, false, W},
    {"fadeIn", 0x12C6, 0xDA5D8346, [](P &p, R &) { p.fadeIn(); }, 0, 0, false, W},
    {"until counter", 0x0FBF, 0x7C6BBFFE, [](P &p, R &r) { r.next = p.console.counter ? 0x0FBF : 0; }, 0, 0, false, Routine::Poll},
    {"until frames", 0x0FC8, 0x5ABF6D5D, [](P &p, R &r) { r.next = p.console.frameTimer ? 0x0FC8 : 0; }, 0, 0, false, Routine::Poll},
    {"until walked", 0x0FD1, 0xA3588900, [](P &p, R &r) { r.next = p.console.walkCounter ? 0x0FD1 : 0; }, 0, 0, false, Routine::Poll},
    {"waitForClick", 0x0269, 0x77CAFCB9, [](P &p, R &) { p.waitForClick(); }, 0, 0, false, U},

    // disks
    {"loadGame", 0x1810, 0xB084518F, [](P &p, R &) { p.loadGame(); }, 0, 0, false, W},
    {"loadHero", 0x182A, 0x5A321EC1, [](P &p, R &) { p.loadHero(); }, 0, 0, false, W},
    {"storeHero", 0x1B4B, 0x4EEBB967, [](P &p, R &) { p.storeHero(); }, 0, 0, false, W},
    {"checksum", 0x1B89, 0x6DC84B65, [](P &p, R &r) { r.ax = p.checksum(r.ds, r.si); }, 0, 0, true},
    {"loadHeroProgram", 0x1B15, 0x1F447B84, [](P &p, R &r) { p.loadHeroProgram(r.al(), r.ah()); }, 0, 0, false, W},
    {"refreshHero", 0x1F4A, 0x652A4865, [](P &p, R &) { p.refreshHero(); }, 0, 0, false, W},
    {"loadHeroShapes", 0x1CCF, 0x21ACA572, [](P &p, R &r) { p.loadHeroShapes(r.al(), r.ah()); }, 0, 0, false, W},
    {"creaturesA", 0x1D38, 0x1FC57697, [](P &p, R &r) { p.creaturesA(r.al(), r.ah()); }, 0, 0, false, W},
    {"creaturesB", 0x1DDA, 0xE9A17195, [](P &p, R &r) { p.creaturesB(r.al(), r.ah()); }, 0, 0, false, W},
    {"creaturesC", 0x1E1C, 0xAC1DAACB, [](P &p, R &r) { p.creaturesC(r.al(), r.ah()); }, 0, 0, false, W},
    {"ownCharacters", 0x1E51, 0x61B9BBCC, [](P &p, R &r) { p.ownCharacters(r.al()); }, 0, 0, false, W},
    {"thingShapes", 0x1E8D, 0xE042D68F, [](P &p, R &) { p.thingShapes(); }, 0, 0, false, W},
    {"effectShapes", 0x1ED8, 0xE042D68F, [](P &p, R &) { p.effectShapes(); }, 0, 0, false, W},
    {"land", 0x1BC7, 0x4B585DE0, [](P &p, R &r) { p.land(r.al(), r.ah()); }, 0, 0, false, W},
    {"talkPicture 1", 0x1F5C, 0x97E87648, [](P &p, R &r) { p.talkPicture(0x81FF, r.al()); }, 0, 0, false, W},
    {"talkPicture 2", 0x1F62, 0xCD254338, [](P &p, R &r) { p.talkPicture(0x820C, r.al()); }, 0, 0, false, W},
    {"talkPicture 3", 0x1F68, 0x7DE17E2B, [](P &p, R &r) { p.talkPicture(0x8219, r.al()); }, 0, 0, false, W},
    {"music", 0x1F23, 0x9ABC752A, [](P &p, R &r) { p.music(r.al(), r.ah()); }, 0, 0, false, W},
    {"fadeMusic", 0x1298, 0xFBB6D508, [](P &p, R &r) { p.fadeMusic(r.al()); }},
    {"fadeOut", 0x12A8, 0xDA5D8346, [](P &p, R &) { p.fadeOut(); }, 0, 0, false, W},
    {"monsterProgram", 0x1AD7, 0x25F516C3, [](P &p, R &r) { p.monsterProgram(r.al()); }, 0, 0, false, W},
    {"loadMap", 0x1961, 0x6ECFBF94, [](P &p, R &) { p.loadMap(); }, 0, 0, false, W},
    {"enterMap", 0x18BC, 0x0362DE3B, [](P &p, R &r) { p.enterMap(r.al()); }, 0, 0, false, W},
    {"storeMap", 0x1A10, 0xF445310E, [](P &p, R &) { p.storeMap(); }, 0, 0, false, W},
    {"countSeen", 0x503C, 0x677C8EE1, [](P &p, R &) { p.countSeen(); }},
    {"copyHero", 0x1FAF, 0x5BF61BED, [](P &p, R &) { p.copyHero(); }, 0, 0, false, W},
    {"copyMaps", 0x2019, 0x5D80CE9D, [](P &p, R &) { p.copyMaps(); }, 0, 0, false, W},

    // the hero finds a way
    {"planRoute", 0xA418, 0x8AA63E62, [](P &p, R &r) { p.planRoute(r); }, 0, 0, false, W},
    {"routeLook", 0xA450, 0x35774392, [](P &p, R &r) { r.next = p.routeLook(r); }, All, way::NoCarry, false, L},
    {"showMapForChoice", 0xA500, 0x0FAE5D1C, [](P &p, R &r) { p.showMapForChoice(); r.al(4); }, SI, 0, false, W},
    {"squareOnMap", 0x9133, 0x7DE26256, [](P &p, R &r) { u16 square = r.dx; r.carry = !p.squareOnMap(r.al(), square); if (!r.carry) r.dx = square; }, AX | BX | CX | SI | DX, 0, false, W},
    {"squaresForWay", 0xA51A, 0x80F8AC15, [](P &p, R &r) { p.squaresForWay(r); }, 0, 0, false, W},
    {"spreadWay", 0xA59D, 0x243C6F12, [](P &p, R &r) { p.spreadWay(r.dx); }},
    {"writeWay", 0xA786, 0x3DF0D56E, [](P &p, R &r) { p.writeWay(r.si); r.carry = 0; }},
    {"leapSpell", 0x8F3F, 0x6D323EC6, [](P &p, R &r) { p.leapSpell(r); }, 0, 0, false, W},
    {"leapAfterLoading", 0x8FF8, 0x3FAF72E1, [](P &p, R &r) { p.leapAfterLoading(r); }, All, 0, false, U},
    {"leapAfterLoadingDone", 0x911D, 0x4DEB34B2, [](P &p, R &) { p.leapAfterLoadingDone(); }, All, 0, false, W},
    {"leapLook", 0x8F5E, 0x338CD82B, [](P &p, R &r) { r.next = p.leapLook(r) ? 0x8F5E : way::NoCarry; }, All, way::NoCarry, false, L},

    // scenes, boxes, start
    {"stageStep", 0xAAFB, 0x86C02047, [](P &p, R &r) { p.stageStep(r.si, r.di); }, CX | BP, 0, false, W},
    {"playMoves", 0xAAC8, 0x097ECA1A, [](P &p, R &r) { p.playMoves(r.si, r.di); }, 0, 0, false, W},
    {"speaker", 0xA9F6, 0x38E0BCEE, [](P &p, R &r) { p.speaker(r.al(), r.si); }, 0, 0, false, W},
    {"monsterScene", 0x81F3, 0x9CDC3A24, [](P &p, R &r) { p.monsterScene(r); }, 0, 0, false, W},
    {"monsterSceneDone", 0x8201, 0xD2640B95, [](P &p, R &) { p.monsterSceneDone(); }, All, way::Back, false, W},
    {"doorScene", 0x8158, 0x1C843F4A, [](P &p, R &r) { p.doorScene(r); }, 0, 0, false, W},
    {"doorSceneDone", 0x818E, 0x03F4B922, [](P &p, R &r) { p.doorSceneDone(r); }, All, way::Back, false, W},
    {"openBox 0", 0x8A0C, 0xDA2C5170, [](P &p, R &r) { p.openBox(0, r); }, 0, 0, false, W},
    {"openBox 1", 0x8A10, 0x0E521224, [](P &p, R &r) { p.openBox(1, r); }, 0, 0, false, W},
    {"openBox 2", 0x8A14, 0x2D55A7C2, [](P &p, R &r) { p.openBox(2, r); }, 0, 0, false, W},
    {"openBox 3", 0x8A18, 0xFA5460FC, [](P &p, R &r) { p.openBox(3, r); }, 0, 0, false, W},
    {"closeBox", 0x8A7D, 0x93B2C109, [](P &p, R &r) { r.next = p.closeBox(); }, All, way::BackTwice, false, W},
    {"prepareScreen", 0x00BD, 0x6BBEFFF8, [](P &p, R &) { p.prepareScreen(); }, All, 0x0143, false, W},
    {"beginGame", 0x1370, 0xFEE3BDCD, [](P &p, R &) { p.beginGame(); }, All, 0x13A9, false, W},
    {"beginPlay", 0x13AC, 0x0F741719, [](P &p, R &) { p.beginPlay(); }, All, 0x13DA, false, W},
    {"movePointer", 0x03C3, 0x5EF62707, [](P &p, R &r) { p.movePointer(r.bx, r.cx); r.bx = p.console.pointerX; r.cx = p.console.pointerY; }},

    // small services
    {"groundBelow", 0x4C29, 0x6E9E3890, service::groundBelow}, {"groundOf", 0x76A2, 0xCADD3AE6, service::groundOf}, {"wayOf", 0x4D51, 0x7805BD05, service::wayOf}, {"wayOfEight", 0x4D5F, 0xFC6D4C59, service::wayOfEight},
    {"record", 0x502E, 0xF617E683, service::record}, {"recordOfSlot", 0x5021, 0x336CF717, service::recordOfSlot},
    {"freeEffect", 0x50AD, 0xD3F95D6F, service::freeEffect}, {"freeCreature", 0x50D1, 0xB8F5FA95, service::freeCreature}, {"freeCompanion", 0x50E7, 0xBC346E41, service::freeCompanion}, {"copyCreature", 0x50C3, 0x30FF5067, service::copyCreature},
    {"facingBack", 0x51CB, 0x93BC1850, service::facingBack},
    {"fallInto", 0x4F94, 0x65B4545F, service::fallInto, 0, 0, false, W},
    {"mixAreas", 0x6EDE, 0xA5F271E4, [](P &p, R &) { service::mixAreas(p); }, AX | CX, 0x6F3C},
    {"toggleMode 1", 0x71A6, 0x44A0AB1F, [](P &p, R &r) { service::toggleMode(p, r, 1); }}, {"toggleMode 2", 0x71C1, 0x44A0AB1F, [](P &p, R &r) { service::toggleMode(p, r, 2); }},
    {"findThing", 0x7823, 0x7CA1F93C, service::findThing}, {"roomOnGround", 0x77DF, 0xC99CCE72, service::roomOnGround}, {"dropRecord", 0x7C4F, 0x9D7F8BBB, service::dropRecord},
    {"keyHole", 0x7DE3, 0x65CF87C1, service::keyHole, 0, 0, false, W}, {"noSuchKey", 0x7E16, 0xCCB5370C, service::noSuchKey, 0, 0, false, W}, {"keyTurns", 0x7E1F, 0x67D30911, service::keyTurns, 0, 0, false, W}, {"isKey", 0x7E30, 0xDD64C316, service::isKey, 0, 0, false, W},
    {"targetIs", 0x99CC, 0xA71E8806, service::targetIs}, {"dies", 0x9651, 0xC7336E50, service::dies, 0, 0, false, W},

    // the programs that are loaded to C700 (their bytes tell which one is there)
    {"shop opens", 0xC700, 0xD3266F61, [](P &p, R &r) { Parlour(p).shopOpens(r); }, 0, 0, false, W},
    {"shop begins", 0xCA4B, 0x6AB3ED01, [](P &p, R &r) { p.shop.openBox = 0; r.next = 0xCA50; }, All, 0},
    {"shop", 0xCA50, 0x17F75D08, [](P &p, R &r) { r.next = Parlour(p).shopLook() ? 0xCA50 : 0; }, All, 0, false, L},
    {"shop closes", 0xC7C5, 0x60D184B5, [](P &p, R &) { Parlour(p).shopCloses(); }, All, way::Back, false, W},
    {"shop says", 0xC9B4, 0xB5757C1A, [](P &p, R &r) { Parlour(p).say(r.al()); }},
    {"shop is quiet", 0xC9E8, 0x0835FD74, [](P &p, R &) { Parlour(p).quiet(); }},
    {"shop, purse", 0xC95D, 0x74AA1513, [](P &p, R &) { Parlour(p).purse(); }},
    {"shop, mark", 0xCF86, 0x01D54CC5, [](P &p, R &r) { Parlour(p).markGoods(r.al()); }, All},
    {"healer opens", 0xC700, 0xA76C8473, [](P &p, R &r) { Parlour(p).healerOpens(r); }, 0, 0, false, W},
    {"healer begins", 0xC926, 0x6AB3ED01, [](P &p, R &r) { p.shop.openBox = 0; r.next = 0xC92B; }, All, 0},
    {"healer", 0xC92B, 0x17F75D08, [](P &p, R &r) { r.next = Parlour(p).healerLook(); }, All, 0, false, L},
    {"healer closes", 0xC79F, 0x2A84ED17, [](P &p, R &) { Parlour(p).healerCloses(); }, All, way::Back, false, W},
    {"healer says", 0xC88F, 0xB5757C1A, [](P &p, R &r) { Parlour(p).healerSays(r.al()); }},
    {"healer is quiet", 0xC8C3, 0x0835FD74, [](P &p, R &) { Parlour(p).healerQuiet(); }},
    {"healer, purse", 0xC838, 0x74AA1513, [](P &p, R &) { Parlour(p).purse(); }},
    {"exchange opens", 0xC700, 0xCAA096EF, [](P &p, R &r) { Parlour(p).exchangeOpens(r); }, 0, 0, false, W},
    {"exchange begins", 0xC929, 0x6AB3ED01, [](P &p, R &r) { p.shop.openBox = 0; r.next = 0xC92E; }, All, 0},
    {"exchange", 0xC92E, 0x17F75D08, [](P &p, R &r) { r.next = Parlour(p).exchangeLook() ? 0xC92E : 0; }, All, 0, false, L},
    {"exchange closes", 0xC7A2, 0x2EA765B5, [](P &p, R &) { Parlour(p).exchangeCloses(); }, All, way::Back, false, W},
    {"cards open", 0xC700, 0xABA26E21, [](P &p, R &r) { Parlour(p).cardsOpen(r); }, 0, 0, false, W},
    {"cards begin", 0xC9D7, 0x6D757923, [](P &p, R &r) { r.next = Parlour(p).cardsBegin() ? 0xCA77 : 0; }, All, 0, false, W},
    {"cards, bet", 0xCA77, 0x895E2CA1, [](P &p, R &r) { const auto n = Parlour(p).betLook(); r.next = n == Parlour::Over ? 0 : n == Parlour::Choose ? 0xCACF : 0xCA77; }, All, 0, false, L},
    {"cards, choose", 0xCACF, 0x36CD1251, [](P &p, R &r) { const auto n = Parlour(p).chooseLook(); r.next = n == Parlour::Over ? 0 : n == Parlour::Bet ? 0xCA77 : 0xCACF; }, All, 0, false, L},
    {"cards close", 0xC73B, 0xBDE82F4B, [](P &p, R &) { Parlour(p).cardsClose(); }, All, way::Back, false, W},
    {"reels open", 0xC700, 0xF34B022A, [](P &p, R &r) { Parlour(p).reelsOpen(); p.goOnWith(0xC808, 0xC7BA); }, All, 0, false, W},
    {"reels ready", 0xC808, 0xBAED6C60, [](P &p, R &r) { Parlour(p).reelsReady(); r.next = 0xC87C; }, All, 0, false, W},
    {"reels", 0xC87C, 0xAD468AB7, [](P &p, R &r) { const auto n = Parlour(p).reelsLook(r.ah()); r.next = n == Parlour::Over ? 0 : n == Parlour::Bet ? 0xC808 : 0xC87C; }, All, 0, false, L},
    {"reels close", 0xC7BA, 0x0C9498DC, [](P &p, R &) { Parlour(p).reelsClose(); }, All, 0, false, W},
    {"area map opens", 0xC700, 0x612A06E1, [](P &p, R &r) { Parlour(p).areaOpens(); r.next = 0xC7CC; }, All, 0, false, W},
    {"area map", 0xC7CC, 0x4B39D5C5, [](P &p, R &r) { r.next = Parlour(p).areaLook() ? 0xC7CC : 0; }, All, 0, false, L},
    {"test page opens", 0xC700, 0xC8CE4FEB, [](P &p, R &r) { r.next = Parlour(p).testOpens(r.al()); }, All, 0, false, W},
    {"test page, story", 0xC721, 0xF4F3036B, [](P &p, R &r) { r.next = Parlour(p).storyLook() ? 0xC721 : 0; }, All, 0, false, L},
    {"test page, music", 0xC7D2, 0xDD87B3AF, [](P &p, R &r) { r.next = Parlour(p).musicLook() ? 0xC7D2 : 0; }, All, 0, false, L},

    // what single maps draw
    {"slidingPictures", 0xC4CE, 0x403B093F, [](P &p, R &r) {  if (r.al()) r.next = 0xC4D5; else p.slidingPictures(); }, AX},
    {"shipInWindow", 0xC1EA, 0xC0C2187A, [](P &p, R &r) {
        const u8 asked = r.al();
        if (asked == 1) p.shipInWindow();
        else if (asked >= 0x80) r.next = 0xC1FC;
        else if (asked == 2 || asked == 3) r.next = asked == 2 ? 0xC25F : 0xC269;
        else if (asked) r.carry = 0;
    }, All},
    {"clock runs", 0xB777, 0x99A4C57B, [](P &p, R &r) { r.next = p.floor.notes[2] ? 0xB781 : 0xB835; }, 0, 0xB835},
    {"clockOfMap", 0xB793, 0xACF63BDF, [](P &p, R &) { p.clockOfMap(); }, All, 0xB835},
    {"toTheEnding", 0xB924, 0xFAAFED08, [](P &p, R &) { p.toTheEnding(); }, 0, 0, false, W},

    // the page about the hero, the same in all his programs but for its place
    HERO(0, 0xEC93, 0x5DF357C5, 0x07369763, 0x1966837B)
    HERO(1, 0xF1CE, 0x2F80D4ED, 0x07369763, 0xA92F7808)
    HERO(2, 0xF373, 0xA70DC600, 0x07369763, 0x6F102EAE)
    HERO(3, 0xF2C3, 0x40D8BBE7, 0x07369763, 0x331FC1EE)
    HERO(4, 0xE9EB, 0x90B57172, 0x07369763, 0xD49F1BB4)
    HERO(5, 0xEAA3, 0x3E74BC9F, 0x07369763, 0x5EA34BBE)
    HERO(6, 0xEB01, 0x06E4C059, 0x07369763, 0x1A810F86)
    HERO(7, 0xE9F5, 0x87708704, 0x07369763, 0xB8730224)
    HERO(8, 0xEA67, 0xED66829B, 0x07369763, 0x3AC0CEAC)
    HERO(9, 0xEC4B, 0xAE2A846D, 0x07369763, 0xC0474980)
    HERO(10, 0xE9BE, 0x4B1D5DE5, 0x07369763, 0x7420D878)
};
}
std::span<const Routine> drawingRoutines() { return list; }
}
