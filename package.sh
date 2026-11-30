#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output=build/workshop/panel-foundry
plugins="$output/content/tesmioloader/plugins"
mkdir -p "$plugins"
cp build/wrsr_gui.dll "$plugins/"
cp LICENSE "$output/content/LICENSE.txt"
cp README.md README.ru.md "$output/content/"
cp workshop/* "$output/"
git archive --format=zip --prefix=panel-foundry/ -o "$output/content/source.zip" HEAD -- . \
    ':(exclude)examples' \
    ':(exclude)bindings/c/examples' \
    ':(exclude)bindings/cpp/examples' \
    ':(exclude)bindings/python/examples' \
    ':(exclude)bindings/rust/example'
printf 'Upload content from %s\n' "$output/content"
