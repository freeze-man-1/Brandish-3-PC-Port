#include "mapper.h"
#include "hudparts.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

extern "C" const uint8_t *b3_kanji(uint16_t jis);

namespace engine::mapper {
using namespace hudparts;
namespace {
constexpr Colour Paper{16, 20, 44}, Title{30, 36, 76}, Bar{52, 64, 128}, Edge{168, 152, 104}, Faint{88, 80, 56}, Ink{232, 232, 224}, Dim{136, 140, 160}, Shell{44, 50, 84}, ShellLow{28, 32, 60}, Well{12, 14, 30}, Lit{250, 214, 130};
constexpr int Buttons = int(PadButton::Count), Works = int(PadDo::Count);

// ---- what can be given to a button or a key

struct Work { const char *name, *file; Sign sign; };
constexpr Work Works_[] = {
    {"nothing", "nothing", {"", {".........", ".........", ".........", "..sssss..", ".........", ".........", ".........", ".........", "........."}}},
    {"walk forward", "forward", {"", {"....n....", "...nnn...", "..nnnnn..", ".nnnnnnn.", "...nnn...", "...nnn...", "...nnn...", "...nnn...", "........."}}},
    {"walk back", "back", {"", {".........", "...nnn...", "...nnn...", "...nnn...", "...nnn...", ".nnnnnnn.", "..nnnnn..", "...nnn...", "....n...."}}},
    {"turn left", "turnleft", {"", {"...b.....", "..bb.....", ".bbbbbb..", "..bb...b.", "...b....b", "........b", ".......b.", "...bbbb..", "........."}}},
    {"turn right", "turnright", {"", {".....b...", ".....bb..", "..bbbbbb.", ".b...bb..", "b....b...", "b........", ".b.......", "..bbbb...", "........."}}},
    {"step left", "stepleft", {"", {".........", "...n.....", "..nn.....", ".nnnnnnn.", "nnnnnnnn.", ".nnnnnnn.", "..nn.....", "...n.....", "........."}}},
    {"step right", "stepright", {"", {".........", ".....n...", ".....nn..", ".nnnnnnn.", ".nnnnnnnn", ".nnnnnnn.", ".....nn..", ".....n...", "........."}}},
    {"jump", "jump", {"", {"...ggg...", "..g...g..", ".g.....g.", ".g.....g.", "g.....ggg", "g......g.", ".........", "ooo...ooo", "ooo...ooo"}}},
    {"guard", "guard", {"", {"sssssssss", "sbbbsbbbs", "sbbbsbbbs", "sssssssss", "sbbbsbbbs", ".sbbsbbs.", ".sbbsbbs.", "..sbsbs..", "...sss..."}}},
    {"strike", "strike", {"", {".......ww", "......www", ".....www.", "....www..", "o..www...", "oowww....", ".ooo.....", "oo.oo....", "o........"}}},
    {"magic", "magic", {"", {"....g....", "....g....", "...ggg...", "...gwg...", "gggwwwggg", "...gwg...", "...ggg...", "....g....", "....g...."}}},
    {"take, open", "take", {"", {".........", ".ooooooo.", "ooooooooo", "ooogggooo", "ggggwgggg", "ooogggooo", "ooooooooo", "ooooooooo", "........."}}},
    {"look, talk", "look", {"", {".........", ".wwwwwww.", "wwwwwwwww", "wwbwbwbww", "wwwwwwwww", ".wwwwwww.", "..ww.....", ".ww......", "........."}}},
    {"rest", "rest", {"", {"bbbbb....", "...b.....", "..b......", ".b...bbbb", "bbbbb..b.", "......b..", ".....bbbb", ".........", "........."}}},
    {"the game's menu", "status", {"", {".wwwwwww.", ".wsssssw.", ".wwwwwww.", ".wssssww.", ".wwwwwww.", ".wsssssw.", ".wwwwwww.", ".wsswwww.", ".wwwwwww."}}},
    {"left click", "leftclick", {"", {".ggg.sss.", "gggg.ssss", "gggg.ssss", "gggg.ssss", ".........", "sssssssss", "sssssssss", "sssssssss", ".sssssss."}}},
    {"right click", "rightclick", {"", {".sss.ggg.", "ssss.gggg", "ssss.gggg", "ssss.gggg", ".........", "sssssssss", "sssssssss", "sssssssss", ".sssssss."}}},
    {"this menu", "menu", {"", {".........", "wwwwwwwww", "wwwwwwwww", ".........", "wwwwwwwww", "wwwwwwwww", ".........", "wwwwwwwww", "wwwwwwwww"}}},
    {"the big map", "map", {"", {"ww..ss..w", "wwwwsswww", "wrwwsswnw", "wwrwsswnw", "wwwrssnww", "wwwwrsnww", "wwwwssrww", "wwwwsswww", "w..wss..w"}}},
    {"the bag", "bag", {"", {"...ooo...", "..o...o..", ".ooooooo.", "ooooooooo", "oogggggoo", "ooogggooo", "ooooooooo", "ooooooooo", ".ooooooo."}}},
    {"quick slot 1", "quick1", {"", {"ggggggggg", "g.......g", "g...w...g", "g..ww...g", "g...w...g", "g...w...g", "g..www..g", "g.......g", "ggggggggg"}}},
    {"quick slot 2", "quick2", {"", {"ggggggggg", "g.......g", "g.www...g", "g....w..g", "g...w...g", "g..w....g", "g.wwww..g", "g.......g", "ggggggggg"}}},
    {"quick slot 3", "quick3", {"", {"ggggggggg", "g.......g", "g.www...g", "g....w..g", "g..ww...g", "g....w..g", "g.www...g", "g.......g", "ggggggggg"}}},
    {"quick slot 4", "quick4", {"", {"ggggggggg", "g.......g", "g.w.w...g", "g.w.w...g", "g.wwww..g", "g...w...g", "g...w...g", "g.......g", "ggggggggg"}}},
    {"change hero", "hero", {"", {"..ooo....", "..ooo.gg.", "..ooo..gg", ".rrrrr.gg", "rrrrrrr..", "rrrrrrr..", "gg.bb.bb.", "gg.bb.bb.", ".gg......"}}}};
static_assert(std::size(Works_) == std::size_t(Works));
const Work &work(PadDo d) { return Works_[int(d)]; }

// ---- the kinds of gamepads

enum Family { Xbox, PlayStation, Switch, Generic };
constexpr const char *FamilyNames[] = {"Xbox", "PlayStation", "Switch Pro", "other"};
// the lower, right, left and upper one are drawn, here is what they are called in a line of text
constexpr const char *Names[4][Buttons] = {
    {"A", "B", "X", "Y", "View", "Menu", "LS", "RS", "LB", "RB", "Cross up", "Cross down", "Cross left", "Cross right", "LT", "RT"},
    {"Cross", "Circle", "Square", "Triangle", "Share", "Options", "L3", "R3", "L1", "R1", "Pad up", "Pad down", "Pad left", "Pad right", "L2", "R2"},
    {"B", "A", "Y", "X", "-", "+", "LS", "RS", "L", "R", "Cross up", "Cross down", "Cross left", "Cross right", "ZL", "ZR"},
    {"Lower button", "Right button", "Left button", "Upper button", "Back", "Start", "L3", "R3", "L1", "R1", "Cross up", "Cross down", "Cross left", "Cross right", "L2", "R2"}};
Family found = Xbox;
std::string plugged;                                           // its name, empty: there is none
Family family() { const int s = setting("padtype"); return s > 0 ? Family(s - 1) : found; }
const char *nameOf(PadButton b) { return Names[family()][int(b)]; }

// ---- the keyboard

struct Cap { int code; const char *name; float x, y, wide; };  // in keys, wide 0: not drawn
constexpr int S = 0x400000, F1 = S + 28, Num0 = S + 134;
enum : int { Esc = S + 1, TabKey = S + 2, Backspace = S + 4, Enter = S + 5, Insert = S + 7, Delete = S + 8, Home = S + 13, End = S + 14, ArrowLeft = S + 15, ArrowUp = S + 16, ArrowRight = S + 17, ArrowDown = S + 18, PageUp = S + 19, PageDown = S + 20,
    Shift = S + 21, Ctrl = S + 22, Alt = S + 24, CapsLock = S + 25 };
std::vector<Cap> makeCaps() {
    static const char *const letters[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"},
        *const digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"}, *const fs[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"},
        *const nums[] = {"Num 0", "Num 1", "Num 2", "Num 3", "Num 4", "Num 5", "Num 6", "Num 7", "Num 8", "Num 9"};
    std::vector<Cap> c = {{Esc, "Esc", 0, 0, 1}, {'`', "`", 0, 1, 1}, {'-', "-", 11, 1, 1}, {'=', "=", 12, 1, 1}, {Backspace, "Back", 13, 1, 2}, {TabKey, "Tab", 0, 2, 1.5f}, {'[', "[", 11.5f, 2, 1}, {']', "]", 12.5f, 2, 1}, {'\\', "\\", 13.5f, 2, 1.5f},
        {CapsLock, "Caps", 0, 3, 1.75f}, {';', "Semicolon", 10.75f, 3, 1}, {'\'', "'", 11.75f, 3, 1}, {Enter, "Enter", 12.75f, 3, 2.25f}, {Shift, "Shift", 0, 4, 2.25f}, {',', ",", 9.25f, 4, 1}, {'.', ".", 10.25f, 4, 1}, {'/', "/", 11.25f, 4, 1}, {Shift, "Shift", 12.25f, 4, 2.75f},
        {Ctrl, "Ctrl", 0, 5, 1.5f}, {Alt, "Alt", 2.5f, 5, 1.25f}, {' ', "Space", 3.75f, 5, 6.25f}, {Alt, "Alt", 10, 5, 1.25f}, {Ctrl, "Ctrl", 13.5f, 5, 1.5f},
        {Insert, "Insert", 15.4f, 1, 1}, {Home, "Home", 16.4f, 1, 1}, {PageUp, "Page up", 17.4f, 1, 1}, {Delete, "Delete", 15.4f, 2, 1}, {End, "End", 16.4f, 2, 1}, {PageDown, "Page down", 17.4f, 2, 1},
        {ArrowUp, "Up", 16.4f, 4, 1}, {ArrowLeft, "Left", 15.4f, 5, 1}, {ArrowDown, "Down", 16.4f, 5, 1}, {ArrowRight, "Right", 17.4f, 5, 1}, {S + 129, "Num *", 0, 0, 0}, {S + 130, "Num /", 0, 0, 0}, {S + 131, "Num -", 0, 0, 0}, {S + 132, "Num .", 0, 0, 0}, {S + 133, "Num +", 0, 0, 0}};
    const std::pair<const char *, float> rows[] = {{"1234567890", 1}, {"QWERTYUIOP", 1.5f}, {"ASDFGHJKL", 1.75f}, {"ZXCVBNM", 2.25f}};
    for (int r = 0; r < 4; r++) for (int i = 0; rows[r].first[i]; i++) { const char k = rows[r].first[i]; c.push_back({k, k <= '9' ? digits[k - '0'] : letters[k - 'A'], rows[r].second + float(i), float(r + 1), 1}); }
    for (int i = 0; i < 12; i++) c.push_back({F1 + i, fs[i], 2 + float(i) + float(i / 4) * .5f, 0, 1});
    for (int i = 0; i < 10; i++) c.push_back({Num0 + i, nums[i], 0, 0, 0});
    return c;
}
const std::vector<Cap> &caps() { static const std::vector<Cap> c = makeCaps(); return c; }
const Cap *cap(int code) { for (const Cap &c : caps()) if (c.code == code) return &c; return nullptr; }
std::map<int, std::string> labels;                             // as they are written on this player's keyboard
std::string keyName(int code) { const auto l = labels.find(code); if (l != labels.end()) return l->second; const Cap *c = cap(code); return c ? c->name : ""; }

constexpr PadDo ForKeys[] = {PadDo::Forward, PadDo::BackStep, PadDo::TurnLeft, PadDo::TurnRight, PadDo::StepLeft, PadDo::StepRight, PadDo::Jump, PadDo::Guard,
    PadDo::Strike, PadDo::Magic, PadDo::Take, PadDo::Look, PadDo::Rest, PadDo::Status, PadDo::Map, PadDo::Bag, PadDo::Quick1, PadDo::Quick2, PadDo::Quick3, PadDo::Quick4, PadDo::Hero};
constexpr int KeyWorks = int(std::size(ForKeys));
int keys[Works];                                               // the key of each work, 0: none
int standardKey(PadDo d) {
    switch (d) {
    case PadDo::Forward: return 'W'; case PadDo::BackStep: return 'S'; case PadDo::TurnLeft: return 'Q'; case PadDo::TurnRight: return 'E'; case PadDo::StepLeft: return 'A'; case PadDo::StepRight: return 'D';
    case PadDo::Jump: return 'J'; case PadDo::Map: return 'M'; case PadDo::Bag: return 'I'; case PadDo::Quick1: return '1'; case PadDo::Quick2: return '2'; case PadDo::Quick3: return '3'; case PadDo::Quick4: return '4'; case PadDo::Hero: return 'H';
    default: return 0;
    }
}
// The game's own keys go on working, unless the player gives one of them something else to do.
int gamesKey(PadDo d) {
    switch (d) {
    case PadDo::Forward: return ArrowUp; case PadDo::BackStep: return ArrowDown; case PadDo::TurnLeft: return ArrowLeft; case PadDo::TurnRight: return ArrowRight;
    case PadDo::Guard: return ' '; case PadDo::Take: return PageUp; case PadDo::Look: return PageDown; case PadDo::Rest: return Insert; case PadDo::Status: return Delete;
    default: return 0;
    }
}
PadDo workOf(int code) { for (const PadDo d : ForKeys) if (code && keys[int(d)] == code) return d; return PadDo::Nothing; }
bool taken(int code) { return code == Esc || code == Enter || code == Shift || code == Alt || (code >= F1 + 9 && code <= F1 + 11); }      // by this program or by every screen of the game
void write(PadDo d) {
    const Cap *c = cap(keys[int(d)]);
    controls::setText(std::string("key_") + work(d).file, c ? c->name : "none", d == PadDo::Forward ? "keyboard: a key such as W, F5, Num 4 or none. Easier in the menu, Controls" : "");
}
void standardKeys() { for (const PadDo d : ForKeys) { keys[int(d)] = standardKey(d); write(d); } controls::saveSettings(); }

// ---- the page

enum class By { Keys, Mouse, Pad };
enum Extra { Cross_ = Buttons, Kind_, Standard_, Other_, PadRows };                    // lines below the buttons
enum KeyExtra { KeyStandard = KeyWorks, KeyOther, KeyRows };
bool shown, choosing, waiting, dirty, held[Buttons];           // waiting: for a key of the keyboard
int page_, at[2], pick, mouseX = 320, mouseY = 200, lean[2];
float sticks[4];
By by = By::Keys;
std::string said;
HudPart sheet{0, 0, Width, Height, {}, 0};

constexpr int ListX = 372, ListY = 36, RowHigh = 16, PadX = 186, PadY = 166, GridY = 208, GridRows = 8, ColumnWide = 206, GridX = 12, KeyX = 13, KeyY = 42, KeyWide = 33, KeyHigh = 26, HelpY = 362, Tall = 13;

void blend(int x, int y, Colour c, float a) {
    if (a <= 0 || x < 0 || y < 0 || x >= Width || y >= Height) return;
    a = std::min(a, 1.f);
    u8 *const d = &sheet.dots[std::size_t((y * Width + x) * 4)];
    for (int i = 0; i < 3; i++) d[i] = u8(float(d[i]) + (float(c[std::size_t(i)]) - float(d[i])) * a + .5f);
}
Colour mix(Colour a, Colour b_, float t) { Colour c; for (std::size_t i = 0; i < 3; i++) c[i] = int(float(a[i]) + float(b_[i] - a[i]) * t); return c; }
// A shape by its distance (negative inside), filled from one colour above to another below, with an edge.
template <class F> void shape(int x0, int y0, int x1, int y1, F far, Colour above, Colour below, Colour edge, float thick) {
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        const float d = far(float(x) + .5f, float(y) + .5f);
        if (d > 1) continue;
        blend(x, y, edge, .5f - d);
        blend(x, y, mix(above, below, float(y - y0) / float(y1 - y0)), .5f - d - thick);
    }
}
float roundBox(float x, float y, float cx, float cy, float hx, float hy, float r) {
    const float a = std::fabs(x - cx) - hx + r, c = std::fabs(y - cy) - hy + r;
    return std::hypot(std::max(a, 0.f), std::max(c, 0.f)) + std::min(std::max(a, c), 0.f) - r;
}
float capsule(float x, float y, float ax, float ay, float bx, float by_, float r) {
    const float dx = bx - ax, dy = by_ - ay, t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
    return std::hypot(x - ax - dx * t, y - ay - dy * t) - r;
}
float joined(float a, float c, float k) { const float h = std::clamp(.5f + .5f * (c - a) / k, 0.f, 1.f); return c + (a - c) * h - k * h * (1 - h); }
void disc(int x, int y, float r, Colour fill, Colour edge, float thick = 1.6f) { const int n = int(r) + 2; shape(x - n, y - n, x + n + 1, y + n + 1, [&](float px, float py) { return std::hypot(px - float(x) - .5f, py - float(y) - .5f) - r; }, fill, fill, edge, thick); }
void plate(int x, int y, int wide, int high, float r, Colour above, Colour below, Colour edge) {
    shape(x - 1, y - 1, x + wide + 1, y + high + 1, [&](float px, float py) { return roundBox(px, py, float(x) + float(wide) / 2, float(y) + float(high) / 2, float(wide) / 2, float(high) / 2, r); }, above, below, edge, 1.2f);
}
void big(int x, int y, const std::string &s, Colour c, int most = 99) {               // letters of 8 x 16
    for (int i = 0; i < int(s.size()) && i < most; i++, x += 8) {
        if (s[std::size_t(i)] == '\\') { for (int l = 0; l < 12; l++) dot(x + 1 + l / 2, y + 2 + l, c); continue; }         // the game's letters have a yen sign there
        const u8 *const g = b3_kanji(u16(0x2900 | (s[std::size_t(i)] > 0x20 && s[std::size_t(i)] < 0x7F ? s[std::size_t(i)] : 0x20)));
        for (int l = 0; g && l < 16; l++) for (int k = 0; k < 8; k++) if (g[l] >> (7 - k) & 1) dot(x + k, y + l, c);
    }
}
void middle(int x, int y, const std::string &s, Colour c) { big(x - int(s.size()) * 4, y, s, c); }

bool lit(PadButton b) { return held[int(b)] || (page_ == 0 && at[0] == int(b)); }
// One button as it looks on the pad. small: in the list
void face(PadButton b, int x, int y, bool small, bool on) {
    const Family f = family();
    const float r = small ? 7.5f : 12;
    constexpr Colour Green{90, 200, 100}, Red{240, 90, 90}, Blue{90, 150, 250}, Yellow{240, 200, 70}, Pink{235, 130, 200}, Sky{120, 170, 250}, Teal{80, 200, 180};
    const int i = int(b);
    const Colour own = f == Xbox ? std::array{Green, Red, Blue, Yellow}[std::size_t(i)] : f == PlayStation ? std::array{Sky, Red, Pink, Teal}[std::size_t(i)] : Ink;
    disc(x, y, r, on && !small ? Lit : Well, on ? Lit : own);
    const Colour c = on && !small ? Paper : own;
    if (f == Xbox || f == Switch) return big(x - 4, y - 7, Names[f][i], c);
    const float s = small ? 3.f : 5.f;
    const int n = int(s) + 3;
    if (f == PlayStation) {
        for (int py = -n; py <= n; py++) for (int px = -n; px <= n; px++) {
            const float a = float(px), e = float(py);
            float d = 9;
            if (b == PadButton::A) d = std::min(capsule(a, e, -s, -s, s, s, 0), capsule(a, e, -s, s, s, -s, 0));
            if (b == PadButton::B) d = std::fabs(std::hypot(a, e) - s);
            if (b == PadButton::X) d = std::fabs(std::max(std::fabs(a), std::fabs(e)) - s + .5f);
            if (b == PadButton::Y) d = std::min({capsule(a, e, 0, -s, -s, s - 1, 0), capsule(a, e, 0, -s, s, s - 1, 0), capsule(a, e, -s, s - 1, s, s - 1, 0)});
            blend(x + px, y + py, c, 1.2f - d);
        }
        return;
    }
    static constexpr int Px[] = {0, 1, -1, 0}, Py[] = {1, 0, 0, -1};
    const int far = small ? 4 : 6;
    for (int k = 0; k < 4; k++) disc(x + Px[k] * far, y + Py[k] * far, k == i ? (small ? 2.f : 3.2f) : 1.f, k == i ? c : on && !small ? Paper : Dim, k == i ? c : on && !small ? Paper : Dim, 0);
}
void cross(int x, int y, int arm, int half, int which, bool on) {                      // which: 0 up, down, left, right, -1 none; more than one: held
    const auto whole = [&](float px, float py) { return std::min(roundBox(px, py, float(x) + .5f, float(y) + .5f, float(half), float(arm), 2), roundBox(px, py, float(x) + .5f, float(y) + .5f, float(arm), float(half), 2)); };
    shape(x - arm - 2, y - arm - 2, x + arm + 3, y + arm + 3, whole, Shell, ShellLow, which < 0 ? Edge : Faint, 1.2f);
    static constexpr int Dx[] = {0, 0, -1, 1}, Dy[] = {-1, 1, 0, 0};
    for (int k = 0; k < 4; k++) {
        const bool here = which == k || (which < 0 && lit(PadButton(int(PadButton::Up) + k)));
        if (!here) continue;
        const int gap = half + 1, long_ = arm - gap;
        const int cx = x + Dx[k] * (gap + long_ / 2), cy = y + Dy[k] * (gap + long_ / 2), w = Dx[k] ? long_ : half * 2 - 1, h = Dy[k] ? long_ : half * 2 - 1;
        box(cx - w / 2, cy - h / 2, w, h, on ? Lit : Dim);
    }
}
void label(PadButton b, int x, int y, bool on) {               // in the list, its middle
    if (b <= PadButton::Y) return face(b, x, y, true, on);
    if (b >= PadButton::Up && b <= PadButton::Right) return cross(x, y, 7, 3, int(b) - int(PadButton::Up), true);
    const std::string n = nameOf(b);
    const int w = int(n.size()) * 8 + 8;
    plate(x - w / 2, y - 7, w, 15, 4, Shell, ShellLow, on ? Lit : Dim);
    middle(x, y - 7, n, on ? Lit : Ink);
}

struct Spot { int x, y, wide, high; };                         // where each button is on the drawn pad
Spot spot(PadButton b) {
    const bool low = family() == PlayStation || family() == Generic;                   // both sticks below
    const int stickLX = low ? PadX - 42 : PadX - 88, stickLY = low ? PadY + 34 : PadY - 14, crossX = low ? PadX - 88 : PadX - 42, crossY = low ? PadY - 14 : PadY + 34;
    switch (b) {
    case PadButton::A: return {PadX + 88, PadY + 10, 24, 24};
    case PadButton::B: return {PadX + 112, PadY - 14, 24, 24};
    case PadButton::X: return {PadX + 64, PadY - 14, 24, 24};
    case PadButton::Y: return {PadX + 88, PadY - 38, 24, 24};
    case PadButton::Back: return {PadX - 36, PadY - 26, 18, 10};
    case PadButton::Start: return {PadX + 36, PadY - 26, 18, 10};
    case PadButton::LeftStick: return {stickLX, stickLY, 38, 38};
    case PadButton::RightStick: return {PadX + 42, PadY + 34, 38, 38};
    case PadButton::L1: return {PadX - 86, PadY - 72, 84, 18};
    case PadButton::R1: return {PadX + 86, PadY - 72, 84, 18};
    case PadButton::L2: return {PadX - 86, PadY - 96, 66, 26};
    case PadButton::R2: return {PadX + 86, PadY - 96, 66, 26};
    case PadButton::Up: return {crossX, crossY - 14, 14, 16};
    case PadButton::Down: return {crossX, crossY + 14, 14, 16};
    case PadButton::Left: return {crossX - 14, crossY, 16, 14};
    case PadButton::Right: return {crossX + 14, crossY, 16, 14};
    default: return {0, 0, 0, 0};
    }
}
void drawPad() {
    for (const PadButton b : {PadButton::L2, PadButton::R2, PadButton::L1, PadButton::R1}) {
        const Spot s = spot(b);
        const bool on = lit(b);
        plate(s.x - s.wide / 2, s.y - s.high / 2, s.wide, s.high, 7, on ? Lit : Shell, on ? mix(Lit, Black, .25f) : ShellLow, on ? Lit : Edge);
        middle(s.x, s.y - 8 - (b >= PadButton::L2 ? 2 : 0), nameOf(b), on ? Paper : Ink);
    }
    const float cx = float(PadX) + .5f, cy = float(PadY);
    shape(PadX - 172, PadY - 66, PadX + 173, PadY + 128, [&](float x, float y) {
        x = cx + std::fabs(x - cx);                            // both sides alike
        return joined(roundBox(x, y, cx, cy - 4, 128, 56, 44), capsule(x, y, cx + 104, cy + 12, cx + 132, cy + 90, 32), 22);
    }, Shell, ShellLow, Edge, 1.6f);
    if (family() == PlayStation) plate(PadX - 24, PadY - 42, 49, 30, 5, ShellLow, Well, Faint);
    if (family() == Xbox) disc(PadX, PadY - 34, 8, Well, Dim);
    if (family() == Switch) disc(PadX - 20, PadY + 2, 4, Well, Dim);
    for (const PadButton b : {PadButton::Back, PadButton::Start}) {
        const Spot s = spot(b);
        const bool on = lit(b);
        const std::string n = nameOf(b);
        if (family() == Switch) { disc(s.x, s.y, 7, on ? Lit : Well, on ? Lit : Dim); box(s.x - 3, s.y, 7, 1, on ? Paper : Ink); if (b == PadButton::Start) box(s.x, s.y - 3, 1, 7, on ? Paper : Ink); }
        else plate(s.x - s.wide / 2, s.y - s.high / 2, s.wide, s.high, 4, on ? Lit : Well, on ? Lit : Well, on ? Lit : Dim);
    }
    for (int i = 0; i < 2; i++) {
        const PadButton b = i ? PadButton::RightStick : PadButton::LeftStick;
        const Spot s = spot(b);
        const bool on = lit(b);
        disc(s.x, s.y, 19, Well, on ? Lit : Edge);
        disc(s.x + int(sticks[i * 2] * 6), s.y + int(sticks[i * 2 + 1] * 6), 12, on ? Lit : Shell, on ? Lit : Dim);
        middle(s.x + int(sticks[i * 2] * 6), s.y - 8 + int(sticks[i * 2 + 1] * 6), nameOf(b), on ? Paper : Ink);
    }
    const Spot up = spot(PadButton::Up), left = spot(PadButton::Left);
    cross(up.x, left.y, 23, 7, -1, true);
    for (const PadButton b : {PadButton::A, PadButton::B, PadButton::X, PadButton::Y}) { const Spot s = spot(b); face(b, s.x, s.y, false, lit(b)); }
}

void icon(int x, int y, PadDo d) { drawSign(x, y, work(d).sign); }
bool crossIsQuick() { return controls::padDoes(PadButton::Up) == PadDo::Quick1; }

void line(int x, int y, int wide, bool here) { if (here) box(x, y, wide, RowHigh, Bar); }
void drawPadPage() {
    drawPad();
    if (at[0] < Buttons) {                                     // the chosen one, large
        const PadButton b = PadButton(at[0]);
        const std::string what = work(controls::padDoes(b)).name, name = nameOf(b);
        const int w = std::max(170, int(what.size() + name.size() + 2) * 8 + 44);
        plate(PadX - w / 2, 306, w, 26, 12, Title, Paper, Lit);
        const int x = PadX - (int(what.size() + name.size() + 2) * 8 + 14) / 2;
        big(x, 311, name, Dim);
        icon(x + int(name.size()) * 8 + 14, 319, controls::padDoes(b));
        big(x + int(name.size()) * 8 + 26, 311, what, Gold);
    }
    const std::string pad = plugged.empty() ? "No gamepad is plugged in" : "Plugged in: " + plugged;
    middle(PadX, 338, pad.size() > 42 ? pad.substr(0, 40) + ".." : pad, Dim);
    if (choosing) {
        big(ListX, ListY, "What shall it do?", Gold);
        for (int i = 0; i < Works; i++) {
            const int x = ListX + i / Tall * 128, y = ListY + 24 + i % Tall * 20;
            if (i == pick) box(x - 2, y - 2, 126, 20, Bar);
            icon(x + 7, y + 8, PadDo(i));
            big(x + 18, y, work(PadDo(i)).name, i == pick ? Gold : PadDo(i) == controls::padDoes(PadButton(at[0])) ? Lit : Ink);
        }
        return;
    }
    for (int i = 0; i < PadRows; i++) {
        const int y = ListY + i * RowHigh;
        const bool here = i == at[0];
        line(ListX - 2, y, 258, here);
        const Colour c = here ? Gold : Ink;
        if (i < Buttons) {
            const PadDo d = controls::padDoes(PadButton(i));
            label(PadButton(i), ListX + 32, y + 8, here);
            icon(ListX + 76, y + 8, d);
            big(ListX + 90, y, work(d).name, d == PadDo::Nothing && !here ? Dim : c);
        } else {
            const std::string value = i == Cross_ ? crossIsQuick() ? "< quick slots >" : "< walks >" : i == Kind_ ? "< " + kindOfPad() + " >" : "";
            big(ListX + 4, y, i == Cross_ ? "Whole cross" : i == Kind_ ? "Kind" : i == Standard_ ? "Back to the standard" : "Keyboard ...", here ? Gold : Dim);
            big(ListX + 252 - int(value.size()) * 8, y, value, c);
        }
    }
}

void drawKeyPage() {
    const PadDo now = at[1] < KeyWorks ? ForKeys[at[1]] : PadDo::Nothing;
    for (const Cap &k : caps()) {
        if (k.wide <= 0) continue;
        const int x = KeyX + int(k.x * float(KeyWide)), y = KeyY + int(k.y * float(KeyHigh)), w = int(k.wide * float(KeyWide)) - 2, h = KeyHigh - 2;
        PadDo d = workOf(k.code);
        bool byGame = false;
        if (d == PadDo::Nothing && !taken(k.code)) for (const PadDo g : ForKeys) if (gamesKey(g) == k.code) { d = g; byGame = true; }
        const bool on = d != PadDo::Nothing && d == now;
        plate(x, y, w, h, 4, on ? Bar : taken(k.code) ? Paper : d != PadDo::Nothing ? Shell : ShellLow, on ? Bar : taken(k.code) ? Paper : ShellLow, on ? Lit : d != PadDo::Nothing && !byGame ? Edge : Faint);
        std::string n = keyName(k.code);
        if (int(n.size()) * 8 + 4 > w) n = k.code == PageUp ? "PgU" : k.code == PageDown ? "PgD" : n.substr(0, std::size_t(std::max(1, (w - 4) / 8)));
        static const std::map<int, const char *> arrows = {{ArrowUp, "^"}, {ArrowDown, "v"}, {ArrowLeft, "<"}, {ArrowRight, ">"}};
        if (const auto a = arrows.find(k.code); a != arrows.end()) n = a->second;
        const Colour c = taken(k.code) ? Faint : on ? Gold : d != PadDo::Nothing ? Ink : Dim;
        if (d == PadDo::Nothing) { middle(x + w / 2, y + 4, n, c); continue; }
        if (int(n.size()) * 8 + 16 > w) { big(x + 2, y, n, c); icon(x + w - 7, y + h - 6, d); }
        else { big(x + 4, y + 4, n, c); icon(x + w - 9, y + h / 2, d); }
    }
    for (int i = 0; i < KeyRows; i++) {
        const int x = GridX + i / GridRows * ColumnWide, y = GridY + i % GridRows * (RowHigh + 2);
        const bool here = i == at[1];
        line(x, y, ColumnWide - 4, here);
        const Colour c = here ? Gold : Ink;
        if (i >= KeyWorks) { big(x + 22, y, i == KeyStandard ? "Back to the standard" : "Gamepad ...", here ? Gold : Dim); continue; }
        const PadDo d = ForKeys[i];
        icon(x + 9, y + 8, d);
        big(x + 22, y, work(d).name, c);
        const int k = keys[int(d)], g = gamesKey(d);
        const bool own = k || !g || workOf(g) != PadDo::Nothing;                       // else the game's own key, dim
        std::string n = here && waiting ? "press it" : k ? keyName(k) : own ? "-" : keyName(g);
        big(x + ColumnWide - 10 - int(n.size()) * 8, y, n, here && waiting ? Lit : own && k ? c : Dim, 10);
    }
}

std::string help() {
    const bool pad = by == By::Pad;
    const std::string yes = pad ? nameOf(PadButton::A) : by == By::Mouse ? "Click" : "Enter", no = pad ? nameOf(PadButton::B) : by == By::Mouse ? "Right click" : "Esc";
    if (page_ == 0) {
        if (choosing) return yes + ": take it   " + (by == By::Mouse ? "Esc" : no) + ": leave it as it is";
        if (at[0] == Kind_) return "How the buttons are called and drawn. automatic = what the gamepad says about itself.";
        if (at[0] == Cross_) return "The left stick walks, too, so the cross can hold the four quick slots.";
        if (at[0] == Standard_) return "All buttons as they were at first.";
        if (at[0] == Other_) return "The keys of the keyboard.";
        return yes + ": change   " + (by == By::Mouse ? "Esc" : no) + ": back   Any other button: go to it. The left stick always walks, the right one moves the pointer.";
    }
    if (waiting) return "Press the key for \"" + std::string(work(ForKeys[at[1]]).name) + "\" on the keyboard. Esc: leave it as it is.";
    if (at[1] == KeyStandard) return "All keys as they were at first.";
    if (at[1] == KeyOther) return "The buttons of the gamepad.";
    const PadDo d = ForKeys[at[1]];
    std::string s = yes + ": choose a key   " + (pad ? std::string(nameOf(PadButton::X)) : by == By::Mouse ? "Right click" : "Backspace") + ": no key   " + (by == By::Mouse ? "Esc" : no) + ": back";
    if (const int g = gamesKey(d); g && workOf(g) == PadDo::Nothing) s += "   The game's own key " + keyName(g) + " works, too.";
    if (d == PadDo::Strike || d == PadDo::Magic) s += d == PadDo::Strike ? "   The left mouse button strikes, too." : "   The right mouse button does it, too.";
    return s;
}
void drawAll() {
    to = &sheet;
    const float before = light;
    light = 1;
    sheet.dots.assign(std::size_t(Width * Height * 4), 0);
    box(0, 0, Width, Height, Paper);
    box(0, 0, Width, 30, Title);
    box(0, 30, Width, 1, Edge);
    for (int i = 0; i < 2; i++) {
        if (i == page_) box(12 + i * 100, 4, 92, 24, Bar);
        big(22 + i * 100, 8, i ? "Keyboard" : "Gamepad", i == page_ ? Gold : Dim);
    }
    big(616, 8, "x", Ink);
    if (page_ == 0) drawPadPage(); else drawKeyPage();
    box(12, HelpY - 4, Width - 24, 1, Edge);
    std::string s = said.empty() ? help() : said;
    for (int i = 0; i < 2 && !s.empty(); i++) {
        std::size_t n = s.size();
        if (n > 76) { n = s.rfind(' ', 76); if (n == std::string::npos) n = 76; }
        big(16, HelpY + i * 17, s.substr(0, n), said.empty() ? Ink : Gold);
        s.erase(0, n + 1);
    }
    if (by == By::Mouse) {
        static const char *const arrow[] = {"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.....####", "#..#..#", "#.# #..#", "##  #..#", "#    #..#", "     ##"};
        for (int l = 0; l < 16; l++) for (int c = 0; arrow[l][c]; c++) if (arrow[l][c] != ' ') dot(mouseX + c, mouseY + l, arrow[l][c] == '#' ? Black : White);
    }
    light = before;
}

// ---- what the player does

int rows() { return page_ ? int(KeyRows) : int(PadRows); }
void turnTo(int p) { page_ = p; choosing = waiting = false; said.clear(); }
void move(int dx, int dy) {
    if (page_ == 0 && choosing) { pick = dx ? (pick + Tall) % Works : (pick + dy + Works) % Works; return; }
    if (page_ == 0) {
        if (dy) at[0] = (at[0] + dy + PadRows) % PadRows;
        return;
    }
    if (dy) at[1] = (at[1] + dy + KeyRows) % KeyRows;
    if (dx) { const int n = at[1] + dx * GridRows; if (n >= 0 && n < KeyRows) at[1] = n; else if (dx > 0 && at[1] / GridRows < (KeyRows - 1) / GridRows) at[1] = KeyRows - 1; }
}
void flipCross() {
    constexpr PadDo Walk[] = {PadDo::Forward, PadDo::BackStep, PadDo::TurnLeft, PadDo::TurnRight}, Quick[] = {PadDo::Quick1, PadDo::Quick3, PadDo::Quick4, PadDo::Quick2};      // clockwise from above
    const bool was = crossIsQuick();
    for (int i = 0; i < 4; i++) if (!controls::padGive(PadButton(int(PadButton::Up) + i), was ? Walk[i] : Quick[i])) said = "One button has to open the menu. Give it to another button first.";
}
void step(int d) {                                             // left and right, only on a line with < >: a thumb that slips changes no button
    if (at[0] == Cross_) flipCross();
    else if (at[0] == Kind_) set("padtype", (setting("padtype") + d + 5) % 5);
}
void press() {
    if (page_ == 0) {
        if (choosing) {
            if (controls::padGive(PadButton(at[0]), PadDo(pick))) choosing = false;
            else said = "One button has to open the menu. Give it to another button first.";
        } else if (at[0] < Buttons) { choosing = true; pick = int(controls::padDoes(PadButton(at[0]))); }
        else if (at[0] == Standard_) {
            // the menu's button first, or none would be left in between
            controls::padGive(PadButton::Start, Pad::standard(PadButton::Start));
            for (int i = 0; i < Buttons; i++) controls::padGive(PadButton(i), Pad::standard(PadButton(i)));
            said = "All buttons are as they were at first.";
        } else if (at[0] == Other_) turnTo(1);
        else step(1);
        return;
    }
    if (at[1] == KeyStandard) { standardKeys(); said = "All keys are as they were at first."; }
    else if (at[1] == KeyOther) turnTo(0);
    else waiting = true;
}
void noKey() {
    if (page_ != 1 || at[1] >= KeyWorks) return;
    keys[int(ForKeys[at[1]])] = 0;
    write(ForKeys[at[1]]);
    controls::saveSettings();
}
void back() { if (choosing || waiting) choosing = waiting = false; else shut(); }
int rowUnder(int x, int y) {                                   // -1: none; of the chooser when that is open
    if (page_ == 0 && choosing) {
        const int c = x < ListX - 2 ? -1 : (x - ListX + 2) / 128, r = y < ListY + 22 ? -1 : (y - ListY - 22) / 20;
        return c < 0 || c > 1 || r < 0 || r >= Tall ? -1 : c * Tall + r;
    }
    if (page_ == 0) return x < ListX - 2 || x >= ListX + 256 || y < ListY || y >= ListY + PadRows * RowHigh ? -1 : (y - ListY) / RowHigh;
    const int c = x < GridX ? -1 : (x - GridX) / ColumnWide, r = y < GridY ? -1 : (y - GridY) / (RowHigh + 2);
    const int n = c * GridRows + r;
    return c < 0 || c > 2 || r < 0 || r >= GridRows || n >= KeyRows ? -1 : n;
}
int buttonUnder(int x, int y) {
    int best = -1;
    float least = 1e9f;
    for (int i = 0; i < Buttons; i++) {
        const Spot s = spot(PadButton(i));
        if (std::abs(x - s.x) > s.wide / 2 + 1 || std::abs(y - s.y) > s.high / 2 + 1) continue;
        const float d = std::hypot(float(x - s.x), float(y - s.y));
        if (d < least) { least = d; best = i; }
    }
    return best;
}
void clean(std::string &s) { std::erase_if(s, [](char c) { return c < 0x20 || c > 0x7E; }); }
}

