# Brandish 3 in Godot 4.8

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

Contains nothing of the original game. At the first start the player chooses their own copy, as files, a folder or a zip: the disk images (.d88) or the CD version, Brandish 3 Renewal (.chd, .cue with .bin, .iso, or its files), and, if they have one, their own copy of the English fan translation (its zip or .bps, for the CD version), from which `../plugin/english.cpp` makes the table of texts `english.tsv`. The game's own files are taken out of them once and kept as plain files in `work/game`; the disks or the CD are not needed after that and are never written to. Saved games are files in `work/saves`.

Start: `./play.sh`. To look inside or profile: `./play.sh --editor`, then Debugger > Profiler, Visual Profiler, Monitors.

| Keys | |
|---|---|
| Arrows, mouse and all other keys | as in the original |
| Page Up, Page Down, Insert, Delete | take, look (talk, shop counters), rest, status |
| Space, Shift, Ctrl, Alt | as the original's keys of these names |
| W S, A D, Q E | walk, step aside, turn |
| J | jump two squares ahead |
| M | the big map, for your own stamps, notes and paths |
| I | the bag, over the wide view |
| 1 to 4 | quick slots; with Shift: the thing under the pointer lies there |
| Alt+V | wide view |
| Alt+G | gliding, or the original's steps |
| F10, Alt+M | menu: settings, mods, cheats, lists; the game stands still |
| Shift+F10 | pictures a second |
| F11, Alt+Enter | full screen |
| Alt+E | English or Japanese |
| Alt+S, Alt+L | quick save, quick load (more on the menu's page Saves) |
| F12 (hold) | fast |

Gamepad: any that is plugged in, also later. Left stick or cross: walk; L1, R1: turn; A strike, B magic, X take, Y look, Back the bag (in the original view: status), R2 the game's own menu (save, load, rest), Start this menu, L2 jump, right stick pressed the big map; right stick: pointer, A and B its two clicks. The menu's page Controls changes that, or the lines `pad_...` in `settings.ini`.

The menu's page Controls opens a page for the gamepad and one for the keyboard (`../plugin/mapper.cpp`): a drawn pad and a drawn keyboard with what each button and key does. On the gamepad's page a button is chosen by pressing it; its names and shape follow what is plugged in (Xbox, PlayStation, Switch Pro, other), or `Kind`. A key does one thing: one that is given away again is taken from what it did before. The original's own keys (arrows, space, page up ...) go on working until they get something else to do. Esc, Enter, Shift, Alt, F10, F11 and F12 stay as they are. In `settings.ini` these are the lines `key_...`; `wasd`, `jumpkey`, `mapkey` and `bagkey` of earlier versions are taken over once.

Files in the folder `work` of the player's own folder: `settings.ini`, `log.txt` (mistakes in mods), `sound.log` (which own music is used), `saves`, `backup` (before cheats), `lists`. With `RECOMPLAUNCHER_DATA` set, as RecompLauncher does, the player's own folder is `Brandish3Godot` in there, for everything. `--headless -- --prepare --game=FILE` only takes the game's files out of a copy, without a window (`import/prepare.gd`).

The folder `mods` beside `work` takes the same mods as the SDL version: settings, items, texts and music; examples are in `../repo/mods`.

The menu's page Saves (`../plugin/saves.cpp`) keeps up to 20 slots, the quick save and the last three autosaves, each an ordinary file in `work/saves` (`slot1.b3save`, `quick.b3save`, `auto1.b3save` ...). `Autosave`: off, floors (at first: on another floor, and at the end) or often (every five minutes, too). What the game itself saves with its own Save button is in `game.b3save`; loading a slot leaves it as it is, unless the slot is of another hero: then it is kept as `Replaced game`. Before each load the game in progress is kept as `Before last load`. A save is written to a new file first, which then takes the place of the old one; the old one stays as `.bak`. If writing fails, a message says so and the old save stays. A damaged file is noticed by its check sum: the `.bak` of the game's own save is used by itself. `disk0.d88` is not written for saves any more. At the first start its saves, and an earlier version's `quick.st`, are taken over; the old files stay. Earlier versions do not see the new saves.

The menu's page New game begins again from the player's own untouched floors, as the original or randomized: weapons, armour, shields, potions, elixirs, Revival Rings and gold change places, up to 5 floors away (`nearby`) or further (`everywhere`: weapons, armour and gold up to 12 floors, potions over the whole game). Keys, things of the story, spells, rings, scrolls, charms, hammers, bombs, wires, coins, poisons and whatever a floor asks for stay where they always were, so every game can be played to its end; Tantoll and the last floors have their things as always. `Monsters` gives each ordinary monster another shape from its own floor or one that uses the same pictures and rules, at most one level above what the floor had (`mixed`), or makes about one in eight of them a leader too (`mixed, with leaders`: twice the life, a quarter stronger, leaves something behind and stays dead). Bosses, guards, traps, people and whatever a floor's own program asks for stay as they are. `Shops` puts other weapons, armour and shields of the same kind and like value on the shelves and adds up to four offers, one of them a better piece; potions, hammers, wires and all else stay on sale. A shop has the same goods for the whole game. The same seed with the same choices gives the same game on every computer; it is kept in the game's own saves (four bytes that the original leaves empty) and shown on that page. What was played before goes into a free slot. This needs a disk 0 or 8 on which nobody has played, or the CD: if disk 0 has a game on it, the page asks for one once and keeps its files as `game/new.b3save`. `../plugin/randomize.cpp` has the rules.

`Kind of game`, `dungeon`: no story, eight floors made anew from the seed, with rooms, mazes, chests, a locked room and monsters. The same seed gives the same dungeon. Find the stairs: they lead down, one way, to a harder floor with another look, other monsters and better things. Those of the eighth lead back to the first. Some doors are barred: a chain in a wall on their far side opens them as a shortcut back.

On the menu's Display page the dungeon can be given an enhanced look, each part alone, all off at first: `Smooth picture` (off, smooth, painted), `Lamp light`, `Soft shadows` and `Better weather` (rain, snow, mist). `live/look.gd` and its shaders draw it over the finished picture; `look_edges.gdshader` smooths each dot once, for the others to use, so the game's own colour effects stay. How dark a map is follows from how bright its ground is drawn.

`Movies fill the screen` (on at first) enlarges the small pictures of the opening and the endings up to twice their size, as far as nothing is cut off; off shows them as the original did.

`Sharp scaling` and `Scanlines` (off, soft, strong; both off at first) are for the whole picture, films and menus too: `live/screen.gd` has the game drawn once in whole steps of its size and lays that picture on the window (`screen.gdshader`), each dot counting for as much as it covers of a point of the window. Where neither would change anything the window shows the game itself, at no cost. `live/slow.gd` writes down the seconds in which the game was not fluid, in `logs/slow.txt` of the player's folder; the session before stays as `slow-before.txt`.

`Large talks` (on at first): in the wide view, who speaks with a portrait fills the screen, half as large again and without the panels (`live/talk.gd` cuts the parts out of the game's picture). Shops keep their panels, as they are worked with them. The enhanced look is drawn anew only when something in the view has changed, not for each picture on the monitor (`live/look.gd`), and what the wide view covers of the panels is not followed (`engine::coverPanel`).

The wide view shows all that the hero could walk to on this map, so streets beyond a wall do not come and go; the original looks for ways within its own small view only, and that view still does.

`Compass map` ("turns" at first): the small map is round, with the hero in the middle and a ring that says N, E, S, W; it turns with him or keeps north above. Below it: the place's name, his square (X to the east, Y to the south, from 0) and where he looks. "off" is the square map. `Turning` ("quick" at first): the dungeon turns around the hero in 0.2 s (`live/view.gd`, `live/land.gdshader`: the views before and after, laid on each other). It is only a picture, the game has turned at once. "at once": as in the original.

`Places on the map` (on at first): shops, healers, inns, springs, gaming tables, the arena and ferries get a sign on the small map of the wide view and on the screen with the whole map (Utility, World Map Edit), once their square has been seen. Near one its name stands below the map; on the whole map the pointer shows it. Two hidden shops get theirs only after a visit (kept in `locked.txt`, too). `../plugin/hud.cpp` finds them in the lists of squares that `../repo/rules` has of each map's program, so nothing about places stands in this folder.

The big map (M, the right stick pressed, or menu, Display, `Open the big map`) shows the whole floor while the game stands still. Four tools write on it: 16 stamps, paths in four colours, notes of up to 32 letters (typed, chosen letter by letter with a gamepad, or ready-made) and an eraser. Its right side says which keys, buttons or clicks do what. Everything is kept in `mapnotes.txt` beside the settings, for each hero and floor; saves of the game know nothing of it, and dying or loading takes nothing away.

`Own stamps on small maps`, `Own paths on small maps` (both on at first): the compass map and the game's own maps show them, too, and a note can be read below the compass map on its square or beside it. `Trail of your steps` ("all maps" at first, "big map" or "off"): the last 400 squares of your way on each floor, as small dots; a new start or loading begins it anew.

The bag (I, or menu, Display, `Open the bag`; a gamepad button can be given to it under Controls) shows what the hero wears and carries over the wide view, and the game goes on meanwhile. A click uses a thing, puts it on or takes it off; the right button lays it into a quick slot, Shift and a click puts it down before the hero, or into an open chest there. With a gamepad: cross, A use, X quick slot, Y put down, B close. The game's own rules decide what goes together (`../repo/rules/quick.cpp`); if both hands do not, the other hand's thing goes into the bag. `Icons in empty slots` (on at first): an empty place under WORN shows in a dim picture what this hero can wear there; the pictures are the game's own things.

`Quick slots` (on at first): four things at the keys 1 to 4, kept in `quickslots.txt` for each hero. A weapon is put on, and pressing again brings back the one before; potions, rings and magic are used. Under Controls, `All of the cross` gives a gamepad's cross to the four slots; the left stick still walks.

`Smooth shop lists` (on at first; menu, Display): in shops and at the counter for prizes one click on an arrow moves the list by one thing, holding it goes on after a pause at about nine a second, the mouse wheel moves it, too, and the rows slide. The pointer stays. off = the original, which jumps about thirty rows a second while the button is down (`Parlour::scroll` in `../repo/draw/parlours.cpp`, `slideShelf` in `../plugin/engine.cpp`).

`Item tips` (on at first): the pointer on a thing in the bag, a box, the quick slots or on a shop's shelf shows what it is and does, its price, and power and defence now and with it. For weapons it gives the lowest and highest hit from the front, the side and behind, on the enemy ahead or hit last, else before any defence. The game has no roll for the harm itself, but the heroes choose among their blows by luck; so the engine plays 48 blows from each side on a copy of the game's memory. An enemy that guards takes less. `Damage numbers` (on at first): what a blow has done rises from who was hit. The last blow shows the life that was left. `../plugin/bag.cpp` draws all this.

`Change heroes on the way` (off at first; menu, Game): Ares, Dela, Amber and Jinza take turns. H, or a gamepad button that is given `change hero` under Controls, opens a window with the four; arrows and Enter, 1 to 4, the cross and A, or a click choose who goes on. Each has life, magic, strengths and what is worn of their own; bag, boxes, gold, keys, map and level belong to all. A weapon or armour of another hero becomes this hero's own kind when it is put on, as the game itself does it at the start of a game. Whoever comes for the first time brings the gear a new game gives them. The story stays the one of the hero the game was begun with. Not in a talk, a shop, the arena or the last fight, nor in the middle of a blow or a fall. All kinds of saves keep those who wait.

`Costume of ...` (own look at first; menu, Game, or C, X or a right click in that window): a hero looks like one of the seven hidden characters. Only the look changes. The pictures come from the player's own disk 5 (`../repo/draw/costume.cpp`).

`Status over the wide view` (on at first): in the wide view life, magic, level and strengths with the way to their next point, the small map, the things in use, the creature hit last and messages stand over the dungeon without a panel. Unknown squares of the map stay open; the number of uses turns red when little is left. A door or chest that the hero has looked at or tried and found locked gets a sign on the small map, a padlock or a chest, until it is unlocked; `locked.txt` beside the settings keeps them with the game's own clock, so a new game or a save from before does not show them. `../plugin/hud.cpp` draws it from the game's memory. Talks and questions open over the wide view, and it goes dark as a whole when the hero rests. For shops, chests, the status and options pages and saving the original's screen comes back.

`CD music` (on at first, only there with the CD): TANTOLL as a band plays it, track 3 of the CD, in place of the chip's tune. The CD's other recordings are not music of this game. `Add the CD or English` in the same place, or files dropped on the window, add it later. An own `BGM13` comes first.

`Wait in the background` (on at first): the game stands still, without a sound, while another window is in front.

## How it works

The game's rules, windows, story, music and files are the C++ of `../repo`, built as a plug-in from `../plugin`. Godot draws the dungeon itself (`live/view.gd` and the shaders) from what the rules say, and lays the game's own windows over it (`live/game.gd`).

The CD version has the same pictures, maps and texts as the disks, and the same program built once more, so its addresses differ. `../plugin/cdimport.cpp` turns each piece of the program into that of the disks by a table (`cdrecipe.inc`, made by `../tools/cdrecipe.py`): where its parts moved to, and the addresses and single numbers that differ. Code that only the disks' program has is left empty, as none of it runs; sums of such pieces are translated in `../repo/machine/cdpairs.inc`. Then it compares sums of everything and writes the same plain files as an import from the disks.

A `.chd` is read by `../plugin/disc.cpp` with libchdr (`../repo/deps/chdr`), music included.

Files: `../plugin/diskimage.cpp` reads a disk image, only for the import; `../plugin/gamefolder.cpp` checks what was taken out and writes `work/game`: the game's archives as they are, `start.b3save` (the player's files as they came with disk 0) and `new.b3save` (the same of a game nobody has played on). If neither is free of a begun game, the start screen asks for an untouched disk 0 or 8, zip or CD before the first game, or lets the player go on without new games. At the start everything is read into memory once (`../repo/machine/files.h`), and `../repo/system/filestore.cpp` answers from there when the game asks for a file. What the game itself saves goes to `saves/game.b3save`. A work folder of build 8.9 or older, with `disk0.d88` to `disk7.d88`, is taken over at the first start; its images stay where they are and are not used any more.

Settings, menu, mods and gamepad are `../repo/port`, tied in by `../plugin/controls.cpp`. A setting that belongs only to Godot is a line in the table `own` there; `_apply_settings` in `live/game.gd` puts it in force.

Build the plug-in: `../plugin/build.sh` or `../plugin/build.sh windows`. It needs godot-cpp in `../tools/godot-cpp-kit`.

## Tests

`test/live.gd` plays a script (`-- --play=FILE.json`) and compares Godot's picture with the game's own, dot by dot; the pointer is part of it. `bench` measures. Scripts are lists of steps such as `["wait",60]`, `["key",58,8]`, `["click",x,y]`, `["checks",5,3]`, `["talks","name"]`, `["door","name",x,y]`. Others send what a player's devices would, at the game's own speed: `["pad",button,seconds]`, `["stick",axis,value,seconds]`, `["press",key,"alt"]`, `["mouse",x,y,button]`.
