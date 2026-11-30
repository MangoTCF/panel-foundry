#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output=../../build/bindings
mkdir -p "$output"
llvm-dlltool -m i386:x86-64 -d host/kernel32.def -l "$output/python_kernel32.lib"
clang++ --target=x86_64-pc-windows-msvc -std=c++17 -O2 -Wall -Wextra -Werror \
    -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector \
    -c host/wrsr_gui_python.cpp -o "$output/wrsr_gui_python.obj"
lld-link /dll /noentry /nodefaultlib /machine:x64 "/out:$output/wrsr_gui_python.dll" \
    "$output/wrsr_gui_python.obj" "$output/python_kernel32.lib"
