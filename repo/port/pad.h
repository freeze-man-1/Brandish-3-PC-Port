// Gamepad: buttons and sticks become the keys, clicks and pointer moves that the game knows. No SDL here.
#pragma once
#include "settings.h"
#include <array>
#include <functional>
#include <vector>

enum class PadButton { A, B, X, Y, Back, Start, LeftStick, RightStick, L1, R1, Up, Down, Left, Right, L2, R2, Count };   // A is the lower, B the right one
enum class PadDo { Nothing, Forward, BackStep, TurnLeft, TurnRight, StepLeft, StepRight, Jump, Guard, Strike, Magic, Take, Look, Rest, Status, LeftClick, RightClick, Menu, Map, Bag, Quick1, Quick2, Quick3, Quick4, Hero, Count };

class Pad {
public:
    std::function<void(int code, bool down)> key;             // PC-98 key code
    std::function<void(bool right, bool down)> mouse;
    std::function<void()> menu;
    std::function<void(PadDo)> own;           // from Map on: what the front end does itself
    // For quick turns, if somebody can tell: where the hero looks, and whether the game has noticed that the last key was let go.
    std::function<int()> facing;
    std::function<bool()> listens;
    void configure(Settings &, Log);          // pad_a=strike and so on; missing lines are added
    void button(PadButton, bool down);
    void act(PadDo, bool down);               // the same from elsewhere, such as a key
    PadDo does(PadButton b) const { return does_[std::size_t(b)]; }
    void change(Settings &, PadButton, PadDo);
    static PadDo standard(PadButton);
    void leftStick(float x, float y);         // -1 to 1, down and right are positive
    void rightStick(float x, float y) { pointerX_ = x; pointerY_ = y; }
    void mouseMoved();                        // the player has the mouse in hand: a stick that is a little off is not steering
    // once a frame of the game. x, y: where the pointer shall be; gameX, gameY: where the game has it;
    // playing: the hero can be moved, no screen of the game (bag, shop, talk, options) is open
    void frame(float &x, float &y, int gameX, int gameY, bool playing);
    void letGo();                             // everything, now
private:
    static constexpr int StepLength = 7, Shortest = 9;        // frames: the game looks only once in each of its steps
    std::array<PadDo, int(PadButton::Count)> does_{};
    std::array<bool, int(PadDo::Count)> want_{}, tapped_{}, stick_{}, on_{};   // tapped: pressed and not yet passed on, however short it was
    std::array<int, int(PadDo::Count)> since_{};             // frames since it was passed on or let go
    std::array<int, 128> keys_{};             // how many actions hold this key
    float pointerX_ = 0, pointerY_ = 0;
    bool pointing_ = false;                   // the player steers the pointer: A and B click there, not on the hero
    int waited_ = 0, settled_ = 0;
    // worn sticks do not come back to the middle: where this one lies when nobody touches it
    float restX_ = 0, restY_ = 0, stillX_ = 0, stillY_ = 0;
    int still_ = 0;                           // frames it has not moved
    bool steering();
    std::array<unsigned, int(PadDo::Count)> pressed_{};      // which one was pressed last
    unsigned presses_ = 0;
    std::vector<PadDo> turns_;                // still to be made, each tap is one
    int before_ = 0;                          // where he looked when the present one began
    bool turn(bool playing);                  // false: none is under way
    void out(PadDo, bool down);
    void hold(int code, bool down);
};
