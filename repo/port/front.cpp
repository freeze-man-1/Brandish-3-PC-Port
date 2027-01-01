#include "front.h"
#include "../sound/gamesound.h"
#include <algorithm>

void Front::start(const Files &files, Host h) {
    host = std::move(h);
    files_ = files;
    settings.load(files.settings, host.log);
    if (!items.load(*files.game)) host.log("the table of items could not be read: mods cannot change items");
    if (!texts.load(files.texts)) host.log("there is no table of English texts");
    liveItems.original(items.rows);
    readMods();
    menu.tabs = {
        {"Display", [this] { return displayTab(); }},
        {"Game", [this] { return gameTab(); }},
        {"Mods", [this] { return modsTab(); }},
        {"Cheats", [this] { return page_ == ItemPage ? itemPage() : page_ == SlotPage ? slotPage() : heroTab(); }},
        {"Tools", [this] { return toolsTab(); }},
    };
    menu.close = [this] { if (page_ == HeroPage) menu.open = false; else goTo(page_ - 1, page_ == ItemPage ? 1 : int(heroValues.size()) + 2 + slot_); };
    menu.left = [this] { page_ = HeroPage; };
}

void Front::readMods() {
    mods.read(files_.mods, settings.text("mods"), items, texts, host.log);
    applyMods();
}
void Front::applyMods() {
    std::vector<ItemRow> rows = items.rows;
    TextTable changed = texts;
    mods.apply(settings, rows, changed);
    liveItems.want(rows);
    std::string file = files_.texts;
    if (mods.changesTexts()) { if (changed.write(files_.changedTexts)) file = files_.changedTexts; else host.log("the texts of the mods could not be written, they are not used"); }
    const bool again = !textFile_.empty() && (file != textFile_ || file == files_.changedTexts);
    textFile_ = file;
    if (again && host.texts) host.texts(file);
    applyRules();
}
void Front::modSwitched() {
    settings.setText("mods", mods.list(), "folders in mods that are on, in their order, with | between them");
    settings.save();
    applyMods();
    host.log(("mods on: " + mods.list()).c_str());
}

void Front::applyRules() { rules::chosenTuning = settings.tuning(); }

void Front::settled(int id) {
    settings.save();
    applyRules();
    if (host.applied) host.applied(id);
}
void Front::change(int id, int value) { settings.set(id, value); settled(id); }
void Front::stepSetting(int id, int direction) {
    if (const std::string &mod = settings.overriddenBy(id); !mod.empty()) return menu.say("The mod \"" + mod + "\" sets this. Switch the mod off to change it.");
    settings.step(id, direction);
    settled(id);
}

std::vector<Row> Front::settingRows(Page page) {
    std::vector<Row> rows;
    for (std::size_t i = 0; i < settingsTable.size(); i++) {
        const Setting &s = settingsTable[i];
        if (s.page != page) continue;
        const int id = int(i);
        const std::string &mod = settings.overriddenBy(id);
        Row r{s.label, settings.shown(id), s.help, [this, id](int d) { stepSetting(id, d); }, {}};
        if (s.rule && settings.get(id) != s.standard) r.value += " *";
        if (!mod.empty()) { r.value += " " + mod; r.look = Row::Faint; }
        rows.push_back(r);
    }
    return rows;
}

std::vector<Row> Front::displayTab() {
    std::vector<Row> rows = settingRows(Page::Display);
    rows.push_back({"", "", "", {}, {}, {}, Row::Faint});
    rows.push_back({"Quick save (Alt+S)", "", "Keeps the whole machine as it is now. There is one such save, a new one replaces it.", {}, [this] { menu.open = false; host.quickSave(); }});
    rows.push_back({"Quick load (Alt+L)", "", "Back to the last quick save. What happened since then is lost.", {}, [this] { menu.open = false; host.quickLoad(); }});
    rows.push_back({"Leave the game", "", "Closes the program. Save in the game first, or with quick save.", {}, [this] { menu.open = false; host.quit(); }});
    return rows;
}

std::vector<Row> Front::gameTab() {
    std::vector<Row> rows;
    const bool same = settings.asOriginal(), native = settings.get("rules") == 1;
    rows.push_back({same ? "All as in the original game" : native ? "* = different from the original game" : "* has no effect: this needs Rules = native", "", "", {}, {}, {}, same ? Row::Faint : native ? Row::Heading : Row::Warning});
    for (Row &r : settingRows(Page::Game)) rows.push_back(std::move(r));
    if (!same) rows.push_back({"Back to the original values", "", "Sets everything marked * back. Mods stay on.", {}, [this] {
        for (std::size_t i = 0; i < settingsTable.size(); i++) if (settingsTable[i].rule) settings.set(int(i), settingsTable[i].standard);
        settled(settingId("experience"));
    }});
    return rows;
}

