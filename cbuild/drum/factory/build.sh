#!/bin/sh
# Builds the factory tool and, with "all", the card folder, the scores for the web, PIECES.md and the renders (in out/).
set -e
cd "$(dirname "$0")"
mkdir -p out
cc -std=gnu99 -O2 -ffp-contract=off -Wall -Wextra -Wno-misleading-indentation -o out/factory factory.c sounds.c ../engine.c ../strip.c ../fm.c ../fx.c ../fx_reverb.c ../kit.c ../seq.c ../pattern.c ../params.c ../project.c -lm
[ "$1" = all ] || exit 0
./out/factory build out
cp out/PIECES.md ../PIECES.md
./out/factory check
./out/factory render out
