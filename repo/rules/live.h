/* The rules in C++ (rules.h) inside the running game: they take the place of the original's routines.
 *
 * All functions are to be called between two frames (outside Machine::frame), by the thread that runs the machine. */
#ifndef B3_RULES_LIVE_H
#define B3_RULES_LIVE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void b3_rules_start(void);               /* after the machine has been set up */
/* 1 = one of the rules waits for something else to finish. That waiting is not part of a saved state, so run on, frame by
 * frame, until this is 0, and save then. */
int  b3_rules_busy(void);
void b3_rules_arrived(void);             /* before the drawing takes a routine: it may be the first one of a shop that has just been loaded */
uint16_t b3_rules_place(uint16_t at);    /* where the jumps there lead to, once the programs in memory have been looked at */
void b3_rules_picture(void);             /* the part the program of the map has in each picture */
void b3_rules_loaded(void);              /* call after loading a state */
#ifdef __cplusplus
}
namespace draw { struct Registers; }
namespace live {
// Runs the rule that begins there, on the stack of whoever asks; the registers are arguments and results. false: there is none.
// next: where it goes on, 0: back to the caller.
bool callRule(uint16_t at, uint16_t sp, draw::Registers &, uint16_t &next);
// Is there nothing to do at a place that a program names in its lists? carry: what it answers with that, if anything.
bool nothingAt(const uint8_t *code, uint16_t at, bool &carry);
}
#endif
#endif
