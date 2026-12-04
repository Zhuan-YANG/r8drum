// The card for project.c (the pio_ functions in project.h): files of 512-byte blocks, kept in pieces that exist once something has been
// written to them. A write is done at once in memory; `changed(name, piece, bytes)` lets the page store it for good.
export const PIECE = 64 * 512;                              // bytes
const OK = 0, NOFILE = 2, EXISTS = 3, NAME = 9;             // PJ_OK .., PJ_NAME

export class Disk {
  constructor({ changed = () => {}, random = () => Math.random() * 2 ** 32 } = {}) {
    this.files = new Map(); this.open = null; this.changed = changed; this.random = random; this.dirty = new Set();
  }
  attach(memory) { this.memory = memory; }
  bytes(p, n) { return new Uint8Array(this.memory.buffer, p, n); }
  text(p) { const b = this.bytes(p, NAME); let s = ''; for (let i = 0; i < NAME && b[i]; i++) s += String.fromCharCode(b[i]); return s; }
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
        const n = [...this.files.keys()].sort().slice(0, max);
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
      pj_random: () => this.random() | 0,
    };
  }
}
