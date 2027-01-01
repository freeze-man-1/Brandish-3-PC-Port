#include "dungeon.h"
#include "../repo/rules/ownfloor.h"
#include "../repo/rules/team.h"
#include "engine.h"
#include "gamefolder.h"
#include "controls.h"
#include "saves.h"
#include "mapper.h"
#include "../repo/draw/scratch.h"
#include "../repo/draw/layers.h"
#include "../repo/draw/places.h"
#include "../repo/draw/drawlive.h"
#include "../repo/films/live_films.h"
#include "../repo/machine/machine.h"
#include "../repo/machine/state.h"
#include "../repo/rules/live.h"
#include "../repo/sound/live_sound.h"
#include "../repo/system/system_live.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>

extern "C" {
extern uint8_t mem[];
int b3_text_load(const char *file); void b3_text_on(int on);
}

namespace engine {
namespace {
namespace at = draw::at;
using pc98::Machine;
constexpr std::uint32_t GameData = 0x1E190;
constexpr int ViewX = 160, ViewY = 16, ViewWide = 320;
constexpr int Hole = 16, Wall = 32, DarkNumber = 0x100;

std::string workFolder, fontFolder;
std::vector<std::int16_t> heard;
const u16 *shown;                                              // the machine's picture
View views[2], now;                                            // what each page shows; the one that is on the screen
int shownVersion = 0;
bool holes = true;                                             // in the windows, for the dungeon
bool sentYet[2], complete[2], fresh, translated;               // translated: there is a table of English texts
int viewPage = -1;                                             // the page `now` is from
// The pictures as they were when a page was made: in scenes the game changes them for the next page while this one is still on the screen.
struct Pictures {
    std::vector<u8> land = std::vector<u8>(LandWidth * LandHeight), sprites = std::vector<u8>(SpriteWidth * SpriteHeight), dark = std::vector<u8>(256), tilesSeen, shapesSeen, weather = std::vector<u8>(320 * 320), weatherSeen;
    u16 wallsSeen = 0, openLow[256]{}, wallHigh[256]{};        // for each picture of a square: 16 bits, column by column
    unsigned landVersion = 0, spriteVersion = 0, weatherVersion = 0;
} pictures[2];
unsigned lastVersion;
std::vector<u8> windowPicture(Width * Height * 4), pointerPicture(32 * 16 * 4);
bool panelGone() {                                             // the game has taken it away: a picture of its own is there, such as the title after the introduction
    for (int y = 0; y < Height; y += 3)
        for (int x = 0; x < ViewX - 16; x++) if (shown[y * Width + x]) return false;
    return true;
}
std::vector<u8> pointerSeen(256);
u8 paletteSeen[16][3];
float palette[48];
std::vector<u16> shownSeen(Width * Height);
u8 marksSeen[ViewWide * 40];
int pageSeen = -1;

u8 b(unsigned a) { return mem[GameData + a]; }
u16 w(unsigned a) { return u16(b(a) | b(a + 1) << 8); }
pc98::Files game;                                              // the game's files, all of them, from the start on

void run() {
    Machine &m = b3m_machine();
    m.frame();
    if (heard.size() < SoundRate * 2) heard.insert(heard.end(), m.heard.begin(), m.heard.end());
    m.heard.clear();
    shown = m.screen.pixels();
}

// ---- pictures out of the game's tiles

const u8 *segment(unsigned pointer) { return mem + std::uint32_t(w(pointer)) * 16; }
// One tile of 16 x 16 dots: 32 bytes for each plane.
void tile(const u8 *dots, u8 *to, int line, int extra, bool holes) {
    for (int y = 0; y < 16; y++, to += line)
        for (int side = 0; side < 2; side++) {
            const int i = y * 2 + side;
            const u8 p0 = dots[i], p1 = dots[i + 32], p2 = dots[i + 64], p3 = dots[i + 96];
            for (int k = 0; k < 8; k++) {
                const int s = 7 - k, n = (p0 >> s & 1) | (p1 >> s & 1) << 1 | (p2 >> s & 1) << 2 | (p3 >> s & 1) << 3;
                to[side * 8 + k] = u8((n == 15 && holes ? Hole : n) | extra);
            }
        }
}
void empty(u8 *to, int line) { for (int y = 0; y < 16; y++) std::memset(to + y * line, Hole, 16); }

constexpr std::uint32_t ShapesSize = 0x8000;
void lookForPictures(int page) {
    auto &[landPictures, spritePictures, dark, tilesSeen, shapesSeen, weather_, weatherSeen_, wallsSeen, openLow, wallHigh, landVersion, spriteVersion, weatherVersion_] = pictures[page];
    const u8 *const tiles = segment(at::TileSegment), *const shapes = segment(at::ShapeSegment);
    if (tiles + 0x8000 > mem + 0xA0000 || shapes + ShapesSize > mem + 0xA0000 || tiles == mem || shapes == mem) return;
    const std::size_t room = std::min<std::size_t>(0x1000, std::size_t((shapes > tiles ? shapes : mem + 0xA0000) - tiles) / 128);
    const u16 walls = state::now().course.wallsEnd;
    static std::vector<u8> changedTile;
    const bool all = tilesSeen.size() != room * 128 || walls != wallsSeen;
    if (all) { tilesSeen.assign(room * 128, 0); shapesSeen.assign(ShapesSize, 0); }
    changedTile.assign(room, all);
    bool any = all;
    const std::size_t block = 128 * 64;                        // tiles below 100 are made anew for each step
    for (std::size_t at = DarkNumber * 128; at < room * 128; at += block) {
        const std::size_t n = std::min(block, room * 128 - at);
        if (!all && !std::memcmp(&tilesSeen[at], tiles + at, n)) continue;
        for (std::size_t t = at; t < at + n; t += 128) if (all || std::memcmp(&tilesSeen[t], tiles + t, 128)) { std::memcpy(&tilesSeen[t], tiles + t, 128); changedTile[t / 128] = 1; any = true; }
    }
    if (!any && !std::memcmp(shapesSeen.data(), shapes, ShapesSize)) return;
    wallsSeen = walls;
    auto number = [&](std::uint32_t a) { return u16(shapes[a] | shapes[a + 1] << 8); };
    bool landNew = false, spritesNew = false;
    for (int p = 0; p < 256; p++) {
        const std::uint32_t from = std::uint32_t(p) * 64;
        bool changed = all || std::memcmp(&shapesSeen[from], shapes + from, 64);
        for (int i = 0; i < 32 && !changed; i++) { const u16 n = number(from + std::uint32_t(i) * 2); changed = n < room && changedTile[n]; }
        if (!changed) continue;
        landNew = true;
        openLow[p] = wallHigh[p] = 0;
        for (int column = 0; column < 4; column++)
            for (int row = 0; row < 4; row++)
                for (int low = 0; low < 2; low++) {
                    const u16 n = number(from + std::uint32_t(column * 16 + row * 2 + low * 8));
                    u8 *const to = &landPictures[std::size_t(((p >> 4) * 128 + low * 64 + row * 16) * LandWidth + (p & 15) * 64 + column * 16)];
                    const bool wall = n < walls;
                    if (low && !wall) openLow[p] |= u16(1 << (column * 4 + row));
                    if (!low && wall) wallHigh[p] |= u16(1 << (column * 4 + row));
                    if (n < room) tile(tiles + n * 128, to, LandWidth, wall ? Wall : 0, !low && !wall); else empty(to, LandWidth);
                }
    }
    for (int p = 0; p < 512; p++) {
        const std::uint32_t from = 0x4000 + std::uint32_t(p) * 32;
        bool changed = all || std::memcmp(&shapesSeen[from], shapes + from, 32);
        for (int i = 0; i < 16 && !changed; i++) { const u16 n = number(from + std::uint32_t(i) * 2); changed = n < room && changedTile[n]; }
        if (!changed) continue;
        spritesNew = true;
        for (int column = 0; column < 4; column++)
            for (int row = 0; row < 4; row++) {
                const u16 n = number(from + std::uint32_t(column * 8 + row * 2));
                u8 *const to = &spritePictures[std::size_t(((p >> 5) * 64 + row * 16) * SpriteWidth + (p & 31) * 64 + column * 16)];
                if (n < room) tile(tiles + n * 128, to, SpriteWidth, 0, true); else empty(to, SpriteWidth);
            }
    }
    std::memcpy(shapesSeen.data(), shapes, ShapesSize);
    if (changedTile[DarkNumber]) { tile(tiles + DarkNumber * 128, dark.data(), 16, 0, false); landNew = true; }
    const Pictures &other = pictures[page ^ 1];                // the same number when both pages have the same pictures
    const bool same = tilesSeen == other.tilesSeen && shapesSeen == other.shapesSeen && wallsSeen == other.wallsSeen && dark == other.dark;
    if (landNew) landVersion = same ? other.landVersion : ++lastVersion;
    if (spritesNew) spriteVersion = same ? other.spriteVersion : ++lastVersion;
}

void lookForWeather(int page) {
    if (!state::now().course.overlayOn) return;
    const u8 *const cells = mem + GameData + at::Overlay, *const tiles = segment(at::TileSegment);
    Pictures &to = pictures[page];
    static std::vector<u8> dots(400 * 129);                    // the numbers can stay the same while the game changes the tiles behind them
    for (int i = 0; i < 400; i++) {
        const u16 n = u16(cells[i * 2] | cells[i * 2 + 1] << 8);
        const bool none = (n & 0xFF) == 0xFF || tiles + n * 128 + 128 > mem + 0xA0000;
        dots[std::size_t(i)] = none;
        if (none) std::memset(&dots[std::size_t(400 + i * 128)], 0, 128); else std::memcpy(&dots[std::size_t(400 + i * 128)], tiles + n * 128, 128);
    }
    if (dots == to.weatherSeen) return;
    to.weatherSeen = dots;
    for (int i = 0; i < 400; i++) {                            // column by column
        u8 *const at = &to.weather[std::size_t(i % 20 * 16 * 320 + i / 20 * 16)];
        if (dots[std::size_t(i)]) empty(at, 320); else tile(&dots[std::size_t(400 + i * 128)], at, 320, 0, true);
    }
    to.weatherVersion = dots == pictures[page ^ 1].weatherSeen ? pictures[page ^ 1].weatherVersion : ++lastVersion;
}

// Called by the drawing: the numbers in memory are those the page was made from.
void viewSent(int page) {
    View &v = views[page];
    sentYet[page] = complete[page] = true;
    layers::wholeMap = false;
    v.map = *place(at::MapNumber);
    v.y = *place(at::HeroPlace);
    v.x = *place(at::HeroPlace + 1);
    v.facing = *place(at::HeroFacing) & 3;
    v.step = state::now().course.tick;
    if (state::now().course.ghost) {                                        // the earth quakes
        const u16 s = w(unsigned(at::GhostSteps + (state::now().course.ghost & 3) * 2));
        v.y += std::int8_t(s);
        v.x += std::int8_t(s >> 8);
    }
    v.border = state::now().floor.border() >> 6;
    v.weather = state::now().course.overlayOn;
    std::memcpy(v.ground, state::now().floor.ground, 1024);
    v.sprites.clear();
    for (int i = 0; i < layers::spriteCount; i++) {
        const layers::Sprite &s = layers::sprites[i];
        v.sprites.push_back({s.record, s.picture, std::int8_t(s.x), std::int8_t(s.y), s.mode, s.lifted});
    }
    lookForPictures(page);
    lookForWeather(page);
}

void forgetField() { std::memset(layers::marks, 0xFF, sizeof layers::marks); for (auto &page : layers::field) for (auto &plane : page) for (int i = 0; i < 0x8000; i++) plane[i] = u8(0x5A ^ i * 37); }      // like nothing that is ever drawn

// ---- windows: the machine's picture without the dungeon

bool panelCovered = false;                                     // by the wide view: only what lies over the dungeon matters
bool popupOpen() { int x, y, wide, high; popup(x, y, wide, high); return wide > 0; }
void lookAtScreen() {
    const Screen &screen = b3m_screen();
    const Screen::Colours &given = screen.colours();
    const int page = screen.shownPage();
    if (sentYet[page] && (complete[page] || page != viewPage)) {        // not simply the last one sent: in scenes that is often not on the screen yet
        complete[page] = false;
        viewPage = page;
        now = views[page];
        landVersion = pictures[page].landVersion;
        spriteVersion = pictures[page].spriteVersion;
        fresh = true;
        weatherVersion = pictures[page].weatherVersion;
    }
    if (std::memcmp(paletteSeen, given, sizeof paletteSeen)) {
        std::memcpy(paletteSeen, given, sizeof paletteSeen);
        for (int i = 0; i < 16; i++) { palette[i * 3] = given[i][1] / 15.f; palette[i * 3 + 1] = given[i][2] / 15.f; palette[i * 3 + 2] = given[i][0] / 15.f; }
        coloursVersion++;
    }
    const u8 *const planes[] = {screen.plane(page, 0), screen.plane(page, 1), screen.plane(page, 2), screen.plane(page, 3)};
    const bool whole = panelGone() || layers::speaker == 1;    // no dungeon at all: black there is black
    for (int cy = 0; cy < 20 && layers::speaker != 1; cy++)     // what looks like the field again is field again
        for (int cx = 0; cx < 20; cx++) {
            const int place = (ViewY + cy * 16) * 80 + (ViewX + cx * 16) / 8;
            bool marked = false, same = true;
            for (int i = 0; i < 16; i++) marked |= layers::marks[page][place + i * 80] || layers::marks[page][place + i * 80 + 1];
            if (!marked) continue;
            for (int p = 0; p < 4 && same; p++) for (int i = 0; i < 16 && same; i++) same = !std::memcmp(planes[p] + place + i * 80, &layers::field[page][p][place + i * 80], 2);
            if (same) for (int i = 0; i < 16; i++) layers::marks[page][place + i * 80] = layers::marks[page][place + i * 80 + 1] = 0;
        }
    static bool again[Height];                                 // the lines that differ from last time
    std::memset(again, 0, sizeof again);
    bool changed = page != pageSeen;
    for (int y = 0; y < ViewWide; y++) {
        const u8 *const marks = &layers::marks[page][(ViewY + y) * 80 + ViewX / 8];
        if (!std::memcmp(marksSeen + y * 40, marks, 40)) continue;
        std::memcpy(marksSeen + y * 40, marks, 40);
        changed = again[ViewY + y] = true;
    }
    static bool smallSeen, wholeSeen;
    const bool small = panelCovered && !popupOpen();          // the panel's own blinking then costs nothing
    // Under the wide view: the dungeon, and what the game writes into the panel below it, which stands over the view then.
    struct Area { int left, top, right, bottom; };
    static constexpr Area All[] = {{0, 0, Width, Height}};
    static constexpr Area Small[] = {{ViewX, ViewY, ViewX + ViewWide, ViewY + ViewWide}, {TalkX, TalkY, TalkX + TalkWide, TalkY + TalkHigh}, {NameX, NameY, NameX + NameWide, LifeY + LifeHigh}};
    const Area *const areas = small ? Small : All, *const areasEnd = small ? std::end(Small) : std::end(All);
    static u8 colours16[sizeof given];
    const bool all = small != smallSeen || whole != wholeSeen, under = page != pageSeen || std::memcmp(colours16, given, sizeof colours16);     // under letters there can be other dots unseen
    std::memcpy(colours16, given, sizeof colours16);
    for (const Area *a = areas; a != areasEnd; a++)
        for (int y = a->top; y < a->bottom; y++) {
            u16 *const was = &shownSeen[std::size_t(y * Width + a->left)];
            const std::size_t bytes = std::size_t(a->right - a->left) * 2;
            if (!std::memcmp(was, shown + y * Width + a->left, bytes)) continue;
            std::memcpy(was, shown + y * Width + a->left, bytes);
            changed = again[y] = true;
        }
    if (!changed && !all && !under) return;
    smallSeen = small;
    wholeSeen = whole;
    pageSeen = page;
    shownVersion++;

    u16 own[16];
    std::uint32_t rgba[16];
    for (int i = 0; i < 16; i++) {
        const int blue = given[i][0] * 17, red = given[i][1] * 17, green = given[i][2] * 17;
        own[i] = u16((red >> 3) << 11 | (green >> 2) << 5 | blue >> 3);
        rgba[i] = std::uint32_t(red | green << 8 | blue << 16) | 0xFF000000u;
    }
    static bool open[ViewWide];                                // the lines with a dot of the dungeon
    static const auto spread = [] {                             // the eight dots of a byte, the left one lowest
        std::array<std::uint64_t, 256> a{};
        for (int v = 0; v < 256; v++) for (int k = 0; k < 8; k++) a[std::size_t(v)] |= std::uint64_t(v >> (7 - k) & 1) << (8 * k);
        return a;
    }();
    bool different = false;
    for (const Area *a = areas; a != areasEnd; a++) for (int y = a->top; y < a->bottom; y++) {
        if (!all && !again[y] && !(under && screen.lettersIn(y))) continue;
        bool seen = false;
        const int left = a->left, right = a->right;
        const u16 *const from = shown + y * Width;
        std::uint32_t line[Width];
        const bool plain = !screen.lettersIn(y);                       // no letters: every dot is one of the graphics
        for (int byte = left / 8; byte < right / 8; byte++) {
            const int o = y * 80 + byte;
            const bool inView = !whole && y >= ViewY && y < ViewY + ViewWide && byte >= ViewX / 8 && byte < (ViewX + ViewWide) / 8;
            const u8 marks = inView ? layers::marks[page][o] : 0xFF;
            if (plain && !marks) { std::memset(line + byte * 8, 0, 32); seen = true; continue; }
            const u8 p0 = planes[0][o], p1 = planes[1][o], p2 = planes[2][o], p3 = planes[3][o];
            std::uint64_t dots = spread[p0] | spread[p1] << 1 | spread[p2] << 2 | spread[p3] << 3;
            for (int k = 0; k < 8; k++, dots >>= 8) {
                const int s = 7 - k, n = int(dots & 15);
                const u16 dot = from[byte * 8 + k];
                std::uint32_t &to = line[byte * 8 + k];
                if (dot == own[n]) { to = marks >> s & 1 ? rgba[n] : 0; seen |= !to; }
                else to = std::uint32_t((dot >> 11) * 255 / 31 | (dot >> 5 & 63) * 255 / 63 << 8 | (dot & 31) * 255 / 31 << 16) | 0xFF000000u;       // the layer of text above it
            }
        }
        const std::size_t wide = std::size_t(right - left) * 4;
        u8 *const to = &windowPicture[std::size_t(y * Width + left) * 4];
        if (std::memcmp(to, line + left, wide)) { std::memcpy(to, line + left, wide); different = true; }
        if (y >= ViewY && y < ViewY + ViewWide) open[y - ViewY] = seen;
    }
    holes = std::memchr(open, 1, sizeof open);
    if (!different) return;
    windowsVersion++;
}

void lookAtPointer() {
    const u8 *const shape = draw::scratch().pointer.shape[0];
    static unsigned colours_ = ~0u;
    if (!std::memcmp(shape, pointerSeen.data(), 256) && colours_ == coloursVersion) return;
    std::memcpy(pointerSeen.data(), shape, 256);
    colours_ = coloursVersion;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 32; x++) {
            auto dot = [&](int part) { return shape[part * 64 + y * 4 + x / 8] >> (7 - (x & 7)) & 1; };
            const int n = dot(1) | dot(2) << 1 | dot(3) << 2;
            u8 *const to = &pointerPicture[std::size_t((y * 32 + x) * 4)];
            for (int c = 0; c < 3; c++) to[c] = u8(palette[n * 3 + c] * 255 + .5f);
            to[3] = dot(0) || n ? 255 : 0;
        }
    pointerVersion++;
}
}

