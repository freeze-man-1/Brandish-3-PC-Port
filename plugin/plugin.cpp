#include <algorithm>
// The game as a class for Godot.
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef MIN
#undef MAX
#endif
#include "engine.h"
#include "saves.h"
#include "cdimport.h"
#include "english.h"
#include "gamefolder.h"
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <gdextension_interface.h>
#include <godot_cpp/classes/audio_stream_generator_playback.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
using namespace godot;

class Brandish3Engine : public RefCounted {
    GDCLASS(Brandish3Engine, RefCounted)
    static std::string text(const String &s) { return s.utf8().get_data(); }
    static PackedByteArray bytes(const std::vector<std::uint8_t> &v) { PackedByteArray a; a.resize(int64_t(v.size())); memcpy(a.ptrw(), v.data(), v.size()); return a; }
    static Ref<Image> image(const std::vector<std::uint8_t> &v, int w, int h, Image::Format f) { return Image::create_from_data(w, h, false, f, bytes(v)); }

protected:
    static void _bind_methods() {
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("real_windows"), &Brandish3Engine::real_windows);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("import_disk", "image", "folder"), &Brandish3Engine::import_disk);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("missing_parts", "folder"), &Brandish3Engine::missing_parts);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("import_cd", "from", "folder"), &Brandish3Engine::import_cd);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("import_english", "patch", "folder"), &Brandish3Engine::import_english);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("has_untouched", "folder"), &Brandish3Engine::has_untouched);
        ClassDB::bind_static_method("Brandish3Engine", D_METHOD("differences", "a", "b", "most"), &Brandish3Engine::differences);
        ClassDB::bind_method(D_METHOD("start", "folder", "font_folder", "texts", "music_folders", "mods_folder"), &Brandish3Engine::start);
        ClassDB::bind_method(D_METHOD("frame"), &Brandish3Engine::frame);
        ClassDB::bind_method(D_METHOD("key", "code", "down"), &Brandish3Engine::key);
        ClassDB::bind_method(D_METHOD("mouse", "at", "left", "right"), &Brandish3Engine::mouse);
        ClassDB::bind_method(D_METHOD("pour_sound", "to"), &Brandish3Engine::pour_sound);
        ClassDB::bind_method(D_METHOD("new_view"), &Brandish3Engine::new_view);
        ClassDB::bind_method(D_METHOD("place"), &Brandish3Engine::place);
        ClassDB::bind_method(D_METHOD("facts"), &Brandish3Engine::facts);
        ClassDB::bind_method(D_METHOD("sprites"), &Brandish3Engine::sprites);
        ClassDB::bind_method(D_METHOD("versions"), &Brandish3Engine::versions);
        ClassDB::bind_method(D_METHOD("panel_needed"), &Brandish3Engine::panel_needed);
        ClassDB::bind_method(D_METHOD("curtain"), &Brandish3Engine::curtain);
        ClassDB::bind_method(D_METHOD("popup"), &Brandish3Engine::popup);
        ClassDB::bind_method(D_METHOD("hud_look"), &Brandish3Engine::hud_look);
        ClassDB::bind_method(D_METHOD("want_hero", "number"), &Brandish3Engine::want_hero);
        ClassDB::bind_method(D_METHOD("heroes_open"), &Brandish3Engine::heroes_open);
        ClassDB::bind_method(D_METHOD("open_heroes"), &Brandish3Engine::open_heroes);
        ClassDB::bind_method(D_METHOD("heroes_key", "what"), &Brandish3Engine::heroes_key);
        ClassDB::bind_method(D_METHOD("want_costume", "hero", "form"), &Brandish3Engine::want_costume);
        ClassDB::bind_method(D_METHOD("open_bag"), &Brandish3Engine::open_bag);
        ClassDB::bind_method(D_METHOD("page_open"), &Brandish3Engine::page_open);
        ClassDB::bind_method(D_METHOD("bag_open"), &Brandish3Engine::bag_open);
        ClassDB::bind_method(D_METHOD("bag_pointer", "at"), &Brandish3Engine::bag_pointer);
        ClassDB::bind_method(D_METHOD("bag_click", "other", "shift"), &Brandish3Engine::bag_click);
        ClassDB::bind_method(D_METHOD("quick_slot", "number", "choose"), &Brandish3Engine::quick_slot);
        ClassDB::bind_method(D_METHOD("hidden_panel", "at"), &Brandish3Engine::hidden_panel);
        ClassDB::bind_method(D_METHOD("bag_look"), &Brandish3Engine::bag_look);
        ClassDB::bind_method(D_METHOD("bag_image", "part"), &Brandish3Engine::bag_image);
        ClassDB::bind_method(D_METHOD("bag_place", "part"), &Brandish3Engine::bag_place);
        ClassDB::bind_method(D_METHOD("harms"), &Brandish3Engine::harms);
        ClassDB::bind_method(D_METHOD("number_image", "number", "hero"), &Brandish3Engine::number_image);
        ClassDB::bind_method(D_METHOD("open_map"), &Brandish3Engine::open_map);
        ClassDB::bind_method(D_METHOD("shut_map"), &Brandish3Engine::shut_map);
        ClassDB::bind_method(D_METHOD("map_open"), &Brandish3Engine::map_open);
        ClassDB::bind_method(D_METHOD("map_writing"), &Brandish3Engine::map_writing);
        ClassDB::bind_method(D_METHOD("map_key", "key", "down"), &Brandish3Engine::map_key);
        ClassDB::bind_method(D_METHOD("map_type", "letter"), &Brandish3Engine::map_type);
        ClassDB::bind_method(D_METHOD("map_mouse", "at", "left", "right"), &Brandish3Engine::map_mouse);
        ClassDB::bind_method(D_METHOD("map_wheel", "lines"), &Brandish3Engine::map_wheel);
        ClassDB::bind_method(D_METHOD("map_image", "delta"), &Brandish3Engine::map_image);
        ClassDB::bind_method(D_METHOD("whole_map_look"), &Brandish3Engine::whole_map_look);
        ClassDB::bind_method(D_METHOD("hud_image", "part"), &Brandish3Engine::hud_image);
        ClassDB::bind_method(D_METHOD("hud_place", "part"), &Brandish3Engine::hud_place);
        ClassDB::bind_method(D_METHOD("ground_image"), &Brandish3Engine::ground_image);
        ClassDB::bind_method(D_METHOD("cover_panel", "on"), &Brandish3Engine::cover_panel);
        ClassDB::bind_method(D_METHOD("speaker"), &Brandish3Engine::speaker);
        ClassDB::bind_method(D_METHOD("last_colour_seen"), &Brandish3Engine::last_colour_seen);
        ClassDB::bind_method(D_METHOD("land_image"), &Brandish3Engine::land_image);
        ClassDB::bind_method(D_METHOD("sprite_image"), &Brandish3Engine::sprite_image);
        ClassDB::bind_method(D_METHOD("dark_image"), &Brandish3Engine::dark_image);
        ClassDB::bind_method(D_METHOD("weather_image"), &Brandish3Engine::weather_image);
        ClassDB::bind_method(D_METHOD("windows_image"), &Brandish3Engine::windows_image);
        ClassDB::bind_method(D_METHOD("pointer_image"), &Brandish3Engine::pointer_image);
        ClassDB::bind_method(D_METHOD("sight_image", "steps", "hero_at"), &Brandish3Engine::sight_image);
        ClassDB::bind_method(D_METHOD("own_picture"), &Brandish3Engine::own_picture);
        ClassDB::bind_method(D_METHOD("palette"), &Brandish3Engine::palette);
        ClassDB::bind_method(D_METHOD("movie_reach"), &Brandish3Engine::movie_reach);
        ClassDB::bind_method(D_METHOD("brightness"), &Brandish3Engine::brightness);
        ClassDB::bind_method(D_METHOD("view_seen"), &Brandish3Engine::view_seen);
        ClassDB::bind_method(D_METHOD("pointer_shown"), &Brandish3Engine::pointer_shown);
        ClassDB::bind_method(D_METHOD("volume", "music", "effects"), &Brandish3Engine::volume);
        ClassDB::bind_method(D_METHOD("english", "on"), &Brandish3Engine::english);
        ClassDB::bind_method(D_METHOD("ended"), &Brandish3Engine::ended);
        ClassDB::bind_method(D_METHOD("why_ended"), &Brandish3Engine::why_ended);
        ClassDB::bind_method(D_METHOD("busy"), &Brandish3Engine::busy);
        ClassDB::bind_method(D_METHOD("save", "file"), &Brandish3Engine::save);
        ClassDB::bind_method(D_METHOD("load", "file"), &Brandish3Engine::load);
        ClassDB::bind_method(D_METHOD("peek", "at"), &Brandish3Engine::peek);
        ClassDB::bind_method(D_METHOD("poke", "at", "value"), &Brandish3Engine::poke);
        ClassDB::bind_method(D_METHOD("setting", "key"), &Brandish3Engine::setting);
        ClassDB::bind_method(D_METHOD("set_setting", "key", "value"), &Brandish3Engine::set_setting);
        ClassDB::bind_method(D_METHOD("settings_version"), &Brandish3Engine::settings_version);
        ClassDB::bind_method(D_METHOD("wants_files"), &Brandish3Engine::wants_files);
        ClassDB::bind_method(D_METHOD("files_added"), &Brandish3Engine::files_added);
        ClassDB::bind_method(D_METHOD("quick_save"), &Brandish3Engine::quick_save);
        ClassDB::bind_method(D_METHOD("quick_load"), &Brandish3Engine::quick_load);
        ClassDB::bind_method(D_METHOD("finish"), &Brandish3Engine::finish);
        ClassDB::bind_method(D_METHOD("take_note"), &Brandish3Engine::take_note);
        ClassDB::bind_method(D_METHOD("open_menu"), &Brandish3Engine::open_menu);
        ClassDB::bind_method(D_METHOD("shut_menu"), &Brandish3Engine::shut_menu);
        ClassDB::bind_method(D_METHOD("menu_open"), &Brandish3Engine::menu_open);
        ClassDB::bind_method(D_METHOD("menu_key", "key", "times"), &Brandish3Engine::menu_key);
        ClassDB::bind_method(D_METHOD("menu_pointer", "at"), &Brandish3Engine::menu_pointer);
        ClassDB::bind_method(D_METHOD("menu_click", "right"), &Brandish3Engine::menu_click);
        ClassDB::bind_method(D_METHOD("menu_wheel", "lines"), &Brandish3Engine::menu_wheel);
        ClassDB::bind_method(D_METHOD("shelf_wheel", "lines"), &Brandish3Engine::shelf_wheel);
        ClassDB::bind_method(D_METHOD("menu_image"), &Brandish3Engine::menu_image);
        ClassDB::bind_method(D_METHOD("pad_button", "button", "down"), &Brandish3Engine::pad_button);
        ClassDB::bind_method(D_METHOD("pad_axis", "axis", "value"), &Brandish3Engine::pad_axis);
        ClassDB::bind_method(D_METHOD("pad_let_go"), &Brandish3Engine::pad_let_go);
        ClassDB::bind_method(D_METHOD("act", "what", "down"), &Brandish3Engine::act);
        ClassDB::bind_method(D_METHOD("hud_turn", "quarters"), &Brandish3Engine::hud_turn);
        ClassDB::bind_method(D_METHOD("key_does", "code"), &Brandish3Engine::key_does);
        ClassDB::bind_method(D_METHOD("name_key", "code", "label"), &Brandish3Engine::name_key);
        ClassDB::bind_method(D_METHOD("wants_key"), &Brandish3Engine::wants_key);
        ClassDB::bind_method(D_METHOD("take_key", "code"), &Brandish3Engine::take_key);
        ClassDB::bind_method(D_METHOD("pad_named", "name", "vendor", "product"), &Brandish3Engine::pad_named);
        ClassDB::bind_method(D_METHOD("pad_mouse"), &Brandish3Engine::pad_mouse);
        ClassDB::bind_method(D_METHOD("pad_frame", "pointer", "playing"), &Brandish3Engine::pad_frame);
    }

