#!/bin/sh
# Build the browser version of R8DRUM: out/drum.wasm. Needs a C compiler that can write LLVM bitcode for wasm32 and a wasm linker.
#   WASM_CC  default: clang (Apple's is enough: it has no wasm back end, but it only writes bitcode here)
#   WASM_LD  default: wasm-ld if there is one, else the linker inside the Rust toolchain
set -e
cd "$(dirname "$0")"
D=../cbuild/drum
CC=${WASM_CC:-clang}
if [ -n "${WASM_LD:-}" ]; then LD=$WASM_LD
elif command -v wasm-ld >/dev/null; then LD=wasm-ld
elif command -v rustc >/dev/null; then LD=$(ls "$(rustc --print sysroot)"/lib/rustlib/*/bin/rust-lld | head -1)
else echo "error: no wasm linker (install LLVM's lld or Rust, or set WASM_LD)" >&2; exit 1; fi
case $LD in *rust-lld) FLAVOR="-flavor wasm" ;; *) FLAVOR= ;; esac
mkdir -p out/obj; rm -f out/obj/*.bc
SRC="c/web.c c/stock.c $D/factory/sounds.c"
for f in $(cat "$D/core.files"); do SRC="$SRC $D/$f"; done
for f in $SRC; do                               # contract=off: a*b+c is rounded twice everywhere, so that every build sounds the same to the last bit
    $CC --target=wasm32-unknown-unknown -std=c99 -O2 -Wall -Wextra -Wno-misleading-indentation -ffreestanding -nostdinc -ffp-contract=off -mbulk-memory -flto -I"$D" -Ic \
        -c "$f" -o "out/obj/$(basename "$f" .c).bc"
done
"$LD" $FLAVOR --no-entry --stack-first -z stack-size=262144 --lto-O2 -O2 --strip-all --import-undefined -o out/drum.wasm out/obj/*.bc
ls -l out/drum.wasm | awk '{ print "out/drum.wasm: " $5 " bytes" }'

# The factory pieces (cbuild/drum/factory) for the lessons that play them: their project, which the page puts on the browser's card, and their
# scores. Built with this computer's C compiler; the lessons make the samples in the browser. For the Install page, which puts the pieces on an
# R8's card too, their samples as the card has them: out/factory/card, listed in card.txt
"$D/factory/build.sh"; (cd "$D/factory" && ./out/factory build out >/dev/null)
mkdir -p out/factory; gzip -9n < "$D/factory/out/card/R8DRUM/PROJECTS/FACTORY.R8D" > out/factory/FACTORY.R8D.gz; cp "$D/factory/out/factory.json" out/factory/
rm -rf out/factory/card; mkdir -p out/factory/card/R8DRUM/SAMPLES; cp -R "$D/factory/out/card/R8DRUM/SAMPLES/FACTORY" out/factory/card/R8DRUM/SAMPLES/
(cd out/factory/card && find R8DRUM -type f | LC_ALL=C sort) > out/factory/card.txt
ls -l out/factory/FACTORY.R8D.gz | awk '{ print "out/factory: the project, " $5 " bytes gzipped, the scores, and for the card" }'; echo "  $(wc -l < out/factory/card.txt | tr -d ' ') samples, $(du -sk out/factory/card | cut -f1) KB" 

# For the Install page, what has been built of the rest (the R8's programs need TI's compiler, the launcher's patch your own R8SYS.BIN, in
# fw/ or named by R8SYS): out/files. Without them the page still explains everything, but offers less
mkdir -p out/files
for f in ../cbuild/drum/out/DRUM.BIN ../cbuild/chooser/out/APP.BIN; do if [ -f "$f" ]; then cp "$f" out/files/; else echo "no $f: the Install page will not offer it"; fi; done
FW=${R8SYS:-../fw/R8SYS.BIN}
if [ -f "$FW" ] && [ -f ../cbuild/launcher/out/launch.out ]; then python3 -I ../tools/mkwebpatch.py "$FW" ../cbuild/launcher/out/launch.out out/files/launcher.json
else echo "no $FW or launcher build: the Install page cannot make the launcher firmware"; fi
