#include "mods.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
namespace fs = std::filesystem;

const std::vector<ItemField> itemFields = {
    {"attack", 4, 1, true, "-116 to 139"}, {"defence", 5, 1, true, "-116 to 139"}, {"magic", 6, 1, true, "-116 to 139"}, {"resist", 7, 1, true, "-116 to 139"},
    {"price", 8, 3, false, "in G as the game shows it, in steps of 10; for things with uses the price of one use"}, {"wear", 2, 1, false, "normal, never or once"},
    {"power", 12, 1, false, "bits: 4 venomous, 8 reflects magic, 16 halves ice, 32 no blast, 64 halves fire, 128 cannot be hurt"},
};
namespace {
constexpr int Wear = 5, MostMistakes = 25;
constexpr std::size_t MostLines = 20000, MostSize = 1 << 20;

bool isHex(const std::string &s) { return s.size() >= 4 && s.size() % 2 == 0 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos; }
std::string upper(std::string s) { for (char &c : s) c = char(std::toupper(static_cast<unsigned char>(c))); return s; }
std::string unquoted(const std::string &s) { return s.size() >= 2 && s.front() == '"' && s.back() == '"' ? s.substr(1, s.size() - 2) : s; }
// for log and menu: no control characters, not too long
std::string shortened(std::string s, std::size_t most = 60) {
    for (char &c : s) if (static_cast<unsigned char>(c) < 0x20) c = '?';
    return s.size() > most ? s.substr(0, most - 3) + "..." : s;
}
std::string loose(const std::string &s) { return lower(trimmed(s)); }       // how texts and names are compared
// the control codes in an English text, "{0A03}\n$1", which a new text must have as well
std::string codes(const std::string &s) {
    std::string c;
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) { i++; if (s[i] == '{') continue; }      // line feeds and colours may differ
        else if (s[i] == '{') { while (i < s.size() && s[i] != '}') { if (s[i] != ' ') c += char(std::toupper(static_cast<unsigned char>(s[i]))); i++; } c += '}'; }
        else if ((s[i] == '$' || s[i] == '@') && i + 1 < s.size()) { c += s[i]; c += s[i + 1]; }
    }
    return c;
}
std::size_t shownLength(const std::string &s) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '{') while (i < s.size() && s[i] != '}') i++;
        else if (s[i] == '\\' && i + 1 < s.size()) { i++; if (s[i] == 'c') i++; else n++; }
        else n++;
    }
    return n;
}
}

// ---- texts

