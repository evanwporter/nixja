#!/usr/bin/env bash

dir="${1:-.}"
output="${2:-output.txt}"

find "$dir" -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 |
    sort -z |
    while IFS= read -r -d '' file; do
        printf '\n========== %s ==========\n\n' "$file"
        cat -- "$file"
        printf '\n'
    done >"$output"
