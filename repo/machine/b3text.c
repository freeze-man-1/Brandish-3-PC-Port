/* English text for Brandish 3, see b3text.h.  The C++ asks here before it draws a text.
 *
 * The game has these ways to draw text (offsets in the program at 0E19:0000):
 *   print    formatted line, string and arguments in DS   UTY 1CBF, MAIN 20F9 / 400B, DEMO 1551 / DEBC
 *   message  the two line window at the bottom            MAIN 2494
 *   talk     dialogue, typed with key waits               MAIN 41E6
 *   narration, fading in letter by letter                 MAIN 4997, DEMO 19D8
 *   film     opening scroll 5208, subtitles 42FD          DEMO
 *   system   disk and error boxes in the text layer       resident part 0B99:0D12
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "b3game.h"
#include "b3text.h"
#include "b3font6.h"

typedef uint8_t u8;
typedef uint16_t u16;
#define PROG 0x0e190u                    /* linear address of UTY / MAIN / DEMO */
#define SYS  0x0b990u                    /* resident BIOS.SYS */
#define MAXKEY 2048
#define MAXOUT 2048

/* ---- table ---- */
typedef struct ENTRY {
	struct ENTRY *next;
	u8 *key; int nkey;
	u8 *text; int len;                   /* control codes included */
	int room;                            /* half width characters, 0 = as the original */
	char align, face;                    /* 'c' 'r' or 0;  'n' 'f' or 0 */
	const char *fields;                  /* places the game fills in, see filled(); such entries are in blanks[] only */
} ENTRY;

#define NHASH 4096
static ENTRY *table[NHASH], *seen[NHASH];
static ENTRY *blanks[64];
static int nblanks;
static unsigned count[4];
static FILE *missing;
static int on;

static unsigned hash(const u8 *p, int n)
{
	unsigned h = 2166136261u;
	while (n--) h = (h ^ *p++) * 16777619u;
	return (h ^ h >> 13) % NHASH;
}

static ENTRY *lookup(ENTRY **t, const u8 *key, int n)
{
	ENTRY *e = t[hash(key, n)];
	while (e && (e->nkey != n || memcmp(e->key, key, n))) e = e->next;
	return e;
}

static ENTRY *add(ENTRY **t, const u8 *key, int n)
{
	ENTRY *e = calloc(1, sizeof(ENTRY)), **h = &t[hash(key, n)];
	e->key = malloc(n); memcpy(e->key, key, n); e->nkey = n;
	e->next = *h;
	return *h = e;
}

/* texts with places the game fills in while running (names and numbers written into the string).
 * fields: "n36:14;d63:8/4" = name at byte 36, 14 bytes long; number at 63, 8 bytes, to be shown 4 wide.
 * The English has $1 $2 .. for them.  A filled text becomes an entry of the table like all others. */
static ENTRY *filled(const u8 *key, int n)
{
	int i, k, f, at[9], len[9], wide[9];
	char kind[9];
	for (i = 0; i < nblanks; i++) {
		const ENTRY *b = blanks[i];
		const char *s = b->fields;
		u8 text[MAXOUT];
		int out = 0, nf = 0, same = 0;
		ENTRY *e;
		if (b->nkey != n) continue;
		for (; nf < 9 && *s; nf++) {
			char *p;
			kind[nf] = *s;
			at[nf] = (int)strtol(s + 1, &p, 10);
			len[nf] = *p == ':' ? (int)strtol(p + 1, &p, 10) : 2;
			wide[nf] = *p == '/' ? (int)strtol(p + 1, &p, 10) : 0;
			s = *p ? p + 1 : p;
			if (at[nf] < same || memcmp(key + same, b->key + same, at[nf] - same)) break;
			same = at[nf] + len[nf];
		}
		if (*s || same > n || memcmp(key + same, b->key + same, n - same)) continue;
		for (k = 0; k < b->len && out < MAXOUT - 300; k++) {
			char number[16];
			const u8 *v = (const u8 *)number;
			int nv = 0, left = 0, z;
			if (b->text[k] != '$' || k + 1 >= b->len || (f = b->text[k + 1] - '1') < 0 || f >= nf) { text[out++] = b->text[k]; continue; }
			k++;
			if (kind[f] == 'd') {                 /* full width digits, blanks in front */
				for (z = at[f]; z + 1 < at[f] + len[f] && nv < 15; z += 2)
					if (key[z] == 0x82 && key[z + 1] >= 0x4f && key[z + 1] <= 0x58) number[nv++] = (char)(key[z + 1] - 0x4f + '0');
				while (nv > 1 && v[0] == '0') { v++; nv--; }
				if (!nv) { number[0] = '0'; nv = 1; }
				left = wide[f] - nv;
			} else {                              /* a name: without the blanks around it, in English */
				int a = at[f], y = a + len[f];
				while (a < y) if (key[a] == ' ') a++; else if (key[a] == 0x81 && key[a + 1] == 0x40) a += 2; else break;
				while (y > a) if (key[y - 1] == ' ') y--; else if (y - a > 1 && key[y - 2] == 0x81 && key[y - 1] == 0x40) y -= 2; else break;
				e = y > a ? lookup(table, key + a, y - a) : NULL;
				if (y > a && !e) return NULL;
				if (e) { v = e->text; nv = e->len > 250 ? 250 : e->len; }
				left = (wide[f] - nv + 1) / 2;
			}
			for (z = 0; z < left; z++) text[out++] = ' ';
			memcpy(text + out, v, nv); out += nv;
			for (z = nv + (left > 0 ? left : 0); z < wide[f]; z++) text[out++] = ' ';
		}
		e = add(table, key, n);
		e->text = malloc(out + 1); memcpy(e->text, text, out); e->text[out] = 0; e->len = out;
		e->room = b->room; e->align = b->align; e->face = b->face;
		return e;
	}
	return NULL;
}

