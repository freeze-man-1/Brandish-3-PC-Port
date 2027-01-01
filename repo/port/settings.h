// One table of everything that can be set. It makes settings.ini, the menu, what a mod may change, and what the rules get.
#pragma once
#include "../rules/tuning.h"
#include <string>
#include <vector>

enum class Page { Display, Game };

struct Setting {
    const char *key;                          // in settings.ini and mod.ini
    Page page;
    const char *label, *help;
    int standard, low, high;
    std::vector<int> stops;                   // what the menu offers; the file may hold anything from low to high
    std::vector<const char *> words;          // names of the values 0, 1, 2, ... in the menu
    const char *fileWords;                    // the same in the file, "original native verify"; null: the number
    char unit;                                // '%', 'x' (200 = x2) or 0
    int rules::Tuning::*rule;                 // null: nothing the rules know about
};
extern const std::vector<Setting> settingsTable;
int settingId(const std::string &key);        // -1: there is none

using Log = void (*)(const char *text);

class Settings {
public:
    Settings();
    void load(const std::string &file, Log);  // makes the file if it is missing
    void save();                              // keeps comments and lines it does not know
    int get(int id) const { return overriddenBy(id).empty() ? own_[id] : forced_[id]; }
    int get(const char *key) const { return get(settingId(key)); }
    int own(int id) const { return own_[id]; }
    void set(int id, int value);              // the player's own choice
    void step(int id, int direction);         // to the next stop
    std::string shown(int id) const;
    // mods lay their values over the player's
    void clearMods();
    void force(int id, int value, const std::string &mod) { forced_[id] = value; by_[id] = mod; }
    const std::string &overriddenBy(int id) const { return by_[id]; }
    rules::Tuning tuning() const;
    bool asOriginal() const;                  // are all rules those of the original?
    // lines of the file that are not in the table (list of mods, buttons of the gamepad)
    std::string text(const std::string &key, const std::string &standard = "") const;
    void setText(const std::string &key, const std::string &value, const std::string &comment = "");

    static bool parse(int id, const std::string &text, int &value);
private:
    struct Line { std::string key, value, comment; };   // key empty: the whole line is in comment
    std::vector<int> own_, forced_;
    std::vector<std::string> by_;
    std::vector<Line> lines_;
    std::string file_;
    std::string written(int id) const;
    Line &line(const std::string &key);
};

// small helpers for all files of the "name = value ; comment" kind
std::string trimmed(const std::string &);
std::string lower(std::string);