unsigned landVersion, spriteVersion, coloursVersion, windowsVersion, pointerVersion, weatherVersion;

std::string start(const std::string &folder, const std::string &font, const std::string &texts, const std::string &music, const std::string &mods) {
    static bool begun;
    if (begun) return "the game runs already";
    workFolder = folder;
    startLocks(folder + "/locked.txt");
    startBook(folder + "/mapnotes.txt");
    startBag(folder + "/quickslots.txt");
    rules::ownfloor::tell = [](rules::ownfloor::News n, int depth) {
        using enum rules::ownfloor::News;
        const std::string all = std::to_string(std::size(dungeon::Slots));
        saves::say(n == Again ? "!You have found the stairs! This older dungeon has only one floor: you begin it again." : n == Down ? "Floor " + std::to_string(depth) + " of " + all
            : n == Done ? "!You have come through all " + all + " floors of the dungeon! You are at its entrance again. For another one: menu, New game."
            : n == ShortcutOpens ? "!The chain opens a barred door near here." : "The door is barred. A chain in a wall opens it.");
    };
    fontFolder = font;
    if (!missingParts(workFolder).empty() || !game.read(gameFolder(workFolder))) return "the game's files are not complete";
    const std::string english_ = controls::start(workFolder, texts, music, mods);
    if (const std::string wrong = saves::start(workFolder); !wrong.empty()) return wrong;
    Machine &m = b3m_machine();
    for (const char *f : {"/np2kai/font.bmp", "/font.bmp"}) if (m.screen.readCharacters(fontFolder + f)) break;
    forgetField();
    if (!m.start(game)) return "the game does not start: BR3.EXE is damaged";
    begun = true;
    translated = !english_.empty() && b3_text_load(english_.c_str()) > 0;
    english(setting("english"));
    b3_rules_start();
    b3_draw_first(b3_rules_arrived);
    controls::ready();
    const bool ready = b3_sound_start(SoundRate) != 0;
    b3_system_files(saves::files(), game, saves::written);
    b3_system_start();
    run();                                                     // the game's first steps are the C++'s already
    layers::ownPointer = b3_films_active;
    layers::sent = viewSent;
    return ready ? "" : "parts of the game do not fit";
}