void start() {
    // before there was this page, four settings said which keys there are
    const bool old = controls::text("key_forward").empty();
    const auto was = [](const char *k, std::initializer_list<const char *> words) {        // a word or its number, -1: no such line
        const std::string t = lower(controls::text(k));
        int i = 0;
        for (const char *w : words) { if (t == lower(w) || t == std::to_string(i)) return i; i++; }
        return -1;
    };
    static const char Jumps[] = "\0JCGFHRVXZ";
    for (const PadDo d : ForKeys) {
        int k = standardKey(d);
        if (old) {
            if (d >= PadDo::Forward && d <= PadDo::StepRight && was("wasd", {"off", "on"}) == 0) k = 0;
            if (const int n = was("jumpkey", {"none", "J", "C", "G", "F", "H", "R", "V", "X", "Z"}); d == PadDo::Jump && n >= 0) k = Jumps[n];
            if (const int n = was("mapkey", {"none", "M", "Tab", "N", "B"}); d == PadDo::Map && n >= 0) k = std::array<int, 5>{0, 'M', TabKey, 'N', 'B'}[std::size_t(n)];
            if (const int n = was("bagkey", {"none", "I", "B", "Tab"}); d == PadDo::Bag && n >= 0) k = std::array<int, 4>{0, 'I', 'B', TabKey}[std::size_t(n)];
        } else {
            const std::string t = lower(controls::text(std::string("key_") + work(d).file));
            bool known = t.empty() || t == "none";
            if (t == "none") k = 0;
            for (const Cap &c : caps()) if (t == lower(c.name)) { k = c.code; known = true; }
            if (!known) controls::note("settings.ini: key_" + std::string(work(d).file) + ": there is no key \"" + t.substr(0, 40) + "\"");
        }
        if (taken(k) || workOf(k) != PadDo::Nothing) k = 0;    // each key does one thing
        keys[int(d)] = k;
        write(d);
    }
}

