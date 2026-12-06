# R8DRUM in a browser

The drum machine of `cbuild/drum`, running on a web page: the same engine, sequencer, panel logic and display, compiled to WebAssembly, in a three-dimensional model of the R8. Nothing is sent anywhere; any static web server will do.

```sh
web/build.sh             # web/out/drum.wasm
python3 web/serve.py     # http://localhost:8008
web/test.sh              # the engine, without a browser
python3 web/test/page.py # the page, in Chrome without a window; pictures in web/out/pictures
```

**The player's guide in Chinese** is `web/GUIDE.zh.md`, since Chinese is kept to `web/`. It follows `cbuild/drum/GUIDE.md`, the guide of record: a change there is made here too.

**What it keeps.** Published, the page keeps the visitor's projects in the browser's database and a few settings (language, desk, hands, nails) in its local storage. Opened from this computer (`localhost`), it keeps nothing and reads nothing kept before: every visit is a first one, as a new visitor sees it, and only switching off and on again within it keeps the work. `?keep` keeps, as the published page does (`js/store.js`).

**What the build needs.** No SDK. `clang` (Apple's will do) writes LLVM bitcode for wasm32, and a wasm linker turns it into code: `wasm-ld`, or the `rust-lld` that comes with a Rust toolchain. Set `WASM_CC` and `WASM_LD` for others. The tests use `jsc`, which is part of macOS.

**To publish**, `web/dist.sh` puts what a web server needs into `web/out/site`, with `LICENSES.txt` (R8DRUM, three.js, and TI's runtime helpers inside the R8 programs, `cbuild/LICENSE-TI-RTS.txt`); `--no-card` leaves the files for the card out. `SITE=web/out/site python3 web/test/page.py` tries that folder instead of `web/`.

**What a release offers** is named by SHA-256 sums: `web/sums.sh` prints one for each R8 program the Install page offers (DRUM.BIN, APP.BIN, the launcher's patch) and one for FACTORY with its samples; given a card's root (or `web/out/site`) it prints the same for what is there. Note them when a build is tried on an R8; the Install page also shows DRUM.BIN's.

**On GitHub Pages**, `web/pages.sh DRUM.BIN=… APP.BIN=… launcher.json=… FACTORY=…` runs `dist.sh` and commits its folder to the local branch `site`, but only from a commit with nothing changed beside it, and only when what the folder offers has exactly the sums given, those of the build that was tried; they go into the commit. It puts it under `web/` there, with a workflow that publishes it when `site` is pushed (the page is static and uses relative paths, so it works under `https://NAME.github.io/REPOSITORY/`). It pushes nothing. Once, on GitHub: Settings > Pages > Source: GitHub Actions, and Settings > Environments > github-pages: allow the branch `site`.

**The Install page** offers files for the card when TI's compiler is there: `cbuild/drum/out/DRUM.BIN` and `cbuild/chooser/out/APP.BIN`, which `web/build.sh` builds again (with our own font) whenever one of their sources is newer, so that the page never offers an old one; without the compiler an old one is left out, not offered. Also the launcher's patch, which `tools/mkwebpatch.py` makes from `cbuild/launcher/out/launch.out` and your own stock `R8SYS.BIN` (in `fw/`, or named by `R8SYS=`). The patch carries only our own bytes; what the launcher takes over from Zoom's firmware is copied from the visitor's file. Without these files the page still explains everything. `page.py` tries the patch when it finds the same files. The demo pieces always go along: `R8DRUM/PROJECTS/FACTORY.R8D` and the samples it uses in `R8DRUM/SAMPLES/FACTORY`, copied by `web/build.sh` from the factory build's card into `out/factory` (about 3 MB, fetched only when the files are made). A card set up before can get them alone.

## Switching it on

As on an R8: the POWER switch starts Zoom's firmware, whose top screen shows the project PRJ000, the name the firmware gives a new one. TOOL → SD CARD → RUN APP opens the launcher's app list, and ENTER on DRUM.BIN starts R8DRUM. The firmware's screens are a sketch after the R8's manual, in our own font; only the way to RUN APP works. Until R8DRUM runs, the panel shows its own printing without R8DRUM's tape, the drum machine is silent and reads the faders when it starts. The lesson beside the panel says each key; a button skips the way, and whatever on the page needs the drum machine (a sound put on a track, a piece, a lesson) starts it at once.

## The factory pieces

The eight pieces of `cbuild/drum/factory` are lessons too, in the project FACTORY, each in two parts (D40), both made by the factory tool into `out/factory/factory.json`:

- **Its sounds:** each track's sound, made again on the panel page by page, from an empty track or from the pattern it grows out of, then the pattern's effects. Start, a button of the page, puts the track back where its part starts (notes and locks stay); the lesson says so, since the R8 has no key that resets only a track's sound (effects: EFFECT + STOP, one at a time). Page buttons are drawn dark in the lesson's text, the R8's keys amber. the lesson says the next key, fader or turn of the wheel and goes on when the display has shown the value for a second, so that turning through it is not enough. At the end the sound is the factory's; RHYTHM + F3 brings that back at once too.
- **Playing it:** the score, cue by cue, as the music goes. Listen lets R8DRUM play it by itself, through the panel alone. Its time runs while the R8 plays: a STOP the score does not have makes it wait where the pattern's round began, because PLAY starts the pattern from its first step. Each cue is marked done (green, with a tick) or missed (red, said once more with its bar) in the text and on the score: what the machine shows counts for the mutes, the tempo, PLAY and STOP, what was touched for the gestures. A mute names the pads that differ from the score at that point.
- The text under the R8 only grows within a lesson, so the 3D view, which is fitted to the space above it, keeps its size while the words change. The colour of the text says whether a step is right.

`test.sh` plays every piece through the panel and compares each bar's loudness with the factory tool's renders; then it does every sound lesson through the panel as a player is told to, and compares every value of every pattern with FACTORY's.

## Rubber hands

Connect a gamepad and press a button, or choose a look under **Hands**.

| | Left hand | Right hand |
| --- | --- | --- |
| Move | left stick, or W A S D | right stick, or I J K L or the arrows |
| Next finger down | LT, or E | RT, or U |
| Last finger up (held: all) | LB, or Q | RB, or O |
| Shake (held: on every beat) | left stick pressed in, or R | right stick pressed in, or Y |

- Fingers go down in the order index, middle, ring, little, thumb, and stay on what they pressed while the hand goes on. They come up in the reverse order, so a combination works like brackets: hold a step, take a fader, let go of the fader, let go of the step.
- While a hand holds a fader, its stick pushes that fader up and down (all faders that the hand holds). On the wheel, circles of the stick turn it.
- How fast the trigger is pulled is how hard a pad is hit.
- Put two fingers down and move the stick round and round them.
- A shake flicks the whole hand, and the rubber fingers whip after it. Held, it shakes on every beat while the music plays, and on and on while it doesn't.
- The nails of the pink hands take a colour from the row under **Hands**, or one of your own.
- Now and then a black cat as big as a real one comes over the desk, when nobody has touched the R8 for a while, or at once when it is let onto the desk. It walks over the R8, so mostly its legs and belly are in the picture. Its paws play the pads they come down on, and STOP, as a plain stop (never while a key is held, when STOP would clear, nor while a factory piece plays itself), and nothing else: it can change or stop the music for a moment, but not what has been made. It may knead the pads, or bite a rubber finger and tug at it until that hand is shaken.

## How it works

| File | What it does |
| --- | --- |
| `../cbuild/drum/app.[ch]`, `core.files` | The instrument without a machine around it, shared with the R8; the list of portable sources |
| `c/web.[ch]` | What JavaScript calls |
| `c/stock.c` | The R8 before R8DRUM runs: the firmware's top screen and menus as a sketch, and the launcher's app list |
| `js/worklet.js` | Runs all of it in the audio thread: sound, keys, LCD, saving. About 57 times a second it sends the lights, and half as often the picture |
| `js/machine.js` | The page's end: power, keys, faders, the state last shown |
| `js/disk.js`, `js/store.js` | The card. Project files are the R8's own `.R8D` files, kept in pieces in the browser's database |
| `js/panel.js` | One table of every control: place, key ID, what it does in R8DRUM, which computer key works it |
| `js/scene.js` | The model, made from that table |
| `js/decor.js` | The desk: six surfaces painted once by the graphics card, things to push about, and whole sets (everyday, Christmas, New Year). The coffee trembles with the level, the plant nods, the cat waves once a beat, the fairy lights run with the steps |
| `js/tuxedo.js` | The black cat that comes by: its way over the R8, its gait, its paws on the pads, kneading and biting |
| `js/input.js` | Mouse, touch, keyboard |
| `js/hands.js` | Two rubber hands: which fingers are down on what, and how they stretch, twist and spring back. No drawing, so `test/hands.mjs` can play with them |
| `js/handmesh.js` | What they look like: one hand sculpted as a distance field, in three looks, whose skin follows the fingers |
| `js/gamepad.js` | A gamepad, or the computer's keys in its place |
| `js/coach.js` | The lessons, which watch what the player does |
| `js/pieces.js`, `js/perform.js` | A factory piece: its score as a lesson; the score played by itself in the worklet, on the panel alone |
| `js/sound.js` | A piece's sound lesson: from what the panel shows, the next move |
| `js/pieces.zh.js` | The pieces' words in Chinese, keyed by the English that the factory tool writes |
| `js/sounds.js` | The Sounds page. A second instrument plays what one listens to, a third one computes the pictures |
| `js/files.js` | Projects as files, out of the browser and into it |
| `js/install.js` | The Install page: the steps, the launcher firmware made from the visitor's own `R8SYS.BIN` and checked against what `tools/utilmenu.py` makes, a zip or a direct write to the card (only the three files and the demo pieces, and never onto a card with a boot loader or panel file on it); the demo pieces alone for a card set up before |
| `js/midi.js` | The MIDI page: the player's own assignment of a controller (`midimap.h`), learnt by moving a control, eight in a row if wished. Web MIDI where the browser has it, a controller drawn on the page everywhere |
| `js/strings.js` | English, and Chinese for those who ask for it (the 中文 button or `?lang=zh`), whatever the browser speaks |
| `vendor/three` | three.js 0.187.0, MIT, unchanged |

- **One thread.** The worklet calls everything in C, so the queues between the panel and the engine need no locks, and the page needs no `SharedArrayBuffer` and no special headers.
- **The same to the last bit.** `test.sh` plays a 20 second performance with the native build and the browser build and compares sound, screen and lights byte for byte. Both are built without fused multiply-add for that.
- **Saving.** On the R8 the first project is made when the player asks for it, because the card may be somebody else's. In a browser it is made at the first start.
- The page carries no logo, font or code of Zoom's. It is unofficial.
