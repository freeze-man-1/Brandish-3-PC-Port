#include "emulated.h"

namespace films {

Registers readRegisters() {
    const u16 flags = b3_get(B3_FLAGS);
    return {b3_get(B3_AX), b3_get(B3_BX), b3_get(B3_CX), b3_get(B3_DX), b3_get(B3_SI), b3_get(B3_DI), b3_get(B3_BP), b3_get(B3_DS), b3_get(B3_ES),
        bool(flags & 1), bool(flags & 0x40)};
}
void writeRegisters(const Registers &r) {
    b3_set(B3_AX, r.ax); b3_set(B3_BX, r.bx); b3_set(B3_CX, r.cx); b3_set(B3_DX, r.dx);
    b3_set(B3_SI, r.si); b3_set(B3_DI, r.di); b3_set(B3_BP, r.bp); b3_set(B3_DS, r.ds); b3_set(B3_ES, r.es);
}
}
