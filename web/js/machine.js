// The page's end of the instrument: switches it on and off, passes on what the hands do, keeps what it last showed. Everything that shows the
// panel reads `state`; everything that works it calls key, pad, fader, wheel.
import * as store from './store.js';
export const INFO = { PLAYING: 0, BPM10: 1, PATTERN: 2, TRACK: 3, VOICES: 4, PROJECT: 5, GHOSTS: 6, MUTE: 7, STEP: 8, POS: 9, REC: 10, FM: 11, THROWN: 12, SINCE: 13 };          // SINCE: 1/256 steps since PLAY

// The factory pieces' project (web/build.sh), for the card the first time; without it the pieces cannot be played, the rest can
async function factoryProject() {
  try {
    const r = await fetch(new URL('../out/factory/FACTORY.R8D.gz', import.meta.url)); if (!r.ok) return null;
    return await new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  } catch { return null; }
}
export const pieces = () => fetch(new URL('../out/factory/factory.json', import.meta.url)).then(r => r.ok ? r.json() : { pieces: [] }).catch(() => ({ pieces: [] }));

export class Machine extends EventTarget {
  constructor() {
    super();
    this.on = false; this.starting = false; this.monitor = 'main'; this.volume = 1;
    this.faders = [100, 100, 100, 100, 100, 100, 100, 100, 100]; this.balance = 0; this.metro = 0;
    this.down = new Map();                                  // key id -> how many fingers are on it
    this.pads = new Map(); this.blank();
  }
  // boot: [stage, selection] while the R8's own firmware shows, before R8DRUM runs (c/stock.c), else null
  blank() { this.perf = null; this.state = { ms: 0, screen: new Uint8Array(1024), lights: new Uint8Array(10), info: new Int32Array(14).fill(-1), level: [0, 0], cpu: 0, project: '', boot: null }; this.seq = (this.seq || 0) + 1; }
  tell(type, detail) { this.dispatchEvent(new CustomEvent(type, { detail })); }
  send(m) { if (this.on) this.node.port.postMessage(m); }
  skip() { this.send({ t: 'boot' }); }                      // R8DRUM at once, without the way through the R8's menus

  async power(want = !this.on) {                            // has to be called from a click or a key press: browsers ask for that before there is sound
    if (this.starting || want === this.on) return;
    if (!want) return this.off();
    this.starting = true; this.tell('power');
    try {
      const ctx = this.ctx = new AudioContext({ sampleRate: 44100, latencyHint: 'interactive' }); ctx.resume();
      const [wasm, files, , factory] = await Promise.all([
        fetch(new URL('../out/drum.wasm', import.meta.url)).then(r => { if (!r.ok) throw new Error('drum.wasm: ' + r.status); return r.arrayBuffer(); }),
        store.load().catch(() => null), ctx.audioWorklet.addModule(new URL('./worklet.js', import.meta.url)), factoryProject()]);
      const node = this.node = new AudioWorkletNode(ctx, 'r8drum', { numberOfInputs: 0, numberOfOutputs: 2, outputChannelCount: [2, 2],
        processorOptions: { wasm, files: files || [], factory, faders: this.faders, balance: this.balance, project: true } });
      node.onprocessorerror = e => { console.error('the instrument stopped', e); this.tell('error', String(e.message || e)); };
      node.port.onmessage = e => this.take(e.data);
      this.gains = { main: ctx.createGain(), phones: ctx.createGain() }; this.gains.main.connect(ctx.destination); this.gains.phones.connect(ctx.destination);
      node.connect(this.gains.main, 0); node.connect(this.gains.phones, 1);
      this.on = true; this.state.boot = [0, 0]; this.listen(this.monitor, 0); this.send({ t: 'metro', v: this.metro });
      for (const id of this.down.keys()) this.send({ t: 'key', id, down: 1 });
    } catch (e) { this.ctx?.close(); this.tell('error', e.message); throw e; } finally { this.starting = false; this.tell('power'); }
  }
  async off() {
    const { node, ctx } = this; this.starting = true;
    await new Promise(ok => { this.gone = ok; node.port.postMessage({ t: 'off' }); setTimeout(ok, 500); });
    await Promise.allSettled([this.writing]); await ctx.close();
    this.on = this.starting = false; this.blank(); this.tell('power'); this.tell('state');
  }
  take(m) {
    if (m.t === 'state') {
      const { t, midi, seen, faders, metro, perf, ...s } = m; Object.assign(this.state, s); if (s.screen) this.seq++; if (midi) this.tell('midi', midi); if (s.map) this.tell('map'); if (seen) this.tell('seen', seen);
      if (faders) for (const [f, v] of faders) this.faders[f] = v;          // moved by a piece that plays itself: the caps follow, nothing is sent back
      if (metro) this.metro = metro;
      if (perf !== undefined) { this.perf = perf; this.tell('perf', perf); }  // { n, cue, bar } while a piece plays itself, else null
      this.tell('state');
    }
    else if (m.t === 'piece') this.writing = Promise.allSettled([this.writing, store.putPiece(m.name, m.blocks, m.i, m.data)]);
    else if (m.t === 'files' || m.t === 'file') this.tell(m.t, m);
    else if (m.t === 'up') { this.presets = m.presets; this.samples = m.samples; this.names = m.names; this.tell('up'); }
    else if (m.t === 'off') this.gone?.();
  }
  listen(which, time = 0.03) {                              // line out or headphones
    this.monitor = which; if (!this.on) return;
    for (const k of ['main', 'phones']) this.gains[k].gain.setTargetAtTime(k === which ? this.volume : 0, this.ctx.currentTime, time);
  }

  // ---- the panel. A key that two fingers hold is down until both have gone, like a real one
  key(id, down, by) {                                       // by: who, if not the player (the cat)
    const n = (this.down.get(id) || 0) + (down ? 1 : -1);
    if (n < 0) return;
    if (n) this.down.set(id, n); else this.down.delete(id);
    if (down ? n === 1 : n === 0) { this.send({ t: 'key', id, down: down ? 1 : 0 }); this.tell('key', { id, down, by }); }
  }
  pad(pad, vel, by) {                                       // vel as the panel reports it: soft 8, normal 65, hard 108; 0 = released
    const n = (this.pads.get(pad) || 0) + (vel ? 1 : -1);
    if (n < 0) return;
    if (n) this.pads.set(pad, n); else this.pads.delete(pad);
    if (vel ? n === 1 : n === 0) { this.send({ t: 'pad', pad, vel }); this.tell('pad', { pad, vel, by }); }
  }
  fader(f, v) { v = Math.max(0, Math.min(127, Math.round(v))); if (v !== this.faders[f]) { this.faders[f] = v; this.send({ t: 'fader', fader: f, v }); this.tell('fader', { f, v }); } }
  wheel(d) { if (d) { this.turned = (this.turned || 0) + d; this.send({ t: 'wheel', d }); this.tell('wheel', d); } }
  setBalance(v) { this.balance = Math.max(0, Math.min(127, Math.round(v))); this.send({ t: 'balance', v: this.balance }); }
  setMetro(v) { this.metro = v; this.send({ t: 'metro', v }); }
  // one control of js/panel.js, pressed or let go
  press(c, down, vel = 65, by) { if (c.kind === 'key') this.key(c.id, down, by); else if (c.kind === 'pad') this.pad(c.pad, down ? vel : 0, by); }
  held(c) { return c.kind === 'key' ? this.down.has(c.id) : c.kind === 'pad' && this.pads.has(c.pad); }
}