static void clear(ENTRY **t)
{
	int i;
	for (i = 0; i < NHASH; i++)
		while (t[i]) { ENTRY *e = t[i]; t[i] = e->next; free(e->key); free(e->text); free(e); }
}

#ifdef B3TEXT_TRACE   /* test builds: every text drawn is written down with its routine, letter width, width and room in dots */
static FILE *trace;
void b3_text_trace(const char *file) { if (trace) fclose(trace); trace = file ? fopen(file, "w") : NULL; }
static void tell(const char *what, const u8 *key, int n, int latin, int w, int room, int at)
{
	int i;
	if (!trace) return;
	fprintf(trace, "%s\t%d\t%d\t%d\t%d\t", what, latin, w, room, at);
	for (i = 0; i < n; i++) fprintf(trace, "%02X", key[i]);
	fputc('\n', trace); fflush(trace);
}
#else
#define tell(what, key, n, latin, w, room, at) ((void)0)
#endif

static ENTRY *find(const u8 *key, int n, const char *where)
{
	ENTRY *e = n > 0 ? lookup(table, key, n) : NULL;
	int i, jp = 0;
	if (!e && n > 0) e = filled(key, n);
	if (e) { count[0]++; return e; }
	for (i = 0; i < n; i++) {                                 /* frame lines, wide blanks, digits and Latin letters stay */
		if (key[i] == 0x86 || (key[i] == 0x81 && i + 1 < n && key[i + 1] == 0x40) || (key[i] == 0x82 && i + 1 < n && key[i + 1] < 0x9b)) i++;
		else jp |= key[i] >= 0x80;
	}
	if (jp && !lookup(seen, key, n)) {
		add(seen, key, n);
		count[1]++;
		if (missing) {
			for (i = 0; i < n; i++) fprintf(missing, "%02X", key[i]);
			fprintf(missing, "\t\t%s\n", where);
			fflush(missing);
		}
	}
	return NULL;
}

static int lead(u8 c) { return (c >= 0x81 && c < 0xa0) || c >= 0xe0; }

/* Shift-JIS to JIS, as the game does it */
static u16 jis(u8 h, u8 l)
{
	h -= 0x71; if (h >= 0x2f) h -= 0x40;
	h = h * 2 + 1;
	if (l >= 0x80) l--;
	l -= 0x1f;
	if (l >= 0x7f) { l -= 0x5e; h++; }
	return (u16)(h << 8 | l);
}

/* ---- text ready for drawing: cells with a character and a colour ---- */
typedef struct { u16 ch; u8 colour; } CELL; /* ch < 100h: Latin, else JIS code */
typedef struct { int n, colour; CELL c[MAXOUT]; } LINE;

static void put(LINE *l, u16 ch)
{
	if (l->n < MAXOUT) { l->c[l->n].ch = ch; l->c[l->n++].colour = (u8)l->colour; }
}

/* the game's number format: right aligned in w characters, w = 0 as short as possible; zero: character for 0, or 0 = blank */
static void number(LINE *l, unsigned v, int w, char zero, char fill)
{
	char b[24];
	int i, n = v ? sprintf(b, "%u", v) : (b[0] = zero, zero != 0);
	for (i = n; i < w; i++) put(l, i - n < 3 ? (u8)fill : ' '); /* 'z' fills three places */
	for (i = w && n > w ? n - w : 0; i < n; i++) put(l, (u8)b[i]);
}

/* what a text names by its address: some of it is not in the memory any more (state.cpp) */
u8 b3_text_byte(u16 seg, u16 at);
extern void b3_text_put(uint16_t segment, uint16_t at, uint8_t v);
/* the data may have become variables of the game: they are found by the address that they had */
static u8 text_rb(u16 s, u16 o) { return b3_text_byte(s, o); }
static u16 named_word(u16 seg, u16 at);
static void text_wb(u16 s, u16 o, u8 v) { b3_text_put(s, o, v); }
static void text_ww(u16 s, u16 o, u16 v) { text_wb(s, o, (u8)v); text_wb(s, (u16)(o + 1), (u8)(v >> 8)); }
static u16 named_word(u16 seg, u16 at) { return (u16)(b3_text_byte(seg, at) | b3_text_byte(seg, (u16)(at + 1)) << 8); }

/* s: string with the game's '@' formats and colours; args: offset of the argument pointers in seg;
 * known: format letters of this routine, behind the highest width digit; blank0: address of the switch "0 is left blank"
 * (prices are kept without their last digit, which stands in the text) */
