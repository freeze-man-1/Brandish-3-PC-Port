// What the player sets and holds: settings.ini, the menu, mods and the gamepad, all from ../repo/port. The part of it that engine.cpp needs.
#pragma once
#include <string>

namespace engine::controls {
// Before the machine starts. Returns the file with the English texts, changed by the mods.
std::string start(const std::string &work, const std::string &texts, const std::string &music, const std::string &mods);
void ready();                                                  // the machine has started
void beforeFrame();
void beforeSave();
void loaded();                                                 // another state of the machine is there
bool leftHeld();                                               // mouse buttons that the gamepad holds
bool rightHeld();
std::string itemName(int item);                                // English if there is one, else as the game has it, in UTF-8
std::string nameInEnglish(const unsigned char *japanese);            // of a name in the game's memory, empty: there is none
bool leaving();                                                // chosen in the menu
void note(const std::string &);                                // a line in log.txt
}
