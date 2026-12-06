#!/bin/sh
# The factory pieces: the tool built with the undefined-behaviour checker, the project made and read back, the scores and the renders checked.
set -e
cd "$(dirname "$0")"
mkdir -p out
cc -std=gnu99 -O2 -ffp-contract=off -Wall -Wextra -Wno-misleading-indentation -fsanitize=undefined -fno-sanitize-recover -o out/factory_t factory.c sounds.c ../engine.c ../strip.c ../fm.c ../fx.c ../fx_reverb.c ../kit.c ../seq.c ../pattern.c ../params.c ../project.c -lm
./out/factory_t build out/t > /dev/null
r=0; ./out/factory_t test > out/test.txt || r=$?
grep -v '^|' out/test.txt || true
exit $r