static void format(LINE *l, const u8 *s, int len, const char *known, u16 blank0, u16 seg, u16 ds, u16 *args, int depth, int english)
{
	const u8 *end = s + len;
	u16 base = 0;
	while (s < end) {
		u8 c = *s++;
		int w = 5;
		if (c >= 0x18 && c < 0x20) { l->colour = c - 0x18; continue; }
		if (c < 0x20) { if (c == 1 || c == 0x0d) put(l, 1); continue; }   /* line feed, DEMO DEBC only */
		if (!english && lead(c) && s < end) { put(l, jis(c, *s++)); continue; }
		if (c == '@') {
			while (s < end && *s >= '0' && *s <= known[0]) w = *s++ - '0';
			c = s < end ? *s++ : 0;
			if (c && strchr(known + 1, c)) {
				u16 p = named_word(seg, *args);
				*args += 2;
				if (c == 'o') { base = named_word(ds, p); continue; }
				p += base;
				if (c == 'S') p = named_word(ds, p);
				if (c == 'U') p = named_word(ds, p);
				if (c == 's' || c == 'S') {
					u8 b[MAXKEY];
					int n = 0;
					const ENTRY *e;
					u16 a;
					while (n < MAXKEY - 1 && (b[n] = b3_text_byte(ds, (u16)(p + n))) != 0) n++;
					a = (u16)(p + n + 1);
					if (depth > 3) continue;
					e = find(b, n, "part");
					if (e) format(l, e->text, e->len, known, blank0, ds, ds, &a, depth + 1, 1);
					else format(l, b, n, known, blank0, ds, ds, &a, depth + 1, 0);
					continue;
				}
				if (c == 'z') { number(l, b3_text_byte(ds, p), w, '0', '0'); continue; }
				if (!w && known[1] == 'u' && known[2] == 'l') {        /* 400B: one place more */
					unsigned v = named_word(ds, p);
					for (w = 2; w < 5 && v >= 10; v /= 10) w++;
				}
				number(l, c == 'l' ? named_word(ds, p) | (unsigned)b3_text_byte(ds, (u16)(p + 2)) << 16
					: c == 'd' || c == 'f' || (w && w < 3) ? b3_text_byte(ds, p) : named_word(ds, p),
					w, blank0 && b3_text_byte(ds, blank0) ? 0 : c == 'f' || c == 'g' ? '-' : '0', ' ');
				continue;
			}
		}
		if (c) put(l, c);
	}
}

static int width(const LINE *l, int latin, int kanji)    /* of the longest line */
{
	int i, w = 0, most = 0;
	for (i = 0; i < l->n; i++) {
		if (l->c[i].ch == 1) w = 0;
		else w += l->c[i].ch < 0x100 ? latin : kanji;
		if (w > most) most = w;
	}
	return most;
}

/* ---- dots ---- */
static void glyph(u16 ch, int latin, int kanji, u16 row[16])  /* bit 15 = leftmost; kanji 8 = the squeezed style */
{
	const u8 *g;
	int y;
	if (ch < 0x100 && latin == 6) {
		for (y = 0; y < 16; y++) row[y] = ch >= 0x20 && ch < 0x7f ? (u16)(font6[ch - 0x20][y] << 8) : 0;
		return;
	}
	g = b3_kanji(ch < 0x80 ? 0x2900 | ch : ch < 0x100 ? 0x2980 + ch : ch); /* A0..DF are kana */
	for (y = 0; y < 16; y++) {
		unsigned r = g[y] << 8, b, a;
		if (ch < 0x100 && kanji == 8) { row[y] = (u16)r; continue; }
		if (ch < 0x100) { row[y] = (u16)((r | r << 1) & 0xff00); continue; } /* bold like the game */
		r |= g[y + 0x800];
		if (kanji == 8) {
			for (a = b = 0; b < 8; b++) a |= (r >> (14 - 2 * b) & 3 ? 0x8000u : 0) >> b;
			row[y] = (u16)a;
			continue;
		}
		b = r << 1 & 0xffff;
		if (ch < 0x3021) { row[y] = (u16)(r | b); continue; }
		a = ~(b << 1 & r) & 0xffff;
		row[y] = (u16)(((a >> 1 | 0x8000) & b) | r);
	}
}

/* one character in all four planes at dot x, line y; the screen bank selected now */
static void draw1(int x, int y, u16 ch, int latin, int kanji, int colour)
{
	u16 row[16];
	int i, k, p;
	if (ch == ' ' || ch == 0x2121 || x < 0) return;
	glyph(ch, latin, kanji, row);
	for (p = 0; p < 4; p++) for (i = 0; i < 16; i++) {
		uint32_t m = (uint32_t)row[i] << 8 >> (x & 7);
		int at = (y + i) * 80 + (x >> 3);
		for (k = 0; k < 3; k++, at++) {
			u8 b = (u8)(m >> (16 - 8 * k));
			if (b && (x >> 3) + k < 80 && at < 0x8000) {
				u8 v = b3_dots(p, (u16)at);
				b3_put_dots(p, (u16)at, colour >> p & 1 ? v | b : v & ~b);
			}
		}
	}
}

/* a line; both screen banks unless the game says it draws in one only ([30A0]) */
static void drawline(const CELL *c, int n, int x, int y, int latin, int kanji)
{
	const u16 ss = b3_get(B3_SS);
	const u8 bank = text_rb(ss, 0x3136) & 1;
	int pass, i, at;
	for (pass = 0; pass < 2; pass++) {
		if (pass) { if (named_word(ss, 0x30a0)) break; b3_draw_page(bank ^ 1); }
		for (i = 0, at = x; i < n; i++) {
			draw1(at, y, c[i].ch, latin, kanji, c[i].colour);
			at += c[i].ch < 0x100 ? latin : kanji;
		}
	}
	if (pass == 2) b3_draw_page(bank);
}

/* letter width for a text of w8 dots in 8 dot letters (w6 in 6 dot letters) and the given room */
static int face(const ENTRY *e, int w8, int w6, int room)
{
	int f = e->face == 'n' ? 6 : e->face == 'f' || w8 <= room ? 8 : 6;
	if ((f == 6 ? w6 : w8) > room) count[2]++;
	return f;
}
static int indent(const ENTRY *e, int w, int room)
{
	if (w >= room) return 0;
	return e->align == 'c' ? (room - w) / 2 : e->align == 'r' ? room - w : 0;
}