public:
    // [number of the disk (8: master disk, -1: none of this game), what is wrong]
    static Array import_disk(const PackedByteArray &d, const String &folder) {
        int number = -1;
        const std::string wrong = engine::importDisk(std::vector<std::uint8_t>(d.ptr(), d.ptr() + d.size()), text(folder), number);
        Array a;
        a.push_back(number);
        a.push_back(String::utf8(wrong.c_str()));
        return a;
    }
    static PackedInt32Array missing_parts(const String &folder) { PackedInt32Array a; for (const int n : engine::missingParts(text(folder))) a.push_back(n); return a; }
    static bool has_untouched(const String &folder) { return engine::saves::hasUntouched(text(folder)); }
    static String import_cd(const String &from, const String &folder) { return String::utf8(engine::importCd(text(from), text(folder)).c_str()); }
    static String import_english(const PackedByteArray &d, const String &folder) { return String::utf8(engine::importEnglish(std::vector<std::uint8_t>(d.ptr(), d.ptr() + d.size()), text(folder)).c_str()); }
    // For tests: dots of two pictures (RGB8) that differ by more than `most`.
    static int differences(const Ref<Image> &a, const Ref<Image> &b, int most) {
        const PackedByteArray x = a->get_data(), y = b->get_data();
        int n = 0;
        for (int64_t i = 0; i + 2 < MIN(x.size(), y.size()); i += 3) for (int k = 0; k < 3; k++) if (ABS(int(x[i + k]) - int(y[i + k])) > most) { n++; break; }
        return x.size() == y.size() ? n : -1;
    }
    String start(const String &folder, const String &font, const String &texts, const String &music, const String &mods) { return String::utf8(engine::start(text(folder), text(font), text(texts), text(music), text(mods)).c_str()); }
    void frame() { engine::frame(); }
    void key(int code, bool down) { engine::key(code, down); }
    void mouse(Vector2i at, bool left, bool right) { engine::mouse(at.x, at.y, left, right); }
    // Hands over what has been made; without a listener it is thrown away. Returns the number of sounds, 44100 a second.
    static bool real_windows() {               // and not Wine, which says so itself
#ifdef _WIN32
        const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        return nt && !GetProcAddress(nt, "wine_get_version");
#else
        return false;
#endif
    }
    int pour_sound(const Ref<AudioStreamGeneratorPlayback> &to) {
        auto &from = engine::sound();
        const int n = int(from.size() / 2);
        if (to.is_valid() && n) {
            const int fits = MIN(n, to->get_frames_available());
            PackedVector2Array a;
            a.resize(fits);
            Vector2 *const p = a.ptrw();
            for (int i = 0; i < fits; i++) p[i] = Vector2(from[size_t(i) * 2] / 32768.f, from[size_t(i) * 2 + 1] / 32768.f);
            to->push_buffer(a);
        }
        from.clear();
        return n;
    }
    bool new_view() { return engine::newView(); }
    Vector3i place() { const auto &v = engine::view(); return Vector3i(v.x, v.y, v.facing); }
    PackedInt32Array facts() { const auto &v = engine::view(); PackedInt32Array a; for (int i : {v.map, v.step, v.border, int(v.weather)}) a.push_back(i); return a; }
    PackedInt32Array sprites() {                               // six numbers each: who, picture, x, y, mode, lifted
        const auto &v = engine::view().sprites;
        PackedInt32Array a;
        a.resize(int64_t(v.size() * 6));
        static_assert(sizeof(engine::Sprite) == 24);
        if (!v.empty()) memcpy(a.ptrw(), v.data(), v.size() * 24);
        return a;
    }
    PackedInt32Array versions() { PackedInt32Array a; for (unsigned i : {engine::landVersion, engine::spriteVersion, engine::coloursVersion, engine::windowsVersion, engine::pointerVersion, engine::weatherVersion}) a.push_back(int(i)); return a; }
    Ref<Image> ground_image() { return image(std::vector<std::uint8_t>(engine::view().ground, engine::view().ground + 1024), 32, 32, Image::FORMAT_R8); }      // a row for each column of the map
    int speaker() { return engine::speaker(); }
    void cover_panel(bool on) { engine::coverPanel(on); }
    // Can colour 15 be anywhere in the view of this map? It blinks all the time for the arrow on the game's own small map, which need not have the dungeon drawn anew.
    bool last_colour_seen() {
        static unsigned seenIn = 0;
        static signed char known[256];                         // -1: not looked for yet
        const auto &land = engine::land();
        if (seenIn != engine::landVersion) {
            seenIn = engine::landVersion;
            memset(known, -1, sizeof known);
        }
        auto has = [&](int n) {
            if (known[n] >= 0) return known[n] != 0;
            known[n] = 0;
            for (int y = 0; y < 128 && !known[n]; y++) for (int x = 0; x < 64; x++) if (const int dot = land[((n >> 4) * 128 + y) * engine::LandWidth + (n & 15) * 64 + x]; (dot & 15) == 15 && (y >= 64 || (dot & 48) != 16)) known[n] = 1;
            return known[n] != 0;
        };
        const auto &v = engine::view();
        if (has(v.border & 255)) return true;
        for (int cell : v.ground) for (int turn = 0; turn < 4; turn++) if (has((cell & 252) | turn)) return true;
        for (const auto &one : v.sprites) if (one.mode == 3 || one.mode == 4) return true;      // see people.gdshader
        const auto &dark = engine::darkTile(), &shapes = engine::sprites(), &falls = engine::weather();
        static unsigned shapesIn = 0, fallsIn = 0;
        static bool inShapes, inFalls;
        if (shapesIn != engine::spriteVersion) { shapesIn = engine::spriteVersion; inShapes = std::find(shapes.begin(), shapes.end(), 15) != shapes.end(); }
        if (fallsIn != engine::weatherVersion) { fallsIn = engine::weatherVersion; inFalls = std::find(falls.begin(), falls.end(), 15) != falls.end(); }
        return inShapes || (v.weather && inFalls) || std::find(dark.begin(), dark.end(), 15) != dark.end();
    }
    Ref<Image> land_image() { return image(engine::land(), engine::LandWidth, engine::LandHeight, Image::FORMAT_R8); }
    Ref<Image> sprite_image() { return image(engine::sprites(), engine::SpriteWidth, engine::SpriteHeight, Image::FORMAT_R8); }
    Ref<Image> dark_image() { return image(engine::darkTile(), 16, 16, Image::FORMAT_R8); }
    Ref<Image> weather_image() { return image(engine::weather(), 320, 320, Image::FORMAT_R8); }
    Ref<Image> windows_image() { return image(engine::windows(), engine::Width, engine::Height, Image::FORMAT_RGBA8); }
    Ref<Image> pointer_image() { return image(engine::pointer(), 32, 16, Image::FORMAT_RGBA8); }
    Ref<Image> sight_image(Vector2i steps, Vector2i hero) { static std::vector<std::uint8_t> v; engine::sight(steps.x, steps.y, hero.x, hero.y, v); return image(v, steps.x + 2, steps.y + 2, Image::FORMAT_R8); }
    Ref<Image> own_picture() { PackedByteArray a; a.resize(engine::Width * engine::Height * 2); memcpy(a.ptrw(), engine::picture(), size_t(a.size())); return Image::create_from_data(engine::Width, engine::Height, false, Image::FORMAT_RGB565, a); }
    void want_hero(int number) { engine::wantHero(number); }
    bool heroes_open() { return engine::heroesOpen(); }
    void open_heroes() { engine::openHeroes(); }
    void heroes_key(int what) { engine::heroesKey(what); }
    void want_costume(int hero, int form) { engine::wantCostume(hero, form); }
    void open_bag() { engine::openBag(); }
    bool page_open() { return engine::pageOpen(); }
    bool bag_open() { return engine::bagOpen(); }
    void bag_pointer(Vector2i at) { engine::bagPointer(at.x, at.y); engine::heroesPointer(at.x, at.y); }
    bool bag_click(bool other, bool shift) { return engine::heroesClick(other) || engine::bagClick(other, shift); }
    bool quick_slot(int number, bool choose) { return engine::quickSlot(number, choose); }
    bool hidden_panel(Vector2i at) { return engine::hiddenPanel(at.x, at.y); }
    PackedInt32Array bag_look() { PackedInt32Array a; for (int v : engine::lookAtBag()) a.push_back(v); a.push_back(engine::lookAtHeroes()); return a; }
    Ref<Image> bag_image(int part) { const auto &p = part == 3 ? engine::heroesPart() : engine::bagPart(part); return image(p.dots, p.wide, p.high, Image::FORMAT_RGBA8); }
    Vector2i bag_place(int part) { const auto &p = part == 3 ? engine::heroesPart() : engine::bagPart(part); return Vector2i(p.x, p.y); }
    PackedInt32Array harms() { PackedInt32Array a; for (int v : engine::takeHarms()) a.push_back(v); return a; }
    Ref<Image> number_image(int number, bool hero) { const auto p = engine::numberPicture(number, hero); return image(p.dots, p.wide, p.high, Image::FORMAT_RGBA8); }
    void open_map() { engine::openBook(); }
    void shut_map() { engine::shutBook(); }
    bool map_open() { return engine::bookOpen(); }
    bool map_writing() { return engine::bookWriting(); }
    void map_key(int key, bool down) { if (key >= 0 && key <= int(engine::BookKey::Close)) engine::bookKey(engine::BookKey(key), down, false); }
    void map_type(int letter) { engine::bookType(letter); }
    void map_mouse(Vector2i at, bool left, bool right) { engine::bookMouse(at.x, at.y, left, right); }
    void map_wheel(int lines) { engine::bookWheel(lines); }
    Ref<Image> map_image(float delta) { engine::bookTime(delta); return engine::drawBook() ? image(engine::bookPicture(), engine::Width, engine::Height, Image::FORMAT_RGBA8) : Ref<Image>(); }      // null: it looks as before
    int whole_map_look() { return engine::lookAtWholeMap() ? int(engine::hud(6).version) : -1; }      // -1: it is not open
    PackedInt32Array hud_look() { engine::lookAtHud(); PackedInt32Array a; for (int i = 0; i < engine::HudParts; i++) a.push_back(int(engine::hud(i).version)); return a; }
    Ref<Image> hud_image(int part) { const auto &p = engine::hud(part); return image(p.dots, p.wide, p.high, Image::FORMAT_RGBA8); }
    Vector2i hud_place(int part) { const auto &p = engine::hud(part); return Vector2i(p.x, p.y); }
    PackedVector3Array palette() { PackedVector3Array a; a.resize(16); const float *c = engine::colours(); for (int i = 0; i < 16; i++) a[i] = Vector3(c[i * 3], c[i * 3 + 1], c[i * 3 + 2]); return a; }
    Vector3i movie_reach() { int x, y; const int film = engine::movieReach(x, y); return Vector3i(x, y, film); }
    float brightness() { return engine::brightness(); }
    bool view_seen() { return engine::viewSeen(); }
    bool panel_needed() { return engine::panelNeeded(); }
    Ref<Image> curtain() { const auto *p = engine::curtain(); return p ? image(*p, 16, 16, Image::FORMAT_RGBA8) : Ref<Image>(); }      // null: it is open
    Rect2i popup() { int x, y, wide, high; engine::popup(x, y, wide, high); return Rect2i(x, y, wide, high); }
    bool pointer_shown() { return engine::pointerShown(); }
    void volume(int music, int effects) { engine::volume(music, effects); }
    void english(bool on) { engine::english(on); }
    bool ended() { return engine::ended(); }
    String why_ended() { return String::utf8(engine::whyEnded()); }
    bool busy() { return engine::busy(); }
    bool save(const String &f) { return engine::save(text(f)); }
    bool load(const String &f) { return engine::load(text(f)); }
    int peek(int at) { return *engine::place(unsigned(at)); }
    void poke(int at, int v) { *engine::place(unsigned(at)) = std::uint8_t(v); }

    int setting(const String &key) { return engine::setting(text(key)); }
    void set_setting(const String &key, int value) { engine::set(text(key), value); }
    int settings_version() { return int(engine::settingsVersion); }
    bool wants_files() { return engine::wantsFiles(); }
    void files_added() { engine::filesAdded(); }
    void quick_save() { engine::quickSave(); }
    void quick_load() { engine::quickLoad(); }
    void finish() { engine::finish(); }
    String take_note() { return String::utf8(engine::takeNote().c_str()); }
    void open_menu() { engine::openMenu(); }
    void shut_menu() { engine::shutMenu(); }
    bool menu_open() { return engine::menuOpen(); }
    void menu_key(int key, int times) { engine::menuKey(key, times); }
    void menu_pointer(Vector2i at) { engine::menuPointer(at.x, at.y); }
    void menu_click(bool right) { engine::menuClick(right); }
    void menu_wheel(int lines) { engine::menuWheel(lines); }
    bool shelf_wheel(int lines) { return engine::shelfWheel(lines); }
    Ref<Image> menu_image() { return engine::drawMenu() ? image(engine::menuPicture(), engine::Width, engine::Height, Image::FORMAT_RGBA8) : Ref<Image>(); }      // null: it looks as before
    void pad_button(int button, bool down) { engine::padButton(button, down); }
    void pad_axis(int axis, float value) { engine::padAxis(axis, value); }
    void pad_let_go() { engine::padLetGo(); }
    void act(int what, bool down) { engine::act(what, down); }
    void hud_turn(float quarters) { engine::hudTurn(quarters); }
    int key_does(int code) { return engine::keyDoes(code); }
    void name_key(int code, const String &label) { engine::nameKey(code, text(label)); }
    bool wants_key() { return engine::wantsKey(); }
    void take_key(int code) { engine::takeKey(code); }
    void pad_named(const String &name, int vendor, int product) { engine::padNamed(text(name), vendor, product); }
    void pad_mouse() { engine::padMouse(); }
    Vector2 pad_frame(Vector2 pointer, bool playing) { float x = float(pointer.x), y = float(pointer.y); engine::padFrame(x, y, playing); return Vector2(x, y); }
};

