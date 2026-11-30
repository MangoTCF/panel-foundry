#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output=../build/examples
mkdir -p "$output"

for example in styled_menu residence_toolbar construction_palette; do
    clang++ --target=x86_64-pc-windows-msvc -std=c++17 -O2 -Wall -Wextra -Werror \
        -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector \
        -c "$example.cpp" -o "$output/$example.obj"
    lld-link /dll /noentry /nodefaultlib /machine:x64 \
        "/out:$output/foundry_example_$example.dll" "$output/$example.obj"
done
