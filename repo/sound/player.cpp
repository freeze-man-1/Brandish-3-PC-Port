#include "player.h"
#include "../machine/begins.h"
#include <algorithm>

namespace sound {

constexpr u16 SongAt = 0xC888;                              // where DEMO keeps its songs: room for the longest

Player::Player(Kind k, int rate) : chip(rate), memory(65536), kind(k), driver(memory.data(), *this, k) {}

bool Player::tables(const std::vector<u8> &bios) {
    // the driver's variables with their first values; found by the pitches of the FM notes
    static constexpr std::uint32_t pitches = 0x0F90A353;
    const auto at = bios.begin() + (pc98::findBegins(bios.data(), bios.data() + bios.size(), pitches, 12) - bios.data());
    const size_t before = offsetof(State, fmPitch);
    if (at == bios.end() || size_t(at - bios.begin()) < before || size_t(bios.end() - at) < sizeof(State) - before) return false;
    std::copy_n(at - long(before), sizeof(State), memory.begin() + Driver::StateAt);
    driver.state().timerUnit = 708;
    chip.reset(); driver.start();
    return true;
}

void Player::effects(const std::vector<u8> &data) { std::copy_n(data.begin(), std::min<size_t>(data.size(), SongAt - Driver::Effects), memory.begin() + Driver::Effects); }

void Player::play(const std::vector<u8> &song) {
    std::copy_n(song.begin(), std::min<size_t>(song.size(), 65536 - SongAt), memory.begin() + SongAt);
    memory[Driver::SongPointer] = u8(SongAt); memory[Driver::SongPointer + 1] = u8(SongAt >> 8);
    driver.play();
    for (int i = 0; i < 10; i++) { last[i] = driver.state().ch[i].at; turns[i] = 0; }
}

void Player::write(int bank, u8 reg, u8 value) {
    if (!bank) {
        regs[reg] = value;
    }
    chip.write(bank, reg, value);
    if (listen) listen(bank, reg, value);
}

// A voice has begun again when it stands behind an FF command that it stood before.
void Player::countRounds() {
    const State &s = driver.state();
    for (int i = 0; i < 10; i++) {
        const u16 to = s.ch[i].at; u16 q = last[i];
        if (to < q) for (int k = 0; k < 400; k++) {
            const u8 op = memory[q];
            if (op == 0xFF) { turns[i]++; break; }
            if (op == 0xF6 && memory[u16(q + 1)] != memory[u16(q + 2)]) break;
            q = u16(q + 1 + (op < 0xF0 ? !(op & 0x80) : op == 0xF6 ? 4 : s.length[op & 15]));
        }
        last[i] = to;
    }
}

int Player::rounds() const {
    int least = 1 << 30; bool any = false;
    const int from = kind == Kind::Opn ? 3 : 0, to = kind == Kind::Beeper ? 1 : kind == Kind::Opn ? 9 : 10;
    for (int i = from; i < to; i++) if (!(driver.state().ch[i].flags & Channel::Ended)) { least = std::min(least, turns[i]); any = true; }
    return any ? least : 0;
}

void Player::render(int16_t *to, int frames) {
    const double each = 1.0 / chip.rate();
    while (frames > 0) {
        while (std::min(musicDue, effectDue) <= now) {
            served = std::min(musicDue, effectDue);             // timers go on from their own time, not from the sample at hand
            if (musicDue <= effectDue) { musicDue = 1e18; driver.musicTick(); countRounds(); }
            else { effectDue = 1e18; driver.effectTick(); if (kind == Kind::Beeper) countRounds(); }
        }
        served = now;
        Chip::Gains g; const State &s = driver.state();
        const bool beeperEffect = !(s.ch[10].flags & Channel::Ended);
        g.fm = g.drums = musicGain; g.beeper = beeperEffect ? effectGain : musicGain;
        for (int i = 0; i < 3; i++) g.ssg[i] = s.ch[6 + i].flags & Channel::Covered ? effectGain : musicGain;
        chip.gains(g);
        const int n = std::clamp(int((std::min(musicDue, effectDue) - now) / each) + 1, 1, frames);
        chip.render(to, n);
        to += 2 * n; frames -= n; samples += n; now = double(samples) * each; served = now;
    }
}

}  // namespace sound
