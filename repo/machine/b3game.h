/* What the pieces of the game have in common as long as they work like the original: its memory, the registers in which some
 * still hand each other values, and the places of its program, by which its course is told. C and C++. */
#ifndef B3GAME_H
#define B3GAME_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* registers for b3_get / b3_set (order is part of the interface) */
enum { B3_AX, B3_CX, B3_DX, B3_BX, B3_SP, B3_BP, B3_SI, B3_DI,
       B3_ES, B3_CS, B3_SS, B3_DS, B3_IP, B3_FLAGS, B3_NREG };

/* what a function that goes on at a place answers */
#define B3_NOTMINE  0                    /* it has done nothing: ask the next one */
#define B3_RET      1                    /* back to the place on the stack */
#define B3_JUMPED   2                    /* the function has set the place itself */

typedef int (*b3_fn)(void *user);

/* Who goes on at a place of the program is written in who.h. */
int   b3_known(uint16_t seg, uint16_t off);                    /* does anybody, for the program that is there now? */
b3_fn b3_who(uint16_t seg, uint16_t off, void **user);         /* the one who is asked first there now, or NULL */

uint16_t b3_get(int reg);
void     b3_set(int reg, uint16_t v);
/* memory as the program sees it: its 640 KB */
uint8_t  b3_rb(uint16_t seg, uint16_t off);
uint16_t b3_rw(uint16_t seg, uint16_t off);
void     b3_wb(uint16_t seg, uint16_t off, uint8_t v);
void     b3_ww(uint16_t seg, uint16_t off, uint16_t v);
uint8_t *b3_ram(uint16_t seg, uint16_t off); /* direct pointer (NULL above 9FFFF) */
const uint8_t *b3_kanji(uint16_t jis);   /* 16x16 dots of a character: 16 left bytes, right bytes at +800h */
/* the picture for those who write C (all others: ../draw/screen.h) */
uint8_t  b3_dots(int plane, uint16_t at);                        /* eight dots of the page drawn on */
void     b3_put_dots(int plane, uint16_t at, uint8_t dots);
void     b3_draw_page(int page);
void     b3_text_cell(uint16_t cell, uint16_t character);

void b3_wait(void);                      /* the game has nothing to do until something else happens: the next picture, a tick of the music */
/* Whoever waits says so with its last step: fn goes on as soon as something has happened, wherever the game stands. With
 * B3_NOTMINE those at the place are asked. Not part of a saved state. */
void b3_wake(b3_fn fn);

#ifdef __cplusplus
}
#endif
#endif
