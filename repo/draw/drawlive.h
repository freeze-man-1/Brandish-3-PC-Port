/* The drawing in C++ (painter.h) inside the running game: it takes the place of the original's routines.
 *
 * To be called between two frames (outside Machine::frame), by the thread that runs the machine. */
#ifndef B3_DRAWLIVE_H
#define B3_DRAWLIVE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* 1 = a drawing function waits for the next frame or for another routine. That is not part of a saved state: run on until
 * this is 0, and save then: a few frames, or until the player has read a talk, a sign or the sheet of a thing. */
int  b3_draw_busy(void);
void b3_draw_first(void (*fn)(void));    /* fn is asked before each step of the drawing */
void b3_draw_arrived(void);              /* asks it */
void b3_draw_loaded(void);               /* call after loading a state */
void b3_draw_english(int on);            /* 1 = b3text.c replaces texts (say it whenever b3_text_on is called) */
#ifdef __cplusplus
}
namespace draw { struct Routine; class Translation; }
draw::Translation *b3_draw_translation();                // null: the game's own words
const draw::Routine *b3_draw_routine(uint16_t entry);    // the drawing function that would run there now, or null
#endif
#endif
