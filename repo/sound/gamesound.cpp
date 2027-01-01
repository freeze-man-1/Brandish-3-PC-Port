#include "gamesound.h"
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <thread>
#include "gamefiles.h"
namespace sound {

GameSound fromFiles(const pc98::Files &files) {
    GameSound g;
    for (const auto &name : files.names()) {
        if (name.size() < 5 || name.compare(name.size() - 4, 4, ".KLB")) continue;
        const std::string base = name.substr(0, name.size() - 4);
        if (base != "BR3MAIN" && base.compare(0, 6, "BR3PRG") && base.compare(0, 6, "BR3DAT")) continue;
        for (const Member &m : archive(files, base)) {
            if (m.name == "BIOS.SYS") g.biosSys = m.data;
            else if (m.name == "MAIN.BZH" || m.name == "UTY.BZH") { auto s = unpack(m.data); if (s.size() > 1) (m.name[0] == 'M' ? g.gameEffects : g.menuEffects) = s[1]; }
            else if (m.name.rfind("B3_BGM", 0) == 0) { auto s = unpack(m.data); if (!s.empty()) g.songs[std::atoi(m.name.c_str() + 6) % 100] = s[0]; }
        }
    }
    return g;
}

std::string exportInBackground(const pc98::Files &files, const std::string &folder) {
    static std::atomic<int> songs = -1, result = -1; static std::atomic<bool> running = false;
    if (running) return "Still writing: " + std::to_string(songs) + " songs are done";
    if (result >= 0) { const int n = result.exchange(-1); return std::to_string(n) + " files were written into the folder " + folder; }
    running = true; songs = 0;
    std::thread([files, folder] {
        int n = 0;
        try { const GameSound g = fromFiles(files); if (!g.songs.empty() && !g.biosSys.empty()) n = exportSounds(g, folder, {}, [](const std::string &) { songs++; }); } catch (...) {}
        result = n; running = false;
    }).detach();
    return "Writing has begun and takes some minutes; you can play on. Choose this again to see how far it is";
}

}  // namespace sound
