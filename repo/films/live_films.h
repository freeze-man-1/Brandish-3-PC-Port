/* The menu and the films in C++ inside the running game: they take over when one of the original's programs for them has been loaded.
 * All functions are to be called between two frames, by the thread that runs the machine. */
#ifndef B3_FILMS_LIVE_H
#define B3_FILMS_LIVE_H
#ifdef __cplusplus
extern "C" {
#endif
int  b3_films_begin(void);               /* a program has been loaded, its registers are set: 1 = it was one of these and has begun */
int  b3_films_frame(void);               /* with each picture, before anything of the game: 1 = a film or the menu has had its frame */
void b3_films_translated(int on);        /* 1 = English is on: b3text draws what it knows */
void b3_films_skip(int on);              /* option, off at first: Esc leaves a film (the original cannot do that) */
void b3_films_loaded(void);              /* call after loading a state */
int  b3_films_active(void);              /* 1 = the menu or a film runs. Nothing can be saved then */
int  b3_films_movie(void);               /* 1 = the opening runs, 2 = an ending with words below the picture; 0 also in the menu */
#ifdef __cplusplus
}
#endif
#endif
