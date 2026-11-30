#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p build
steam_game="${HOME}/.local/share/Steam/steamapps/common/SovietRepublic"
game_dir="${1:-${WRSR_GAME_DIR:-$steam_game}}"
python3 tools/extract_gui.py --game "$game_dir" --header build/gui_profile.h --report build/gui_profile.json
llvm-dlltool -m i386:x86-64 -d kernel32.def -l build/kernel32.lib
target=x86_64-pc-windows-msvc
cxxflags=(--target="$target" -std=c++17 -Ibuild -O2 -Wall -Wextra -Werror
    -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector)
linkflags=(/dll /noentry /nodefaultlib /machine:x64)
clang++ "${cxxflags[@]}" -c resident_relocation.cpp -o build/resident_relocation.obj
clang++ "${cxxflags[@]}" -c gui/wrsr_gui.cpp -o build/wrsr_gui.obj
clang++ "${cxxflags[@]}" -c gui/native_calls.cpp -o build/native_calls.obj
clang --target="$target" -c gui/call_bridge.s -o build/call_bridge.obj
clang --target="$target" -c gui/toolbar.s -o build/toolbar.obj
lld-link "${linkflags[@]}" /out:build/wrsr_gui.dll build/wrsr_gui.obj build/toolbar.obj build/native_calls.obj build/call_bridge.obj build/kernel32.lib
lld-link "${linkflags[@]}" /out:build/resident_relocation.dll build/resident_relocation.obj build/kernel32.lib
./mods/mod_browser/build.sh
