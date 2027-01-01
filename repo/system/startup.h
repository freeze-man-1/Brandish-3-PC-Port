// The start of the game, and the way from one of its programs to the next: BR3.EXE, the first program, the menu, the game, the films.
#pragma once
#include "resident.h"
namespace resident {
void readyToStart();
void runProgram(u8 number);              // takes the place of the one that runs; 0: the player leaves the game
bool startupRuns();
void forgetStartup();                    // another state has been loaded
}
