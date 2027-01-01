#include "pad.h"
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace {
constexpr int HeroX = 320, HeroY = 275;       // a click here strikes (left) or uses the magic (right)
enum : int { KeyLook = 0x36, KeyTake = 0x37, KeyRest = 0x38, KeyStatus = 0x39, KeyUp = 0x3A, KeyLeft = 0x3B, KeyRight = 0x3C, KeyDown = 0x3D, KeySpace = 0x34, KeyShift = 0x70 };
const char *const Buttons[] = {"a", "b", "x", "y", "back", "start", "leftstick", "rightstick", "l1", "r1", "up", "down", "left", "right", "l2", "r2"};
const char *const Actions[] = {"nothing", "forward", "back", "turnleft", "turnright", "stepleft", "stepright", "jump", "guard", "strike", "magic", "take", "look", "rest", "status", "leftclick", "rightclick", "menu", "map", "bag", "quick1", "quick2", "quick3", "quick4", "hero"};
constexpr PadDo Standard[] = {PadDo::Strike, PadDo::Magic, PadDo::Take, PadDo::Look, PadDo::Status, PadDo::Menu, PadDo::Rest, PadDo::Jump, PadDo::TurnLeft, PadDo::TurnRight,
    PadDo::Forward, PadDo::BackStep, PadDo::TurnLeft, PadDo::TurnRight, PadDo::RightClick, PadDo::LeftClick};
static_assert(std::size(Buttons) == std::size_t(PadButton::Count) && std::size(Actions) == std::size_t(PadDo::Count) && std::size(Standard) == std::size(Buttons));
bool isTurn(PadDo d) { return d == PadDo::TurnLeft || d == PadDo::TurnRight; }
bool isWalk(PadDo d) { return d == PadDo::Forward || d == PadDo::BackStep || d == PadDo::StepLeft || d == PadDo::StepRight; }
bool isClick(PadDo d) { return d == PadDo::Strike || d == PadDo::Magic || d == PadDo::LeftClick || d == PadDo::RightClick; }
}

void Pad::configure(Settings &s, Log log) {
    std::string all;
    for (const char *a : Actions) all += (all.empty() ? "" : " ") + std::string(a);
    for (std::size_t b = 0; b < std::size(Buttons); b++) {
        const std::string k = std::string("pad_") + Buttons[b], want = lower(s.text(k, Actions[int(Standard[b])]));
        does_[b] = Standard[b];
        bool known = false;
        for (std::size_t a = 0; a < std::size(Actions); a++) if (want == Actions[a]) { does_[b] = PadDo(a); known = true; }
        if (!known) log(("settings.ini: " + k + " cannot be \"" + want + "\". Possible: " + all).c_str());
        s.setText(k, Actions[int(does_[b])], b == 0 ? "gamepad: " + all : "");
    }
}

void Pad::change(Settings &s, PadButton b, PadDo d) {
    letGo();
    does_[std::size_t(b)] = d;
    s.setText(std::string("pad_") + Buttons[std::size_t(b)], Actions[std::size_t(d)], "");
}

PadDo Pad::standard(PadButton b) {
    switch (b) {
    case PadButton::L2: return PadDo::Jump;
    case PadButton::R2: return PadDo::Bag;
    // the left stick and L1, R1 walk and turn already
    case PadButton::Up: return PadDo::Quick1;
    case PadButton::Right: return PadDo::Quick2;
    case PadButton::Down: return PadDo::Quick3;
    case PadButton::Left: return PadDo::Quick4;
    case PadButton::RightStick: return PadDo::Map;
    case PadButton::Back: return PadDo::Status;               // the game's own menu
    default: return Standard[int(b)];
    }
}
void Pad::button(PadButton b, bool down) { act(does_[int(b)], down); }
void Pad::act(PadDo d, bool down) {
    if (d == PadDo::Menu) { if (down && menu) menu(); return; }
    if (d >= PadDo::Map) { if (down && own) own(d); return; }
    want_[int(d)] = down;
    if (down) pressed_[std::size_t(d)] = ++presses_;
    if (isTurn(d)) { if (down && turns_.size() < 3) turns_.push_back(d); }
    else if (down) tapped_[int(d)] = true;
}

