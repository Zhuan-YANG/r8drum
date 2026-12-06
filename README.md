# R8DRUM

A drum machine for the Zoom R8 multitrack recorder. It runs as an app on the R8 itself, with no computer needed: eight tracks of samples or FM, a sequencer with a lock on every parameter and micro timing for every note, send effects and a sidechain compressor, separate mixes for the line out and the headphones, and USB MIDI.

[cbuild/drum/SPEC.md](cbuild/drum/SPEC.md) describes version 1, and its section 10 lists the milestones.

It also runs in a web browser: [zhuan-yang.github.io/r8drum](https://zhuan-yang.github.io/r8drum/) is a playable R8 with the same engine and a lesson for each demo piece, and its Install page puts the launcher, R8DRUM and the demo pieces on a card.

**Status (7 December 2026).** Milestones 1 to 6 run on an R8. Sixteen FM voices with every effect and the compressor use 73% of the CPU without dropouts. Projects with their samples, the sample browser, recording from the inputs and songs are tested on an R8, and the card passes `fsck_msdos` after saving; interrupted saves are tested in the simulator only. Milestone 7, optimisation and battery behaviour, has not started.

## Built on Andrew Turley's work

R8DRUM stands on [zoom-r8-hardware-and-firmware](https://github.com/aturley/zoom-r8-hardware-and-firmware) by Andrew Turley. He worked out how the R8's hardware and stock firmware work, and how to run new code on it safely. From that he built the launcher, which adds RUN APP to the stock firmware, and the Forth core, with USB, the SD card and the file system. He also wrote the panel and LCD drivers, a simulator of the R8's processor, and a writeup for anyone who wants to write firmware for the R8.

R8DRUM is one of those apps. Its firmware is linked with his core and drivers, it is started by his launcher, and it is tested in his simulator. Everything from his repository is kept here under his MIT licence, and his commits are at the start of the history. A few of his files have small changes R8DRUM needed: USB MIDI, the card, the panel, one simulator instruction and some notes in the writeup.

<p align="center"><img src="images/r8.jpg" width="560" alt="A Zoom R8 running Andrew Turley's Forth app: its LCD shows the Forth console in his font"></p>

## Layout

| Directory | Contents |
| --- | --- |
| `cbuild/drum/` | R8DRUM: specification, source and tests |
| `cbuild/` (the rest) | From Andrew Turley: the launcher, the Forth core and drivers R8DRUM uses, his other apps (Forth, Sampler, Blippoo, PADTEST, POWERLOG, the chooser) and utilities |
| `tools/` | From Andrew Turley: firmware image handling, packaging, the C674x simulator, card deploy and the test runner. Added for R8DRUM: the files named `drum*`, `test_drum*` and `test_project.py`, `midiio.swift` and `multirec.swift`: tests in the simulator, and tools that play and measure a real R8 over MIDI and through an audio interface |
| `writeup/` | Andrew Turley's notes on the R8's hardware, stock firmware, safety, techniques and panel protocol |
| `images/` | Photos for this README |
| `.claude/` | For Claude Code: the `groovebox-design` skill (general principles for deciding a groovebox's controls and features), Andrew Turley's `r8-firmware` skill (how to work on the R8 safely) and his hook (`tools/r8guard.py`) that blocks commands breaking the safety rules |

## Disclaimer

**Use this at your own risk.** Installing the launcher rewrites your R8's firmware, and R8DRUM runs code on it that Zoom never made or tested. A failed or interrupted update, a mistake in this code, or a build that went wrong can leave your R8 unusable, damage the SD card or lose the recordings on it. [Safety and recovery](writeup/02-safety-and-recovery.md) explains what can and cannot be undone and how to go back to the stock firmware, but nothing guarantees that this works on your unit. Back up the card before you start.

As the [licence](LICENSE) says, the software comes without warranty of any kind, and its authors are not liable for any damage to your R8, your card, your recordings or anything else.

This project is not affiliated with, endorsed or supported by Zoom Corporation. Zoom and the R8 are named here only to say which hardware it runs on. Changing the firmware may end any support you would get from Zoom.

## Build and run

Read the disclaimer above and [Safety and recovery](writeup/02-safety-and-recovery.md) first. Then:

1. Follow [Getting started](writeup/getting-started.md) up to the launcher on your R8 (steps 1 to 6). This needs TI's C6000 code generation tools (`cl6x`) and your own copy of the stock firmware 1.17, as described there.
2. Build R8DRUM with `./cbuild/drum/build.sh` and copy `cbuild/drum/out/DRUM.BIN` to `R8APPS/DRUM.BIN` on the card.
3. On the R8: TOOL → SD CARD → RUN APP, then pick `DRUM.BIN` from the list.

`cbuild/drum/test.sh` runs the engine's tests on a computer with any C compiler. `python3 tools/test_drum.py` runs the built app in the simulator.

## What you need to supply

This repository contains no Zoom code. The launcher build and several tests read your own copy of the stock firmware:

1. Create a directory `fw/` at the top of this repository (git ignores it).
2. Put your stock `R8SYS.BIN` (version 1.17) in it. Zoom publishes it with the R8 firmware update.

A few tests compare against captures from a real unit, which they read from `data/` (also ignored).

## Licence

MIT: see [LICENSE](LICENSE), which carries Andrew Turley's copyright and ours. It covers the code, tools and writeup in this repository, including the apps' LCD font, which was drawn for Andrew Turley's repository (`cbuild/forth/font.txt`). An optional build (`FONT=stock`) uses the stock font from your own firmware instead; binaries built that way contain Zoom's data and shouldn't be shared. It does not cover Zoom's firmware, which you supply yourself, or the launcher image a build makes from it (see [writeup/03-installing.md](writeup/03-installing.md)).
