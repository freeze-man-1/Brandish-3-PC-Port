#include "songs.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>
#include "player.h"
#include "tune.h"

namespace sound {

// Everything that decides which notes come next: places in the notes, waits, counters of the repeats.
static uint64_t where(Player &p, const u8 *notes, size_t size) {
    uint64_t h = 1469598103934665603ull; const auto add = [&](u8 v) { h = (h ^ v) * 1099511628211ull; };
    for (int i = 0; i < 10; i++) { const Channel &c = p.inside().state().ch[i]; add(c.wait); add(u8(c.at)); add(u8(c.at >> 8)); add(c.flags & Channel::Ended); add(c.volume); add(c.gate); add(u8(c.detune));
        add(c.type); add(i < 6 || i == 9 ? c.patch : c.patch & 0xF0); if (i < 6) add(c.pan & 0xC0); else if (i < 9) { add(c.envLevel); add(c.shown); add(c.envStep); add(c.envWait); add(c.envGoal); add(c.patch); }
        add(c.note); add(c.ties & 1);     // and the sound of them
        add(c.flags & Channel::NoBend); add(c.bendDelay); add(c.bendWait); add(u8(c.bendStep)); add(u8(c.bendStep >> 8)); add(c.bendTurns); }
    for (int i = 0; i < 6; i++) add((&p.inside().state().ch[9].envStep)[i]);
    add(p.inside().state().tempo);
    for (int i = 10; i < 15; i++) for (u8 v : p.inside().state().envelope[i]) add(v);        // the voices' own envelopes
    for (size_t i = 0; i < size; i++) add(notes[i]);
    return h;
}

SongLength measure(const GameSound &g, int song, Kind kind) {
    // Without the chip's samples: only the driver, tick by tick, on a clock of its own
    SongLength r; const auto it = g.songs.find(song); if (it == g.songs.end()) return r;
    struct Quiet final : Board { u8 mixer = 0; unsigned effect = 1; void write(int, u8 reg, u8 v) override { if (reg == 7) mixer = v; } u8 has(u8) override { return mixer; } void musicTimer(u8) override {} void musicOff() override {}
        void effectTimer(u16 c) override { effect = c ? c : 65536; } void beeperPitch(u16) override {} void beeperOn(bool) override {} };
    Player p(kind, 8000); if (!p.tables(g.biosSys)) return r;
    p.play(it->second); const u8 *notes = p.inside().memory() + 0xC888;
    Quiet q; Driver d(p.inside().memory(), q, kind);
    std::unordered_map<uint64_t, double> seen; double now = 0, once = 0, twice = 0;
    for (long ticks = 0; now < 600 || !twice; ticks++) {
        if (d.stopped()) { r.end = now + 1; return r; }
        if (now > 3000) return r;
        const auto [at, fresh] = seen.emplace(where(p, notes, it->second.size()), now);
        if (!fresh) { r = {at->second, now, true}; return r; }
        if (kind == Kind::Beeper) { d.effectTick(); now += q.effect / 2457600.0; } else { d.musicTick(); now += 1152 * (256 - d.state().tempo) / 3993600.0; }
        p.countRounds();
        if (!once && p.rounds() >= 1) once = now;
        if (!twice && p.rounds() >= 2) twice = now;
    }
    return {once, twice, true, false};
}

int exportSounds(const GameSound &g, const std::string &folder, const ExportOptions &o, const std::function<void(const std::string &)> &log) {
    std::error_code e; std::filesystem::create_directories(std::filesystem::path(std::u8string(folder.begin(), folder.end())) / "effects", e);
    int files = 0;
    const auto two = [](int n) { return std::string{char('0' + n / 10), char('0' + n % 10)}; };
    const auto loudness = [](const std::vector<int16_t> &v) { int m = 0; for (int16_t x : v) m = std::max(m, std::abs(int(x))); return m; };
    for (const auto &[number, notes] : g.songs) {
        Player p(o.kind, o.rate); if (!p.tables(g.biosSys)) { log("BIOS.SYS is not the one this was made for"); return files; }
        if (!o.drums) p.chip.silenceDrums();
        SongLength len = measure(g, number, o.kind);
        if (len.loops) { len.loopStart += 1.5; len.end += 1.5; }    // so that the notes dying away at the jump are the same ones
        const double end = len.loops ? len.end + (len.end - len.loopStart) * (o.rounds - 1) : len.end;
        const size_t frames = size_t((end + (len.loops ? o.fade : 0)) * o.rate); std::vector<int16_t> v(frames * 2);
        p.play(notes); p.render(v.data(), int(frames));
        const bool fades = len.loops && o.fade > 0;
        if (fades) for (size_t i = size_t(end * o.rate); i < frames; i++) { const double k = double(frames - i) / (o.fade * o.rate); for (size_t c = 0; c < 2; c++) v[2 * i + c] = int16_t(v[2 * i + c] * k * k); }
        saveWav(folder + "/BGM" + two(number) + ".wav", v, o.rate, len.loops && !fades ? size_t(len.loopStart * o.rate) : 0, len.loops && !fades ? size_t(end * o.rate) : 0); files++;
        char line[160]; std::snprintf(line, sizeof line, len.loops ? "BGM%02d  %6.1f s, repeats from %.1f s%s, loudest %d" : "BGM%02d  %6.1f s, ends at %.1f s%s, loudest %d", number, end, len.loops ? len.loopStart : end, len.exact ? "" : " (nearly: its voices never meet again exactly)", loudness(v)); log(line);
    }
    if (o.effects) for (int part = 0; part < 2; part++) for (int id = 0; id < 64; id++) {
        Player p(o.kind, o.rate); if (!p.tables(g.biosSys)) return files;
        p.effects(part ? g.menuEffects : g.gameEffects); p.effect(id);
        std::vector<int16_t> v, piece(size_t(o.rate) / 50 * 2); int quiet = 0;
        while (v.size() < size_t(o.rate) * 2 * 20 && quiet < 5) { p.render(piece.data(), int(piece.size() / 2)); v.insert(v.end(), piece.begin(), piece.end()); quiet = p.inside().state().effectPriority || loudness(piece) > 20 ? 0 : quiet + 1; }
        if (loudness(v) < 50) continue;                     // number not used
        saveWav(folder + "/effects/" + (part ? "menu_" : "game_") + two(id) + ".wav", v, o.rate); files++;
    }
    return files;
}

}  // namespace sound
