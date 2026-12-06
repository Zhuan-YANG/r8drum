// The card for project.c (the pio_ functions in project.h): files of 512-byte blocks, kept in pieces that exist once something has been
// written to them. A write is done at once in memory; `changed(name, piece, bytes)` lets the page store it for good.
// Its samples for pool.c (the sio_ functions in pool.h, through web.c's wav_ ones): whole files below R8DRUM/SAMPLES, by path ("REC/REC001.WAV").
// A new one is handed to `changed` as SAMPLES/ and its path, piece -1. The factory's samples are not here: web.c makes them when they are read.
export const PIECE = 64 * 512;                              // bytes
const OK = 0, NOFILE = 2, EXISTS = 3, FULL = 4, NAME = 9;   // PJ_OK .., PJ_NAME
export const SAMPLES = 'SAMPLES/';                          // the prefix of a sample's name for `changed`
const PATH = 48, ENT = 88, ENT_N83 = 64, ENT_SIZE = 80, ENT_DIR = 84, SIO_NAME = 64;   // PJ_PATH; sio_ent, as web.c checks it

export class Disk {
  constructor({ changed = () => {}, random = () => Math.random() * 2 ** 32 } = {}) {
    this.files = new Map(); this.open = null; this.changed = changed; this.random = random; this.dirty = new Set();
    this.wavs = new Map();                                  // path -> bytes
  }
  wav(path) { const u = path.toUpperCase(); for (const [p, d] of this.wavs) if (p.toUpperCase() === u) return d; return null; }      // FAT: case is kept, not compared
  attach(memory) { this.memory = memory; }
  bytes(p, n) { return new Uint8Array(this.memory.buffer, p, n); }
  text(p, max = NAME) { const b = this.bytes(p, max); let s = ''; for (let i = 0; i < max && b[i]; i++) s += String.fromCharCode(b[i]); return s; }
  put_text(p, s, max) { const b = this.bytes(p, max); b.fill(0); for (let k = 0; k < s.length && k < max - 1; k++) b[k] = s.charCodeAt(k); }
  add(name, blocks, pieces = []) { const f = { name, blocks, pieces: new Map(pieces) }; this.files.set(name, f); return f; }

  // a whole file, as it is on a real card
  put(name, data) {
    const f = this.add(name, data.length / 512);
    for (let o = 0; o < data.length; o += PIECE) { const p = new Uint8Array(PIECE); p.set(data.subarray(o, o + PIECE)); if (p.some(x => x)) { f.pieces.set(o / PIECE, p); this.mark(f, o / PIECE); } }
    return f;
  }
  get(name) {
    const f = this.files.get(name); if (!f) return null;
    const d = new Uint8Array(f.blocks * 512);
    for (const [i, p] of f.pieces) d.set(p.subarray(0, Math.min(PIECE, d.length - i * PIECE)), i * PIECE);
    return d;
  }
  mark(f, i) { this.dirty.add(f.name + '/' + i); }
  flush() {                                                 // hand what has changed to the page
    for (const k of this.dirty) { const [name, i] = k.split('/'), f = this.files.get(name); if (f) this.changed(name, f.blocks, +i, f.pieces.get(+i).slice()); }
    this.dirty.clear();
  }

  imports() {
    const each = (block, n, fn) => {                        // the pieces that blocks block..block+n-1 lie in
      for (let a = block * 512, end = a + n * 512, at = 0; a < end;) { const i = Math.floor(a / PIECE), o = a % PIECE, k = Math.min(PIECE - o, end - a); fn(i, o, k, at); a += k; at += k; }
    };
    return {
      pio_ready: () => 1,
      pio_open: p => { const f = this.files.get(this.text(p)); this.open = f || null; return f ? OK : NOFILE; },
      pio_create: (p, blocks) => { const n = this.text(p); if (this.files.has(n)) return EXISTS; this.open = this.add(n, blocks); return OK; },
      pio_list: (p, max) => {
        const n = [...this.files.keys()].filter(f => f !== this.hide).sort().slice(0, max);       // hide: one the card does not show for now
        n.forEach((s, i) => { const b = this.bytes(p + NAME * i, NAME); b.fill(0); for (let k = 0; k < s.length && k < NAME - 1; k++) b[k] = s.charCodeAt(k); });
        return n.length;
      },
      pio_read: (block, n, dst) => {
        const f = this.open; if (!f || block + n > f.blocks) return -1;
        const d = this.bytes(dst, n * 512);
        each(block, n, (i, o, k, at) => { const p = f.pieces.get(i); if (p) d.set(p.subarray(o, o + k), at); else d.fill(0, at, at + k); });
        return 0;
      },
      pio_write: (block, n, src) => {
        const f = this.open; if (!f || block + n > f.blocks) return -1;
        const s = this.bytes(src, n * 512);
        each(block, n, (i, o, k, at) => { let p = f.pieces.get(i); if (!p) f.pieces.set(i, p = new Uint8Array(PIECE)); p.set(s.subarray(at, at + k), o); this.mark(f, i); });
        return n;
      },
      pio_busy: () => 0,
      wav_list: (folder, out, max) => {                     // folders first, then WAV files, by name
        const f = this.text(folder, PATH), pre = f ? f.toUpperCase() + '/' : '', seen = new Map();
        for (const p of this.wavs.keys()) {
          if (!p.toUpperCase().startsWith(pre)) continue;
          const rest = p.slice(pre.length), i = rest.indexOf('/'), dir = i >= 0, name = dir ? rest.slice(0, i) : rest;
          if (name && !seen.has(name.toUpperCase())) seen.set(name.toUpperCase(), { name, dir, size: dir ? 0 : this.wavs.get(p).length });
        }
        const e = [...seen.values()].filter(x => x.dir || /\.wav$/i.test(x.name)).sort((a, b) => a.dir !== b.dir ? b.dir - a.dir : a.name.toUpperCase() < b.name.toUpperCase() ? -1 : 1).slice(0, max);
        e.forEach((x, k) => {
          const at = out + ENT * k; this.bytes(at, ENT).fill(0); this.put_text(at, x.name, SIO_NAME); this.put_text(at + ENT_N83, x.name.toUpperCase().slice(0, 12), 13);
          new DataView(this.memory.buffer).setUint32(at + ENT_SIZE, x.size, true); this.bytes(at + ENT_DIR, 1)[0] = x.dir ? 1 : 0;
        });
        return e.length;
      },
      wav_read: (path, dst, max, got) => {
        const d = this.wav(this.text(path, PATH)); if (!d) return NOFILE; if (d.length > max) return FULL;
        this.bytes(dst, d.length).set(d); new DataView(this.memory.buffer).setUint32(got, d.length, true); return OK;
      },
      wav_new: (folder, path, buf, size) => {               // RECnnn.WAV, the next number in that folder
        const f = this.text(folder, PATH), pre = f ? f + '/' : ''; let top = 1;
        for (const p of this.wavs.keys()) { const m = p.toUpperCase().startsWith(pre.toUpperCase()) && /^REC(\d+)\.WAV$/i.exec(p.slice(pre.length)); if (m && +m[1] >= top) top = +m[1] + 1; }
        if (top > 999) return FULL;
        const p = pre + 'REC' + String(top).padStart(3, '0') + '.WAV', d = this.bytes(buf, size).slice();
        this.wavs.set(p, d); this.put_text(path, p, PATH); this.changed(SAMPLES + p, d.length, -1, d.slice());
        return OK;
      },
      pj_random: () => this.random() | 0,
    };
  }
}