void open(int p) { shown = true; turnTo(p); std::fill(std::begin(held), std::end(held), false); std::fill(std::begin(sticks), std::end(sticks), 0.f); lean[0] = lean[1] = 0; dirty = true; }
void shut() { shown = choosing = waiting = false; }
bool isOpen() { return shown; }
void key(MenuKey k) {
    by = By::Keys;
    said.clear();
    dirty = true;
    switch (k) {
    case MenuKey::Up: return move(0, -1);
    case MenuKey::Down: return move(0, 1);
    case MenuKey::Left: case MenuKey::Right: if (page_ == 0 && !choosing) step(k == MenuKey::Left ? -1 : 1); else move(k == MenuKey::Left ? -1 : 1, 0); return;
    case MenuKey::First: (choosing ? pick : at[page_]) = 0; return;
    case MenuKey::Last: (choosing ? pick : at[page_]) = (choosing ? Works : rows()) - 1; return;
    case MenuKey::NextTab: case MenuKey::LastTab: return turnTo(1 - page_);
    case MenuKey::Enter: return press();
    case MenuKey::Erase: return noKey();
    case MenuKey::Close: return back();
    default: return;
    }
}
void pointer(int x, int y) {
    if (x == mouseX && y == mouseY) return;
    mouseX = x; mouseY = y;
    by = By::Mouse;
    dirty = true;
    if (waiting) return;
    const int r = rowUnder(x, y);
    if (r >= 0) (choosing && page_ == 0 ? pick : at[page_]) = r;
}
void click(bool other) {
    by = By::Mouse;
    dirty = true;
    said.clear();
    if (mouseY < 30) {
        if (mouseX >= 608) return shut();
        for (int i = 0; i < 2; i++) if (mouseX >= 12 + i * 100 && mouseX < 104 + i * 100) return turnTo(i);
        return;
    }
    if (waiting) { waiting = false; return; }
    const int r = rowUnder(mouseX, mouseY);
    if (page_ == 0) {
        if (choosing && (other || r < 0)) choosing = false;
        if (!choosing && r < 0) { if (const int b = buttonUnder(mouseX, mouseY); b >= 0) { at[0] = b; press(); } return; }
        if (choosing) { pick = r; return press(); }
        if (r < 0) return;
        at[0] = r;
        if (r == Kind_ || r == Cross_) return step(other || (r == Kind_ && mouseX < ListX + 252 - int(kindOfPad().size() + 2) * 8) ? -1 : 1);
        if (!other) press();
        return;
    }
    if (r >= 0) { at[1] = r; if (other) noKey(); else press(); return; }
    for (const Cap &k : caps()) {                              // a drawn key: what it does
        const int x = KeyX + int(k.x * float(KeyWide)), y = KeyY + int(k.y * float(KeyHigh));
        if (k.wide <= 0 || mouseX < x || mouseY < y || mouseX >= x + int(k.wide * float(KeyWide)) || mouseY >= y + KeyHigh) continue;
        for (int i = 0; i < KeyWorks; i++) if (workOf(k.code) == ForKeys[i] || (workOf(k.code) == PadDo::Nothing && gamesKey(ForKeys[i]) == k.code)) at[1] = i;
        if (taken(k.code)) said = keyName(k.code) + " is always the same and cannot be given away.";
    }
}
void wheel(int lines) { dirty = true; if (!waiting) move(0, lines > 0 ? -1 : 1); }
void button(PadButton b, bool down) {
    held[int(b)] = down;
    dirty = true;
    if (!down) return;
    by = By::Pad;
    said.clear();
    if (b >= PadButton::Up && b <= PadButton::Right) {
        const int dx = b == PadButton::Left ? -1 : b == PadButton::Right ? 1 : 0, dy = b == PadButton::Up ? -1 : b == PadButton::Down ? 1 : 0;
        if (waiting) return;
        if (dx && page_ == 0 && !choosing) return step(dx);
        return move(dx, dy);
    }
    if (b == PadButton::A) { if (!waiting) press(); return; }
    if (b == PadButton::B) return back();
    if (page_ == 0 && !choosing) at[0] = int(b);
    else if (page_ == 1 && b == PadButton::X && !waiting) noKey();
}
void axis(int a, float value) {
    if (a < 0 || a > 3) return;
    if (std::fabs(sticks[a] - value) > .08f || (value == 0) != (sticks[a] == 0)) { sticks[a] = std::clamp(value, -1.f, 1.f); dirty = true; }
    if (a > 1 || waiting) return;
    int &l = lean[a];
    const int now = value > .6f ? 1 : value < -.6f ? -1 : std::fabs(value) < .35f ? 0 : l;
    if (now == l) return;
    l = now;
    if (!now) return;
    by = By::Pad;
    said.clear();
    if (a == 1) move(0, now); else if (page_ == 0 && !choosing) step(now); else move(now, 0);
}
bool draw() {
    if (!dirty) return false;
    dirty = false;
    drawAll();
    return true;
}
const std::vector<u8> &picture() { return sheet.dots; }
std::string kindOfPad() { return setting("padtype") ? FamilyNames[family()] : std::string("auto: ") + FamilyNames[found]; }
}

