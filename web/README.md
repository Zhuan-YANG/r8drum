# R8DRUM in a browser

The drum machine of `cbuild/drum`, running on a web page: the same engine, sequencer, panel logic and display, compiled to WebAssembly, in a three-dimensional model of the R8. Nothing is sent anywhere; any static web server will do.

```sh
web/build.sh             # web/out/drum.wasm
python3 web/serve.py     # http://localhost:8008
web/test.sh              # the engine, without a browser
python3 web/test/page.py # the page, in Chrome without a window; pictures in web/out/pictures
```

**What the build needs.** No SDK. `clang` (Apple's will do) writes LLVM bitcode for wasm32, and a wasm linker turns it into code: `wasm-ld`, or the `rust-lld` that comes with a Rust toolchain. Set `WASM_CC` and `WASM_LD` for others. The tests use `jsc`, which is part of macOS.

## How it works

| File | What it does |
| --- | --- |
| `../cbuild/drum/app.[ch]`, `core.files` | The instrument without a machine around it, shared with the R8; the list of portable sources |
| `c/web.[ch]` | What JavaScript calls |
| `js/worklet.js` | Runs all of it in the audio thread: sound, keys, LCD, saving. About 57 times a second it sends the lights, and half as often the picture |
| `js/machine.js` | The page's end: power, keys, faders, the state last shown |
| `js/disk.js`, `js/store.js` | The card. Project files are the R8's own `.R8D` files, kept in pieces in the browser's database |
| `js/panel.js` | One table of every control: place, key ID, what it does in R8DRUM, which computer key works it |
| `js/scene.js` | The model, made from that table |
| `js/input.js` | Mouse, touch, keyboard |
| `js/coach.js` | The lessons, which watch what the player does |
| `js/strings.js` | Chinese and English |
| `vendor/three` | three.js 0.187.0, MIT, unchanged |

- **One thread.** The worklet calls everything in C, so the queues between the panel and the engine need no locks, and the page needs no `SharedArrayBuffer` and no special headers.
- **The same to the last bit.** `test.sh` plays a 20 second performance with the native build and the browser build and compares sound, screen and lights byte for byte. Both are built without fused multiply-add for that.
- **Saving.** On the R8 the first project is made when the player asks for it, because the card may be somebody else's. In a browser it is made at the first start.
- The page carries no logo, font or code of Zoom's. It is unofficial.