static int getstr(u16 seg, u16 off, u8 *b, int stop)      /* bytes up to one below stop */
{
	int n = 0;
	while (n < MAXKEY && (b[n] = text_rb(seg, (u16)(off + n))) >= stop) n++;
	return n;
}

/* ---- print: hooked at the loop that takes the next character, behind the original's preparations ---- */
typedef struct { const char *name; uint32_t at; u16 leave, colour; char seg; const char *known; u8 kanji; u16 blank0; } PRINT;
static const PRINT print[] = {
	{ "uty print",  PROG + 0x1ce0, 0x1e85, 0x6eac, 'd', "5udfgUsSzo", 16, 0x6ecf },
	{ "main print", PROG + 0x211a, 0x22d1, 0x825e, 'd', "8udfgUsSzlo", 16, 0x82bb },
	{ "main half",  PROG + 0x402c, 0x40d0, 0x825e, 'd', "8ul",  8, 0x82bb },
	{ "demo print", PROG + 0x156f, 0x1726, 0x640e, 'd', "8udfgUsSzol", 16, 0x643d },
	{ "demo print2",PROG + 0xded7, 0xe071, 0x640e, 'c', "9udlfgUsSz", 16, 0x643d },
};

/* a name in corner or angle brackets (speakers in talk windows): found by the bare name, too */
static ENTRY *named(const u8 *key, int n)
{
	static ENTRY made;
	static u8 text[256];
	const ENTRY *e;
	int i;
	if (n < 5 || key[0] != 0x81 || (key[1] != 0x79 && key[1] != 0x71) || key[n - 2] != 0x81 || key[n - 1] != key[1] + 1
		|| lookup(table, key, n)) return NULL;
	e = lookup(table, key + 2, n - 4);
	if (e) made = *e;
	else {                                                    /* a name out of an English text */
		for (i = 2; i < n - 2; i++) if (key[i] < 0x20 || key[i] >= 0x7f) return NULL;
		memset(&made, 0, sizeof(made));
		made.text = (u8 *)key + 2; made.len = n - 4;
		e = &made;
	}
	made.len = e->len > 250 ? 250 : e->len;
	text[0] = key[1] == 0x79 ? '[' : '<';
	memcpy(text + 1, e->text, made.len);
	text[++made.len] = key[1] == 0x79 ? ']' : '>'; made.len++;
	made.text = text;
	count[0]++;
	return &made;
}

/* The English of the string at seg:si, if there is one: drawn at *di (behind it afterwards), *bx past its arguments. */
static int replace(const PRINT *p, u16 seg, u16 ds, u16 si, u16 *di, u16 *bx)
{
	static LINE en, jp;
	const u8 colour = text_rb(ds, p->colour);
	u8 key[MAXKEY];
	int n, i, room, latin, w, lines = 0;
	u16 args, a2;
	ENTRY *e;
	n = getstr(seg, si, key, p->seg == 'c' ? 1 : 0x18);
	e = named(key, n);
	for (i = 0; !e && i < n && key[i] >= 0x18 && key[i] < 0x20; i++) e = lookup(table, key + i + 1, n - i - 1); /* key without the colour */
	if (e && i) count[0]++;
	if (!e) e = find(key, n, p->name);
	if (!e) return 0;
	args = a2 = *bx;
	jp.n = en.n = 0;
	jp.colour = en.colour = colour;
	format(&jp, key, n, p->known, p->blank0, seg, ds, &args, 0, 0);
	for (i = 0; i < n && key[i] >= 0x18 && key[i] < 0x20; i++) en.colour = key[i] - 0x18;
	format(&en, e->text, e->len, p->known, p->blank0, seg, ds, &a2, 0, 1);
	room = e->room ? e->room * 8 : width(&jp, 8, p->kanji);
	latin = face(e, width(&en, 8, p->kanji), width(&en, 6, p->kanji), room);
	w = width(&en, latin, p->kanji);
	tell(p->name, key, n, latin, w, room, *di);
	for (n = i = 0; n <= en.n; n++) {                         /* n: end of a line, i: its start */
		if (n < en.n && en.c[n].ch != 1) continue;
		{
			LINE one = { n - i, 0, {{0, 0}} };
			memcpy(one.c, en.c + i, (n - i) * sizeof(CELL));
			drawline(one.c, one.n, *di % 80 * 8 + indent(e, width(&one, latin, p->kanji), room), *di / 80 + 16 * lines, latin, p->kanji);
		}
		i = n + 1; lines++;
	}
	i = indent(e, w, room);
	text_wb(ds, p->colour, (u8)jp.colour);
	*bx = args;
	*di = (u16)(*di + (i + w + 7) / 8);
	return 1;
}
/* the same for MAIN's print routines in C++ (narrow: 400B, else 20F9); 0 = no English for it, or switched off */
int b3_text_print(int narrow, unsigned short ds, unsigned short text, unsigned short *place, unsigned short *arguments)
{
	return on ? replace(&print[narrow ? 2 : 1], ds, ds, text, place, arguments) : 0;
}

/* ---- running text: dialogue, message window, narration ----
 * The key is the whole text with its control codes, up to (without) the code that ends it; the English
 * carries the same codes.  The original goes on doing all the work (typing, waiting, paging, flags,
 * jumps); at the place where it takes its next byte it is handed the bytes of the English one by one,
 * and line feeds where words would not fit.  Operands of codes are put into a small buffer, SI points
 * there meanwhile.  The place reached is kept in emulated memory (vectors of the unused interrupts
 * FA..FD), so it is saved and loaded with a state. */
