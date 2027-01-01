// What every program of the game does by itself, with the same code: pointer, input, palette, what is done with each picture, page changes.
// Works on the data segment (the same places in MAIN, UTY and DEMO), and the screen.
#pragma once
#include "../machine/state.h"
#include "resident.h"
#include "../draw/screen.h"

namespace resident {
enum class Program : u8 { Uty, Main, Demo };

struct Position { u16 x, y; };
struct PointerState { u8 zone, buttons; Position at; };  // buttons: bits 2, 3 newly pressed (since the last question), bits 0, 1 now

class Front {
public:
    Front(u8 *data, Screen &screen, Program program) : d_(data), screen_(screen), program_(program) {}

    // ---- pointer. A counter of 0 shows it; each hide() needs a show().
    void resetPointer();
    void showPointer();
    void hidePointer();
    PointerState readPointer();
    void pointerLimits(u16 left, u16 top, u16 right, u16 bottom);
    Position position() const { return {console_.pointerX, console_.pointerY}; }
    Position movePointer(Position);                     // as far as the limits allow
    bool pointerShape(u8 shape);                        // MAIN: 16 and above are the marker with its present directions; true: that was it
    u8 markerDirections() const { return *state::now().find(d_, at::MarkerChosen); }
    void markerShape(u8 directions);                    // MAIN: the walking marker, coloured for the directions it takes
    void zones(u16 list);                               // DS:list: height, width, y, x, value, 0 ... until a word 0
    u8 zoneAt(Position) const;
    void drawPointer();
    void drawPointerHiddenPage();                       // on the page that is about to be shown; swapPointer() then makes it the pointer
    void erasePointer();
    void swapPointer();

    // ---- palette. Brightness 0 to 255 is made of two values: fades use one, the blinking of the error box the other.
    void sendPalette();
    void setPalette(u16 colours);                       // DS:colours, 16 times blue, red, green
    bool fadeOutStep();                                 // false: finished
    bool fadeInStep();
    void beginCrossFade(u16 colours);
    bool crossFadeStep();                               // false: finished, colours are the new ones

    // ---- pages: the one that is written to and the one that is shown
    void flipWritePage();
    void flipShownPage();

    // ---- sound requests
    void playSound(u8 rank, u8 number);                 // unless one of a higher rank waits
    void fadeMusic(u8 speed);

    // ---- the player
    void keyboard(const u8 (&down)[16]);                // a bit for each key
    void pointer(Position);
    void buttons(u8 now);                               // 1 left, 2 right

    // ---- with each picture. MAIN draws a step of its map film before frame() when `filmRuns()`.
    bool filmRuns() const;
    void frame();                                       // MAIN and UTY
    void demoFrame(void (*scene)(void *), void *argument);      // DEMO: with the jobs its scenes leave to it; `scene` is their own
    void frameBetweenPrograms();

private:
    u8 *d_;
    Screen &screen_;
    Program program_;
    state::Console &console_ = state::now().console;
    state::Course &course_ = state::now().course;           // of the game itself, only for Program::Main

    u8 &b(u16 o) const { return d_[o]; }
    u16 w(u16 o) const { return u16(d_[o] | d_[u16(o + 1)] << 8); }
    void w(u16 o, u16 v) const { d_[o] = u8(v); d_[u16(o + 1)] = u8(v >> 8); }
    u16 dots(int plane, u16 at) const { u8 v[2]; screen_.get(Screen::Plane(plane), at, v, 2); return u16(v[0] | v[1] << 8); }     // sixteen, at even places
    void dots(int plane, u16 at, u16 value) const { const u8 v[2] = {u8(value), u8(value >> 8)}; screen_.put(Screen::Plane(plane), at, v, 2); }
    void frameMarkerChoice();
    void draw(u16 &drawnX, u16 &drawnY, u16 &place, u8 *under);
    void blend();
    void keysOfFrame();
    void paletteOfFrame();
};
}