const pc98::Files &gameFiles() { return game; }
// The goods in a shop slide: what the shelf showed before and what it shows now, one behind the other, move past its place.
namespace {
std::vector<u8> slidPicture;
bool slides;
int wheelAge;
void slideShelf(bool before) {
    using namespace layers;
    static std::vector<u8> was(std::size_t(SlideWide) * Height * 4);
    static unsigned seen;
    static int at_;
    constexpr std::size_t Line = std::size_t(SlideWide) * 4;
    auto place = [](int y) { return std::size_t(y * Width + SlideLeft) * 4; };
    if (before) {                                              // the picture is still the one from before the game went on
        for (int y = 0; y < Height; y++) std::memcpy(&was[std::size_t(y) * Line], &windowPicture[place(y)], Line);
        return;
    }
    if (seen != slide.number) { seen = slide.number; at_ = 0; slides = true; }
    if (!slides) return;
    static std::vector<u8> from;
    if (!at_) from = was;
    windowsVersion++;
    if (++at_ >= slide.frames || !room || slide.top + slide.lines > Height) { slides = false; return; }
    const int far = SlideStep * at_ / slide.frames;
    slidPicture = windowPicture;
    for (int y = 0; y < slide.lines; y++) {
        const int old = y + (slide.down ? far : -far);         // the line of the old picture that has come here; beyond its end there is the new thing
        const bool there = old >= 0 && old < slide.lines;
        const u8 *const source = there ? &from[std::size_t(slide.top + old) * Line] : &windowPicture[place(slide.top + old + (slide.down ? -SlideStep : SlideStep))];
        std::memcpy(&slidPicture[place(slide.top + y)], source, Line);
    }
}
}
bool shelfWheel(int lines) {
    if (!layers::room || layers::roomKind == layers::Room::Healer || layers::popup.wide || !layers::smoothShelf) return false;
    layers::shelfWheel = std::clamp(layers::shelfWheel + lines, -6, 6);
    wheelAge = 0;
    return true;
}
void frame() {
    controls::beforeFrame();
    layers::smoothShelf = setting("smoothshelf") == 1;
    if (!layers::room || ++wheelAge > 60) layers::shelfWheel = 0;       // nobody has asked for it
    if (layers::room) slideShelf(true);
    run();
    lookAtScreen();
    slideShelf(false);
    lookAtPointer();
    followHero();
    bagFrame();
    heroesFrame();
}
void coverPanel(bool on) { if (on == panelCovered) return; panelCovered = on; if (!on && shown) lookAtScreen(); }
void key(int code, bool down) { b3_key(code, down); }
void gamePointer(int &x, int &y) {
    x = std::int16_t(state::now().console.pointerX);
    y = std::int16_t(state::now().console.pointerY);
}
void mouse(int x, int y, bool left, bool right) {              // the game's pointer goes to where the real one is
    int atX, atY;
    gamePointer(atX, atY);
    if (atX >= 0 && atX < Width && atY >= 0 && atY < Height && (x != atX || y != atY)) b3_pointer(x, y);
    b3_buttons(left || controls::leftHeld(), right || controls::rightHeld());
}
std::vector<std::int16_t> &sound() { return heard; }
bool newView() { const bool was = fresh; fresh = false; return was; }
const View &view() { return now; }
const std::vector<u8> &land() { return pictures[std::max(viewPage, 0)].land; }
const std::vector<u8> &sprites() { return pictures[std::max(viewPage, 0)].sprites; }
const std::vector<u8> &darkTile() { return pictures[std::max(viewPage, 0)].dark; }
const std::vector<u8> &weather() { return pictures[std::max(viewPage, 0)].weather; }
const float *colours() { return palette; }
const std::vector<u8> &windows() { return slides ? slidPicture : windowPicture; }
const std::vector<u8> &pointer() { return pointerPicture; }
namespace {
void reach(int &x, int &y) {
    x = y = 0;
    if (std::equal(shown + 1, shown + Width * Height, shown)) { y = shown[0] != 0; return; } // a flash is like the dark
    for (int line = 0; line < Height; line++) {
        const u16 *const dots = shown + line * Width;
        const int far = line < Height / 2 ? Height / 2 - line : line + 1 - Height / 2;
        int i = 0;
        for (const int most = Width / 2 - x; i < most; i++) if (dots[i] || dots[Width - 1 - i]) { x = Width / 2 - i; break; }
        if (far <= y) continue;
        for (i = 0; i < Width; i++) if (dots[i]) { y = far; break; }
    }
}
}
int movieReach(int &x, int &y) {
    static int wide, high, of = -1;
    x = y = -1;
    const int film = b3_films_movie();
    if (!film || !shown) return 0;
    if (of != shownVersion) { of = shownVersion; reach(wide, high); }
    x = wide;
    y = high;
    return film;
}
float brightness() {
    int many[64]{}, all = 0;
    for (const u8 g : now.ground) many[g >> 2]++;
    double sum = 0;
    for (int p = 0; p < 64; p++) for (int i = 0; many[p] && i < 64; i++) {
        const int tile = p << 2, n = land()[std::size_t(((tile >> 4) * 128 + 64 + (i >> 3) * 8 + (i & 7) % 5) * LandWidth + (tile & 15) * 64 + (i & 7) * 8 + (i >> 3) % 3)];
        if (n > 15) continue;                                   // walls and holes
        sum += (palette[n * 3] * 0.299 + palette[n * 3 + 1] * 0.587 + palette[n * 3 + 2] * 0.114) * many[p];
        all += many[p];
    }
    return all ? float(sum / all) : 0.4f;
}
bool viewSeen() { return holes; }
const std::vector<u8> *curtain() {
    static std::vector<u8> pattern(16 * 16 * 4);
    static unsigned of = ~0u;
    static bool closed;
    constexpr u16 Curtain = 100;                               // where the view begins there is a letter: the curtain is made of them
    if (!b3m_screen().textAt(Curtain)) {                        // or it is painted: he rests, all is black but a word
        int bright = 0;
        for (int y = 0; y < ViewWide && bright < 4000; y++) for (int x = 0; x < ViewWide; x++) bright += shown[(ViewY + y) * Width + ViewX + x] != 0;
        of = ~0u;
        if (bright >= 4000) return nullptr;
        for (std::size_t i = 0; i < 256; i++) pattern[i * 4 + 3] = 255;
        return &pattern;
    }
    if (of == windowsVersion) return closed ? &pattern : nullptr;
    of = windowsVersion;
    int covered[256]{};                                        // in how many of the view's 400 squares is this dot covered? Not in all: black on black ground does not count
    for (int y = 0; y < ViewWide; y++) {
        const u8 *d = &windowPicture[std::size_t(((ViewY + y) * Width + ViewX) * 4)];
        int *const line = covered + (y & 15) * 16;
        for (int x = 0; x < ViewWide; x++, d += 4) line[x & 15] += d[3] && !(d[0] | d[1] | d[2]);
    }
    closed = false;
    for (std::size_t i = 0; i < 256; i++) { const bool is = covered[i] >= 8; pattern[i * 4 + 3] = is ? 255 : 0; closed |= is; }
    return closed ? &pattern : nullptr;
}
int speaker() { return layers::speaker; }
bool panelNeeded() { return state::now().course.windowOpen || shown && panelGone(); }       // a window that belongs to it, or a picture of the game's own
void popup(int &x, int &y, int &wide, int &high) { const auto &p = layers::popup; x = p.x; y = p.y; wide = p.wide; high = p.high; }
bool pointerShown() { return state::now().console.pointerHidden == 0 && !b3_films_active(); }       // those draw their own

