#include "settings.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
using rules::Tuning;

namespace {
std::vector<int> range(int from, int to, int step) { std::vector<int> v; for (int i = from; i <= to; i += step) v.push_back(i); return v; }
const std::vector<const char *> OffOn = {"off", "on"};
}

const std::vector<Setting> settingsTable = {
    // key, page, label, help, standard, low, high, stops, words, words in the file, unit, field of the rules
    {"english", Page::Display, "Language", "Language of the game's texts. Alt+E changes it, too", 1, 0, 1, {0, 1}, {"Japanese", "English"}, nullptr, 0, nullptr},
    {"volume", Page::Display, "Volume", "0 = silent, 100 = loudest", 80, 0, 100, range(0, 100, 5), {}, nullptr, '%', nullptr},
    {"music_volume", Page::Display, "Music", "Music alone", 100, 0, 100, range(0, 100, 5), {}, nullptr, '%', nullptr},
    {"effects_volume", Page::Display, "Effects", "Sound effects alone", 100, 0, 100, range(0, 100, 5), {}, nullptr, '%', nullptr},
    {"sound_driver", Page::Display, "Sound driver", "native = in C++, original = the game's own code, verify = both, compared", 1, 0, 2, {0, 1, 2}, {"original", "native (C++)", "verify"}, "original native verify", 0, nullptr},
    {"scale", Page::Display, "Window size", "1 = 640 x 400 dots, up to 4 times that", 2, 1, 4, {1, 2, 3, 4}, {}, nullptr, 'n', nullptr},
    {"fullscreen", Page::Display, "Full screen", "F11 changes it, too", 0, 0, 1, {0, 1}, OffOn, nullptr, 0, nullptr},
    {"smooth", Page::Display, "Smoothing", "on (1) = soft picture, off (0) = sharp dots", 0, 0, 1, {0, 1}, OffOn, nullptr, 0, nullptr},

    {"rules", Page::Game, "Rules", "native = in C++, original = the game's own code, verify = both, compared (Alt+R)", 1, 0, 2, {0, 1, 2}, {"original", "native (C++)", "verify"}, "original native verify", 0, nullptr},
    {"drawing", Page::Game, "Drawing", "native = in C++, original = the game's own code, verify = both, compared (Japanese text)", 1, 0, 2, {0, 1, 2}, {"original", "native (C++)", "verify"}, "original native verify", 0, nullptr},
    {"experience", Page::Game, "Experience", "What enemies teach you: x2 = levels come twice as fast (in the file 200)", 100, 0, 1000, {100, 200, 400}, {}, nullptr, 'x', &Tuning::experience},
    {"growth", Page::Game, "Growth of STR, INT, MGR", "How fast strength, intellect and resistance rise (in the file 200 = x2)", 100, 0, 1000, {100, 200, 400}, {}, nullptr, 'x', &Tuning::growth},
    {"damage_dealt", Page::Game, "Damage you deal", "50 to 200 percent of the original", 100, 50, 200, range(50, 200, 10), {}, nullptr, '%', &Tuning::dealt},
    {"damage_taken", Page::Game, "Damage you take", "50 to 200 percent of the original, traps and falls too", 100, 50, 200, range(50, 200, 10), {}, nullptr, '%', &Tuning::taken},
    {"weapon_wear", Page::Game, "Weapons wear out", "off (0) = blows no longer use up weapons", 1, 0, 1, {0, 1}, OffOn, nullptr, 0, &Tuning::weaponsWear},
    {"gold", Page::Game, "Gold you find", "What lies in chests and on the ground; prices stay (in the file 200 = x2)", 100, 0, 1000, {50, 100, 150, 200, 400}, {}, nullptr, 'x', &Tuning::gold},
    {"poison", Page::Game, "Poison hurts", "off (0) = being poisoned costs no life", 1, 0, 1, {0, 1}, OffOn, nullptr, 0, &Tuning::poisonHurts},
    {"walking", Page::Game, "Walking speed", "While you walk the whole game runs faster, enemies too, like the game's own speeds (in the file 200 = x2)", 100, 100, 200, {100, 125, 150, 200}, {}, nullptr, 'x', &Tuning::walkPace},
};

int settingId(const std::string &key) {
    for (std::size_t i = 0; i < settingsTable.size(); i++) if (key == settingsTable[i].key) return int(i);
    return -1;
}

