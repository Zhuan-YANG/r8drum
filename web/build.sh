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
    $CC --target=wasm32-unknown-unknown -std=c99 -O2 -Wall -Wextra -Wno-misleading-indentation -ffreestanding -nostdinc -ffp-contract=off -mbulk-memory -flto -DDM_WEB -I"$D" -Ic \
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

# For the Install page, the R8's programs and the launcher's patch: out/files. A program is built here again, with our own font, when one of
# its sources is newer than what was built, so that the page never offers an old one; that needs TI's compiler. The launcher's patch also
# needs your own R8SYS.BIN, in fw/ or named by R8SYS. Without them the page still explains everything, but offers less
CL6X=${CGT:-/Applications/ti/ti-cgt-c6000_8.5.0.LTS}/bin/cl6x
mkdir -p out/files; rm -f out/files/DRUM.BIN out/files/APP.BIN out/files/launcher.json
newer() { b=$1; shift; [ ! -f "$b" ] || [ -n "$(find "$@" -path '*/out' -prune -o -type f -newer "$b" \( -name '*.[ch]' -o -name '*.asm' -o -name '*.cmd' -o -name '*.sh' -o -name '*.txt' \) -print | head -1)" ]; }
built() {   # built app file sources...: cbuild/<app>/out/<file>, made again first if a source is newer. Fails if it is missing or old
  d=../cbuild/$1; b=$d/out/$2; shift 2
  newer "$b" "$d" "$@" || return 0
  if [ ! -x "$CL6X" ]; then echo "$b is missing or older than its sources, and there is no TI compiler: the Install page will not offer it"; return 1; fi
  (cd "$d" && env -u FONT ./build.sh >/dev/null) || exit 1; echo "built again: $b"
}
built drum DRUM.BIN ../cbuild/forth ../cbuild/synth ../cbuild/r8lib.c ../cbuild/font.sh && cp ../cbuild/drum/out/DRUM.BIN out/files/
built chooser APP.BIN ../cbuild/forth ../cbuild/synth ../cbuild/r8lib.c ../cbuild/font.sh && cp ../cbuild/chooser/out/APP.BIN out/files/
FW=${R8SYS:-../fw/R8SYS.BIN}
if [ ! -f "$FW" ]; then echo "no $FW: the Install page cannot make the launcher firmware"
elif built launcher launch.out ../cbuild/r8rt.c ../cbuild/r8lib.c; then python3 -I ../tools/mkwebpatch.py "$FW" ../cbuild/launcher/out/launch.out out/files/launcher.json; fi
