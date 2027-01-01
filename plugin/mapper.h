// The page on which the player gives the gamepad's buttons and the keyboard's keys their work: a drawn pad, a drawn keyboard.
// It lies over the menu, which stays open behind it: whoever asks menuOpen() gets true.
#pragma once
#include "engine.h"
#include "../repo/port/menu.h"
#include "../repo/port/pad.h"

namespace engine::mapper {
void start();                                                  // reads the keys from the settings, which are loaded by now
void open(int page);                                           // 0 the gamepad, 1 the keyboard
void shut();
bool isOpen();
void key(MenuKey);
void pointer(int x, int y);
void click(bool other);
void wheel(int lines);
void button(PadButton, bool down);
void axis(int axis, float value);
bool draw();                                                   // false: it looks as before
const std::vector<u8> &picture();                              // RGBA, 640 x 400
std::string kindOfPad();                                       // for the menu's line
}

// controls.cpp: what the page needs of the rest
namespace engine::controls {
PadDo padDoes(PadButton);
bool padGive(PadButton, PadDo);                                // false: no other button would open the menu
std::string text(const std::string &key);                      // a line of settings.ini
void setText(const std::string &key, const std::string &value, const std::string &help);
void saveSettings();
void note(const std::string &);                                 // in log.txt
}
