// Small services of MAIN's for the programs of maps, monsters and heroes: arguments and results in registers.
#pragma once
#include "painter.h"

namespace draw::service {
void groundBelow(Painter &, Registers &);      // 4C29: AL = ground at a place DX (4 to a square), BX = square
void groundOf(Painter &, Registers &);         // 76A2: AX = ground of a square DX
void wayOf(Painter &, Registers &);            // 4D51: CX = one step in direction AL
void wayOfEight(Painter &, Registers &);       // 4D5F
void record(Painter &, Registers &);           // 502E: DI = what is known of thing AL
void recordOfSlot(Painter &, Registers &);     // 5021
void freeEffect(Painter &, Registers &);       // 50AD: DI = a free record
void freeCreature(Painter &, Registers &);     // 50D1
void freeCompanion(Painter &, Registers &);    // 50E7: 0 if none
void copyCreature(Painter &, Registers &);     // 50C3: BX to DI
void facingBack(Painter &, Registers &);       // 51CB: AL = the hero's direction turned round
void fallInto(Painter &, Registers &);         // 4F94: carry = SI stands on a trap
void mixAreas(Painter &);                      // 6EDE: a confused hero: the pointer means something else each time
void toggleMode(Painter &, Registers &, u8 mode);          // 71A6 71C1
void findThing(Painter &, Registers &);        // 7823: BX = slot of thing AL, carry = he has none
void roomOnGround(Painter &, Registers &);     // 77DF: DI = first record of what lies about
void dropRecord(Painter &, Registers &);       // 7C4F
void keyHole(Painter &, Registers &);          // 7DE3: does the key CL fit DX
void noSuchKey(Painter &, Registers &);        // 7E16
void keyTurns(Painter &, Registers &);         // 7E1F
void isKey(Painter &, Registers &);            // 7E30
void targetIs(Painter &, Registers &);         // 99CC
void dies(Painter &, Registers &);             // 9651
}