// ---- what can be seen: all that hangs together with the hero's step, up to the walls around it

static void turned(int &x, int &y, int facing, int last) {
    const int a = x, c = y;
    if (facing == 1) { x = c; y = last - a; }
    else if (facing == 2) { x = last - a; y = last - c; }
    else if (facing == 3) { x = last - c; y = a; }
}
void sight(int viewWide, int viewHigh, int heroX, int heroY, std::vector<u8> &to) {
    const Pictures &seen = pictures[std::max(viewPage, 0)];
    int left = now.x, top = now.y;
    turned(left, top, now.facing, 124);
    left -= heroX + 1;
    top -= heroY + 1;
    viewWide += 2;
    viewHigh += 2;
    to.assign(std::size_t(viewWide * viewHigh), 0);
    // The original looks for ways within its own view only. In the wide one whole streets beyond a wall would come and go
    // with a door at its edge, so there ways through all of the map count.
    int before = 0, above = 0, wide = viewWide, high = viewHigh;                      // the part that is searched: so much more to the left and above
    if (viewWide > ViewWide / 16 + 2) {
        constexpr int Map = 128;
        before = std::max(left, 0);
        above = std::max(top, 0);
        wide = std::max(left + viewWide, Map) - left + before;
        high = std::max(top + viewHigh, Map) - top + above;
        left -= before;
        top -= above;
    }
    static std::vector<u8> open, found;
    static std::vector<int> next;
    open.assign(std::size_t(wide * high), 0);
    found.assign(open.size(), 0);
    next.clear();
    auto picture = [&](int x, int y) {                         // of a square of the turned map
        turned(x, y, (4 - now.facing) & 3, 31);
        if (x < 0 || y < 0 || x > 31 || y > 31) return now.border & 0xFF;
        const int cell = now.ground[x * 32 + y];
        return (cell & 0xFC) | ((cell - now.facing) & 3);
    };
    for (int x = 0; x < wide; x++)
        for (int y = 0; y < high; y++) {
            const int sx = (left + x) >> 2, sy = (top + y) >> 2, bit = ((left + x) & 3) * 4 + ((top + y) & 3);
            open[std::size_t(y * wide + x)] = (seen.openLow[picture(sx, sy)] >> bit & 1) && !(seen.wallHigh[picture(sx, sy + 1)] >> bit & 1);
        }
    int start = (above + heroY + 1) * wide + before + heroX + 1 + 2, tries = 4;
    while (tries && !open[std::size_t(start)]) { start -= wide; tries--; }
    if (!tries) return;                                        // no open step near him: the original darkens everything
    found[std::size_t(start)] = 255;
    next.push_back(start);
    for (std::size_t i = 0; i < next.size(); i++) {
        const int c = next[i], x = c % wide;
        if (!open[std::size_t(c)]) continue;                   // a wall is seen, but not what lies behind it
        auto also = [&](bool there, int n) { if (there && !found[std::size_t(n)]) { found[std::size_t(n)] = 255; next.push_back(n); } };
        also(x > 0, c - 1);
        also(x < wide - 1, c + 1);
        also(c >= wide, c - wide);
        also(c + wide < wide * high, c + wide);
    }
    for (int y = 0; y < viewHigh; y++) std::copy_n(&found[std::size_t((above + y) * wide + before)], viewWide, &to[std::size_t(y * viewWide)]);
}