// RecompLauncher names one folder for all that a game writes, and moves, keeps and removes it with the game. Godot's own folder (user://) then lies
// in there: saves, settings, mods, logs and shaders. This runs when the library is loaded, before Godot opens its log or a window.
static void useLauncherFolder() {
    namespace fs = std::filesystem;
    constexpr const char *Own = "Brandish3Godot";             // as in project.godot
    std::error_code e;
#ifdef _WIN32
    const auto variable = [](const wchar_t *name) {
        std::wstring s(GetEnvironmentVariableW(name, nullptr, 0), L'\0');
        if (!s.empty()) s.resize(GetEnvironmentVariableW(name, s.data(), DWORD(s.size())));
        return fs::path(s);
    };
    const fs::path to = variable(L"RECOMPLAUNCHER_DATA"), before = variable(L"APPDATA");
#else
    const auto variable = [](const char *name) { const char *v = std::getenv(name); return fs::path(v ? v : ""); };
    const fs::path to = variable("RECOMPLAUNCHER_DATA"), before = variable("XDG_DATA_HOME").empty() ? variable("HOME") / ".local/share" : variable("XDG_DATA_HOME");
#endif
    if (!to.is_absolute() || to == before) return;
    fs::create_directories(to / Own, e);
    if (e) return;
#ifdef _WIN32
    SetEnvironmentVariableW(L"APPDATA", to.c_str());
#else
    setenv("XDG_DATA_HOME", to.c_str(), 1);
#endif
    if (before.is_absolute() && fs::is_empty(before / Own, e) && !e) fs::remove(before / Own, e);      // Godot has just made it
}

static void begin(ModuleInitializationLevel level) { if (level == MODULE_INITIALIZATION_LEVEL_SCENE) GDREGISTER_CLASS(Brandish3Engine); }
static void end(ModuleInitializationLevel) {}
extern "C" GDExtensionBool GDE_EXPORT brandish3_init(GDExtensionInterfaceGetProcAddress get, GDExtensionClassLibraryPtr library, GDExtensionInitialization *r) {
    useLauncherFolder();
    GDExtensionBinding::InitObject init(get, library, r);
    init.register_initializer(begin);
    init.register_terminator(end);
    init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
