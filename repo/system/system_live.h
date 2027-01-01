/* The resident services and the front routines (pointer, input, palette, the work with each picture) in C++ inside the running game,
 * and what the player does. Everything is called between two frames. */
#ifndef B3_SYSTEM_LIVE_H
#define B3_SYSTEM_LIVE_H
#ifdef __cplusplus
extern "C" {
#endif
void b3_system_start(void);              /* the game may begin */

/* What the player does. The game sees it with the next picture. */
void b3_key(int code, int down);         /* the PC-98's number of the key, 0-7F */
void b3_buttons(int left, int right);
void b3_pointer(int x, int y);           /* the game's pointer goes there, as far as the game lets it */

int  b3_system_busy(void);               /* 1 = the game goes from one program to the next: no saving of states now */
void b3_system_loaded(void);             /* after loading a state */
#ifdef __cplusplus
}
namespace draw { struct Registers; }
namespace pc98 { class Files; }
/* Where the files come from: the player's own (changed is called after each change) and the game's. Before b3_system_start */
void b3_system_files(pc98::Files &own, const pc98::Files &game, void (*changed)());
/* The service that BX asks for, at once; the results are in the registers. sp: the stack of whoever asks, if it has to wait.
 * For service 0 they are the ones the loaded program begins with. */
void b3_system_service(draw::Registers &, unsigned short sp);
#endif
#endif
