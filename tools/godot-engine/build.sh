#!/bin/bash
# build.sh [windows|linux] [optimize]: Godot 4.8 with only what the game needs -> out/windows_small.exe or out/linux_small
# Linux: on an old system (Ubuntu 22.04), so that it runs on others, too. Needs pkg-config and wayland-scanner.
cd "$(dirname "$0")" || exit 1
T=${1:-windows}
# the source is unpacked when it is not there (about 1.1 GB with its objects; may be deleted again afterwards)
[ -d godot-4.8-stable ] || { sha256sum -c <(awk '{print $1"  godot-4.8-stable.tar.xz"}' godot-4.8-stable.tar.xz.sha256) && tar -xJf godot-4.8-stable.tar.xz && patch -p1 -d godot-4.8-stable < SConstruct.patch || exit 1; }
cd godot-4.8-stable || exit 1
ON="gdscript freetype text_server_fb svg zip"
M="modules_enabled_by_default=no"; for m in $ON; do M="$M module_${m}_enabled=yes"; done
if [ "$T" = linux ]; then P="platform=linuxbsd use_static_cpp=yes speechd=no"; else P="platform=windows use_mingw=yes d3d12=no angle=no"; fi
nice ../scons-env/bin/scons -j4 $P arch=x86_64 target=template_release production=yes lto=full optimize=${2:-size} debug_symbols=no \
  disable_3d=yes disable_physics_2d=yes disable_navigation_2d=yes disable_xr=yes vulkan=no forward_plus_renderer=no forward_mobile_renderer=no \
  accesskit=no $M build_profile=../brandish3.gdbuild progress=no || exit 1
mkdir -p ../out
if [ "$T" = linux ]; then cp "$(ls -t bin/godot.linuxbsd.template_release* | head -1)" ../out/linux_small && strip ../out/linux_small
else cp "$(ls -t bin/*template_release*.exe | grep -v console | head -1)" ../out/windows_small.exe && x86_64-w64-mingw32-strip ../out/windows_small.exe; fi
ls -la ../out