namespace engine {
using namespace mapper;
int keyDoes(int code) { return int(workOf(code)); }
void nameKey(int code, const std::string &label_) { std::string s = label_; clean(s); if (!s.empty() && s.size() <= 10 && cap(code)) labels[code] = s; }
bool wantsKey() { return menuOpen() && isOpen() && waiting; }
void takeKey(int code) {
    if (!wantsKey()) return;
    by = By::Keys;
    dirty = true;
    if (code == Esc) { waiting = false; return; }
    if (taken(code) || !cap(code)) { said = (cap(code) ? keyName(code) : "This key") + " cannot be given away. Press another one, or Esc."; return; }
    waiting = false;
    const PadDo d = ForKeys[at[1]], before = workOf(code);
    if (before != PadDo::Nothing && before != d) { keys[int(before)] = 0; write(before); said = keyName(code) + " was \"" + work(before).name + "\" before, which has no key of its own now."; }
    keys[int(d)] = code;
    write(d);
    controls::saveSettings();
}
void padNamed(const std::string &name, int vendor, int product) {
    (void)product;
    plugged = name;
    clean(plugged);
    const std::string n = lower(plugged);
    const auto has = [&](std::initializer_list<const char *> w) { return std::any_of(w.begin(), w.end(), [&](const char *p) { return n.find(p) != std::string::npos; }); };
    if (n.empty() && !vendor) found = Xbox;
    else if (vendor == 0x054C || has({"playstation", "dualshock", "dualsense", "sony", "ps3", "ps4", "ps5"})) found = PlayStation;
    else if (vendor == 0x057E || has({"nintendo", "switch", "joy-con"})) found = Switch;
    else if (vendor == 0x045E || vendor == 0x28DE || has({"xbox", "x-box", "xinput", "x360", "steam"})) found = Xbox;
    else found = Generic;
    dirty = true;
}
}
