#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output=../../build
mkdir -p "$output"
llvm-dlltool -m i386:x86-64 -d kernel32.def -l "$output/mod_browser_kernel32.lib"
flags=(--target=x86_64-pc-windows-msvc -std=c++17 -O2 -Wall -Wextra -Werror
    -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector)
clang++ "${flags[@]}" -c catalog.cpp -o "$output/mod_browser_catalog.obj"
clang++ "${flags[@]}" -c mod_browser.cpp -o "$output/mod_browser.obj"
lld-link /dll /noentry /nodefaultlib /machine:x64 "/out:$output/wrsr_mod_browser.dll" \
    "$output/mod_browser_catalog.obj" "$output/mod_browser.obj" "$output/mod_browser_kernel32.lib"
