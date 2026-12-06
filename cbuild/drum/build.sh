#!/bin/sh
# Build R8DRUM: out/drum.out/.dis/.map and out/DRUM.BIN (R8APPS/DRUM.BIN on the card).
set -e
cd "$(dirname "$0")"
CGT=${CGT:-/Applications/ti/ti-cgt-c6000_8.5.0.LTS}
. ../font.sh
F=../forth
mkdir -p out
[ -f ../out/r8rts.lib ] || ../build_rts.sh
"$CGT/bin/cl6x" $FONTDEF -DR8_USB_MIDI -mv6740 --abi=eabi --c99 -O2 --mem_model:data=far --mem_model:const=far \
    --no_compress --disable:sploop --interrupt_threshold=1000 --display_error_number --diag_warning=225 \
    -I"$CGT/include" -I. -I$F -I../synth --obj_directory=out --asm_directory=out -k \
    $F/entry.asm vectors.asm ../synth/hw.c ../synth/lcd.c ../synth/panel.c ../synth/battery.c \
    $F/fat.c $F/clock.c $F/reload.c $F/tramp.asm $F/usb.c $F/msc.c $F/sd.c $F/aio.c $F/forth.c $F/core.c \
    engine.c strip.c fm.c fx.c fx_reverb.c seq.c pattern.c params.c kit.c control.c project.c pool.c rec.c card.c gfx.c ui.c midimap.c audio.c main.c ../r8lib.c \
    -z l2.cmd --library=../out/r8rts.lib -o out/drum.out -m out/drum.map
"$CGT/bin/dis6x" out/drum.out > out/drum.dis
if grep -qE "\.fphead|SPLOOP" out/drum.dis; then echo "error: compact instructions or SPLOOP" >&2; exit 1; fi
python3 -I ../../tools/mkapp.py out/drum.out out/DRUM.BIN
