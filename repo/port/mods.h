// Folders mods/<name>/mod.ini: settings, items and texts that a player can change without programming.
#pragma once
#include "gamefiles.h"
#include <map>
#include "settings.h"

struct TextLine { std::string key, text, options; };          // a line of english.tsv
class TextTable {                             // english.tsv as a list, to be changed and written again
public:
    bool load(const std::string &file);
    bool write(const std::string &file) const;
    int find(const std::string &keyHex) const;
    const std::string *english(const Bytes &japanese) const;
    std::vector<TextLine> lines;
private:
    std::map<std::string, int> byKey_;
    std::vector<std::string> remarks_;
};

struct ItemField { const char *name; int at, bytes; bool isSigned; const char *help; };
extern const std::vector<ItemField> itemFields;

struct Mod {
    std::string folder, name, about, author;
    bool on = false;
    int mistakes = 0;
    std::vector<std::pair<int, int>> settings;
    struct ItemChange { int item, field, value; };
    std::vector<ItemChange> items;
    std::vector<TextLine> texts;
};

class Mods {
public:
    std::vector<Mod> all;                     // in the order in which they are applied, a later one wins
    // reads all folders. The list says which are on, in which order: "Easy|My mod"
    void read(const std::string &folder, const std::string &list, const ItemTable &, const TextTable &, Log);
    std::string list() const;
    void apply(Settings &, std::vector<ItemRow> &items, TextTable &texts) const;
    bool changesTexts() const;
private:
    void readOne(Mod &, const std::string &file, const ItemTable &, const TextTable &, Log);
};
std::string itemName(const ItemTable &, const TextTable &, int item);       // English if there is one

// Keeps the changed item table in the running game: puts it in when the game's program has been loaded, and takes it out again.
class LiveItems {
public:
    void original(std::vector<ItemRow> rows) { original_ = std::move(rows); wanted_.clear(); }
    void want(std::vector<ItemRow> rows) { wanted_ = std::move(rows); if (same(wanted_, original_)) wanted_.clear(); }
    void frame(uint8_t *data);                // between two frames; data: the game's data segment
    void takeOut(uint8_t *data);              // before the machine is saved
    bool active() const { return !wanted_.empty(); }
private:
    static bool same(const std::vector<ItemRow> &, const std::vector<ItemRow> &);
    std::vector<ItemRow> original_, wanted_, there_;   // there_: what we have written, empty if nothing
};