std::vector<Row> Front::modsTab() {
    std::vector<Row> rows;
    int on = 0;
    for (const Mod &m : mods.all) on += m.on;
    rows.push_back({mods.all.empty() ? "The folder \"mods\" is empty" : on ? "Later ones win. Left and right change the order" : "No mod is on: the game is the original", "", "", {}, {}, {}, on ? Row::Heading : Row::Faint});
    for (std::size_t i = 0; i < mods.all.size(); i++) {
        const Mod &m = mods.all[i];
        Row r;
        r.label = m.name;
        r.value = m.on ? "on, " + std::to_string(i + 1) + "." : "off";
        r.help = m.about + (m.author.empty() ? "" : " (" + m.author + ")");
        if (m.mistakes) { r.look = Row::Warning; r.value += m.mistakes == 1 ? "  1 mistake" : "  " + std::to_string(m.mistakes) + " mistakes"; r.help = "What is wrong stands in log.txt; everything else in this mod works. " + m.about; }
        else if (!m.on) r.look = Row::Faint;
        r.press = [this, i, on] {             // it goes behind the ones that are on
            Mod x = mods.all[i];
            x.on = !x.on;
            mods.all.erase(mods.all.begin() + long(i));
            const int to = x.on ? on : on - 1;
            mods.all.insert(mods.all.begin() + to, x);
            modSwitched();
            menu.choose(to + 1);
            menu.say("\"" + x.name + "\" is " + (x.on ? "on" : "off"));
        };
        r.change = [this, i, on](int d) {
            if (!mods.all[i].on) return menu.say("Enter or a click on the name switches it on");
            const int to = int(i) + d;
            if (to < 0 || to >= on) return;
            std::swap(mods.all[i], mods.all[std::size_t(to)]);
            modSwitched();
            menu.choose(to + 1);
        };
        rows.push_back(r);
    }
    rows.push_back({"Read the mods folder again", "", "After changing a mod.ini. What is wrong in it will stand in log.txt", {}, [this] { readMods(); menu.say("Done: " + std::to_string(mods.all.size()) + " mods found"); }});
    return rows;
}

std::vector<Row> Front::toolsTab() {
    return {
        {"For people who make mods", "", "", {}, {}, {}, Row::Heading},
        {"Write lists of items, monsters and texts", "", "From your own game into the folder \"" + files_.lists + "\", as tables (.tsv) for a text editor or a spreadsheet.", {}, [this] { menu.say(writeLists()); }},
        {"Write music and effects as WAV files", "", "From your own game into the folder \"wav\": about 1.4 GB, with loop points. Rename one to music/BGM10.wav to replace it.", {}, [this] { menu.say(sound::exportInBackground(*files_.game, "wav")); }},
    };
}

// ---- cheats

void Front::goTo(int page, int row) { page_ = decltype(page_)(page); menu.choose(row); menu.refresh(); }
int Front::usual(int item) const { return items.rows[std::size_t(item)].bytes[2] >= 0xFE ? 1 : 50; }

std::vector<Row> Front::heroTab() {
    std::vector<Row> rows;
    if (!hero.inGame()) return {{"CHEATING: changes the hero of the running game", "", "", {}, {}, {}, Row::Warning}, {"Start or continue a game first, then come back here.", "", "", {}, {}, {}, Row::Faint}};
    if (backup_.empty()) return {
        {"CHEATING: changes the hero of the running game", "", "", {}, {}, {}, Row::Warning},
        {"This is not how the game is meant to be played. Before", "", "", {}, {}, {}, Row::Faint}, {"anything changes, the running game and your saves", "", "", {}, {}, {}, Row::Faint},
        {"are copied into the folder work/backup.", "", "", {}, {}, {}, Row::Faint}, {"", "", "", {}, {}, {}, Row::Faint},
        {"Make the backup and let me cheat", "", "Nothing changes in the game yet. Your own disks or CD are never touched.", {}, [this] {
            backup_ = host.backup ? host.backup() : "";
            menu.choose(1);
            menu.say(backup_.empty() ? "The backup could not be made, so nothing can be changed. See log.txt" : "Backup: " + backup_);
        }}};
    rows.push_back({"CHEATING: arrows (Shift: 10 steps) or type a number", "", "", {}, {}, {}, Row::Warning});
    for (const HeroValue &v : heroValues) {
        Row r{v.label, std::to_string(hero.get(v)), v.help, [this, &v](int d) { hero.set(v, hero.get(v) + d * v.times); }, {}};
        r.type = [this, &v](long n) { hero.set(v, int(std::min(n, 99999999L))); };
        rows.push_back(r);
    }
    rows.push_back({"What the hero carries", "", "", {}, {}, {}, Row::Heading});
    for (std::size_t i = 0; i < bagSlots.size(); i++) {
        const BagSlot &s = bagSlots[i];
        const int item = hero.slotByte(s, 0), uses = hero.slotByte(s, 1);
        const bool empty = item >= int(items.rows.size());
        Row r{s.label, empty ? "-" : itemName(items, texts, item) + (items.rows[std::size_t(item)].bytes[2] < 0xFE ? " " + std::to_string(uses) : ""), "", {}, {}};
        if (empty) r.look = Row::Faint;
        if (!empty || !s.worn) { r.press = [this, i, empty] { slot_ = int(i); goTo(empty ? ItemPage : SlotPage, empty ? 0 : 1); }; r.help = empty ? "Enter: put something here" : "Enter: change it"; }
        rows.push_back(r);
    }
    rows.push_back({"Undo: back to the backup", "", "The whole machine as it was in " + backup_, {}, [this] { hero.forget(); menu.open = false; host.undo(); }});
    return rows;
}

