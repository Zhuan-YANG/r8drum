#!/bin/sh
# Unit tests of the drum engine on this computer. (No AddressSanitizer: its runtime hangs at start-up on macOS 26.)
set -e
cd "$(dirname "$0")"
mkdir -p out
# The core (core.files) has to stay free of libraries and of machines: it must compile for a browser and for Linux on ARM as it is. (Syntax
# only, so any clang will do; the browser build and its tests are in web/.)
if cc --version | grep -q clang; then
    for t in wasm32-unknown-unknown aarch64-unknown-linux-gnu armv7-unknown-linux-gnueabihf; do
        for f in $(cat core.files); do cc --target=$t -std=c99 -ffreestanding -nostdinc -fsyntax-only -Wall -Wextra -Wno-misleading-indentation "$f"; done
        echo "PASS the core compiles for $t"
    done
fi
cc -std=gnu99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_strip test_strip.c strip.c -lm
./out/test_strip
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_seq test_seq.c seq.c pattern.c params.c -lm
./out/test_seq
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_engine test_engine.c engine.c strip.c fm.c fx.c fx_reverb.c kit.c seq.c pattern.c params.c -lm
./out/test_engine
cc -std=gnu99 -O2 -Wall -Wno-misleading-indentation -fsanitize=undefined -fno-sanitize-recover -o out/test_fx test_fx.c engine.c strip.c fm.c fx.c fx_reverb.c kit.c seq.c pattern.c params.c -lm
./out/test_fx
cc -std=gnu99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_voice test_voice.c engine.c strip.c fm.c fx.c fx_reverb.c seq.c pattern.c params.c -lm
./out/test_voice
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_control test_control.c control.c engine.c strip.c fm.c fx.c fx_reverb.c kit.c seq.c pattern.c params.c -lm
./out/test_control
cc -std=gnu99 -O2 -Wall -Wno-misleading-indentation -fsanitize=undefined -fno-sanitize-recover -o out/test_project test_project.c project.c kit.c engine.c strip.c fm.c fx.c fx_reverb.c seq.c pattern.c params.c -lm
./out/test_project
cc -std=gnu99 -O2 -Wall -Wno-misleading-indentation -fsanitize=undefined -fno-sanitize-recover -o out/test_ui test_ui.c ui.c gfx.c midimap.c project.c pool.c rec.c control.c engine.c strip.c fm.c fx.c fx_reverb.c kit.c seq.c pattern.c params.c -lm
./out/test_ui
cc -std=gnu99 -O2 -Wall -Wno-misleading-indentation -fsanitize=undefined -fno-sanitize-recover -o out/test_midimap test_midimap.c $(cat core.files) -lm
./out/test_midimap
cc -std=c99 -O2 -Wall -Wextra -o out/host host.c engine.c strip.c fm.c fx.c fx_reverb.c kit.c seq.c pattern.c params.c -lm
./out/host out/main.wav out/phones.wav 16
./factory/test.sh