typedef struct {
	const char *name;
	uint32_t at;                         /* where the next byte is taken */
	char seg;                            /* text in 'c' CS or 'd' DS */
	u16 ctl, chr;                        /* continue here with a control code / a character in AL */
	u16 slot, buffer;                    /* state at 0000:slot (8 bytes); operands at seg:buffer */
	const char *codes;                   /* code, number of operand bytes ('s' = string), ... */
	u16 col, line, line2;                /* column byte at SS:col, or 0: DI - DS:[line] - DS:[line2] */
	int cols, lines;                     /* lines on a page, 0 = 8 dot letters only */
} RUN;
static const RUN run[] = {
	{ "talk",    PROG + 0x4201, 'c', 0x42dd, 0x4209, 0x3f0, 0xae80, "\2" "0\3" "0\4" "0\5" "2\6" "2\7" "2\x8" "0\x9" "2\xa" "1\xb" "s\xd" "0\x13" "2\x14" "2\x15" "2\x16" "2\x17" "2",
	  0x826f, 0, 0, 32, 4 },
	{ "message", PROG + 0x24aa, 'd', 0x24fd, 0x24af, 0x3e8, 0x0100, "\2" "0\3" "0\4" "0\5" "2\6" "2\7" "2\xd" "0\x13" "2\x14" "2\x15" "2\x16" "2\x17" "2",
	  0x8265, 0, 0, 38, 2 },
	{ "narration", PROG + 0x49ad, 'd', 0x4a2d, 0x49b0, 0x3f0, 0, "\xd" "0",
	  0, 0x8278, 0x827a, 40, 0 },
	{ "film text", PROG + 0x19fc, 'c', 0x1a5b, 0x19ff, 0x3f0, 0xff80, "\3" "0\4" "0\5" "2\x8" "1\xd" "0",
	  0, 0x76ce, 0, 42, 0 },
};
#define TALK (&run[0])
#define MESSAGE (&run[1])
enum { MODE = 0, DOT = 1, KEY = 2, POS = 4, NEXT = 6 };
/* MODE B6h / B8h: feeding with 6 / 8 dot letters, +1: the last byte was a character; DOT: x behind it (6 dots);
 * KEY: address of the Japanese text; POS: next byte of the English; NEXT: SI expected at the next call */

static int mode(const RUN *r)
{
	int m = text_rb(0, r->slot);
	return m == 0xb6 || m == 0xb7 || m == 0xb8 || m == 0xb9 ? m : 0;
}

/* length of the token at s (n bytes left): -1 = ends the text */
static int token(const RUN *r, const u8 *s, int n, int japanese)
{
	const char *c;
	int k;
	if (*s >= 0x20) return japanese && lead(*s) && n > 1 ? 2 : 1;
	if (*s >= 0x18) return 1;
	for (c = r->codes; *c && (u8)*c != *s; c += 2) {}
	if (!*c) return -1;
	if (c[1] != 's') return 1 + c[1] - '0';
	for (k = 1; k < n && s[k]; k++) {}
	return k + 1;
}

/* the longest text of the table that starts at seg:off and ends where a code or character ends */
static const ENTRY *match(const RUN *r, u16 seg, u16 off, int first)
{
	static u8 b[MAXKEY + 8];
	static short end[MAXKEY + 1];
	int n, k, ends = 0, at = 0;
	const ENTRY *e;
	for (n = 0; n < MAXKEY; n++) b[n] = text_rb(seg, (u16)(off + n));
	while (at < MAXKEY - 2 && (k = token(r, b + at, MAXKEY - at, 1)) > 0 && at + k <= MAXKEY) end[ends++] = (short)(at += k);
	for (k = ends; k-- > 0;) if ((e = lookup(table, b, end[k])) != NULL || (nblanks && (e = filled(b, end[k])) != NULL)) return e;
	if (first && ends) find(b, end[ends - 1], r->name);       /* only to count and report it */
	return NULL;
}

/* width in letters of the word at t, colours do not count */
static int word(const u8 *t, const u8 *end)
{
	int n = 0;
	for (; t < end && *t != ' ' && (*t > ' ' || (*t >= 0x18 && *t < 0x20)); t++) n += *t > ' ';
	return n;
}

/* 0: the character at t fits at dot x; 1: line feed before it; 2: line feed in place of this blank */
static int breaks(const u8 *t, const u8 *end, int x, int latin, int room)
{
	int w;
	if (*t != ' ') return x + latin > room;
	w = word(t + 1, end) * latin;
	return x + latin > room || (x && w && x + latin + w > room && w <= room) ? 2 : 0;
}

/* most lines between two pauses or clearings */
static int layout(const RUN *r, const ENTRY *e, int latin, int x)
{
	const u8 *t = e->text, *end = t + e->len;
	int lines = 1, most = 1, k;
	while (t < end) {
		if (*t >= 0x20) {
			k = breaks(t, end, x, latin, r->cols * 8);
			if (k) { lines++; x = 0; }
			if (k != 1) { t++; x += k ? 0 : latin; }
		} else {
			if (*t == 2 || *t == 0x0d) { lines++; x = 0; }
			if (*t == 3 || *t == 8 || *t == 0x0a || *t == 0x0b) { lines = 1; if (*t != 8) x = 0; }
			k = token(r, t, (int)(end - t), 0);
			t += k > 0 ? k : 1;
		}
		if (lines > most) most = lines;
	}
	return most;
}

