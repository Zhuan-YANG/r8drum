#!/bin/sh
# Build the cycle benchmark (out/bench.out) for tools/test_drum_cycles.py.
set -e
cd "$(dirname "$0")"
CGT=${CGT:-/Applications/ti/ti-cgt-c6000_8.5.0.LTS}
mkdir -p out
[ -f ../out/r8rts.lib ] || ../build_rts.sh
"$CGT/bin/cl6x" -mv6740 --abi=eabi --c99 -O2 --mem_model:data=far --mem_model:const=far \
    --no_compress --disable:sploop --interrupt_threshold=1000 --display_error_number --diag_warning=225 \
    -I"$CGT/include" -I. -I../synth -I../forth --obj_directory=out --asm_directory=out -k \
    ../forth/entry.asm bench.c engine.c strip.c fx.c kit.c seq.c pattern.c params.c fm.c fx_reverb.c ../r8lib.c \
    -z ../forth/l2.cmd --library=../out/r8rts.lib -o out/bench.out -m out/bench.map
