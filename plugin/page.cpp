// The original's own screens with the hero's things (options, his page, an open box) and its shops: the cross goes from place to place there,
// and one press sends a thing where it belongs. Everything is done with the pointer and its buttons, as a player would.
#include "controls.h"
#include "engine.h"
#include "saves.h"
#include "../repo/draw/layers.h"
#include "../repo/draw/places.h"
#include "../repo/port/pad.h"
#include "../repo/rules/bind.h"
#include "../repo/rules/quick.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>

extern "C" std::uint8_t mem[];

namespace engine {
namespace quick = rules::quick;
namespace {
namespace at = draw::at;
constexpr int Across = 80, Down = 50, Things = 0x80, InBox = Things + quick::All, Last = 0xA0, Longest = 150, Settle = 9, Column = 128;
constexpr int FirstFullBox = 0x65, LastFullBox = 0x68, MostOfAKind = 100;

struct Place { int area = 0, x = 0, y = 0; };
struct Click { int area; bool other; };
std::deque<Click> clicks;                                      // still to be made
bool pressed, seen;                                            // the present one: passed on; the game's button has gone down
int waited, rested, wantsBag, home, atX, atY, toX = -1, toY;
bool inRoom() { return layers::room && setting("pagecross") == 1; }

u8 b(unsigned a) { return *place(a); }
unsigned address(int n) {                                      // of the slot at a place, as in travel.cpp
    if (n >= quick::All) { const u8 box = state::now().items.hand.box; n += box == 1 ? 12 : box == 2 ? 24 : box == 3 ? 36 : 0; }
    return unsigned(at::LeftHand + n * 4);
}
int itemAt(int n) { const u8 i = b(address(n)); return i & 0x80 ? -1 : i; }

// In a shop, at the healer's or at the counter for prizes: does this place answer at all? As the looks in parlours.cpp have it.
bool answers(int area) {
    const auto &shop = state::now().shop;
    const layers::Room kind = layers::roomKind;
    const int row = area - 0x20, first = kind == layers::Room::Healer ? 0 : shop.firstShown;
    if (area < 0x20 || area == 0xA1) return false;
    if (area <= 0x2A) return kind == layers::Room::Healer ? row < 4 && row < shop.count : kind == layers::Room::Prizes ? row == 0 || row <= shop.count - first : row < shop.count - first;
    if (area == 0x32 || area == 0x34) return true;             // leave, talk
    if (kind == layers::Room::Healer) return false;
    if (area == 0x30) return first > 0;
    if (area == 0x31) return first + (kind == layers::Room::Prizes ? 9 : 10) < shop.count;
    if (area == 0x33) return true;                             // the magnifier
    if (area >= 0x40 && area <= 0x45) return kind == layers::Room::Shop && shop.record.modes >> (area - 0x40) & 1;
    return area >= Things;
}

std::vector<Place> places() {                                  // everything that can be clicked, by its middle, but not the names of the keys along the top
    struct Reach { int left = Across, right = -1, top = Down, bottom = -1; } all[256];
    for (int y = 0; y < Down; y++) for (int x = 0; x < Across; x++) if (const u8 a = b(at::Areas + unsigned(y * Across + x))) {
        Reach &r = all[a];
        r.left = std::min(r.left, x); r.right = std::max(r.right, x); r.top = std::min(r.top, y); r.bottom = std::max(r.bottom, y);
    }
    std::vector<Place> found;
    for (int a = 1; a <= Last; a++) if (all[a].right >= 0 && (layers::room ? answers(a) : all[a].bottom > 1)) found.push_back({a, (all[a].left + all[a].right + 1) * 4, (all[a].top + all[a].bottom + 1) * 4});
    return found;
}
bool there(int area, Place &p) { for (const Place &q : places()) if (q.area == area) { p = q; return true; } return false; }
int areaAt(int x, int y) { return b(at::Areas + unsigned(std::clamp(y, 0, Height - 1) >> 3) * Across + unsigned(std::clamp(x, 0, Width - 1) >> 3)); }
bool boxOpen() { Place p; return there(InBox, p); }

void go(int dx, int dy) {
    if (layers::room && layers::popup.wide) {                  // yes or no
        if (dy) { toX = layers::popup.answerX; toY = layers::popup.answerY + (dy > 0 ? layers::AnswerStep : 0); }
        return;
    }
    const auto all = places();
    const int here = areaAt(atX, atY);
    Place from{0, atX, atY}, best;
    for (const Place &p : all) if (p.area == here) from = p;
    if (!from.area) { if (layers::room ? there(0x20, best) || there(0x32, best) : there(Things + quick::Worn, best)) { toX = best.x; toY = best.y; } return; }       // into the bag first
    float least = 1e9f;
    for (const Place &p : all) {
        const int ahead = (p.x - from.x) * dx + (p.y - from.y) * dy, aside = std::abs((p.x - from.x) * dy) + std::abs((p.y - from.y) * dx);
        if (ahead < 8 || (layers::room && dy && aside > Column)) continue;       // up and down stay with what is above and below
        const float d = float(ahead) + float(aside) * 2.5f;
        if (d < least) { least = d; best = p; }
    }
    if (best.area) { toX = best.x; toY = best.y; }
}

bool piles(int item) { return item == 0x50 || (item >= 0x58 && item <= 0x5E) || item == 0x69 || item == 0x6A || item == 0x6D; }      // of a kind in one place; rings could break
int room(int first, int end, int item, int from) {             // -1: none
    if (piles(item)) for (int n = first; n < end; n++) if (n != from && itemAt(n) == item && b(address(n) + 1) < MostOfAKind) return n;
    for (int n = first; n < end; n++) if (n == from || itemAt(n) < 0) return n;
    return -1;
}
void send(int area) {
    if (area < Things || area > Last) return;
    const bool inHand = layers::carrying, box = boxOpen();
    int from = area - Things;
    if (inHand) for (int n = 0; n <= Last - Things; n++) if (address(n) == state::now().items.hand.from) from = n;
    const int item = itemAt(from), bagEnd = quick::All;
    if (item < 0) return;
    int to = -1;
    if (box && from >= quick::Worn && from < quick::All) {
        if (item >= FirstFullBox && item <= LastFullBox) return saves::say("The open box cannot go into itself.");
        to = room(quick::All, Last - Things + 1, item, from);
        if (to < 0) return saves::say("The box is full.");
    } else if (from < quick::Worn || from >= quick::All) {
        to = room(quick::Worn, bagEnd, item, from);
        if (to < 0) return saves::say("The bag is full.");
    } else {
        to = quick::doing(bindGame(mem, nullptr, b(at::HeroProgram)), u8(item)) == quick::Do::Wear ? quick::placeFor(bindGame(mem, nullptr, b(at::HeroProgram)), u8(item)) : -1;
        if (to < 0) return saves::say("That cannot be worn.");
    }
    home = area;
    waited = rested = 0;
    pressed = seen = false;
    if (!inHand) clicks.push_back({Things + from, false});
    clicks.push_back({Things + to, false});
}
void stop() { if (pressed) act(int(clicks.empty() || !clicks.front().other ? PadDo::LeftClick : PadDo::RightClick), false); clicks.clear(); pressed = seen = false; waited = rested = home = 0; }
void work() {                                                  // one click after the other, each when the game has seen the one before
    if (clicks.empty()) return;
    const Click c = clicks.front();
    const int what = int(c.other ? PadDo::RightClick : PadDo::LeftClick);
    if (Place p; there(c.area, p)) { toX = p.x; toY = p.y; } else return stop();
    if (++waited > Longest) return stop();
    const bool held = c.other ? controls::rightHeld() : controls::leftHeld();
    if (!pressed) { act(what, true); act(what, false); pressed = true; return; }
    if (held) seen = true;
    if (!seen || held || ++rested < Settle) return;
    clicks.pop_front();
    pressed = seen = false;
    waited = rested = 0;
    if (!clicks.empty()) return;
    if (layers::carrying && !c.other) { clicks.push_back({c.area, true}); saves::say("That does not fit there."); }       // back to where it was
    else if (Place p; home && there(home, p)) { toX = p.x; toY = p.y; home = 0; }
}
}

bool pageOpen() { Place p; return b(at::WindowOpen) && !layers::room && !layers::speaker && there(Things + quick::Worn, p) && there(Things, p); }
bool pageButton(int button, bool down) {
    const PadButton k = PadButton(button);
    if (inRoom()) {
        if (k < PadButton::Up || k > PadButton::Right) return false;
        if (down) go((k == PadButton::Right) - (k == PadButton::Left), (k == PadButton::Down) - (k == PadButton::Up));
        return true;
    }
    if (setting("pagecross") != 1 || !pageOpen()) return false;
    if (k < PadButton::Up || k > PadButton::Right) {
        if (!clicks.empty()) return k <= PadButton::Y;         // his hands are full
        if (k != PadButton::Y || areaAt(atX, atY) < Things) return false;
        if (down) send(areaAt(atX, atY));
        return true;
    }
    if (down && clicks.empty()) go((k == PadButton::Right) - (k == PadButton::Left), (k == PadButton::Down) - (k == PadButton::Up));
    return true;
}
bool pageSend(int x, int y) {
    if (setting("pagecross") != 1 || !pageOpen() || areaAt(x, y) < Things) return false;
    if (clicks.empty()) send(areaAt(x, y));
    return true;
}
void bagInstead() {                                            // the screen closes, and the bag opens as soon as the hero stands there again
    if (wantsBag) return;
    stop();
    wantsBag = Longest;
    if (layers::carrying) { act(int(PadDo::RightClick), true); act(int(PadDo::RightClick), false); }
    act(int(PadDo::Status), true);
    act(int(PadDo::Status), false);
}
void pageForget() { clicks.clear(); pressed = seen = false; waited = rested = wantsBag = home = 0; toX = -1; layers::carrying = false; }
void pageFrame(float &x, float &y, bool playing) {
    const bool open = pageOpen() || inRoom();
    static bool asked, answered;                               // a question in a shop: afterwards the pointer is back at the thing it was about
    static float askX, askY;
    const bool asks = layers::room && layers::popup.wide;
    if (asks && !asked) { askX = x; askY = y; answered = false; }
    if (asks && toX >= 0) answered = true;
    if (!asks && asked && answered && open) { toX = int(askX); toY = int(askY); }
    asked = asks;
    static bool wasOpen, moved;                                // the cross has led the pointer about: afterwards it goes back to where it was
    static float backX, backY;
    if (open && !wasOpen) { backX = x; backY = y; moved = false; }
    if (open && wasOpen && (int(x) != atX || int(y) != atY)) moved = false;      // the mouse has it
    if (!open && wasOpen && moved) { x = backX; y = backY; moved = false; }
    wasOpen = open;
    if (!open) { if (!clicks.empty()) stop(); toX = -1; }
    if (wantsBag && !--wantsBag) wantsBag = 0;
    if (wantsBag && !open && playing) { if (!bagOpen()) openBag(); if (bagOpen()) wantsBag = 0; }      // the bag learns of it one frame later
    atX = int(x); atY = int(y);
    if (open) work();
    if (toX >= 0) { x = float(toX); y = float(toY); atX = toX; atY = toY; toX = -1; moved = moved || open; }
}
}