bool TextTable::load(const std::string &file) {
    lines.clear(); byKey_.clear(); remarks_.clear();
    std::ifstream in(file, std::ios::binary);
    std::string l;
    while (std::getline(in, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const auto a = l.find('\t');
        if (l.empty() || l[0] == '#' || a == std::string::npos) { if (!l.empty()) remarks_.push_back(l); continue; }
        const auto b = l.find('\t', a + 1);
        TextLine t{upper(l.substr(0, a)), l.substr(a + 1, b == std::string::npos ? b : b - a - 1), b == std::string::npos ? "" : l.substr(b + 1)};
        const auto [at, isNew] = byKey_.try_emplace(t.key, int(lines.size()));
        if (isNew) lines.push_back(t); else lines[at->second] = t;
    }
    return !lines.empty();
}
bool TextTable::write(const std::string &file) const {
    std::ofstream out(file, std::ios::binary);
    for (const std::string &r : remarks_) out << r << '\n';
    for (const TextLine &t : lines) out << t.key << '\t' << t.text << '\t' << t.options << '\n';
    return bool(out.flush());
}
int TextTable::find(const std::string &k) const { const auto f = byKey_.find(upper(k)); return f == byKey_.end() ? -1 : f->second; }
const std::string *TextTable::english(const Bytes &ja) const { const int i = find(hex(ja.data(), ja.size())); return i < 0 || lines[i].text.empty() ? nullptr : &lines[i].text; }

std::string itemName(const ItemTable &items, const TextTable &texts, int item) {
    if (item < 0 || item >= int(items.names.size())) return "?";
    const Bytes &n = items.names[item];
    if (const std::string *e = texts.english(n)) return trimmed(*e);
    return utf8(n.data(), n.size());
}

// ---- reading a mod

void Mods::readOne(Mod &m, const std::string &file, const ItemTable &items, const TextTable &texts, Log log) {
    int lineNumber = 0;
    auto wrong = [&](const std::string &what) {
        if (++m.mistakes <= MostMistakes) log(("mod " + shortened(m.folder) + ", mod.ini line " + std::to_string(lineNumber) + ": " + what).c_str());
        if (m.mistakes == MostMistakes + 1) log(("mod " + shortened(m.folder) + ": more mistakes are not listed").c_str());
    };
    std::ifstream in(fs::u8path(file), std::ios::binary);
    std::string body(MostSize + 1, 0);
    in.read(body.data(), std::streamsize(body.size()));
    body.resize(std::size_t(in.gcount()));
    if (body.empty()) return wrong("the file is empty or cannot be read");
    if (body.size() > MostSize) return wrong("the file is larger than 1 MB and is not used");
    if (!body.compare(0, 2, "\xFF\xFE") || !body.compare(0, 2, "\xFE\xFF")) return wrong("saved as Unicode (UTF-16). Please save it as UTF-8 or ANSI");
    if (body.find('\0') != std::string::npos) return wrong("this is not a text file");
    if (!body.compare(0, 3, "\xEF\xBB\xBF")) body.erase(0, 3);

    auto newText = [&](TextLine t, const std::string &value) {
        for (unsigned char c : value) if (c < 0x20 || c >= 0x7F) return wrong("texts can have the letters of English only (ASCII): \"" + shortened(value) + "\"");
        if (value.empty()) return wrong("the new text is empty");
        if (codes(t.text) != codes(value)) return wrong("the new text needs the same codes in {} and places like $1 or @ in the same order as the old one: \"" + shortened(t.text) + "\"");
        if (const auto w = t.options.find("w="); w != std::string::npos && int(shownLength(value)) * 6 > std::atoi(t.options.c_str() + w + 2) * 8)
            wrong("\"" + shortened(value) + "\" is too long for its place, there is room for " + t.options.substr(w + 2, t.options.find(' ', w) - w - 2) + " letters");
        t.text = value;
        m.texts.push_back(t);
    };
    enum { Nowhere, About, SettingsPart, ItemPart, TextPart, Skip } part = Nowhere;
    std::vector<int> which;                   // items of the present section
    std::istringstream stream(body);
    std::string l;
    while (std::getline(stream, l)) {
        if (++lineNumber > int(MostLines)) return wrong("too many lines, the rest is not used");
        l = trimmed(l);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        if (l[0] == '[') {
            const auto end = l.find(']');
            if (end == std::string::npos) { part = Skip; wrong("] is missing: " + shortened(l)); continue; }
            const std::string title = trimmed(l.substr(1, end - 1)), t = lower(title);
            if (t == "mod") part = About;
            else if (t == "settings") part = SettingsPart;
            else if (t == "text" || t == "texts") part = TextPart;
            else if (t.compare(0, 5, "item ") == 0) {
                part = ItemPart;
                which.clear();
                const std::string who = unquoted(trimmed(title.substr(5)));
                char *rest;
                const long number = std::strtol(who.c_str(), &rest, 0);
                if (!who.empty() && *rest == 0) { if (number >= 0 && number < int(items.rows.size())) which.push_back(int(number)); }
                else for (int i = 0; i < int(items.rows.size()); i++) if (loose(itemName(items, texts, i)) == loose(who)) which.push_back(i);
                if (which.empty()) { part = Skip; wrong(items.rows.empty() ? "the game's items could not be read" : "there is no item \"" + shortened(who) + "\". Numbers go from 0 to " + std::to_string(items.rows.size() - 1) + "; the menu can write a list of all names"); }
            } else { part = Skip; wrong("unknown section [" + shortened(title) + "]. Possible: [mod] [settings] [item NAME] [text]"); }
            continue;
        }
        if (part == Skip) continue;
        // in [text] both sides may be in quotation marks, and = may be part of the text
        std::size_t equals = l.find('=');
        if (l[0] == '"') { const auto close = l.find('"', 1); equals = close == std::string::npos ? close : l.find('=', close); }
        if (equals == std::string::npos) { wrong("no = in \"" + shortened(l) + "\""); continue; }
        std::string key = trimmed(l.substr(0, equals)), value = trimmed(l.substr(equals + 1));
        if (part != TextPart) {               // a remark behind the value
            for (std::size_t i = 1; i < value.size(); i++) if (value[i] == ';' && std::isspace(static_cast<unsigned char>(value[i - 1]))) { value = trimmed(value.substr(0, i)); break; }
            key = lower(key);
        }
        switch (part) {
        case About:
            if (key == "name") m.name = shortened(value, 30);
            else if (key == "about") m.about = shortened(value, 118);
            else if (key == "author") m.author = shortened(value, 40);
            else wrong("[mod] knows name, about and author, not \"" + shortened(key) + "\"");
            break;
        case SettingsPart: {
            const int id = settingId(key);
            if (id < 0) { wrong("there is no setting \"" + shortened(key) + "\""); break; }
            if (!settingsTable[id].rule) { wrong("\"" + key + "\" is up to the player, a mod cannot set it"); break; }
            int v = -1000000;
            if (!Settings::parse(id, value, v)) wrong("\"" + shortened(value) + "\" is not possible for " + key + (v == -1000000 ? "" : ", " + std::to_string(v) + " is used"));
            if (v != -1000000) m.settings.push_back({id, v});
            break; }
        case ItemPart: {
            if (key == "name") {
                for (int i : which) {
                    const int t = texts.find(hex(items.names[i].data(), items.names[i].size()));
                    if (t < 0) wrong("this item has no English name to change"); else newText(texts.lines[t], unquoted(value));
                }
                break;
            }
            int f = 0;
            while (f < int(itemFields.size()) && key != itemFields[f].name) f++;
            if (key == "uses") { wrong("how many uses are left belongs to each single thing in the game, not to the kind of item. Possible here: wear = normal, never or once; or weapon_wear in [settings]"); break; }
            if (f == int(itemFields.size())) { wrong("items have no \"" + shortened(key) + "\". Possible: name attack defence magic resist price wear power"); break; }
            int v;
            char *rest;
            if (f == Wear) {
                const std::string w = lower(value);
                v = w == "never" ? 0xFF : w == "once" ? 0xFE : w == "normal" ? 0x64 : -1;
                if (v < 0) { wrong("wear can be normal, never or once, not \"" + shortened(value) + "\""); break; }
            } else {
                const long n = std::strtol(value.c_str(), &rest, 0);
                const long low = itemFields[f].isSigned ? -116 : 0, high = itemFields[f].isSigned ? 139 : itemFields[f].bytes == 3 ? 99999990 : 255;
                if (value.empty() || *rest) { wrong("\"" + shortened(value) + "\" is not a number"); break; }
                if (n < low || n > high) wrong(std::to_string(n) + " is out of range for " + key + " (" + std::to_string(low) + " to " + std::to_string(high) + "), the nearest is used");
                v = int(std::clamp(n, low, high));
                if (itemFields[f].bytes == 3) { if (v % 10) wrong("prices go in steps of 10: " + std::to_string(v / 10 * 10) + " is used"); v /= 10; }   // the last 0 is only drawn
            }
            for (int i : which) m.items.push_back({i, f, v});
            break; }
        case TextPart: {
            key = unquoted(key); value = unquoted(value);
            std::vector<int> found;
            if (const int t = isHex(key) ? texts.find(key) : -1; t >= 0) found.push_back(t);
            else for (int i = 0; i < int(texts.lines.size()); i++) if (loose(texts.lines[i].text) == loose(key)) found.push_back(i);
            if (found.empty()) { wrong("the game has no text \"" + shortened(key) + "\""); break; }
            for (int i : found) newText(texts.lines[i], value);
            break; }
        default: wrong("this line stands before the first [section]");
        }
    }
}

void Mods::read(const std::string &folder, const std::string &list, const ItemTable &items, const TextTable &texts, Log log) {
    all.clear();
    std::error_code e;
    std::vector<std::string> folders;
    for (fs::directory_iterator i(fs::u8path(folder), e), end; !e && i != end && folders.size() < 200; i.increment(e)) {
        std::error_code e2;
        if (!i->is_directory(e2)) continue;
        const auto u = i->path().filename().u8string();
        folders.push_back(std::string(u.begin(), u.end()));
    }
    std::sort(folders.begin(), folders.end(), [](const auto &a, const auto &b) { return lower(a) < lower(b); });
    std::vector<std::string> on;
    std::istringstream names(list);
    for (std::string n; std::getline(names, n, '|');) if (n = trimmed(n); !n.empty() && std::find(on.begin(), on.end(), n) == on.end()) on.push_back(n);

    for (const std::string &f : folders) {
        if (f.find_first_of(";|=") != std::string::npos) { log(("mods: the folder \"" + shortened(f) + "\" is not used, its name must not have ; | or =").c_str()); continue; }
        const std::string file = folder + "/" + f + "/mod.ini";
        if (!fs::is_regular_file(fs::u8path(file), e)) { log(("mods: the folder \"" + shortened(f) + "\" has no mod.ini").c_str()); continue; }
        Mod m;
        m.folder = m.name = f;
        readOne(m, file, items, texts, log);
        if (m.name.empty()) m.name = shortened(f, 30);
        all.push_back(std::move(m));
    }
    // those that are on first, in the player's order
    int at = 0;
    for (const std::string &n : on) {
        const auto f = std::find_if(all.begin(), all.end(), [&](const Mod &m) { return m.folder == n; });
        if (f == all.end()) { log(("mods: \"" + shortened(n) + "\" is switched on, but there is no such folder").c_str()); continue; }
        f->on = true;
        std::rotate(all.begin() + at, f, f + 1);
        at++;
    }
    for (const Mod &m : all) log(("mod \"" + shortened(m.name) + "\": " + (m.on ? "on" : "off") + ", " + std::to_string(m.settings.size()) + " settings, " + std::to_string(m.items.size()) + " item values, "
        + std::to_string(m.texts.size()) + " texts, " + (m.mistakes == 1 ? "1 mistake" : std::to_string(m.mistakes) + " mistakes")).c_str());
}

std::string Mods::list() const { std::string s; for (const Mod &m : all) if (m.on) s += (s.empty() ? "" : "|") + m.folder; return s; }
bool Mods::changesTexts() const { return std::any_of(all.begin(), all.end(), [](const Mod &m) { return m.on && !m.texts.empty(); }); }

void Mods::apply(Settings &settings, std::vector<ItemRow> &items, TextTable &texts) const {
    settings.clearMods();
    for (const Mod &m : all) {
        if (!m.on) continue;
        for (const auto &[id, v] : m.settings) settings.force(id, v, m.name);
        for (const Mod::ItemChange &c : m.items) {
            if (c.item >= int(items.size())) continue;
            const ItemField &f = itemFields[c.field];
            uint8_t *const b = items[c.item].bytes + f.at;
            if (c.field == Wear && c.value == 0x64 && *b < 0xFE) continue;        // it is normal already
            for (int i = 0; i < f.bytes; i++) b[i] = uint8_t(c.value >> 8 * i);
        }
        for (const TextLine &t : m.texts) if (const int i = texts.find(t.key); i >= 0) texts.lines[i].text = t.text;
    }
}

// ---- in the running game

bool LiveItems::same(const std::vector<ItemRow> &a, const std::vector<ItemRow> &b) { return a.size() == b.size() && (a.empty() || !memcmp(a.data(), b.data(), a.size() * sizeof(ItemRow))); }

void LiveItems::frame(uint8_t *data) {
    if (original_.empty() || (wanted_.empty() && there_.empty())) return;
    uint8_t *const table = data + ItemTable::At;
    const std::size_t size = original_.size() * sizeof(ItemRow);
    const bool ours = !there_.empty() && !memcmp(table, there_.data(), size);
    if (!ours && memcmp(table, original_.data(), size)) return;       // another program is there now, or it is being loaded
    const auto &next = wanted_.empty() ? original_ : wanted_;
    if (memcmp(table, next.data(), size)) memcpy(table, next.data(), size);
    there_ = wanted_;
}
void LiveItems::takeOut(uint8_t *data) {
    if (there_.empty() || memcmp(data + ItemTable::At, there_.data(), there_.size() * sizeof(ItemRow))) return;
    memcpy(data + ItemTable::At, original_.data(), original_.size() * sizeof(ItemRow));
}
