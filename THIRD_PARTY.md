# Parts by others

There is no emulator by others in this program. The machine in `repo/machine` was written for this port.

| part | where | licence |
|---|---|---|
| Godot 4.8 | fetched by `tools/fetch.sh` | MIT; its own parts are listed in `Godot.txt` |
| godot-cpp | fetched by `tools/fetch.sh` | MIT |
| ymfm, sound chip YM2608 | `repo/deps/ymfm` | BSD (3 clauses), Aaron Giles |
| libchdr, to read `.chd` images | `repo/deps/chdr` | BSD (3 clauses), Romain Tisserand |
| miniz, zstd (reading only), LZMA SDK (reading only), dr_flac, for libchdr | `repo/deps/chdr` | MIT; BSD; public domain, Igor Pavlov; public domain or MIT-0, David Reid |
| stb_vorbis 1.25, for music mods in OGG | `repo/deps/stb` | public domain or MIT, Sean Barrett |
| Shinonome fonts 0.9.11 | `godot/live/font.bin` is made from shnm8x16r and shnmk16 | public domain, Yasuyuki Furukawa and the /efont/ project |
| narrow letters from koi6x13.bdf | `repo/machine/b3font6.h` | terms of Serge Winitzki, to be kept with copies |
| AppImage runtime 20251108, with libfuse, squashfuse, zstd, zlib and others | first part of the Linux download, fetched by `tools/fetch.sh` | MIT; LGPL 2.1, BSD and others; source: https://github.com/AppImage/type2-runtime |
| mingw-w64 run time, libstdc++, libgcc | linked into the Windows programs | ZPL and others; GPL 3 with the GCC Runtime Library Exception |

The English translation by CODEC BABEL (https://www.romhacking.net/translations/7949/) is not part of this project. `plugin/englishplaces.inc` only
says where its lines stand in the patch that players download themselves.

The full texts are in `tools/godot-package/licences` and in each download.