// Four directions; the other one takes over only when it is clearly ahead, so that a thumb a little off does nothing odd.
void Pad::leftStick(float x, float y) {
    const bool wasAcross = stick_[int(PadDo::StepLeft)] || stick_[int(PadDo::StepRight)], was = wasAcross || stick_[int(PadDo::Forward)] || stick_[int(PadDo::BackStep)];
    stick_ = {};
    if (std::fmax(std::fabs(x), std::fabs(y)) < (was ? 0.35f : 0.5f)) return;
    if (std::fabs(x) * (wasAcross ? 1.3f : 1.0f) > std::fabs(y) * (was && !wasAcross ? 1.3f : 1.0f)) stick_[int(x < 0 ? PadDo::StepLeft : PadDo::StepRight)] = true;
    else stick_[int(y < 0 ? PadDo::Forward : PadDo::BackStep)] = true;
}

void Pad::hold(int code, bool down) {
    int &n = keys_[std::size_t(code)];
    if (down ? n++ == 0 : n > 0 && --n == 0) key(code, down);
}
void Pad::out(PadDo d, bool down) {
    switch (d) {
    case PadDo::Forward: return hold(KeyUp, down);
    case PadDo::BackStep: return hold(KeyDown, down);
    case PadDo::TurnLeft: return hold(KeyLeft, down);
    case PadDo::TurnRight: return hold(KeyRight, down);
    // with shift first and last, or the game sees a turn
    case PadDo::StepLeft: case PadDo::StepRight: case PadDo::Jump: {
        const int k = d == PadDo::StepLeft ? KeyLeft : d == PadDo::StepRight ? KeyRight : KeyUp;
        if (down) { hold(KeyShift, true); hold(k, true); } else { hold(k, false); hold(KeyShift, false); }
        return; }
    case PadDo::Guard: return hold(KeySpace, down);
    case PadDo::Take: return hold(KeyTake, down);
    case PadDo::Look: return hold(KeyLook, down);
    case PadDo::Rest: return hold(KeyRest, down);
    case PadDo::Status: return hold(KeyStatus, down);
    // two actions for each mouse button: it is up when both are
    case PadDo::Strike: case PadDo::LeftClick: return mouse(false, on_[int(PadDo::Strike)] || on_[int(PadDo::LeftClick)]);
    case PadDo::Magic: case PadDo::RightClick: return mouse(true, on_[int(PadDo::Magic)] || on_[int(PadDo::RightClick)]);
    default: return;
    }
}

namespace {
constexpr float Dead = 0.2f, MostOff = 0.5f, Near = 0.1f;     // a stick further out than MostOff is always held by somebody
constexpr int LongestStride = 48;                             // frames: he listens again when he stands on the next square
constexpr int UntilRest = 28;                                 // frames, half a second
bool isNear(float ax, float ay, float bx, float by, float d) { return std::hypot(ax - bx, ay - by) <= d; }
}
bool Pad::steering() {
    if (isNear(pointerX_, pointerY_, stillX_, stillY_, 0.03f)) still_++;
    else { still_ = 0; stillX_ = pointerX_; stillY_ = pointerY_; }
    const float far = std::hypot(pointerX_, pointerY_);
    if (far <= Dead) return false;
    if (far > MostOff) return true;
    if (still_ == UntilRest) pointing_ = false;               // nobody was aiming: A and B are for the hero
    if (still_ >= UntilRest) { restX_ = pointerX_; restY_ = pointerY_; }
    return !isNear(pointerX_, pointerY_, restX_, restY_, Near);
}
void Pad::mouseMoved() {
    if (std::hypot(pointerX_, pointerY_) <= MostOff) { restX_ = pointerX_; restY_ = pointerY_; }
}

