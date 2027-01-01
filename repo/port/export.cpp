#include "export.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace {
const char *const Category[] = {"sword", "knuckles", "axe", "?", "staff", "whip", "throwing weapon", "hammer", "sickle", "armour", "robe", "armour of the third hero", "armour of the fourth hero", "shield",
    "scroll of the fourth hero", "magic or ring", "?", "thing", "key", "quest item"};
const char *const Effect[] = {"", "box 1", "box 2", "box 3", "box 4", "fire", "ice", "nova", "guard", "power", "heal", "warp", "fire", "ice", "nova", "guard", "power", "light", "revive", "heals", "poison: costs life", "fills magic", "poison: costs magic",
    "hides", "antidote", "throw", "hammer", "bomb", "coin toss", "throw", "throw (fourth hero)", "map", "bell"};

// a cell of a table: no tabs or line ends inside
std::string cell(std::string s) { for (char &c : s) if (static_cast<unsigned char>(c) < 0x20) c = ' '; return s; }
std::string number(int n) { return std::to_string(n); }
int signedValue(uint8_t v) { return v < 0x8C ? v : v - 256; }

class Table {
public:
    Table(const std::string &file, const std::vector<std::string> &heads) : out_(file, std::ios::binary) { out_ << "\xEF\xBB\xBF"; row(heads); }
    void row(const std::vector<std::string> &cells) { for (std::size_t i = 0; i < cells.size(); i++) out_ << (i ? "\t" : "") << cell(cells[i]); out_ << "\r\n"; }
    void remark(const std::string &s) { out_ << "# " << s << "\r\n"; }
    bool good() { return bool(out_.flush()); }
private:
    std::ofstream out_;
};

int writeItems(const std::string &file, const ItemTable &items, const TextTable &texts, bool &good) {
    Table t(file, {"number", "name", "Japanese", "kind", "attack", "defence", "magic", "resist", "price in G", "wear", "power", "what using it does"});
    for (int i = 0; i < int(items.rows.size()); i++) {
        const uint8_t *b = items.rows[i].bytes;
        const Bytes &n = items.names[i];
        t.row({number(i), itemName(items, texts, i), utf8(n.data(), n.size()), b[3] < std::size(Category) ? Category[b[3]] : "?", number(signedValue(b[4])), number(signedValue(b[5])), number(signedValue(b[6])), number(signedValue(b[7])),
            std::to_string(items.rows[i].price() * 10), b[2] == 0xFF ? "never" : b[2] == 0xFE ? "once" : "normal", number(b[12]), b[11] < std::size(Effect) ? Effect[b[11]] : "?"});
    }
    good = good && t.good();
    return int(items.rows.size());
}

// The state of each map begins with 29 creatures of 46 bytes.
int writeMonsters(const std::string &file, const pc98::Files &files, const TextTable &texts, bool &good) {
    Table t(file, {"map", "map name", "name", "Japanese", "how many", "kind", "level", "life", "magic", "strength", "defence", "intellect", "resistance", "traits", "program (file.number)"});
    int count = 0;
    for (const Member &m : archive(files, "BR3SDT0")) {
        if (m.name.size() != 9 || m.name.compare(0, 3, "MAP") || m.data.size() < 0x1518) continue;
        const Bytes &d = m.data;
        auto word = [&](std::size_t a) { return d[a] | d[a + 1] << 8; };
        std::string title;
        for (std::size_t a = 0x1502; a < 0x1510 && d[a] >= 0x20; a++) title += char(d[a]);
        std::vector<std::pair<std::vector<std::string>, int>> kinds;
        for (int i = 0; i < 29; i++) {
            const std::size_t a = std::size_t(i) * 46;
            if (d[a] & 0x80) continue;
            const int at = word(a + 44) - 0x0C00;
            if (at < 0 || at + 16 > int(d.size())) continue;
            std::size_t n = 0;
            while (n < 16 && d[at + n]) n++;
            const Bytes ja(d.begin() + at, d.begin() + at + long(n));
            const std::string *en = texts.english(ja);
            const bool thing = d[a] & 0x20;
            std::string traits;
            auto add = [&](bool yes, const char *s) { if (yes) traits += (traits.empty() ? "" : ", ") + std::string(s); };
            if (!thing) {
                add(d[a + 3] & 8, "reflects magic"); add(d[a + 3] & 16, "resists ice"); add(d[a + 3] & 32, "resists blasts"); add(d[a + 3] & 64, "resists fire");
                add(d[a + 3] & 128, "cannot be hurt"); add(d[a + 3] & 4, "teaches nothing"); add(d[a + 2] & 128, "venomous"); add(d[a] & 2, "comes back");
            }
            std::vector<std::string> row = {en ? trimmed(*en) : "", trimmed(utf8(ja.data(), ja.size())), thing ? d[a + 1] & 4 ? "person" : "thing" : "monster", number(d[a + 34]), number(word(a + 18)), number(word(a + 22)), number(d[a + 24]),
                word(a + 26) >= 999 ? "all" : number(word(a + 26)), number(d[a + 28]), d[a + 30] == 255 ? "all" : number(d[a + 30]), traits, d[a + 13] >= 20 ? number(d[0x1516]) + "." + number(d[a + 13] - 20) : ""};
            const auto same = std::find_if(kinds.begin(), kinds.end(), [&](const auto &k) { return k.first == row; });
            if (same == kinds.end()) kinds.push_back({row, 1}); else same->second++;
        }
        for (auto &[row, n] : kinds) {
            std::vector<std::string> all = {m.name.substr(3, 2), trimmed(title), row[0], row[1], number(n)};
            all.insert(all.end(), row.begin() + 2, row.end());
            t.row(all);
            count++;
        }
    }
    good = good && t.good();
    return count;
}

