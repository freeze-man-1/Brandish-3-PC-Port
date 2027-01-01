// The menu's and films' machine in the running game (b3game.h).
#pragma once
#include "machine.h"
#include "b3game.h"

namespace films {

class EmulatedMachine : public Machine {
public:
    EmulatedMachine() : Machine(b3m_screen()) {}
    u8 *memory() override { return b3_ram(0, 0); }
};

Registers readRegisters();
void writeRegisters(const Registers &);
}
