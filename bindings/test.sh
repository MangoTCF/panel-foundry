#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output="$PWD/../build/bindings"
mkdir -p "$output"
target=x86_64-pc-windows-msvc
common=(--target="$target" -O2 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector)
clang "${common[@]}" -std=c11 -c c/examples/menu_client.c -o "$output/menu_c.obj"
clang++ "${common[@]}" -std=c++17 -fno-exceptions -fno-rtti -c cpp/examples/menu_client.cpp -o "$output/menu_cpp.obj"
lld-link /dll /noentry /nodefaultlib /machine:x64 "/out:$output/gui_c_example.dll" "$output/menu_c.obj"
lld-link /dll /noentry /nodefaultlib /machine:x64 "/out:$output/gui_cpp_example.dll" "$output/menu_cpp.obj"
bash python/build.sh

export CARGO_TARGET_DIR="$output/rust"
cargo rustc --locked --offline --release --target "$target" --manifest-path rust/example/Cargo.toml -- \
    -C linker=lld-link -C link-arg=/noentry -C link-arg=/nodefaultlib
install -m 0644 "$CARGO_TARGET_DIR/$target/release/wrsr_gui_rust_example.dll" "$output/gui_rust_example.dll"

clang -std=c11 -Wall -Wextra -Werror tests/abi.c -o "$output/abi"
"$output/abi" > "$output/c.abi"
cargo run --locked --offline --quiet --manifest-path rust/Cargo.toml --example abi_report > "$output/rust.abi"
diff -u "$output/c.abi" "$output/rust.abi"
python3 -B tests/python_abi.py "$output/c.abi"