std::vector<Row> Front::slotPage() {
    const BagSlot &s = bagSlots[std::size_t(slot_)];
    const int item = hero.slotByte(s, 0), uses = hero.slotByte(s, 1), bonus = hero.slotByte(s, 2);
    if (item >= int(items.rows.size())) { page_ = HeroPage; return heroTab(); }
    std::vector<Row> rows = {{std::string("CHEATING: ") + s.label, "", "", {}, {}, {}, Row::Warning}};
    Row what{"Item", itemName(items, texts, item), s.worn ? "Take it off in the game to put something else here" : "Enter: choose from a list", {}, {}};
    if (!s.worn) what.press = [this, item] { goTo(ItemPage, item + 1); };
    rows.push_back(what);
    if (items.rows[std::size_t(item)].bytes[2] < 0xFE) {
        Row r{"Uses left", uses == 127 ? "endless" : std::to_string(uses), "1 to 100; 127 = endless", {}, {}};
        r.type = [this, &s, item, bonus](long n) { hero.setSlot(s, item, n == 127 ? 127 : int(std::clamp(n, 1L, 100L)), bonus); };
        r.change = [this, &s, item, bonus](int d) { const int u = hero.slotByte(s, 1); hero.setSlot(s, item, u == 127 ? d < 0 ? 100 : 127 : u + d > 100 ? 127 : std::max(1, u + d), bonus); };
        rows.push_back(r);
    }
    const int kind = items.rows[std::size_t(item)].bytes[3];
    if (kind <= 8) {                          // weapons: the lower four bits; 16 = venomous
        Row r{"Bonus", "+" + std::to_string(bonus & 15), "+0 to +15 is added to the attack", {}, {}};
        r.type = [this, &s, item, uses, bonus](long n) { hero.setSlot(s, item, uses, (bonus & 0xF0) | int(std::clamp(n, 0L, 15L))); };
        r.change = [this, &s, item, uses](int d) { const int b = hero.slotByte(s, 2); hero.setSlot(s, item, uses, (b & 0xF0) | std::clamp((b & 15) + d, 0, 15)); };
        rows.push_back(r);
        rows.push_back({"Venomous", bonus & 16 ? "yes" : "no", "Its blows poison enemies", [this, &s, item, uses](int) { hero.setSlot(s, item, uses, hero.slotByte(s, 2) ^ 16); }, {}});
    }
    if (!s.worn) rows.push_back({"Throw it away", "", "", {}, [this, &s] { hero.setSlot(s, 0xFF, 0, 0); goTo(HeroPage, int(heroValues.size()) + 2 + slot_); }});
    rows.push_back({"Back", "", "", {}, [this] { goTo(HeroPage, int(heroValues.size()) + 2 + slot_); }});
    return rows;
}

void Front::giveItem(int item) {
    const BagSlot &s = bagSlots[std::size_t(slot_)];
    hero.setSlot(s, item, usual(item), 0);
    goTo(SlotPage, 1);
}
std::vector<Row> Front::itemPage() {
    std::vector<Row> rows = {{std::string("CHEATING: what shall be in ") + bagSlots[std::size_t(slot_)].label + "?", "", "", {}, {}, {}, Row::Warning}};
    for (int i = 0; i < int(items.rows.size()); i++) {
        const int kind = items.rows[std::size_t(i)].bytes[3];
        const bool story = kind == 18 || kind == 19;
        rows.push_back({itemName(items, texts, i), "", story ? "Part of the story: having it too early can confuse the game's events." : "", {}, [this, i] { giveItem(i); }, {}, story ? Row::Faint : Row::Plain});
    }
    return rows;
}
