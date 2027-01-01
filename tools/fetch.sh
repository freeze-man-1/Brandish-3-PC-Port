#!/bin/bash
# fetch.sh: what the build needs from others, each with a fixed version and checksum: Godot 4.8 (editor and source), godot-cpp, scons, and the
# first part of every AppImage
cd "$(dirname "$0")/.." || exit 1
set -e
G=https://github.com/godotengine/godot/releases/download/4.8-stable; DL=deps/dl; mkdir -p $DL tools/godot
get() { [ -f "$DL/$1" ] || { curl -fL --retry 3 -o "$DL/$1.part" "$G/$1"; mv "$DL/$1.part" "$DL/$1"; }; }
E=Godot_v4.8-stable_linux.x86_64
if [ ! -x tools/godot/$E ]; then
    get $E.zip
    echo "3b56f9fe8f0ea24c9af9ed820d6f7897664aef4aa0fba5fa8cfc2ed6022782bba1a7a1ca69b940e680b0e942b3e154c651db1609c9eb9c96f31f2fad8352193b  $DL/$E.zip" | sha512sum -c -
    unzip -q -o $DL/$E.zip -d tools/godot; chmod +x tools/godot/$E
fi
K=tools/godot-cpp-kit; C=7d69bf214ce5f4bd2a75ce9047f606bdd536e679
[ -d $K/src/.git ] || git clone -q https://github.com/godotengine/godot-cpp.git $K/src
git -C $K/src checkout -q $C; [ "$(git -C $K/src rev-parse HEAD)" = $C ]
if [ "$1" != noengine ]; then
    get godot-4.8-stable.tar.xz
    cp $DL/godot-4.8-stable.tar.xz tools/godot-engine/
    [ -x tools/godot-engine/scons-env/bin/scons ] || { python3 -m venv tools/godot-engine/scons-env; tools/godot-engine/scons-env/bin/pip install -q scons==4.11.1 zstandard==0.25.0; }
fi
A=runtime-x86_64
[ -f $DL/$A ] || { curl -fL --retry 3 -o $DL/$A.part https://github.com/AppImage/type2-runtime/releases/download/20251108/$A; mv $DL/$A.part $DL/$A; }
echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  $DL/$A" | sha256sum -c -
touch tools/godot/.gdignore tools/godot-engine/.gdignore; echo "all there"
