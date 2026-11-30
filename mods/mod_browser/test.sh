#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
output=../../build/tests
mkdir -p "$output"
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror \
    catalog.cpp catalog_test.cpp -o "$output/mod_browser_catalog_test"
"$output/mod_browser_catalog_test"
