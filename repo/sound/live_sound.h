/* The sound driver in C++ (driver.h), the chip (chip.h) and replaceable music in the running game.
 *
 * The driver's variables stay in the game's memory, so states can be saved and loaded at any time.
 * All functions are to be called between two frames, by the thread that runs the machine. */
#ifndef B3_SOUND_LIVE_H
#define B3_SOUND_LIVE_H
#ifdef __cplusplus
extern "C" {
#endif
int  b3_sound_start(int rate);           /* after the machine has been set up; rate: samples a second of the machine. 1 = ready */
int  b3_sound_order(unsigned at);        /* start, stop, play ...: by the place the driver in memory has for it. 0 = there is no driver we know */
void b3_sound_loaded(void);              /* call after loading a state */
void b3_sound_effects_tick(void);        /* the two jobs of the driver, see Jobs in machine.h */
void b3_sound_music_tick(void);

void b3_sound_volume(int music, int effects);  /* 0-100 each */
/* Folders with BGMnn.ogg or BGMnn.wav to be played in place of song nn, first come first served; ';' between them; "" = none.
 * drums/2608_BD.WAV, _SD, _TOP, _HH, _TOM, _RIM in one of them replace the stand-in drums. */
void b3_sound_folders(const char *folders);

void b3_sound_log(const char *file);     /* which files are used, or why not; default "sound.log" */
#ifdef __cplusplus
}
#endif
#endif