// One turn after the other. The game turns nobody who walks, so his walking keys are let go meanwhile, and in the middle of a stride
// it does not listen: a key stays down until he has turned.
bool Pad::turn(bool playing) {
    if (turns_.empty()) return false;
    const PadDo d = turns_.front();
    const int i = int(d);
    int &t = since_[std::size_t(i)];
    if (on_[std::size_t(i)]) {
        const bool done = !playing ? !want_[std::size_t(i)] : facing ? facing() != before_ || t >= LongestStride : t >= LongestStride / 2;
        if (!done || t < Shortest) return true;
        on_[std::size_t(i)] = false;
        out(d, false);
        turns_.erase(turns_.begin());
        since_[std::size_t(PadDo::TurnLeft)] = since_[std::size_t(PadDo::TurnRight)] = 0;
        return !turns_.empty();
    }
    for (int k = 1; k < int(PadDo::Count); k++) if (isWalk(PadDo(k)) && on_[std::size_t(k)]) return true;
    if (t < StepLength || (playing && listens && !listens() && t < LongestStride)) return true;
    pointing_ = false;
    before_ = facing ? facing() : 0;
    on_[std::size_t(i)] = true;
    t = 0;
    out(d, true);
    return true;
}

void Pad::frame(float &x, float &y, int gameX, int gameY, bool playing) {
    if (!playing && tapped_[int(PadDo::Status)]) {            // the button that opened a screen closes it
        tapped_[int(PadDo::Status)] = want_[int(PadDo::Status)] = false;
        tapped_[int(PadDo::RightClick)] = true;
    }
    if (steering() && !waited_) {             // slow near the middle, for the small buttons; a click under way stays where it was meant
        const float far = std::hypot(pointerX_, pointerY_), speed = std::fmin(1.0f, (far - Dead) / (1 - Dead)), step = 1.0f + 9.0f * speed * speed;
        x = std::fmin(639, std::fmax(0, x + pointerX_ / far * step));
        y = std::fmin(399, std::fmax(0, y + pointerY_ / far * step));
        pointing_ = true;
    }
    const bool turning = turn(playing);
    // One direction at a time, the one pressed last: forward and aside together would be a jump for the game.
    int walk = 0, walked = 0;
    for (int i = 1; i < int(PadDo::Count); i++) {
        if (!isWalk(PadDo(i))) continue;
        if (on_[i]) walked = i;
        if ((want_[i] || stick_[i] || tapped_[i]) && (!walk || pressed_[i] > pressed_[walk])) walk = i;
    }
    for (int i = 1; i < int(PadDo::Count); i++) {
        const PadDo d = PadDo(i);
        const bool want = (want_[i] || stick_[i] || tapped_[i]) && !(isWalk(d) && (turning || i != walk));
        since_[i]++;
        if (isTurn(d) || (isWalk(d) && !on_[i] && walked)) continue;
        if (want && !on_[i]) {
            if (since_[i] < StepLength) continue;             // let go a moment ago: the game has to notice that first
            if (!isClick(d)) pointing_ = false;               // he plays on: A and B are for the hero again
            if ((d == PadDo::Strike || d == PadDo::Magic) && !pointing_ && playing) { x = HeroX; y = HeroY; }
            // a click counts where the game has its pointer, which needs some frames to follow
            if (isClick(d) && (std::abs(gameX - int(x)) > 2 || std::abs(gameY - int(y)) > 2) && waited_ < 30) { waited_++; settled_ = 0; continue; }
            if (isClick(d) && waited_ && settled_++ < StepLength) continue;       // and the game has to notice what it points at
            waited_ = settled_ = 0;
            on_[i] = true; since_[i] = 0; tapped_[i] = false;
            out(d, true);
        } else if (on_[i] && (!want || tapped_[i]) && since_[i] >= Shortest) {        // tapped: pressed again meanwhile, that is a new one
            on_[i] = false; since_[i] = 0; out(d, false);
        }
    }
}

void Pad::letGo() {
    for (int i = 1; i < int(PadDo::Count); i++) if (on_[i]) { on_[i] = false; since_[i] = 0; out(PadDo(i), false); }
    on_ = {}; want_ = {}; turns_.clear(); tapped_ = {}; stick_ = {}; pointerX_ = pointerY_ = 0; waited_ = settled_ = 0;
}
