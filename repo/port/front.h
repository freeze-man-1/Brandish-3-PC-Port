// Settings, mods and the menu together, without window and machine: main.cpp gives the calls that need those.
#pragma once
#include "menu.h"
#include "export.h"
#include "hero.h"
#include "mods.h"
#include "settings.h"

struct Host {
    std::function<void(int id)> applied;      // a setting has a new value
    std::function<void(const std::string &file)> texts;   // the English texts are in this file from now on
    std::function<std::string()> backup;      // before cheating: keeps the machine and the save disk; returns where, "" = failed
    std::function<void()> undo;               // back to that backup
    std::function<void()> quickSave, quickLoad, quit;
    Log log;
};

class Front {
public:
    Settings settings;
    Menu menu;
    Host host;
    Mods mods;
    LiveItems liveItems;
    HeroEditor hero;
    ItemTable items;
    TextTable texts;                          // without mods
    struct Files { std::string settings, texts, changedTexts, mods, lists; const pc98::Files *game; std::function<pc98::Files()> maps; };
    void start(const Files &, Host);
    void readMods();                          // reads the folder and puts in force what is on
    std::string writeLists() { return exportLists(files_.lists, *files_.game, files_.maps(), items, texts, host.log); }
    std::string textFile() const { return textFile_; }
    void change(int id, int value);           // from a key like Alt+E
    void applyRules();                        // hands the present values to the rules
private:
    std::vector<Row> settingRows(Page);
    std::vector<Row> displayTab(), gameTab(), modsTab(), toolsTab(), heroTab(), slotPage(), itemPage();
    std::string backup_;                      // not empty: the player has said yes to cheating
    enum { HeroPage, SlotPage, ItemPage } page_ = HeroPage;
    int slot_ = 0;
    void goTo(int page, int row);
    void giveItem(int item);
    int usual(int item) const;                // uses of a new one
    Files files_;
    std::string textFile_;
    void applyMods();
    void modSwitched();
    void stepSetting(int id, int direction);
    void settled(int id);
};