/* The next byte of the text at seg:*text. 0: the original's own, at *text (which may have moved on); else *letter is the English one */
static u16 last;                         /* where the last text began or ended */
static int feed(const RUN *r, u16 seg, u16 ds, u16 ss, u16 *text, u8 *letter, u16 place)
{
	const u16 si = *text;
	const u8 *t, *end;
	const ENTRY *e;
	int m = mode(r), x, latin, k, c;
	u16 pos, key;
	pos = named_word(0, (u16)(r->slot + POS));
	if (m && si != named_word(0, (u16)(r->slot + NEXT))) {
		/* a flag code skipped the three bytes behind it, or a jump to another text */
		if (r->buffer && si == (u16)(r->buffer + 5) && named_word(0, (u16)(r->slot + NEXT)) == (u16)(r->buffer + 2)) pos += 3;
		else m = 0;
	}
	x = (r->col ? text_rb(ss, r->col) : (place - named_word(ds, r->line) - (r->line2 ? named_word(ds, r->line2) : 0)) & 0xff) * 8;
	key = m ? named_word(0, (u16)(r->slot + KEY)) : si;
	e = match(r, seg, key, !m && (u16)(si - last - 1) > 40);
	if (!m) {
		last = si;
		if (!e) { text_wb(0, r->slot, 0); return 0; }
		count[0]++;
		m = 0xb8; pos = 0;
		if (r->lines && e->face != 'f' && (e->face == 'n' || (r != TALK && layout(r, e, 8, x) > r->lines))) { /* dialogue pages by itself */
			m = 0xb6;
			if (r == MESSAGE && layout(r, e, 6, x) > r->lines) count[2]++; /* scrolls away unread */
		}
		text_ww(0, (u16)(r->slot + KEY), si);
		tell(r->name, e->key, e->nkey, m & 14, layout(r, e, m & 14, x), r->lines, si);
	}
	if (!e) { text_wb(0, r->slot, 0); return 0; }
	latin = m & 0xe;
	if (m == 0xb7) { x = text_rb(0, (u16)(r->slot + DOT)); text_wb(ss, r->col, (u8)((x + 7) / 8)); }
	t = e->text + pos; end = e->text + e->len;
	if (t >= end) {                                           /* the original goes on behind the Japanese */
		text_wb(0, r->slot, 0);
		if (e->nkey > 2 && e->key[e->nkey - 3] == 6) {        /* which jumped to a common ending: the English has all */
			*letter = 0;
			return 1;
		}
		*text = last = (u16)(key + e->nkey);
		return 0;
	}
	c = *t;
	k = 0;
	if (c >= 0x20) {
		int b = breaks(t, end, x, latin, r->cols * 8);
		if (b) { c = 0x0d; if (b == 2) pos++; }
	} else {
		k = token(r, t, (int)(end - t), 0) - 1;
		if (k < 0) { text_wb(0, r->slot, 0); return 0; }
		pos += (u16)(k + 1);
	}
	*text = key;
	text_ww(0, (u16)(r->slot + NEXT), key);
	if (k > 0 && r->buffer) {
		int i;
		for (i = 0; i < k + 3 && i < 100; i++) text_wb(seg, (u16)(r->buffer + i), t + 1 + i < end ? t[1 + i] : 0);
		*text = r->buffer;
		text_ww(0, (u16)(r->slot + NEXT), (u16)(r->buffer + k));
	}
	*letter = (u8)c;
	text_wb(0, r->slot, (u8)(0xb0 | latin | (c >= 0x20)));
	if (c >= 0x20) { pos++; text_wb(0, (u16)(r->slot + DOT), (u8)(x + latin)); }
	text_ww(0, (u16)(r->slot + POS), pos);
	return 1;
}

/* 6 dot letters are drawn here */
static int narrow(const RUN *r, u16 ss, u16 place, u8 letter)
{
	const int at = place - text_rb(ss, r->col), x = at % 80 * 8 + text_rb(0, (u16)(r->slot + DOT)) - 6;
	CELL c;
	if (mode(r) != 0xb7) return 0;
	c.ch = letter;
	c.colour = text_rb(ss, 0x825e);
	if (r == TALK) draw1(x, at / 80, c.ch, 6, 16, c.colour);  /* in the current bank only */
	else drawline(&c, 1, x, at / 80, 6, 16);
	return 1;
}
/* for MAIN's running texts in C++ */
int b3_text_letter(int what, unsigned short cs, unsigned short ds, unsigned short *text, unsigned char *letter, unsigned short place)
{
	return on ? feed(&run[what], run[what].seg == 'c' ? cs : ds, ds, ds, text, letter, place) : 0;
}
int b3_text_narrow(int what, unsigned short ds, unsigned short place, unsigned char letter) { return on ? narrow(&run[what], ds, place, letter) : 0; }
int b3_text_last(int set) { if (set >= 0) last = (u16)set; return last; }
int b3_text_fed(int what) { return on && mode(&run[what]) & 1; }

/* a line into a one plane picture of the given pitch in main memory */
static int tobitmap(const ENTRY *e, u16 seg, u16 off, int pitch, int room, int clip)
{
	static LINE l;
	u16 none = 0, row[16];
	int latin, i, x, w, y, k;
	l.n = l.colour = 0;
	format(&l, e->text, e->len, "0", 0, 0, 0, &none, 4, 1);
	latin = face(e, width(&l, 8, 16), width(&l, 6, 16), room);
	w = width(&l, latin, 16);
	x = indent(e, w, room);
	tell("film", e->key, e->nkey, latin, w, room, off);
	for (i = 0; i < l.n; i++) {
		int wide = l.c[i].ch < 0x100 ? latin : 16;
		if (x + wide > clip) break;
		glyph(l.c[i].ch, latin, 16, row);
		for (y = 0; y < 16; y++) for (k = 0; k < 3; k++) {
			u8 b = (u8)((uint32_t)row[y] << 8 >> (x & 7) >> (16 - 8 * k));
			u16 at = (u16)(off + y * pitch + (x >> 3) + k);
			if (b) text_wb(seg, at, text_rb(seg, at) | b);
		}
		x += wide;
	}
	return (x + 7) / 8;
}

