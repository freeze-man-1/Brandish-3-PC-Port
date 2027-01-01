/* English text for Brandish 3 (PC-98): replaces whole strings where the game draws them.
 * Table file, one string per line, fields separated by TAB, '#' starts a comment line:
 *   hex bytes of the whole Japanese string (Shift-JIS with its control codes, without the code that ends it)
 *   English text: ASCII; {0A 03} = bytes in hex (control codes with their operands, same as in the
 *     original); \n = line feed 0D; \c0..\c7 = colour codes 18..1F; \\ and \{ = the character itself;
 *     '@' formats as in the original.  Words are wrapped by themselves in dialogue, messages, narration.
 *     In the disk change box write $ for the drive letter and # for the disk number.
 *   options (may be missing), separated by blanks:
 *     w=N  room in half width characters (default: the width of the Japanese text)
 *     c    centre in that room      r  right align in that room
 *     n    always the narrow 6 dot letters      f  always the 8 dot letters
 *     v=n36:14/14;d63:8   places the game fills in while running, by byte position and length in the Japanese:
 *          n = a name (translated by the table), d = a number in full width digits; /14 = width to fill with blanks.
 *          The English has $1, $2, .. in their place
 */
#ifndef B3TEXT_H
#define B3TEXT_H
#ifdef __cplusplus
extern "C" {
#endif
int  b3_text_load(const char *file);     /* returns the number of strings, -1 = file not readable; replaces the old table.
                                          * Call it when the machine is there (it also completes the font) */
void b3_text_on(int on);                 /* 1 = English (default after loading), 0 = original */
/* for MAIN's print routines in C++ (narrow: 400B, else 20F9): draws the English of the string at ds:text and moves
 * place and arguments on; 0 = there is none, or switched off */
int  b3_text_print(int narrow, unsigned short ds, unsigned short text, unsigned short *place, unsigned short *arguments);
/* the same for the title menu (what 0), the films (1) and the last page of the endings (2) */
int  b3_text_film(int what, unsigned short cs, unsigned short ds, unsigned short text, unsigned short *place, unsigned short *arguments);
/* a line of the opening's rolling text, *text goes behind it; a line of words in the films; a row of the disk box. 0 = no English for it */
int  b3_text_scroll(unsigned short ds, unsigned short *text, unsigned short place, unsigned short *columns);
int  b3_text_subtitle(unsigned short ds, unsigned short text);
int  b3_text_box(unsigned short ds, unsigned short text, int row, int column);
/* for running texts in C++, what: 0 talk, 1 message, 2 narration (all MAIN), 3 narration of the films. The next byte to show or obey: 0 = take the game's own at *text,
 * 1 = *letter; *text goes on behind it. place: where narration is on the screen */
int  b3_text_letter(int what, unsigned short cs, unsigned short ds, unsigned short *text, unsigned char *letter, unsigned short place);
int  b3_text_narrow(int what, unsigned short ds, unsigned short place, unsigned char letter);     /* 1 = drawn here, with 6 dots */
int  b3_text_fed(int what);              /* 1 = the last one was English: lines are broken already */
int  b3_text_last(int set);               /* what is remembered outside the program's memory (-1: only tell) */
void b3_text_log(const char *file);      /* writes each untranslated string once: hex, TAB, routine; NULL = stop */
/* 0 strings replaced, 1 strings not in the table, 2 too wide even in 6 dots, 3 bad lines in the table */
unsigned b3_text_count(int what);
#ifdef __cplusplus
}
#endif
#endif
