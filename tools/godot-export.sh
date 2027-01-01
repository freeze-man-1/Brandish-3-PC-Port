#!/bin/bash
# godot-export.sh PROJECT OUT [windows|linux]: the game as a folder that can be started without Godot
# With our own smaller engine (tools/godot-engine/build.sh) if it has been built; B3_FULL=1: with Godot's own full one
T=$(realpath "$(dirname "$0")"); P=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2"); D=$(mktemp -d)
if [ "${3:-windows}" = linux ]; then N=Linux; F=linux_release.x86_64; S=linux_small; G=Brandish3; else N=Windows; F=windows_release_x86_64.exe; S=windows_small.exe; G=Brandish3.exe; fi
E=$T/godot-templates/x; mkdir -p $D/godot/export_templates/4.8.stable; [ -d $E ] && ln -s $E/* $D/godot/export_templates/4.8.stable/
SMALL=${B3_ENGINE:-$T/godot-engine/out/$S}
if [ -z "$B3_FULL" ] && [ -f "$SMALL" ]; then ln -sf "$SMALL" $D/godot/export_templates/4.8.stable/$F; echo "smaller engine"; else echo "full engine"; fi
XDG_DATA_HOME=$D $T/godot/Godot_v4.8-stable_linux.x86_64 --headless --path "$P" --export-release $N "$O/$G" 2>&1 | grep -iE "error|warning|fail"
rm -r $D; ls -la "$O"; [ -f "$O/$G" ] && [ -n "$(ls "$O"/*brandish3*.{dll,so} 2>/dev/null)" ]
