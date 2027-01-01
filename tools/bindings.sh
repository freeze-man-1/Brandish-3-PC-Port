#!/bin/bash
# bindings.sh linux|windows: godot-cpp as the plug-in uses it, into tools/godot-cpp-kit/build-...
cd "$(dirname "$0")/godot-cpp-kit" || exit 1
T=${1:-linux}; W=(); [ "$T" = windows ] && W=(-DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++)
cmake -S src -B build-$T -DCMAKE_BUILD_TYPE=Release -DGODOTCPP_TARGET=template_release -DGODOTCPP_API_VERSION=4.8 -DGODOTCPP_BUILD_PROFILE="$PWD/profile.json" "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$PWD/=" "${W[@]}" > build-$T.log || { cat build-$T.log; exit 1; }
cmake --build build-$T -j "$(nproc)" >> build-$T.log 2>&1 || { tail -30 build-$T.log; exit 1; }
find build-$T -name 'libgodot-cpp*.a'
