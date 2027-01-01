#include "driver.h"
#include <cstddef>
#include <utility>

namespace sound {

// ---- the chip ----

void Driver::out(u8 reg, u8 value) { if (!s.muted) board.write(reg >= 0x30 && kind == Kind::Opna && s.bank ? 1 : 0, reg, value); }

void Driver::musicTimer() { if (!s.muted) board.musicTimer(s.tempo); }
void Driver::effectTimer() { board.effectTimer(u16(u8(-s.effectTempo) * s.timerUnit)); }
void Driver::beeperTimer() {
    const unsigned count = u8(-(s.inEffect ? s.effectTempo : s.tempo)) * s.timerUnit;
    board.effectTimer(count > 0xFFFF ? 0xFFFF : u16(count));
}

template <class F> void Driver::eachFm(F f) {
    if (kind == Kind::Opna) { s.bank = 4; for (int i = 0; i < 3; i++) f(song()[i]); s.bank = 0; }
    for (int i = 3; i < 6; i++) f(song()[i]);
}

void Driver::quietSsg() {
    for (int r = 0; r < 14; r++) if (r != 7) out(u8(r), 0);
    out(7, 0xBF); out(15, 0x8F);
    for (int i : {6, 7, 8, 10, 11}) s.ch[i].shown = 0;
}

void Driver::silence() {
    eachFm([&](Channel &c) { const u8 v = std::exchange(c.volume, 0x7F); fmLevel(c); c.volume = v; });
    if (kind == Kind::Opna) for (u8 voice : {0, 4, 5, 1, 2, 6}) out(0x28, voice);
    else for (u8 voice : {0, 1, 2}) out(0x28, voice);
}

void Driver::resetPan() {
    eachFm([&](Channel &c) { c.pan = 0xC0; out(u8(0xB4 + c.number), 0xC0); });
    drums().volume = 0x38;
    out(0x10, 0xBF);
    std::memset(drumLevel(), 0xC0, 6);
}

// ---- orders of the game ----

void Driver::start() {
    if (kind == Kind::Beeper) return beeperTimer();
    s.tempo = 0xC6;
    if (kind == Kind::Opna) out(0x29, 0x82);                // six FM voices
    quietSsg(); musicTimer(); effectTimer();
}

void Driver::remove() {
    if (kind == Kind::Beeper) return beepOff();
    if (kind == Kind::Opna) resetPan();
    quietSsg();
    board.musicOff();
    if (kind == Kind::Opna) out(0x29, 0x02);
}

void Driver::play() {
    const u16 head = w(SongPointer);
    s.stopped = 1; s.ticks = 0;
    if (kind == Kind::Beeper) {                             // one voice, the one the song names
        Channel &c = song()[0];
        const u8 voice = b(u16(head + 0x1F));
        std::memset(&c, 0, 30);
        s.beeperFm = voice < 6;
        c.at = u16(w(u16(head + 2 * voice)) + head);
        c.flags = (c.flags & Channel::Covered) | Channel::NoBend | Channel::Silent | Channel::NewSound;
        c.wait = 1; c.type = 0x80; c.volume = 15;
        rewindLoops(c);
        s.fading = 0; s.stopped = 0;
        return beeperTimer();
    }
    const bool opna = kind == Kind::Opna;
    if (opna) out(0x29, 0x82);
    silence();
    if (opna) out(0x10, 0xBF);
    quietSsg();
    const int first = firstFm(), last = opna ? 9 : 8;
    for (int i = first; i <= last; i++) std::memset(&s.ch[i], 0, 30);
    for (int i = first; i <= last; i++) {
        Channel &c = s.ch[i];
        c.flags = (c.flags & Channel::Covered) | Channel::NoBend | Channel::Silent | Channel::NewSound;
        c.wait = 1;
        c.at = u16(w(u16(head + 2 * i)) + head);
        if (i < 6) c.volume = 0x7F; else c.type = 0x80;
        rewindLoops(c);
    }
    if (opna) { resetPan(); s.tempo = 0xC6; }
    s.fading = 0; s.master = 0xFF;
    eachFm([&](Channel &c) { fmLevel(c); });
    if (opna) drumsLevel();
    s.stopped = 0;
    musicTimer();
}

void Driver::stop() {
    s.stopped = 1;
    if (kind == Kind::Beeper) { beepLevel(song()[0], 0); s.muted = 0; s.fading = 0; return beepOff(); }
    silence();
    if (kind == Kind::Opna) out(0x10, 0xBF);
    for (int i = 6; i < 9; i++) { s.muted = s.ch[i].flags & Channel::Covered ? 0xFF : 0; level(s.ch[i], 0); }
    s.muted = s.fading = s.master = 0;
}

// ---- ticks ----
// The original lets a tick interrupt a tick: the inner one is only counted and made up for by the outer one.

void Driver::musicTick() {
    if (kind == Kind::Beeper) return;
    board.musicTimer(board.has(0x26));                      // (a tempo that came while the voice was covered has not been sent)
    if (s.musicBusy++) return;
    do { s.ticks = u16(s.ticks + 1); if (!s.stopped) musicStep(); } while ((s.musicBusy = u16(s.musicBusy - 1)) != 0);
}

void Driver::musicStep() {
    if (s.fading) {
        if (s.master < s.fadeStep) return stop();
        s.master -= s.fadeStep;
        eachFm([&](Channel &c) { fmLevel(c); });
        if (kind == Kind::Opna) drumsLevel();
    }
    s.inEffect = 0;
    eachFm([&](Channel &c) { fmTick(c); });
    for (int i = 6; i < 9; i++) ssgTick(s.ch[i]);
    s.muted = 0;
    if (kind == Kind::Opna) drumsTick();
}

void Driver::effectTick() {
    const bool beeper = kind == Kind::Beeper;
    beeper ? beeperTimer() : effectTimer();
    if (beeper) {
        if (s.musicBusy++) return;
        do beeperStep(); while ((s.musicBusy = u16(s.musicBusy - 1)) != 0);
    } else {
        if (s.effectBusy++) return;
        do effectStep(); while ((s.effectBusy = u16(s.effectBusy - 1)) != 0);
    }
}

void Driver::effectStep() {
    wantedEffect();
    s.inEffect = 3; s.muted = 0;
    ssgTick(s.ch[10]); ssgTick(s.ch[11]);
    s.inEffect = 0;
}

void Driver::beeperStep() {
    const Channel &effect = s.ch[10];
    wantedEffect();
    s.ticks = u16(s.ticks + 1);
    if (!s.stopped) {
        if (s.fading) stop();                               // goes on all the same
        if (!(effect.flags & Channel::Ended)) s.muted = 1;
        s.inEffect = 0;
        beepTick(song()[0]);
    }
    s.muted = 0;
    if (!(effect.flags & Channel::Ended)) { s.inEffect = 3; beepTick(s.ch[10]); }
}

void Driver::wantedEffect() {
    const u8 id = std::exchange(s.effectWanted, 0x80);
    if (id & 0x80) return;
    if (kind == Kind::Beeper) return startEffect(s.ch[10], w(u16(BeeperEffects + 2 * id)), song()[0]);
    startEffect(s.ch[10], w(u16(Effects + 4 * id)), s.ch[7]);
    startEffect(s.ch[11], w(u16(Effects + 4 * id + 2)), s.ch[8]);
}

void Driver::startEffect(Channel &c, u16 notes, Channel &covered) {
    std::memset(&c, 0, 30);
    c.at = notes; c.wait = 1; c.shown = 0xFF; c.type = 0x80;
    c.flags = Channel::NoBend | Channel::Silent | Channel::NewSound | Channel::NewNote;
    covered.flags |= Channel::Covered;
    rewindLoops(c);
}

// Repeats count down inside the notes themselves, so a tune left in the middle has to be put right first.
void Driver::rewindLoops(const Channel &c) {
    for (u16 p = c.at;;) {
        const u8 code = b(p++);
        if (code < 0xF0) { if (!(code & 0x80)) p++; }
        else if (code == 0xFF) return;
        else if (code == 0xF6) { b(p) = b(u16(p + 1)); p += 4; }
        else p += s.length[code & 15];
    }
}

bool Driver::allEnded(int from, int count) {
    u8 all = 0xFF;
    for (int i = from; i < from + count; i++) all &= s.ch[i].flags;
    return all & Channel::Ended;
}

// ---- reading the notes ----
// 00-7F n    note n (octave * 16 + semitone, 80 = tied to the next) for so many ticks
// 80-EF      rest
// F0-FF      commands

bool Driver::nextNote(Part part, Channel &c, u16 &p) {
    p = c.at;
    for (;;) {
        const u8 code = b(p++);
        if (code < 0xF0) { c.wait = code & 0x7F; return !(code & 0x80); }
        if (!command(part, c, p, code)) { p = 0; c.wait = 0; return false; }
    }
}

void Driver::takeNote(Channel &c, u16 &p) {
    const u8 code = b(p++), before = c.ties;
    c.at = p;
    c.ties = u8(c.ties << 1 | code >> 7);
    if (!(before & 1) || (code & 0x7F) != c.note) c.flags |= Channel::NewNote;
    c.note = code & 0x7F;
}

bool Driver::command(Part part, Channel &c, u16 &p, u8 code) {
    const u16 q = p;                                        // the operands
    const u8 x = b(q);
    const bool fm = part == Part::Fm, ssg = part == Part::Ssg || part == Part::Beep;
    p++;
    switch (code) {
    case 0xF0:                                              // instrument
        if (fm) { c.patch = x; loadPatch(c); }
        else if (part == Part::Drums) c.patch = x;
        else {
            if (part == Part::Beep && s.beeperFm) break;
            c.patch = u8(x << 4);
            const u8 noise = x >> 3 & 0x1E;
            if (part == Part::Ssg ? noise != 0 : noise == 0) c.type = noise | 0x40;
        }
        break;
    case 0xF1:                                              // volume
        if (fm) { c.volume = table(offsetof(State, fmVolume) + x); fmLevel(c); }
        else if (ssg) c.volume = x;
        else { const u8 v = x & 0x7F ? u8(2 * x + 1) : 0; eachDrum([v](u8 old) { return u8((old & 0xC0) | v); }); }
        break;
    case 0xF2: c.gate = x; break;
    case 0xF3: if (part != Part::Drums) c.detune = s8(x); break;
    case 0xF4:
        if (fm) { c.volume = x; fmLevel(c); }
        else if (ssg) c.type = x;
        else { c.volume = u8(x - 0x40); drumsLevel(); }
        break;
    case 0xF5:
        (s.inEffect ? s.effectTempo : s.tempo) = x;
        if (part == Part::Beep) beeperTimer(); else if (s.inEffect) effectTimer(); else musicTimer();
        break;
    case 0xF6:                                              // count, count to start with, length: repeat
        if (--b(q)) p = u16(q + 4 - w(u16(q + 2)));
        else { b(q) = b(u16(q + 1)); p = u16(q + 4); }
        break;
    case 0xF7:                                              // vibrato or slide
        if (part == Part::Drums) break;
        c.bendDelay = x; c.bendWait = b(u16(q + 1)); c.bendStep = w(u16(q + 2)); c.bendTurns = b(u16(q + 4));
        if (part == Part::Beep && s.beeperFm) c.bendStep = u16(-c.bendStep);
        p = u16(q + 5);
        c.flags = (c.flags & ~Channel::NoBend) | Channel::NewNote | Channel::NewSound;
        break;
    case 0xF8: {                                            // 10: vibrato on or off; else: set any of the values above
        if (part == Part::Drums) break;
        const u8 v = b(p++);
        if (x != 0x10) reinterpret_cast<u8 *>(&c)[x] = v;
        else if (v) c.flags = (c.flags & ~Channel::NoBend) | Channel::NewSound;
        else c.flags |= Channel::NoBend;
        break; }
    case 0xF9: if (ssg) ownEnvelope(c, p); break;
    case 0xFA: { const u8 v = b(p++); if (part != Part::Beep) out(x, v); break; }
    case 0xFB:                                              // softer
        p = q;
        if (fm) { const u8 v = u8(c.volume + 3); c.volume = v >= 0x80 ? 0x7F : v; fmLevel(c); }
        else if (ssg) { if (--c.volume & 0x80) c.volume = 0; }
        else eachDrum([](u8 old) { const int v = (old & 0x1F) - 2; return u8((old & 0xC0) | (v < 0 ? 0 : v)); });
        break;
    case 0xFC:                                              // louder
        p = q;
        if (fm) { c.volume = c.volume < 3 ? 0 : c.volume - 3; fmLevel(c); }
        else if (ssg) { if (u8(c.volume + 1) < 0x10) c.volume++; }
        else eachDrum([](u8 old) { const int v = (old & 0x1F) + 2; return u8((old & 0xC0) | (v > 0x1F ? 0x1F : v)); });
        break;
    case 0xFD: {                                            // leave the repeat that ends there, in its last round
        const u16 to = u16(p + w(q));
        p = b(u16(to + 1)) == 1 ? to : u16(p + 1);
        break; }
    case 0xFE:                                              // left, right, both
        if (fm && kind == Kind::Opna) { c.pan = (c.pan & 0x3F) | (x & 0xC0); out(u8(0xB4 + c.number), c.pan); fmLevel(c); }
        if (part == Part::Drums) eachDrum([x](u8 old) { return u8((old & 0x3F) | x); });
        break;
    case 0xFF:                                              // back to the start, or the end
        if (!(ssg && s.inEffect) && w(q)) { p = u16(q + 2 - w(q)); break; }
        return fm ? fmEnd(c) : part == Part::Ssg ? ssgEnd(c) : part == Part::Drums ? drumsEnd(c) : beepEnd(c);
    }
    return true;
}

bool Driver::fmEnd(Channel &c) {
    c.flags |= Channel::Ended; keyOff(c);
    if (allEnded(firstFm(), kind == Kind::Opna ? 10 : 6)) s.stopped = 1;
    return false;
}

bool Driver::drumsEnd(Channel &c) {
    c.flags |= Channel::Ended; out(0x10, 0xBF);
    if (allEnded(0, 10)) s.stopped = 1;
    return false;
}

bool Driver::ssgEnd(Channel &c) {
    c.flags |= Channel::Ended;
    if (!s.inEffect) {
        level(c, 0);
        if (allEnded(firstFm(), kind == Kind::Opna ? 10 : 6)) s.stopped = 1;
        return false;
    }
    Channel &under = (&c)[-3];                              // the effect gives its voice back to the music
    under.flags &= ~Channel::Covered;
    mixer(under);
    out(u8(8 + under.number), under.shown);
    ssgPitch(under);
    if (allEnded(10, 2)) s.effectPriority = 0;
    return false;
}

bool Driver::beepEnd(Channel &c) {
    c.flags |= Channel::Ended;
    if (!s.inEffect) { beepLevel(c, 0); beepOff(); s.stopped = 1; return false; }
    beep(song()[0]);
    s.inEffect = 0; s.effectPriority = 0;
    return false;
}

// ---- vibrato ----

void Driver::bendStart(Channel &c) {
    c.bendTicks = c.bendWait;
    if (c.flags & Channel::NewSound) { c.bend = s16(c.bendStep); c.bendTicks = u8(c.bendDelay + c.bendWait); }
    c.bendCount = c.bendTurns >> 1;
    c.flags &= ~(Channel::NewNote | Channel::NewSound);
}
void Driver::bendStep(Channel &c) { c.bendTicks = c.bendWait; c.pitch = u16(c.pitch + c.bend); }
void Driver::bendTurn(Channel &c) { if (!--c.bendCount) { c.bendCount = c.bendTurns; c.bend = s16(-c.bend); } }

// ---- FM voices ----

void Driver::keyOff(Channel &c) { out(0x28, kind == Kind::Opna ? u8(c.number + s.bank) : c.number & 15); c.flags |= Channel::NewSound; }
void Driver::keyOn(Channel &c) { out(0x28, u8(c.number + (kind == Kind::Opna ? s.bank : 0)) | 0xF0); }
void Driver::fmPitch(Channel &c, u16 pitch) { out(u8(0xA4 + c.number), u8(pitch >> 8)); out(u8(0xA0 + c.number), u8(pitch)); }
u16 Driver::fmNote(const Channel &c) { return u16(pitchTable(offsetof(State, fmPitch), c.note) + c.detune) | u16((c.note & 0x70) << 7); }

void Driver::fmTick(Channel &c) {
    if (c.flags & Channel::Ended) return;
    if (!(c.ties & 1) && c.wait == c.gate) keyOff(c);
    if (!--c.wait) {
        if (!(c.ties & 1)) keyOff(c);
        u16 p;
        if (nextNote(Part::Fm, c, p)) { keyOn(c); takeNote(c, p); }
        else if (c.flags & Channel::Ended) return;
        else { keyOff(c); c.ties = 0; c.at = p; }
    }
    if (c.flags & Channel::NewNote) { c.pitch = fmNote(c); fmPitch(c, c.pitch); bendStart(c); }
    if (c.flags & Channel::NoBend || --c.bendTicks) return;
    bendStep(c); fmPitch(c, c.pitch); bendTurn(c);
}

void Driver::loadPatch(Channel &c) {
    const u8 n = c.number;
    for (int i = 0; i < 4; i++) out(u8(0x80 + n + 4 * i), 0xFF);
    u16 p = u16(w(SongPointer) + 0x20 + 32 * c.patch);
    for (int i = 0; i < 24; i++) out(u8(0x30 + n + 4 * i), b(p++));
    c.type = b(p) & 7;
    out(u8(0xB0 + n), b(p++));
    if (kind == Kind::Opna) {
        const u8 depth = b(p++) & 0x37;                     // how far the chip's own vibrato reaches
        c.pan = depth | (c.pan & 0xC0);
        out(u8(0xB4 + (n & 3)), c.pan);
        if (depth) out(0x22, b(p) | 8);
    }
    c.shown = 0xFF;
    fmLevel(c);
}

void Driver::fmLevel(Channel &c) {                          // 0 loud - 7F silent
    const u8 v = c.volume > 0x48 ? 0x7F : u8(0x48 - (s.master * (0x48 - c.volume) >> 8));
    if (v == c.shown) return;
    c.shown = v;
    const u8 which = table(offsetof(State, carriers) + c.type);
    for (int i = 0; i < 4; i++) if (which >> i & 1) out(u8(0x40 + c.number + 4 * i), v);
}

// ---- SSG voices ----

void Driver::attack(Channel &c) {
    c.patch &= 0xF0;
    const u8 *e = env(c.patch);
    c.envStep = e[0]; c.envWait = e[1] & 0x7F; c.envGoal = e[2]; c.envLevel = e[3];
    c.flags = (c.flags & ~Channel::Silent) | Channel::NewSound;
}

void Driver::release(Channel &c) {
    c.patch = (c.patch & 0xF0) + 12;
    const u8 *e = env(c.patch);
    c.envStep = e[0]; c.envWait = e[1] & 0x7F; c.envGoal = e[2];
}

void Driver::ownEnvelope(Channel &c, u16 &p) {              // six bytes make a sound of the channel's own
    const int at = u8(s.inEffect + c.number + 10) * 16;
    c.patch = u8(at);
    p--;
    u8 *e = env(at);
    e[3] = b(p); e[0] = b(u16(p + 1)); e[4] = b(u16(p + 2)); e[6] = b(u16(p + 3)); e[8] = b(u16(p + 4)); e[12] = b(u16(p + 5));
    p = u16(p + 6);
}

void Driver::envelopeTick(Channel &c, bool beeper) {
    const auto set = [&](u8 v) { beeper ? beepLevel(c, v) : level(c, v); };
    if (--c.envWait) return set(c.envLevel);
    const u8 wait = *env(c.patch + 1);
    c.envWait = wait & 0x7F;
    const int next = wait & 0x80 ? c.envLevel - c.envStep : c.envLevel + c.envStep;
    if (wait & 0x80 ? next > c.envGoal : next < c.envGoal) return set(u8(next));
    set(c.envGoal);
    if (c.envLevel && !(c.patch & 8)) {
        c.patch += 4;
        const u8 *e = env(c.patch);
        c.envStep = e[0]; c.envWait = e[1] & 0x7F; c.envGoal = e[2];
        return;
    }
    if (beeper) beepOff();
    c.flags |= Channel::Silent;
    set(0);
}

void Driver::level(Channel &c, u8 v) {
    c.envLevel = v;
    unsigned shown = v * u8(c.volume + 1) >> 8;
    if (!s.inEffect) shown = s.master * u8(shown + 1) >> 8;
    if (shown == c.shown) return;
    c.shown = u8(shown);
    out(u8(8 + c.number), c.shown);
}

void Driver::mixer(Channel &c) {
    const auto turn = [](u8 v, int n) { return u8(v << n | v >> (8 - n)); };
    const u8 off = u8((c.type & 0x40 ? 0x80 : 0) | (c.type & 0x80 ? 4 : 0));    // tone, noise
    if (!(c.type & 0x80)) out(6, c.type & 0x7F);
    out(7, (board.has(7) & turn(0x7B, c.number + 1)) | turn(off, c.number + 1));
}

void Driver::ssgPitch(Channel &c) {
    const u16 count = c.pan < 16 ? c.pitch >> c.pan : 0;
    out(u8(2 * c.number), u8(count)); out(u8(2 * c.number + 1), u8(count >> 8));
}
void Driver::ssgNote(Channel &c) { c.pitch = u16(pitchTable(offsetof(State, ssgPitch), c.note) + c.detune); c.pan = c.note >> 4; }

void Driver::ssgTick(Channel &c) {
    if (c.flags & Channel::Ended) return;
    s.muted = c.flags & Channel::Covered ? 0xFF : 0;
    if (!(c.ties & 1) && c.wait == c.gate) release(c);
    if (!--c.wait) {
        u16 p;
        if (nextNote(Part::Ssg, c, p)) { if (!(c.ties & 1)) attack(c); takeNote(c, p); mixer(c); }
        else if (c.flags & Channel::Ended) return;
        else { release(c); c.ties = 0; c.at = p; }
    }
    if (!(c.flags & Channel::Silent)) envelopeTick(c, false);
    if (c.type & 0x40) return;                              // noise only
    if (c.flags & Channel::NewNote) { ssgNote(c); ssgPitch(c); bendStart(c); }
    if (c.flags & (Channel::Ended | Channel::NoBend | Channel::Silent) || --c.bendTicks) return;
    bendStep(c); ssgPitch(c); bendTurn(c);
}

// ---- drums of the YM2608 ----

void Driver::drumsTick() {
    Channel &c = drums();
    if (c.flags & Channel::Ended || --c.wait) return;
    u16 p;
    if (nextNote(Part::Drums, c, p)) { out(0x10, c.patch); p++; }
    else if (c.flags & Channel::Ended) return;
    c.at = p;
}

void Driver::drumsLevel() { out(0x11, u8(s.master * drums().volume >> 8)); }

template <class F> void Driver::eachDrum(F f) {
    for (int i = 0; i < 6; i++) if (drums().patch >> i & 1) { u8 &v = drumLevel()[i]; v = f(v); out(u8(0x18 + i), v); }
    drumsLevel();
}

// ---- beeper ----

void Driver::beepOff() { if (!s.muted) board.beeperOn(false); }
void Driver::beepLevel(Channel &c, u8 v) { c.envLevel = v; c.shown = u8(v * u8(c.volume + 1) >> 8); }

void Driver::beep(const Channel &c) {
    if (s.muted) return;
    if (!c.shown || b(KeyCtrl) & 2) return beepOff();
    const unsigned count = (c.pan < 16 ? c.pitch >> c.pan : 0) * 16u;
    board.beeperPitch(count > 0xFFFF ? 0xFFFF : u16(count));
    board.beeperOn(true);
}

void Driver::beepTick(Channel &c) {
    if (c.flags & Channel::Ended) return;
    if (!(c.ties & 1) && c.wait == c.gate) release(c);
    if (!--c.wait) {
        u16 p;
        if (nextNote(Part::Beep, c, p)) { if (!(c.ties & 1)) attack(c); takeNote(c, p); }
        else if (c.flags & Channel::Ended) return;
        else { beepOff(); release(c); c.ties = 0; c.at = p; }
    }
    if (!(c.flags & Channel::Silent)) envelopeTick(c, true);
    if (c.flags & Channel::NewNote) { ssgNote(c); beep(c); bendStart(c); }
    if (c.flags & Channel::Silent) return beepOff();
    if (c.flags & Channel::NoBend || --c.bendTicks) return beep(c);
    bendStep(c); beep(c); bendTurn(c);
}

}  // namespace sound