int volume(int music, int effects) { b3_sound_volume(music, effects); return music; }
void english(bool on) { on &= translated; b3_text_on(on); b3_films_translated(on); b3_draw_english(on); }
bool ended() { return b3m_machine().cpu.stopped || controls::leaving(); }
const char *whyEnded() { const char *const s = b3m_machine().cpu.stopped; return s && std::strcmp(s, "ended") ? s : ""; }       // "": as the player wanted
bool underWay() { return b3_draw_busy() || b3_rules_busy() || b3_system_busy(); }
bool busy() { return b3_draw_busy() || b3_rules_busy() || b3_films_active() || b3_system_busy(); }
bool save(const std::string &file) {
    if (busy()) return false;
    controls::beforeSave();
    if (!b3m_machine().save(file)) return false;
    if (!keepFloors(file, saves::files())) controls::note("the floors could not be kept with it");
    return true;
}
// bring: another state of the machine; floors: the files as they belong to it.
bool restore(const std::function<bool()> &bring, const std::function<bool()> &floors) {
    if (!bring()) return false;
    rules::team::read("");                                     // who waits is told apart from it
    layers::popup = {};
    layers::wholeMap = false;
    forgetTrail();
    bagForget();
    heroesForget();
    const bool own = floors();
    const int matched = matchFloors(saves::files());
    controls::note((std::string(own ? "with its own floors" : "with the floors as they are") + (matched ? ", " + std::to_string(matched) + " matched" : "")).c_str());
    controls::loaded();
    b3_rules_loaded(); b3_films_loaded(); b3_draw_loaded(); b3_sound_loaded(); b3_system_loaded();
    sentYet[0] = sentYet[1] = complete[0] = complete[1] = false;
    forgetField();
    return true;
}
bool restart() {                                               // from the beginning, with the files as they are now
    layers::popup = {};
    layers::wholeMap = false;
    forgetTrail();
    bagForget();
    heroesForget();
    if (!b3m_machine().start(game)) return false;
    controls::loaded();
    b3_rules_loaded(); b3_films_loaded(); b3_draw_loaded(); b3_sound_loaded(); b3_system_loaded();
    b3_system_start();
    sentYet[0] = sentYet[1] = complete[0] = complete[1] = false;
    forgetField();
    return true;
}
bool load(const std::string &file) { return restore([&] { return b3m_machine().load(file); }, [&] { return bringFloors(file, saves::files()) && (saves::written(), true); }); }
u8 *data() { return mem + GameData; }
u8 *place(unsigned at) { return state::now().find(data(), std::uint16_t(at)); }
const u16 *picture() { return shown; }
}
