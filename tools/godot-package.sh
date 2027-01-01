#!/bin/bash
# godot-package.sh OUT [windows|linux]: the download for players, without anything of the original game.
# Windows: a zip. Linux: an AppImage (RUNTIME, its first part, from tools/fetch.sh), or with OUT ending in "/" the folder that goes into it.
set -e
W=$(realpath "$(dirname "$0")/.."); D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; K=$W/tools/godot-package; O=$(realpath -m "$1")
extras() { cp -r "$K/licences" "$1/"; cp "$K/recomplauncher.json" "$1/"; cp -r "$W/repo/mods" "$1/mods examples"; }
if [ "${2:-windows}" = windows ]; then
    P=$D/Brandish3; mkdir "$P"; bash "$W/tools/godot-export.sh" "$W/godot" "$P" windows
    extras "$P"; sed 's/$/\r/' "$K/README.txt" > "$P/README.txt"
    rm -f "$O"; (cd "$D" && zip -q -r -X "$O" Brandish3)
else
    P=$D/AppDir; mkdir -p "$P/usr/bin"; bash "$W/tools/godot-export.sh" "$W/godot" "$P/usr/bin" linux
    chmod +x "$P/usr/bin/Brandish3"; extras "$P"; cp "$K/README.txt" "$P/"
    cp "$K/AppRun" "$K/brandish3.desktop" "$P/"; chmod +x "$P/AppRun"; cp "$W/tools/icon/brandish3-icon-512.png" "$P/brandish3.png"; ln -s brandish3.png "$P/.DirIcon"
    case $1 in */) mkdir -p "$O"; cp -a "$P/." "$O/";; *)
        mksquashfs "$P" "$D/fs" -root-owned -noappend -comp zstd -b 1M -quiet -no-progress
        cat "${RUNTIME:-$W/deps/dl/runtime-x86_64}" "$D/fs" > "$O"; chmod +x "$O";; esac
fi
ls -la "$O"
