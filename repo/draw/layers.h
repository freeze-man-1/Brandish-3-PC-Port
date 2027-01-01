// Only for a front end that draws the dungeon itself (built with B3_LAYERS; the port is not): which dots on the two pages
// belong to the view of the dungeon and which to windows, texts and pictures above it, and who has been drawn in the view.
#pragma once
#ifdef B3_LAYERS
#include <cstdint>
namespace layers {
enum Writes : std::uint8_t { Windows, Field, Nowhere };        // what is being written to the screen now; Nowhere: the pointer, which the front end draws
struct Sprite { std::uint16_t record, picture; std::uint8_t y, x, mode, lifted; };           // in the order of drawing; mode as in dungeon.cpp
inline std::uint8_t writes = Windows, marks[2][0x8000], field[2][4][0x8000];                 // for each page: dots that are no field; the field alone
inline Sprite sprites[256];
inline int spriteCount = 0;
inline void (*sent)(int page) = nullptr;                       // a new view is complete on this page
inline int (*ownPointer)() = nullptr;                         // title menu and films: their pointer is a part of the picture
struct Popup { int x = 0, y = 0, wide = 0, high = 0, answerX = 0, answerY = 0; };      // the middle of the first answer; the second is AnswerStep below
constexpr int AnswerStep = 0x11;
enum class Room : std::uint8_t { Shop, Healer, Prizes };
inline void (*locked)() = nullptr;                             // the hero has just been told that what is before him is locked
inline void (*looked)() = nullptr;                             // he has just looked at the square before him
inline bool (*covered)(int x, int y) = nullptr;               // is this place of the game's panel out of sight? Then it answers to nothing
inline int (*stocked)(int shop, std::uint8_t *goods, int count) = nullptr;     // what a shop has is on its shelf, four bytes each: how many there are now
inline bool wholeMap = false;                                  // the screen with the whole map is open
inline bool carrying = false;                                  // one of the hero's things is in his hand
inline bool room = false;                                      // a shop, the healer or the counter for prizes is open
inline Room roomKind = Room::Shop;                             // which of them
inline int speaker = 0;                                        // 1: a portrait and what it says stand where the view was, 2: they are leaving
inline std::uint16_t shelf = 0;                               // the thing there that the pointer is on, 0: none
struct Slide { int top = 0, lines = 0, frames = 0; bool down = false; unsigned number = 0; };     // the shelf has moved on by one thing: where, for how many pictures it is to slide, counted up
constexpr int SlideLeft = 16, SlideWide = 112, SlideStep = 32; // in dots
inline bool smoothShelf = false;                               // one thing for each click, and it slides
inline int shelfWheel = 0;                                     // turns of the mouse wheel that wait, down is positive
inline Slide slide;
inline Popup popup;                                             // a question near the pointer: it may lie beside the view
struct As { std::uint8_t was = writes; explicit As(Writes w) { writes = w; } ~As() { writes = was; } };
inline void add(Sprite s) { if (spriteCount < 256) sprites[spriteCount++] = s; }
}
#define B3_WRITES_AS(what) const layers::As writesAs(layers::what)
#define B3_POPUP(...) layers::popup = {__VA_ARGS__}
#define B3_WHOLE_MAP(open) layers::wholeMap = open
#define B3_CARRYING(now) layers::carrying = now
#define B3_ROOM(open) layers::room = open, layers::shelf = 0
#define B3_ROOM_KIND(kind) layers::roomKind = layers::Room::kind
#define B3_SHELF(slot) layers::shelf = slot
#define B3_SPEAKER(state) layers::speaker = state
#define B3_STOCKED(shop, goods, count) (layers::stocked ? layers::stocked(shop, goods, count) : (count))
#define B3_LOCKED if (layers::locked) layers::locked()
#define B3_LOOKED if (layers::looked) layers::looked()
#define B3_COVERED(x, y) (layers::covered && layers::covered(x, y))
#define B3_WRITES_POINTER const layers::As writesAs(layers::ownPointer && layers::ownPointer() ? layers::Windows : layers::Nowhere)
#else
#define B3_WRITES_AS(what)
#define B3_WRITES_POINTER
#define B3_POPUP(...)
#define B3_STOCKED(shop, goods, count) (count)
#define B3_LOCKED
#define B3_LOOKED
#define B3_COVERED(x, y) false
#define B3_CARRYING(now)
#define B3_ROOM(open)
#define B3_ROOM_KIND(kind)
#define B3_SHELF(slot)
#define B3_SPEAKER(state)
#define B3_WHOLE_MAP(open)
#endif
