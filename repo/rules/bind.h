// Where MAIN keeps what the rules work on (offsets in its data segment, tables of the hero program in its code segment).
#pragma once
#include "rules.h"
#include "../machine/memory.h"
#include "../machine/state.h"
using memory::CodeSegment, memory::DataSegment;
rules::Game bindGame(uint8_t *memory, rules::Outside *out, int kind = 0, state::Now &own = state::now());