/* opening scroll: line at ds:*text, place in the picture at [2FD0]; *text goes behind it, *columns = columns used */
static int scroll(u16 ds, u16 *text, u16 place, u16 *columns)
{
	u8 key[MAXKEY];
	const int len = getstr(ds, *text, key, 0x20);
	int n;
	ENTRY *e = find(key, len, "scroll");
	if (!e) return 0;
	for (n = 0; n < 16 * 78; n++) text_wb(named_word(ds, 0x2fd0), (u16)(place + n / 78 * 80 + n % 78), 0);  /* the picture is a ring: old lines are still in it */
	n = tobitmap(e, named_word(ds, 0x2fd0), place, 80, (e->room ? e->room : 78) * 8, 78 * 8);
	*columns = (u16)((n + 1) & ~1);      /* the scroll copies whole words */
	*text = (u16)(*text + len + 1);
	return 1;
}
/* film subtitles: line at ds:text, into the 40 x 16 byte picture at ds:F100 */
static int subtitle(u16 ds, u16 text)
{
	u8 key[MAXKEY];
	int i;
	ENTRY *e = find(key, getstr(ds, text, key, 0x20), "subtitle");
	if (!e) return 0;
	for (i = 0; i < 0x500; i++) text_wb(ds, (u16)(0xf100 + i), 0);
	tobitmap(e, ds, 0xf100, 38, (e->room ? e->room : 38) * 8, 38 * 8);
	return 1;
}
/* text layer: string at ds:si, dx: row, column * 100h.  Text keeps the original's frame characters (86A5) */
static int box(u16 ds, u16 si, u16 dx)
{
	u8 key[MAXKEY];
	int n = getstr(ds, si, key, 1), a = 0, z = n, room, len, i;
	u8 drive = 0, disk = 0, c;
	u16 at = (u16)((dx & 0xff) * 160 + (dx >> 8) * 2);
	ENTRY *e;
	if (n >= 4 && key[0] == 0x86 && key[1] == 0xa5 && key[n - 2] == 0x86 && key[n - 1] == 0xa5) { a = 2; z = n - 2; }
	e = lookup(table, key + a, z - a);                        /* without or with the frame */
	if (!e) e = lookup(table, key, n);
	for (i = a; !e && i < z - 1; i++) {                       /* the game puts in drive and disk: known as A and 1 */
		if (key[i] != 0x82) { i += lead(key[i]); continue; }
		i++;
		if (key[i] == 0x60 || key[i] == 0x61) { drive = (u8)(key[i] - 0x60 + 'A'); key[i] = 0x60; }
		else if (key[i] >= 0x4f && key[i] <= 0x58) { disk = (u8)(key[i] - 0x4f + '0'); key[i] = 0x50; }
	}
	if (!e && drive + disk && !(e = lookup(table, key + a, z - a))) e = lookup(table, key, n);
	if (e) count[0]++;
	else {
		getstr(ds, si, key, 1);
		find(key, n, "system");
		return 0;
	}
	room = z - a;
	len = e->len;
	tell("system", key, n, 8, len, room, at);
	if (len > room) { len = room; count[2]++; }
	at += (u16)(a * 2);
	for (i = 0; i < room; i++) b3_text_cell((u16)(at / 2 + i), ' ');
	at += (u16)((e->align == 'r' ? room - len : e->align == 'c' ? (room - len) / 2 : 0) * 2);
	for (i = 0; i < len; i++) {
		c = e->text[i];
		if (c == '$' && drive) c = drive;                     /* place of the drive letter */
		if (c == '#' && disk) c = disk;                       /* place of the disk number */
		b3_text_cell((u16)(at / 2 + i), c);
	}
	return n + 1;
}
/* for the films, the title menu and the disk box in C++ */
int b3_text_film(int what, unsigned short cs, unsigned short ds, unsigned short text, unsigned short *place, unsigned short *arguments)
{
	const PRINT *p = &print[what == 0 ? 0 : what == 1 ? 3 : 4];
	return on ? replace(p, p->seg == 'c' ? cs : ds, ds, text, place, arguments) : 0;
}
int b3_text_scroll(unsigned short ds, unsigned short *text, unsigned short place, unsigned short *columns) { return on ? scroll(ds, text, place, columns) : 0; }
int b3_text_subtitle(unsigned short ds, unsigned short text) { return on ? subtitle(ds, text) : 0; }
int b3_text_box(unsigned short ds, unsigned short text, int row, int column) { return on ? box(ds, text, (u16)(row | column << 8)) : 0; }

/* ---- set up ---- */
void b3_text_on(int now) { on = now; }

static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : (c |= 32) >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }

/* {0A 03} = bytes in hex, \n \cN \\ \{, typographic UTF-8 characters to ASCII; other bytes are refused.
 * Returns the length, -1 = error */
