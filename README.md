<p align="center"><img src="tools/icon/brandish3-icon-512.png" width="160" alt=""></p>
<h1 align="center">Brandish 3 PC Port</h1>
<p align="center">Play <em>Brandish 3: Spirit of Balcan</em> (Nihon Falcom, PC-98, 1994) as a native game on Windows and Linux, in English or Japanese.</p>
<p align="center">
<a href="https://github.com/freeze-man-1/Brandish-3-PC-Port/releases/latest"><b>Download</b></a> ·
<a href="#how-to-play">How to play</a> ·
<a href="#english">English</a> ·
<a href="CHANGELOG.md">Changes</a>
</p>

Brandish 3 (ブランディッシュ3) came out only in Japan. Here its rules, story, windows and music are new, readable C++, and Godot draws
the dungeon. There is no emulator, and you need no BIOS and no PC-98 setup.

**Nothing of the game is in here: you need your own copy.** This is an unofficial hobby project. It is not connected with or approved by
Nihon Falcom. "Brandish" and "Falcom" are names of their owner, used only to say which game this is for.

## How to play

1. Have your own copy of the game ready, one of these:
   - the **PC-98 floppy disks** as `.d88` images: disks 0 to 7, or 8 in place of 0
   - the **CD version**, *Brandish 3 Renewal*: `.chd`, or `.cue` with its `.bin`, or `.iso`
   - a `.zip` with either of them
2. Get the download for your system from [Releases](https://github.com/freeze-man-1/Brandish-3-PC-Port/releases/latest):
   - **Windows:** unpack the zip and start `Brandish3.exe`. Windows may warn about an unknown program, because it is not signed.
   - **Linux:** make the `.AppImage` executable and start it.
3. Choose your files, or drop them on the window. This is needed only once, and nothing is ever written to them.

F10 opens the options, F11 is full screen. The `README.txt` in the download explains the keys. The CD adds one thing: the music of one town
as a band plays it. You can also add the CD later to a game set up from disks.

## English

The game itself is Japanese. The English comes from the free fan translation by **CODEC BABEL**, which you download from its own page:

**[Brandish 3: Spirit of Balcan, English translation (romhacking.net)](https://www.romhacking.net/translations/7949/)**

Get version **1.0.2-beta** and choose its `.zip` (or the `.bps` in it) together with your copy of the game, or later with F10, Display,
*Add the CD or English*. **Don't patch your CD yourself.** The patch is made for the CD version, but here it works with the floppy disks, too.

The translation belongs to its authors and is not part of this project. The program reads the English lines out of your copy of the patch on
your own computer. About 90 short lines that the patch has no place for were written for this port. Please don't pass patched files on.

## What it adds

Every addition is an option, and the original's way is still there.

- **Picture:** smooth movement and turning, a wide view that fills the screen, sharp or smooth dots, lamp light, shadows, scanlines
- **Maps:** a round map that turns with you, a big map with your own stamps, paths and notes, signs for shops, springs and hidden things
- **Playing:** quick slots, a bag, item tips, damage numbers, jumping, changing between the four heroes, gamepads, your own keys
- **Saving:** 20 slots, a quick save and three autosaves
- **Again and again:** a randomizer with seeds, and a dungeon of eight floors made anew each time
- **Mods:** other numbers, texts and music; examples are in the download

## Questions

- **Which files does it accept?** It checks them. Disk images in other formats (`.hdm`, `.fdi`) and hard disk images (`.hdi`) are not read.
- **Can you send me the game?** No. Please don't ask for game files, and don't put any into issues.
- **Does it run on a Steam Deck?** The Linux version should, but nobody has tried it yet.
- **The AppImage says something about FUSE.** Start it in a terminal with `--appimage-extract-and-run` behind its name.
- **Something is wrong.** Open an [issue](https://github.com/freeze-man-1/Brandish-3-PC-Port/issues) and say what you did, on which system.

## Build

GitHub builds every change for [Windows and Linux](.github/workflows/build.yml). To do it yourself on Ubuntu 24.04 (the Windows version is built
on Linux, too):

```bash
sudo apt-get install cmake curl unzip zip patch python3-venv g++ g++-mingw-w64-x86-64 pkg-config libwayland-bin squashfs-tools
```

```bash
tools/fetch.sh && tools/bindings.sh linux && bash plugin/build.sh linux && godot/play.sh
```

That starts the game on Linux. For the Windows download:

```bash
bash tools/godot-engine/build.sh windows && tools/bindings.sh windows && bash plugin/build.sh windows && mkdir -p build && bash tools/godot-package.sh build/Brandish3-Windows-x64.zip windows
```

For the AppImage, which then runs on systems as new as yours:

```bash
bash tools/godot-engine/build.sh linux && mkdir -p build && bash tools/godot-package.sh build/Brandish3-x86_64.AppImage linux
```

`fetch.sh` downloads Godot 4.8, its source and godot-cpp in fixed versions. `tools/godot-engine/build.sh` builds a smaller Godot, which takes a while.

| | |
|---|---|
| `repo/` | the game in C++: rules, drawing, films, sound, files, and the small PC-98 whose memory and screen it uses |
| `plugin/` | the plug-in for Godot: import of disks, CD and translation, saves, menus, maps, bag, randomizer, dungeon |
| `godot/` | the Godot project; its [README](godot/README.md) explains all options and how it works |
| `tools/` | fetching, building, packaging, the icon, and `recomplauncher.json` |

None of the original's program runs, and none of its code is in here. The C++ still looks up numbers in the player's own copy, and knows its
routines by checksums. The CD's program was built once more, so things lie elsewhere in it: `plugin/cdrecipe.inc` says where they moved to, and
which addresses and single numbers differ. `tools/cdrecipe.py` makes that table from both versions and leaves out all code.
`tools/check_clean.py` compares everything here with your own unpacked game files.

## Licence and thanks

MIT, see [LICENSE](LICENSE). Parts by others are in [THIRD_PARTY.md](THIRD_PARTY.md). Thanks to Nihon Falcom for the game and to CODEC BABEL for the English.
