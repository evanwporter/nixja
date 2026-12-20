#!/usr/bin/env bash

output="./combined.txt"

find . -type f ! -path "$output" -print0 |
    while IFS= read -r -d '' file; do
        printf '\n========== %s ==========\n\n' "$file"
        cat "$file"
        printf '\n'
    done >"$output"