static int plain(char *s)
{
	static const struct { const char *from, *to; } t[] = {
		{"\xe2\x80\x98","'"},{"\xe2\x80\x99","'"},{"\xe2\x80\x9c","\""},{"\xe2\x80\x9d","\""},
		{"\xe2\x80\xa6","..."},{"\xe2\x80\x93","-"},{"\xe2\x80\x94","--"},{"\xc3\xa9","e"} };
	char *d = s, *begin = s;
	size_t i;
	while (*s) {
		if (*s == '{') {
			for (s++; *s && *s != '}'; s += 2) {
				if (*s == ' ') { s--; continue; }
				if (hexval(s[0]) < 0 || hexval(s[1]) < 0) return -1;
				*d++ = (char)(hexval(s[0]) << 4 | hexval(s[1]));
			}
			if (!*s++) return -1;
			continue;
		}
		if (*s == '\\' && s[1] == 'n') { *d++ = '\r'; s += 2; continue; }
		if (*s == '\\' && s[1] == 'c' && s[2] >= '0' && s[2] <= '7') { *d++ = (char)(0x18 + s[2] - '0'); s += 3; continue; }
		if (*s == '\\' && (s[1] == '\\' || s[1] == '{')) s++;
		if (!((u8)*s & 0x80)) { *d++ = *s++; continue; }
		for (i = 0; i < sizeof(t) / sizeof(*t) && strncmp(s, t[i].from, strlen(t[i].from)); i++) {}
		if (i == sizeof(t) / sizeof(*t)) return -1;
		s += strlen(t[i].from);
		memcpy(d, t[i].to, strlen(t[i].to)); d += strlen(t[i].to);
	}
	*d = 0;
	return (int)(d - begin);
}

/* names are padded with blanks to a fixed length, but talk windows show them without: make both known */
static void trimmed(void)
{
	int i, a, z;
	for (i = 0; i < NHASH; i++) {
		ENTRY *e, *n;
		for (e = table[i]; e; e = e->next) {
			const u8 *k = e->key;
			for (a = 0; a < e->nkey;) if (k[a] == ' ') a++; else if (k[a] == 0x81 && k[a + 1] == 0x40) a += 2; else break;
			for (z = e->nkey; z > a;) if (k[z - 1] == ' ') z--; else if (z - a > 1 && k[z - 2] == 0x81 && k[z - 1] == 0x40) z -= 2; else break;
			if (z - a == e->nkey || z - a < 2 || lookup(table, k + a, z - a)) continue;
			n = add(table, k + a, z - a);
			for (a = 0; a < e->len && e->text[a] == ' '; a++) {}
			for (z = e->len; z > a && e->text[z - 1] == ' '; z--) {}
			n->len = z - a;
			n->text = malloc(n->len + 1); memcpy(n->text, e->text + a, n->len); n->text[n->len] = 0;
		}
	}
}

int b3_text_load(const char *file)
{
	FILE *f = fopen(file, "rb");
	static char line[8192];
	int n = 0;
	if (!f) return -1;
	clear(table); clear(seen);
	while (nblanks) { ENTRY *e = blanks[--nblanks]; free(e->key); free(e->text); free((void *)e->fields); free(e); }
	memset(count, 0, sizeof(count));
	while (fgets(line, sizeof(line), f)) {
		char *text, *opt, *p = line;
		u8 key[MAXKEY];
		int k = 0, len, elen;
		ENTRY *e;
		line[strcspn(line, "\r\n")] = 0;
		if (!strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
		if (!*p || *p == '#') continue;
		text = strchr(p, '\t');
		if (text) {
			*text++ = 0;
			for (; hexval(p[0]) >= 0 && hexval(p[1]) >= 0 && k < MAXKEY; p += 2) key[k++] = (u8)(hexval(p[0]) << 4 | hexval(p[1]));
		}
		if (!text || *p || !k) { count[3]++; continue; }
		opt = strchr(text, '\t');
		if (opt) *opt++ = 0;
		if (!*text) continue;            /* not translated yet */
		if ((elen = plain(text)) < 0) { count[3]++; continue; }
		if (opt && (p = strstr(opt, "v=")) != NULL) {   /* filled in by the game: not in the table itself */
			if (nblanks == sizeof(blanks) / sizeof(*blanks)) { count[3]++; continue; }
			e = blanks[nblanks++] = calloc(1, sizeof(ENTRY)); n++;
			e->key = malloc(k); memcpy(e->key, key, k); e->nkey = k;
			len = (int)strcspn(p + 2, " \t");
			e->fields = calloc(1, len + 1); memcpy((char *)e->fields, p + 2, len);
		} else {
			e = lookup(table, key, k);
			if (!e) { e = add(table, key, k); n++; }
		}
		free(e->text);
		e->text = malloc(elen + 1); memcpy(e->text, text, elen + 1); e->len = elen;
		e->room = 0; e->align = e->face = 0;
		for (opt = opt ? strtok(opt, " \t") : NULL; opt; opt = strtok(NULL, " \t")) {
			if (!strncmp(opt, "w=", 2)) e->room = atoi(opt + 2);
			else if (!strcmp(opt, "c") || !strcmp(opt, "r")) e->align = *opt;
			else if (!strcmp(opt, "n") || !strcmp(opt, "f")) e->face = *opt;
			else if (strncmp(opt, "v=", 2)) break;   /* anything else is a remark */
		}
	}
	fclose(f);
	trimmed();
	b3_text_on(1);
	return n;
}

void b3_text_log(const char *file)
{
	if (missing) fclose(missing);
	missing = file ? fopen(file, "ab") : NULL;
	clear(seen);
}

unsigned b3_text_count(int what)
{
	return what >= 0 && what < 4 ? count[what] : 0;
}
