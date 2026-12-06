#!/bin/sh
# A folder to put on any static web server: out/site. Build first (web/build.sh). It holds the page, three.js, drum.wasm, the factory pieces and, when
# web/build.sh found them, the files for the card that the Install page offers; with --no-card it leaves those out. LICENSES.txt holds
# R8DRUM's licence and those of what it brings along: three.js, and TI's runtime helpers inside the R8 programs.
set -e
cd "$(dirname "$0")"
[ -f out/drum.wasm ] || { echo "build first: web/build.sh" >&2; exit 1; }
S=out/site
rm -rf "$S"; mkdir -p "$S/out" "$S/vendor"
cp index.html "$S/"; cp -R css js "$S/"; cp -R vendor/three "$S/vendor/"; cp out/drum.wasm "$S/out/"; cp -R out/factory "$S/out/"
{ echo "R8DRUM, in this folder and in the R8 programs it offers:"; echo; cat ../LICENSE; echo; echo "----"; echo "three.js (vendor/three):"; echo; cat vendor/three/LICENSE; } > "$S/LICENSES.txt"
if [ "${1:-}" != --no-card ] && [ -d out/files ] && [ -n "$(ls out/files)" ]; then
  cp -R out/files "$S/out/"; { echo; echo "----"; echo "TI's runtime helpers, inside DRUM.BIN, APP.BIN and the launcher's patch (out/files):"; echo; cat ../cbuild/LICENSE-TI-RTS.txt; } >> "$S/LICENSES.txt"
fi
echo "$S: $(find "$S" -type f | wc -l | tr -d ' ') files, $(du -sk "$S" | cut -f1) KB$( [ -d "$S/out/files" ] && echo ", with $(ls "$S/out/files" | tr '\n' ' ')" )"