// Which programs and data of the game hold which text of the table.
int writeTexts(const std::string &file, const std::vector<const pc98::Files *> &all, const TextTable &texts, bool &good) {
    std::vector<Bytes> keys;
    std::unordered_multimap<uint32_t, int> starts;        // by the first bytes
    std::vector<uint8_t> first(0x10000);
    for (int i = 0; i < int(texts.lines.size()); i++) {
        const std::string &h = texts.lines[i].key;
        Bytes k;
        for (std::size_t c = 0; c + 1 < h.size(); c += 2) k.push_back(uint8_t(std::strtol(h.substr(c, 2).c_str(), nullptr, 16)));
        if (k.size() >= 4) { starts.emplace(k[0] | k[1] << 8 | k[2] << 16 | uint32_t(k[3]) << 24, i); first[k[0] | k[1] << 8] = 1; }
        keys.push_back(k);
    }
    std::vector<std::string> where(keys.size());
    std::vector<int> places(keys.size());
    auto look = [&](const std::string &name, const Bytes &d) {
        for (std::size_t a = 0; a + 4 <= d.size(); a++) {
            if (!first[d[a] | d[a + 1] << 8]) continue;
            const auto [from, to] = starts.equal_range(d[a] | d[a + 1] << 8 | d[a + 2] << 16 | uint32_t(d[a + 3]) << 24);
            for (auto s = from; s != to; ++s) {
                const Bytes &k = keys[s->second];
                if (a + k.size() > d.size() || !std::equal(k.begin(), k.end(), d.begin() + long(a))) continue;
                std::string &w = where[s->second];
                if (w.size() >= name.size() && !w.compare(w.size() - name.size(), name.size(), name)) continue;      // twice in the same file
                if (places[s->second]++ < 6) w += (w.empty() ? "" : " ") + name;
            }
        }
    };
    for (const pc98::Files *const files : all) {
        for (const std::string &n : files->names()) {
            const auto dot = n.rfind('.');
            const std::string ext = dot == std::string::npos ? "" : n.substr(dot);
            if (ext == ".KHD") {
                if (n == "BR3SDT1.KHD") continue;         // the same maps once more
                for (const Member &m : archive(*files, n.substr(0, dot))) {
                    if (m.name.compare(0, 2, "C_") == 0 || m.name.compare(0, 2, "B_") == 0 || m.name.compare(0, 2, "G_") == 0 || m.name.compare(0, 3, "B3_") == 0 || m.name.compare(0, 3, "BGM") == 0) continue;     // pictures and music
                    const std::string e = m.name.size() > 4 ? m.name.substr(m.name.size() - 4) : "";
                    if (e == ".SDT" || e == ".SAV") look(m.name, m.data);
                    else for (const Bytes &b : unpack(m.data)) look(m.name, b);
                }
            } else if (Bytes d; ext == ".EXE" && files->read(n, d)) look(n, d);
        }
    }
    Table t(file, {"# key (the Japanese text in hex)", "English", "options", "Japanese", "found in"});
    t.remark("For the [text] part of a mod.ini: \"English\" = \"new text\", or key = \"new text\". The columns are those of data/english.tsv.");
    int found = 0;
    for (std::size_t i = 0; i < keys.size(); i++) {
        found += !where[i].empty();
        t.row({texts.lines[i].key, texts.lines[i].text, texts.lines[i].options, utf8(keys[i].data(), keys[i].size()), where[i].empty() ? keys[i].size() < 4 ? "(too short to be looked for)" : "(put together by the game)" : where[i] + (places[i] > 6 ? " ..." : "")});
    }
    good = good && t.good();
    return found;
}
}

std::string exportLists(const std::string &folder, const pc98::Files &game, const pc98::Files &maps, const ItemTable &items, const TextTable &texts, Log log) {
    std::error_code e;
    std::filesystem::create_directories(std::filesystem::path(folder), e);
    bool good = true;
    const int n = writeItems(folder + "/items.tsv", items, texts, good), m = writeMonsters(folder + "/monsters.tsv", maps, texts, good), t = writeTexts(folder + "/texts.tsv", {&maps, &game}, texts, good);
    const std::string s = good ? number(n) + " items, " + number(m) + " kinds of creatures, " + number(int(texts.lines.size())) + " texts (" + number(t) + " found in the game) are in the folder \"" + folder + "\"" : "The lists could not be written to the folder \"" + folder + "\"";
    log(("lists: " + s).c_str());
    return s;
}
