#!/bin/bash
# build.sh [linux|windows] (B3_BIN: another folder than ../godot/bin): the game's engine as a plug-in for Godot, into ../godot/bin. Only what has changed is compiled.
cd "$(dirname "$0")" || exit 1
T=${1:-linux}; KIT=../tools/godot-cpp-kit; O=obj-$T; R=../repo; mkdir -p "$O" ../godot/bin
if [ "$T" = windows ]; then C=x86_64-w64-mingw32-g++; CC=x86_64-w64-mingw32-gcc; L="winfiles.cpp -Wl,--wrap=fopen,--wrap=fopen64 -static -s"; OUT=${B3_BIN:-../godot/bin}/brandish3.windows.x86_64.dll
else C=g++; CC=gcc; L="-static-libstdc++ -static-libgcc -Wl,--no-undefined -Wl,--exclude-libs,ALL -s"; OUT=${B3_BIN:-../godot/bin}/libbrandish3.linux.x86_64.so; fi
F="-ffile-prefix-map=$KIT/= -O2 -fPIC -fvisibility=hidden -fno-strict-aliasing -DB3_LAYERS -I$R/machine -I$R/sound -I$R/port -I$R/deps/ymfm/src -I$R/deps/stb"
D="-DCHD_EXPORT= -DZ7_ST -DWANT_RAW_DATA_SECTOR=1 -DWANT_SUBCODE=1 -DVERIFY_BLOCK_CRC=1 -DLOWRAM_TARGET=0 -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_DEFLATE_APIS -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DZSTDLIB_VISIBLE= -DZSTDERRORLIB_VISIBLE= -I$R/deps/chdr/include"
G="-I$KIT/src/include -I$KIT/build-$T/gen/include -I$KIT/src/gdextension -I$KIT/build-$T/gdextension"
newest=$(find $R -name '*.h' -o -name '*.inc' -o -name '*.in' | xargs ls -t | head -1)
rm -f $O/wanted
{ for f in $R/{draw,rules,system,films,sound,machine}/*.cpp $R/port/{gamefiles,settings,menu,mods,front,hero,export,pad}.cpp $R/machine/b3text.c $R/deps/stb/stb_vorbis.c $R/deps/chdr/{src/*.c,miniz/miniz.c,zstd/zstddeclib.c,lzma/LzmaDec.c} engine.cpp floors.cpp saves.cpp randomize.cpp dungeon.cpp diskimage.cpp gamefolder.cpp cdimport.cpp disc.cpp english.cpp controls.cpp hud.cpp mapbook.cpp bag.cpp heroes.cpp page.cpp mapper.cpp plugin.cpp; do
    o=$O/$(echo "$f" | tr -d . | tr / _).o; echo "$o" >> $O/wanted
    if [ ! "$o" -nt "$f" ] || [ "$newest" -nt "$o" ] || [ engine.h -nt "$o" ] || [ hudparts.h -nt "$o" ] || [ controls.h -nt "$o" ] || [ mapper.h -nt "$o" ] || [ saves.h -nt "$o" ] || [ cdimport.h -nt "$o" ] || [ english.h -nt "$o" ] || [ disc.h -nt "$o" ] || [ gamefolder.h -nt "$o" ] || [ diskimage.h -nt "$o" ] || { [ "$f" = cdimport.cpp ] && { [ cdrecipe.inc -nt "$o" ] || [ cdsums.inc -nt "$o" ]; }; } || { [ "$f" = english.cpp ] && [ englishplaces.inc -nt "$o" ]; }; then
        case $f in *ymfm*) echo "$C -std=c++20 $F -w -c $f -o $o";; *chdr*) echo "$CC $F $D -w -c $f -o $o";; *.c) echo "$CC $F -w -c $f -o $o";; disc.cpp) echo "$C -std=c++20 $F -DCHD_EXPORT= -I$R/deps/chdr/include -Wall -Wextra -c $f -o $o";; plugin.cpp) echo "$C -std=c++20 $F $G -c $f -o $o";; *) echo "$C -std=c++20 $F -Wall -Wextra -Wno-misleading-indentation -c $f -o $o";; esac; fi; done; } > $O/todo
for o in $O/*.o; do grep -qxF "$o" $O/wanted || rm -f "$o"; done      # of sources that are gone
nice xargs -P 4 -d '\n' -I{} sh -c '{}' < $O/todo || { echo "not built"; exit 1; }
$C -shared -o $OUT $O/*.o $(find $KIT/build-$T -name 'libgodot-cpp*.a') $L && ls -la $OUT
