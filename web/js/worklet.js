// The whole instrument runs here, in the audio thread: the engine, the panel's logic, the LCD and the card. The page only sends what the hands
// do and shows what comes back (js/machine.js has the other end).
import { Disk, SAMPLES } from './disk.js';
import { Performer, WHERE } from './perform.js';
const INFO_N = 14, FACTORY = 'FACTORY';                                          // the INFO_ of c/web.h, as js/machine.js names them
const ST_DRUM = 6, STOCK_INFO = Int32Array.from({ length: INFO_N }, (_, i) => [8, 9, 13].includes(i) ? -1 : 0);      // c/stock.c; STEP, POS, SINCE: nothing plays
// what only the drum machine does: asked for before it runs (the Sounds page, a lesson, a piece), it starts at once
const DRUM = new Set(['note', 'preset', 'sample', 'put', 'sound-from', 'fx-from', 'listen', 'open', 'mine', 'boot']);

class Drum extends AudioWorkletProcessor {
  constructor({ processorOptions: o }) {
    super();
    this.disk = new Disk({ changed: (name, blocks, i, data) => this.port.postMessage({ t: 'piece', name, blocks, i, data }, [data.buffer]) });
    for (const [name, blocks, pieces] of o.files || [])
      if (name.startsWith(SAMPLES)) this.disk.wavs.set(name.slice(SAMPLES.length), pieces[0][1]); else this.disk.add(name, blocks, pieces);
    if (o.factory && !this.disk.files.has(FACTORY)) this.disk.put(FACTORY, new Uint8Array(o.factory));                  // the pieces' project, the first time
    // the bytes are sent, not the module: not every browser can send those into a worklet
    this.x = new WebAssembly.Instance(new WebAssembly.Module(o.wasm), { env: this.disk.imports() }).exports;
    this.disk.attach(this.x.memory); this.perf = new Performer(this.x, sampleRate);
    this.x.web_init(sampleRate);
    this.frames = 0; this.n = 0; this.busy = 0; this.cpu = 0; this.told = 0; this.level = [0, 0];
    // the R8's own firmware first, as the player starts R8DRUM (c/stock.c): the drum machine waits, silent, until DRUM.BIN is chosen, and reads
    // the faders when it starts
    this.stock = o.boot !== false; this.held = new Set(); this.left = new Set(); this.faders = [...o.faders || []];
    if (this.stock) this.x.web_stock_on(0); else this.faders.forEach((v, f) => this.x.web_fader(f, v));
    this.x.web_balance(o.balance || 0);
    if (o.project) this.mine();
    this.disk.flush();
    this.port.onmessage = e => this.take(e.data);
    this.port.postMessage({ t: 'up', presets: Array.from({ length: this.x.web_presets() }, (_, i) => this.text(this.x.web_preset_name(i))), samples: Array.from({ length: 128 }, (_, i) => this.text(this.x.web_sample_name(i))),
      names: [0, 1].map(fm => Array.from({ length: this.x.web_params() }, (_, i) => this.text(this.x.web_param_name(fm, i)))) });
  }
  text(p) { const b = new Uint8Array(this.x.memory.buffer); let s = ''; while (b[p]) s += String.fromCharCode(b[p++]); return s; }
  get ms() { return Math.floor(this.frames * 1000 / sampleRate); }
  take(m) {
    const x = this.x;
    if (this.stock) {
      if (m.t === 'key') { if (m.down) this.held.add(m.id); else this.held.delete(m.id); x.web_stock_key(m.id, m.down, this.ms); return; }
      if (m.t === 'wheel') { x.web_stock_wheel(m.d); return; }
      if (m.t === 'pad' || m.t === 'midi') return;
      if (m.t === 'fader') { this.faders[m.fader] = m.v; return; }
      if (DRUM.has(m.t)) this.launch();
    } else if (m.t === 'key' && this.left.has(m.id)) { if (!m.down) this.left.delete(m.id); return; }      // held when R8DRUM started: the chooser's
    switch (m.t) {
      case 'key': x.web_key(m.id, m.down, this.ms); break;
      case 'pad': x.web_pad(m.pad, m.vel, this.ms); break;
      case 'fader': x.web_fader(m.fader, m.v); break;
      case 'wheel': x.web_wheel(m.d); break;
      case 'balance': x.web_balance(m.v); break;
      case 'metro': x.web_metro_phones(m.v); break;
      case 'midi': x.web_midi_in(m.p, this.ms); break;
      case 'map': x.web_map_release(this.ms); new Uint8Array(x.memory.buffer, x.web_map(), 512).set(m.map); this.map = ''; break;                 // all 64 entries
      case 'note': x.web_note(m.trk, m.note, m.pitch, m.vel); break;
      case 'preset': x.web_preset(m.trk, m.n); break;
      case 'sample': x.web_sample(m.trk, m.n); break;
      case 'put': x.web_put(m.trk, m.fm, m.n, this.ms); break;
      // ---- the sound lessons (js/sound.js): where a part starts, and what it looks at
      case 'sound-from': x.web_sound_from(m.trk, m.from); break;
      case 'fx-from': x.web_fx_from(m.from); break;
      case 'look': this.look = m.look; break;
      // ---- the card, for js/files.js
      case 'save': x.web_off(this.ms); this.disk.flush(); this.files(); break;
      case 'files': this.files(); break;
      case 'file': { const f = this.disk.files.get(m.name), p = f ? [...f.pieces].map(([i, d]) => [i, d.slice()]) : []; this.port.postMessage({ t: 'file', name: m.name, blocks: f?.blocks || 0, pieces: p }, p.map(q => q[1].buffer)); break; }
      case 'add': this.disk.add(m.name, m.blocks, m.pieces); this.files(); break;
      case 'drop': if (m.name !== this.text(x.web_project())) this.disk.files.delete(m.name); this.files(); break;
      case 'open': this.files(this.open(m.name)); break;
      case 'mine': if (this.text(x.web_project()) === FACTORY) { this.perf.stop(); this.perfWas = true; this.files(this.mine()); } break;
      // ---- a factory piece played by itself (js/perform.js), in its project
      case 'listen': {                                      // a piece, or none: then what it was playing stops too
        const was = this.perf.playing; this.perf.stop(); this.perfWas = true;
        if (m.piece && (this.text(x.web_project()) === FACTORY || this.open(FACTORY))) this.perf.start(m.piece, this.ms);
        else if (was) { x.web_key(0x20, 1, this.ms); x.web_key(0x20, 0, this.ms); }
        break;
      }
      case 'off': x.web_off(this.ms); this.disk.flush(); this.port.postMessage({ t: 'off' }); this.dead = true; break;
    }
  }
  launch() { this.stock = false; this.left = new Set(this.held); this.fresh = true; this.faders.forEach((v, f) => this.x.web_fader(f, v)); }       // fresh: the whole screen, once
  halt() { const x = this.x; if (new Int32Array(x.memory.buffer, x.web_info(), 1)[0]) { x.web_key(0x20, 1, this.ms); x.web_key(0x20, 0, this.ms); x.web_render(); } }
  open(name) {                                              // stopped first; the project that was open is saved
    const x = this.x; this.halt();
    new Uint8Array(x.memory.buffer, x.web_name(), 9).set([...name.padEnd(9, '\0')].map(c => c.charCodeAt(0)));
    const ok = x.web_open(this.ms); this.disk.flush(); return ok;
  }
  // The player's own project that was open last, never FACTORY: the page starts there, and lessons 1-5 go back to it. Else a new one, with the demo
  mine() {
    const x = this.x, ms = this.ms || 0; this.halt();
    this.disk.hide = FACTORY; const ok = x.web_open_last(ms); this.disk.hide = null;
    const r = ok || x.web_new_project(ms); this.disk.flush(); return r;
  }
  files(ok = 1) { this.port.postMessage({ t: 'files', ok, open: this.text(this.x.web_project()), list: [...this.disk.files.values()].map(f => [f.name, f.blocks, f.pieces.size]) }); }
  process(_, outputs) {
    if (this.dead) return false;
    const t0 = Date.now(), [main, phones] = outputs, n = main[0].length;
    if (this.stock) { this.frames += n; if (this.x.web_stock_poll(this.ms) === ST_DRUM) this.launch(); if (++this.n % 6 === 0) this.tell(); return true; }
    for (let o = 0; o + 32 <= n; o += 32) {
      this.perf.block(this.ms); this.x.web_poll(this.ms);
      const b = new Float32Array(this.x.memory.buffer, this.x.web_render(), 128);
      for (let c = 0; c < 2; c++) {
        main[c].set(b.subarray(32 * c, 32 * c + 32), o);
        if (phones) phones[c].set(b.subarray(64 + 32 * c, 96 + 32 * c), o);
      }
      this.frames += 32;
    }
    for (let c = 0; c < 2; c++) { let m = this.level[c] * 0.97; for (let i = 0; i < n; i += 4) m = Math.max(m, Math.abs(main[c][i])); this.level[c] = m; }
    this.busy += Date.now() - t0;                           // whole milliseconds, but right on average
    if (this.frames % (sampleRate >> 5 << 5) < n) { this.cpu = Math.round(100 * this.busy / 1000); this.busy = 0; }
    if (++this.n % 6 === 0) this.tell();
    return true;
  }
  tell() {                                                  // about 57 times a second
    const x = this.x, mem = x.memory.buffer;
    if (this.stock) {
      const s = { t: 'state', ms: this.ms, lights: new Uint8Array(10), info: STOCK_INFO, level: [0, 0], cpu: 0, boot: [...new Uint8Array(mem, x.web_stock_where(), 2)] };
      if (x.web_stock_draw()) s.screen = new Uint8Array(mem, x.web_stock_screen(), 1024).slice();
      return this.port.postMessage(s);
    }
    const rows = this.n % 12 === 0 || this.fresh ? x.web_draw(Math.min(99, this.cpu)) : 0;
    const s = { t: 'state', ms: this.ms, lights: new Uint8Array(mem, x.web_lights(this.ms), 10).slice(), info: new Int32Array(mem, x.web_info(), INFO_N).slice(), level: this.level.slice(), cpu: this.cpu };
    if (rows || this.fresh) s.screen = new Uint8Array(mem, x.web_screen(), 1024).slice();
    if (this.fresh) { s.boot = null; this.fresh = false; }
    const p = this.perf; if (p.playing || this.perfWas) s.perf = p.playing ? { n: p.piece.n, cue: p.cue, bar: p.bar } : null; this.perfWas = p.playing;       // once more when it is over
    if (p.faders.size) { s.faders = [...p.faders]; p.faders.clear(); }
    if (p.metro) { s.metro = p.metro; p.metro = 0; }
    if (this.look) { const L = this.look, v = {}; for (const id of L.ids) v[id] = [this.text(x.web_shown(L.trk, id)), id < 0 ? 0 : id >= 48 ? x.web_fx(id - 48) : x.web_param(L.trk, id)];
      s.look = { trk: L.trk, where: new Uint8Array(mem, x.web_where(), WHERE).slice(), v, apart: x.web_apart(L.trk) }; }
    const out = []; for (let p; (p = x.web_midi_out());) out.push(p >>> 0);
    if (out.length) s.midi = out;
    const seen = new Uint8Array(mem, x.web_map_seen(), 64); if (seen.some(v => v)) { s.seen = seen.slice(); seen.fill(0); }
    if (this.n % 60 === 0) { this.disk.flush(); s.project = this.text(x.web_project()); }
    if (this.n % 30 === 0 || this.map === '') { const map = new Uint8Array(mem, x.web_map(), 512), was = this.map; this.map = map.join(); if (this.map !== was) s.map = map.slice(); }      // also when a project with another one was opened
    this.port.postMessage(s);
  }
}
registerProcessor('r8drum', Drum);