std::string trimmed(const std::string &s) {
    std::size_t a = 0, z = s.size();
    while (a < z && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    while (z > a && std::isspace(static_cast<unsigned char>(s[z - 1]))) z--;
    return s.substr(a, z - a);
}
std::string lower(std::string s) { for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; }

Settings::Settings() : forced_(settingsTable.size()), by_(settingsTable.size()) { for (const Setting &s : settingsTable) own_.push_back(s.standard); }

// Numbers with or without % or x in front, on/off, yes/no, or the words of the table. False: not understood, or out of range (then the nearest).
bool Settings::parse(int id, const std::string &text, int &value) {
    const Setting &s = settingsTable[id];
    const std::string t = lower(trimmed(text));
    if (s.fileWords) {
        std::istringstream words(s.fileWords);
        std::string w;
        for (int i = 0; words >> w; i++) if (w == t) { value = i; return true; }
        return false;
    }
    if (s.words.size() == 2) {
        if (t == "on" || t == "yes" || t == lower(s.words[1])) { value = 1; return true; }
        if (t == "off" || t == "no" || t == lower(s.words[0])) { value = 0; return true; }
    }
    const bool times = (s.unit == 'x' || s.unit == '%') && s.rule && t[0] == 'x';
    const char *start = t.c_str() + times;
    char *end;
    const double number = std::strtod(start, &end);
    if (end == start || !(number > -1e6 && number < 1e6) || !(*end == 0 || (*end == '%' && end[1] == 0))) return false;
    const int n = int(number * (times ? 100 : 1) + 0.5);
    value = std::clamp(n, s.low, s.high);
    return n == value;
}

std::string Settings::written(int id) const {
    const Setting &s = settingsTable[id];
    if (!s.fileWords) return std::to_string(own_[id]);
    std::istringstream words(s.fileWords);
    std::string w;
    for (int i = 0; i <= own_[id]; i++) words >> w;
    return w;
}

std::string Settings::shown(int id) const {
    const Setting &s = settingsTable[id];
    const int v = get(id);
    if (!s.words.empty()) return v >= 0 && v < int(s.words.size()) ? s.words[v] : "?";
    char t[24];
    if (s.unit == 'x') snprintf(t, sizeof t, v % 100 == 0 ? "x%.0f" : v % 10 == 0 ? "x%.1f" : "x%.2f", v / 100.0);
    else if (s.unit == '%') snprintf(t, sizeof t, "%d%%", v);
    else if (s.unit == 'n') snprintf(t, sizeof t, "x%d", v);
    else snprintf(t, sizeof t, "%d", v);
    return t;
}

void Settings::set(int id, int value) { own_[id] = std::clamp(value, settingsTable[id].low, settingsTable[id].high); }
void Settings::step(int id, int direction) {
    const auto &stops = settingsTable[id].stops;
    const int v = own_[id];
    if (settingsTable[id].words.size() > 0) { set(id, (v + direction + int(stops.size())) % int(stops.size())); return; }   // round and round
    if (direction > 0) { for (int s : stops) if (s > v) return set(id, s); }
    else for (auto s = stops.rbegin(); s != stops.rend(); ++s) if (*s < v) return set(id, *s);
}

void Settings::clearMods() { for (std::string &s : by_) s.clear(); }

Tuning Settings::tuning() const {
    Tuning t;
    for (std::size_t i = 0; i < settingsTable.size(); i++) if (settingsTable[i].rule) t.*settingsTable[i].rule = get(int(i));
    return t;
}
bool Settings::asOriginal() const {
    for (std::size_t i = 0; i < settingsTable.size(); i++) if (settingsTable[i].rule && get(int(i)) != settingsTable[i].standard) return false;
    return true;
}

Settings::Line &Settings::line(const std::string &key) {
    for (Line &l : lines_) if (l.key == key) return l;
    lines_.push_back({key, "", ""});
    return lines_.back();
}
std::string Settings::text(const std::string &key, const std::string &standard) const {
    for (const Line &l : lines_) if (l.key == key) return l.value;
    return standard;
}
void Settings::setText(const std::string &key, const std::string &value, const std::string &comment) {
    Line &l = line(key);
    l.value = value;
    if (l.comment.empty()) l.comment = comment;
}

void Settings::load(const std::string &file, Log log) {
    file_ = file;
    lines_.clear();
    std::ifstream in(file);
    std::string l;
    while (lines_.size() < 5000 && std::getline(in, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        const std::string body = l.substr(0, l.find(';'));
        const auto equals = body.find('=');
        if (equals == std::string::npos) { lines_.push_back({"", "", l}); continue; }
        Line n{lower(trimmed(body.substr(0, equals))), trimmed(body.substr(equals + 1)), body.size() < l.size() ? trimmed(l.substr(body.size() + 1)) : ""};
        if (n.key == "sound_chip" || n.key == "cpu") continue;        // of the older program, they did nothing any more
        const int id = settingId(n.key);
        if (id >= 0) {
            int v = settingsTable[id].standard;
            if (!parse(id, n.value, v)) log(("settings.ini: \"" + n.key + "=" + n.value + "\" is not possible, " + std::to_string(v) + " is used").c_str());
            own_[id] = v;
        }
        lines_.push_back(n);
    }
    if (lines_.empty()) { lines_.push_back({"", "", "; Brandish 3 port settings. F10 or Alt+M in the game opens a menu for them."}); save(); }
}

void Settings::save() {
    if (file_.empty()) return;
    for (std::size_t i = 0; i < settingsTable.size(); i++) setText(settingsTable[i].key, written(int(i)), settingsTable[i].help);
    const std::string next = file_ + ".new";
    {
        std::ofstream out(next);
        for (const Line &l : lines_) {
            if (l.key.empty()) { out << l.comment << '\n'; continue; }
            std::string s = l.key + "=" + l.value;
            if (!l.comment.empty()) { s.resize(std::max<std::size_t>(s.size() + 1, 18), ' '); s += "; " + l.comment; }
            out << s << '\n';
        }
        if (!out.flush()) return;
    }
    std::error_code e;                        // the old file stays whole until the new one is complete
    std::filesystem::rename(next, file_, e);
}
