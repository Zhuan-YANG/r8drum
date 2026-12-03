#!/bin/sh
# Unit tests of the drum engine on this computer. (No AddressSanitizer: its runtime hangs at start-up on macOS 26.)
set -e
cd "$(dirname "$0")"
mkdir -p out
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_seq test_seq.c seq.c pattern.c params.c -lm
./out/test_seq
