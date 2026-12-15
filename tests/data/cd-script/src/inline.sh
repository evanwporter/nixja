#!/usr/bin/env bash
set -eu
{
    printf '#include <stdio.h>\n'
    sed 's/.*/int main(void) { puts("&"); return 0; }/' src/message.txt
} > "$1"
