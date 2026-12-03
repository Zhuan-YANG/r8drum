#!/bin/sh
# Unit tests of the drum engine on this computer. (No AddressSanitizer: its runtime hangs at start-up on macOS 26.)
set -e
cd "$(dirname "$0")"
mkdir -p out
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_seq test_seq.c seq.c pattern.c params.c -lm
./out/test_seq
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_engine test_engine.c engine.c kit.c seq.c pattern.c params.c -lm
./out/test_engine
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_control test_control.c control.c engine.c kit.c seq.c pattern.c params.c -lm
./out/test_control
cc -std=c99 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover -o out/test_ui test_ui.c ui.c control.c engine.c kit.c seq.c pattern.c params.c -lm
./out/test_ui
cc -std=c99 -O2 -Wall -Wextra -o out/host host.c engine.c kit.c seq.c pattern.c params.c -lm
./out/host out/main.wav out/phones.wav 16
