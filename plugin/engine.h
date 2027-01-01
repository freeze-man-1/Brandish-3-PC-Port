// The whole game (repo/: rules, drawing, talks, shops, films, sound, files) as one object without a window. Knows nothing of Godot.
// There is one game in a program, as its parts keep their state in one place.
#pragma once
#include <cstdint>
#include <array>
#include <string>
#include <vector>
namespace pc98 { class Files; }

namespace engine {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
constexpr int Width = 640, Height = 400;
constexpr double FramesPerSecond = 56.4229;
constexpr int SoundRate = 44100;

struct Sprite { int who, picture, x, y, mode, lifted; };      // who: 0 a thing on the ground, else the same number for the same creature

// What there is to see in the dungeon at one step of the game.
struct View {
    int map = 0, x = 0, y = 0, facing = 0, step = 0;           // the hero's place in steps, four to a square
    int border = 0;                                            // the picture around the map
    bool weather = false;
    u8 ground[1024]{};                                         // column by column
    std::vector<Sprite> sprites;                               // in the order in which they are drawn
};


// folder: with "game" (gamefolder.h) and "saves". Empty: all is well, else what is wrong.
// mods: the folder with the player's changes to the game, see ../repo/mods
std::string start(const std::string &folder, const std::string &font, const std::string &texts, const std::string &music, const std::string &mods);
void frame();                                                  // 1 / FramesPerSecond of the game
void key(int code, bool down);                                 // PC-98 key code
void mouse(int x, int y, bool left, bool right);
void gamePointer(int &x, int &y);                              // where the game has it
std::vector<std::int16_t> &sound();                            // what is to be heard; the reader empties it

bool newView();                                                // has there been a step since last asked?
const View &view();
extern unsigned landVersion, spriteVersion, coloursVersion, windowsVersion, pointerVersion, weatherVersion;   // counted up when the pictures below have changed

// colour numbers, one byte a dot: 0-15, +16 nothing there, +32 part of a wall
constexpr int LandWidth = 1024, LandHeight = 2048;             // 16 x 16 pictures of 64 x 128: what rises above the square, then the square
constexpr int SpriteWidth = 2048, SpriteHeight = 1024;         // 32 x 16 pictures of 64 x 64
const std::vector<u8> &land();
const std::vector<u8> &sprites();
const std::vector<u8> &darkTile();                             // 16 x 16
const std::vector<u8> &weather();                              // 320 x 320
const float *colours();                                        // 16 times red, green, blue
bool shelfWheel(int lines);                                   // the mouse wheel in a shop, down is positive; false: nothing there to move
const std::vector<u8> &windows();                              // RGBA, 640 x 400: all that is not the view of the dungeon
const std::vector<u8> &pointer();                              // RGBA, 32 x 16
float brightness();                        // how bright the floors of this map are drawn, 0 to 1: a desert by day, a cave at night
bool viewSeen();                           // is any of the dungeon to be seen between the windows?
bool pointerShown();
void coverPanel(bool on);                  // the wide view lies over the panel: windows() is kept up only where the dungeon is
int speaker();                             // 1: somebody's portrait and words stand where the view was, 2: they are leaving, 0: no
bool panelNeeded();                        // a screen is open that is worked with the panel: status, options, saving, a box
const std::vector<u8> *curtain();          // the pattern that the game draws over the view when it closes or opens it, RGBA, 16 x 16; null: it is open
void popup(int &x, int &y, int &wide, int &high);              // the question that is open, wide 0: none
int movieReach(int &x, int &y);           // how far a film's picture reaches from the middle of the screen; 0 = all is one colour, y then 1 if it is not black, -1 = no film runs. 2 = an ending
// What the hero sees in a view of so many steps with him at (heroX, heroY) in it, and one step more on each side: 255 seen, 0 dark.
void sight(int wide, int high, int heroX, int heroY, std::vector<u8> &to);

// floors.cpp: the floors of the game in progress, which lie in its own files, for the quick save
bool keepFloors(const std::string &saved, const pc98::Files &own);
bool bringFloors(const std::string &saved, pc98::Files &own);
int matchFloors(const pc98::Files &own);

// Where the game writes into its panel, in whole bytes of dots: messages; name and life of the creature hit last.
constexpr int TalkX = 168, TalkY = 360, TalkWide = 304, TalkHigh = 32, NameX = 512, NameY = 364, NameWide = 112, LifeY = 383, LifeHigh = 5;
// hud.cpp: what stands over the wide view: 0 life, magic and strengths, 1 the small map, 2 the things in use, 3 the creature hit last, 4 messages, 5 the hero on the map,
// 6 (not only there) signs on the screen with the whole map
struct HudPart { int x, y, wide, high; std::vector<u8> dots; unsigned version; };          // RGBA
constexpr int HudParts = 7;
void lookAtHud();                              // draws again what has changed of 0 to 5
bool lookAtWholeMap();                         // and of 6; false: that screen is not open
void hudTurn(float quarters);                  // where the hero looks, for the compass: 0 north, 1 east; in between while he turns
void startLocks(const std::string &file);       // what the hero has found locked, for the small map
const HudPart &hud(int part);

// mapbook.cpp: the big map over the whole screen with the player's own stamps, notes and paths; no frame() while it is open
enum class BookKey { Left, Right, Up, Down, Use, Erase, Note, NextTool, LastTool, Next, Last, Clear, Accept, Close };
void startBook(const std::string &file);
void followHero();                             // the trail of his steps
void forgetTrail();
void bookAllowed(bool playing);                // it opens only while he walks
void openBook();
void shutBook();
bool bookOpen();
bool bookWriting();                            // a note is being written: letters go to bookType()
void bookKey(BookKey, bool down, bool pad);
void bookType(int letter);
void bookStick(float x, float y);
void bookCross(int dx, int dy);                // the direction held on the pad's cross
void bookTime(float delta);
void bookMouse(int x, int y, bool left, bool right);
void bookWheel(int lines);
bool drawBook();                               // false: it looks as before
const std::vector<u8> &bookPicture();          // RGBA, 640 x 400

// bag.cpp: the bag over the wide view, quick slots, a sheet about the thing under the pointer, the harm that blows have done
void startBag(const std::string &file);
void bagForget();                              // another state of the machine is there
void bagAllowed(bool playing);
void bagFrame();                               // after each frame()
void openBag();                                // or shuts it
bool bagOpen();
void bagPointer(int x, int y);
bool bagClick(bool other, bool shift);                     // other: the right button. true: it was for the bag or the quick slots
bool bagButton(int button, bool down);         // PadButton; true: it was for the bag
bool quickSlot(int number, bool choose);       // from 0; choose: the thing under the pointer lies in it from now on
// heroes.cpp: another one of the four walks on
void wantHero(int number);                     // 0 to 3, as soon as the hero listens
void wantCostume(int hero, int form);          // 0: his own look, 4 to 10
void openHeroes();                             // or shuts it: the window with the four
bool heroesOpen();
void heroesAllowed(bool playing);
void heroesForget();                           // another state of the machine is there
void heroesFrame();
void heroesPointer(int x, int y);
bool heroesClick(bool other);                  // true: it was for the window
void heroesKey(int what);                      // 0 left, 1 right, 2 this one, 3 close, 4 costume, 5 to 8 one of them
bool heroesButton(int button, bool down);      // PadButton; true: it was for the window
int lookAtHeroes();                            // its version, -1: not to be seen
const HudPart &heroesPart();
const pc98::Files &gameFiles();                                // all of the game's own, as the import has taken them out
// page.cpp: the original's own screens with the hero's things
bool pageOpen();
bool pageButton(int button, bool down);        // PadButton; true: it was for the screen
bool pageSend(int x, int y);                   // what lies there goes where it belongs: worn, into the bag or the open box
void bagInstead();                             // closes the screen and opens the bag
void pageForget();                             // another state of the machine is there
void pageFrame(float &x, float &y, bool playing);          // may move the pointer
bool hiddenPanel(int x, int y);                // a place of the panel's bag, which the wide view covers
std::array<int, 3> lookAtBag();                // versions of the parts: the bag, the quick slots, the sheet; -1: not to be seen
const HudPart &bagPart(int part);
std::vector<int> takeHarms();                  // since last asked; five each: the creature's record, x, y, how much, 1: the hero himself
HudPart numberPicture(int number, bool toHero);

int volume(int music, int effects);
void english(bool on);
const char *whyEnded();                                       // when it cannot go on: the reason
bool ended();                                                  // the player chose to leave, or the game cannot go on
bool busy();                                                   // no saving now
bool underWay();                                               // the game is in the middle of a step (a film or the menu is none)
bool save(const std::string &file);
bool load(const std::string &file);
void finish();                                                 // the program ends: all that is to be saved gets written
std::string takeNote();                                        // something for the player to read, with a ! before it if it is bad news
u8 *data();                                                    // the game's data segment
std::uint8_t *place(unsigned at);               // the same by its old address, also if it is a variable of its own now
const u16 *picture();                                          // the game's own picture, for tests: RGB 565

// ---- controls.cpp: settings.ini, the menu, mods and the gamepad

int setting(const std::string &key);                           // -1: there is none of this name
void set(const std::string &key, int value);                   // and writes the file
extern unsigned settingsVersion;                               // counted up at each change
bool wantsFiles();                                             // chosen in the menu: the player wants to add some; asked once
void filesAdded();
constexpr int MostHeroKeys = 1 << 22;
std::uint32_t gameMark();                                      // of a randomized game (randomize.h), 0: a normal one
int heroKey();                                                 // whose notes and marks on the maps these are: the hero, and his game if it is a randomized one
void quickSave();                                              // as soon as the game allows it
void quickLoad();

void openMenu();                                               // no frame() while it is open
void shutMenu();
bool menuOpen();
void menuKey(int key, int times);                              // MenuKey of ../repo/port/menu.h
void menuPointer(int x, int y);
void menuClick(bool right);
void menuWheel(int lines);
bool drawMenu();                                               // false: it looks as before
const std::vector<u8> &menuPicture();                          // RGBA, 640 x 400, to be laid over the game

void padButton(int button, bool down);                         // PadButton of ../repo/port/pad.h
void padAxis(int axis, float value);                           // left stick x, y, right stick x, y, left and right trigger
void padLetGo();
void act(int what, bool down);                 // PadDo of ../repo/port/pad.h, for keys
// mapper.cpp: which button and which key does what
int keyDoes(int code);                         // a key of Godot: PadDo of ../repo/port/pad.h, 0: nothing of the player's own
void nameKey(int code, const std::string &label);              // what is written on it on this keyboard
bool wantsKey();                               // the next key pressed belongs to the page that gives them their work
void takeKey(int code);
void padNamed(const std::string &name, int vendor, int product);              // the gamepad in use, empty: none
void padMouse();                              // the mouse has moved
void padFrame(float &x, float &y, bool playing);               // before each frame(): moves the pointer; playing: no screen of the game is open
}
