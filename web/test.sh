#!/bin/sh
# Tests of the browser version without a browser. Build first (build.sh). JavaScript runs in JSC, the shell that comes with macOS.
set -e
cd "$(dirname "$0")"
JSC=${JSC:-/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc}
D=../cbuild/drum
SRC=; for f in $(cat "$D/core.files"); do SRC="$SRC $D/$f"; done
cc -std=gnu99 -O2 -ffp-contract=off -I"$D" -Ic -o out/native test/native.c c/web.c $SRC
./out/native < test/perform.txt > out/native.bin
"$JSC" -m test/engine.mjs
"$JSC" -m test/hands.mjs
