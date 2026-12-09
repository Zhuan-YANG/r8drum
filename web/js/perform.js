// The factory pieces, played by themselves: each cue of a score (out/factory/factory.json, from cbuild/drum/factory) becomes what a player's
// hands do on the panel, at the time the score says. It runs where the instrument runs (js/worklet.js), before every block of 32 frames, so it
// is as exact as the sequencer; the tests run it the same way (test/pieces.mjs). Only the panel is used, as a player would: keys, pads, faders
// and the wheel, never the engine itself, so what it does can be done by hand.
export const KEY = { EFFECT: 0x01, TOOL: 0x03, PROJECT: 0x04, ON1: 0x00, RHYTHM: 0x07, TRACK: 0x08, F1: 0x0A, F2: 0x0B, F3: 0x0C, F4: 0x0D, UP: 0x14, DOWN: 0x15,
  ENTER: 0x18, MASTER: 0x1D, STOP: 0x20, PLAY: 0x21, SOFT1: 0x23, REPEAT: 0x27, TEMPO: 0x28, ST: k => k < 4 ? 0x0F + k : 0x15 + k };
export const PG = { SRC1: 0, SRC2: 1, FLT: 2, AMP: 3, FX: 4, LFO: 5, STEP: 6, SET: 7, PROJ: 8, EFF: 9, SMP: 10, SONG: 11 };      // params.h, ui.h
const I = { PLAYING: 0, BPM10: 1, PATTERN: 2, MUTE: 7, SINCE: 13, N: 14 };                 // c/web.h
export const ACTS = ['play', 'stop', 'mute', 'fill', 'throw', 'ride', 'tempo', 'hit', 'keys', 'keep', 'back', 'undo', 'clear', 'metro', 'pattern', 'line', 'say', 'end'];
// Where the panel is (ui_where_t of ui.h, from web_where): page, mixer view, effect shown, keyboard, bank, the effect EFFECT + pad throws into,
// the line of the page's list, and what the wheel refines after a fader moved (-1: the list)
export const WHERE = 14;
export function whereOf(b) {
  const w = { page: b[0], mix: b[1], eff: b[2], sound: b[3], keys: b[4], scale: b[5], bank: b[6], oct: b[7] << 24 >> 24, send: b[8], list: (b[10] | b[11] << 8) << 16 >> 16, refine: (b[12] | b[13] << 8) << 16 >> 16 };
  w.inEff = w.mix > 2 || (w.page === PG.EFF && !w.mix); return w;
}
const BLK = 32, ONE = 256;                                  // frames a block; score time is in 1/256 steps

// The velocity a pad gives for a strike, as ctl_pad with the panel's usual response (PAD_MID); here the other way round
export const strike = vel => vel >= 127 ? 108 : Math.max(5, Math.min(107, Math.round(108 - Math.sqrt((127 - vel) * 10816 / 126))));

export class Performer {
  constructor(x, fs = 44100) { this.x = x; this.fs = fs; this.piece = null; this.faders = new Map(); }
  info(i) { return new Int32Array(this.x.memory.buffer, this.x.web_info(), I.N)[i]; }
  where() { return whereOf(new Uint8Array(this.x.memory.buffer, this.x.web_where(), WHERE)); }
  // ---- the hands. What is held is remembered, so that stopping lets go of everything
  key(id, down) { this.x.web_key(id, down ? 1 : 0, this.ms); if (down) this.held.add(id); else this.held.delete(id); }
  tap(id) { this.key(id, 1); this.key(id, 0); }
  pad(p, vel) { this.x.web_pad(p, vel ? strike(vel) : 0, this.ms); if (vel) this.pads.add(p); else this.pads.delete(p); }
  hit(p) { this.pad(p, 100); this.pad(p, 0); }
  fader(f, v) { v = Math.max(0, Math.min(127, Math.round(v))); this.x.web_fader(f, v); this.faders.set(f, v); }
  wheel(d) { if (d) this.x.web_wheel(d); }

  // ---- the panel to a place: away from the pages whose keys under the display do other things, then to a page, the mixer or an effect
  leave() {
    const side = { [PG.STEP]: [KEY.ENTER], [PG.SET]: [KEY.TOOL], [PG.PROJ]: [KEY.PROJECT], [PG.SMP]: [KEY.ON1], [PG.SONG]: [KEY.MASTER, KEY.RHYTHM] };
    for (let i = 0; i < 3; i++) {
      const w = this.where(), k = w.mix ? null : side[w.page];
      if (w.inEff) this.tap(KEY.EFFECT);
      else if (k) { if (k.length > 1) { this.key(k[0], 1); this.tap(k[1]); this.key(k[0], 0); } else this.tap(k[0]); }
      else return;
    }
  }
  track(t) { this.key(KEY.MASTER, 1); this.hit(t); this.key(KEY.MASTER, 0); }        // FUNC + pad: selects, plays nothing
  page(pg) {
    const soft = [0, 0, 1, 2, 3, 3][pg];
    for (let i = 0; i < 4; i++) { this.leave(); const w = this.where(); if (w.page === pg && !w.mix) return true; this.tap(KEY.SOFT1 + soft); }
    return false;
  }
  mixer() { for (let i = 0; i < 3; i++) { this.leave(); if (this.where().mix === 1) return true; this.tap(KEY.TRACK); } return false; }
  effect(e) {                                               // its own sound, not what the tracks send to it
    for (let i = 0; i < 5; i++) {
      const w = this.where();
      if (!w.inEff) { this.leave(); this.tap(KEY.EFFECT); } else if (w.eff !== e || (e < 3 && !w.sound)) this.tap(KEY.SOFT1 + e); else return true;
    }
    return false;
  }
  pattern(n) {                                              // RHYTHM, the bank's step key if another, the pad
    this.key(KEY.RHYTHM, 1); if (this.where().bank !== n >> 3) this.tap(KEY.ST(n >> 3)); this.hit(n & 7); this.key(KEY.RHYTHM, 0);
  }
  line(t, n) {                                              // the track's line from pattern n (D39): the track selected, then TRACK + RHYTHM + its pad.
    this.finish(r => r.track !== t); this.track(t); this.key(KEY.TRACK, 1);                  // RHYTHM coming while TRACK is down keeps the mixer shut
    this.key(KEY.RHYTHM, 1); if (this.where().bank !== n >> 3) this.tap(KEY.ST(n >> 3)); this.hit(n & 7); this.key(KEY.RHYTHM, 0); this.key(KEY.TRACK, 0);
  }

  // A ride still going when the panel has to go elsewhere is finished first, at once, as a hand would push the fader home before it leaves:
  // on another page the same fader would change something else
  finish(which = () => true) { this.rides = this.rides.filter(r => { if (!which(r)) return true; this.fader(r.f, r.to); return false; }); }

  // ---- a piece: the cues become actions at score times
  start(piece, ms = 0) {
    this.stop(); this.ms = ms; this.piece = piece; this.held = new Set(); this.pads = new Set(); this.rides = []; this.want = 0; this.cue = -1;
    if (this.info(I.PLAYING)) this.tap(KEY.STOP);
    if (this.where().keys) this.tap(KEY.F2);
    this.leave();
    if (this.info(I.PATTERN) !== piece.index) this.pattern(piece.index);
    this.key(KEY.RHYTHM, 1); this.tap(KEY.F3); this.key(KEY.RHYTHM, 0);                  // back to its checkpoint: the piece as it was made
    this.fix();
    const a = []; let run = false;                          // whether the music plays when a cue comes: a pattern chosen while stopped is there at once
    piece.cues.forEach((c, i) => { for (const [t, f] of this.actions(c, !run)) a.push({ t, f, i }); if (c.act === 'play') run = true; else if (c.act === 'stop') run = false; });
    this.todo = a.sort((p, q) => p.t - q.t || p.i - q.i); this.T = 0; this.base = 0; this.over = false;
  }
  stop() {
    if (!this.piece) return;
    for (const p of this.pads) this.x.web_pad(p, 0, this.ms);
    for (const k of this.held) this.x.web_key(k, 0, this.ms);
    this.held?.clear(); this.pads?.clear(); this.piece = null;
  }
  fix() { const d = this.info(I.MUTE) ^ this.want; if (d) { this.key(KEY.REPEAT, 1); for (let p = 0; p < 8; p++) if (d >> p & 1) this.hit(p); this.key(KEY.REPEAT, 0); } }     // MUTE + pads
  actions(c, stopped) {
    const C = c.at * ONE, U = c.until * ONE, k = KEY, early = stopped ? C : C - 2 * ONE;     // early: a change for the next boundary is made before it; stopped, after STOP
    switch (c.act) {
      case 'play': return [[C, () => { this.tap(k.PLAY); this.base = C; }]];
      case 'stop': return [[C, () => this.tap(k.STOP)]];
      case 'mute': return [[C - 8, () => { this.want ^= c.mask; this.fix(); }]];
      case 'fill': return [[C - 4, () => this.key(k.F1, 1)], [U - 4, () => this.key(k.F1, 0)]];
      case 'throw': {                                       // another effect is chosen only if needed: that shows its page, which a ride would lose
        let shown = false;
        return [[C - 64, () => {                        // an effect's ride is finished before, since faders do nothing while EFFECT is held
                  if (this.where().send !== c.a) this.finish(r => r.track < 0);
                  this.key(k.EFFECT, 1); const w = this.where(); if (w.send !== c.a) { shown = !w.inEff; this.tap(k.SOFT1 + c.a); } this.pad(c.track, 100); }],
                [U, () => { this.pad(c.track, 0); this.key(k.EFFECT, 0); if (shown && this.where().inEff) this.tap(k.EFFECT); }]];
      }
      case 'ride': {
        const f = c.fader - 1, from = c.b / 129, to = c.c / 129;
        return [[C - 64, () => {                        // a ride that is ending gives the fader up
                  this.finish();
                  if (c.track < 0) this.effect(c.eff); else if (c.page < 0) this.mixer(); else { this.leave(); this.track(c.track); this.page(c.page); } }],
                [C, () => {                             // the fader is taken where the value is, then to where the ride begins
                  const now = c.track < 0 ? this.x.web_fx(c.a) : this.x.web_param(c.track, c.a); this.fader(f, now / 129); this.fader(f, from);
                  this.rides.push({ f, from, to, C, U, track: c.track });
                }]];
      }
      case 'tempo': return [[C - 32, () => {
        const d = c.a - this.info(I.BPM10), coarse = Math.trunc(d / 10);
        this.key(k.TEMPO, 1); this.wheel(coarse); if (d - 10 * coarse) { this.key(k.MASTER, 1); this.wheel(d - 10 * coarse); this.key(k.MASTER, 0); } this.key(k.TEMPO, 0);
      }]];
      case 'hit': return [[C, () => this.pad(c.c, c.b)], [U > C ? U : C + 32, () => this.pad(c.c, 0)]];
      case 'keys': return c.a < 0 ? [[C - 8, () => { if (this.where().keys) this.tap(k.F2); }]] : [[C - 96, () => {
        this.leave(); this.track(c.track); this.key(k.F2, 1); this.wheel(-8); this.wheel(c.a); this.key(k.F2, 0);
        for (let i = 0; i < 4 && this.where().oct !== c.b; i++) this.tap(this.where().oct < c.b ? k.UP : k.DOWN);
      }]];
      case 'keep': case 'back': case 'undo': return [[C - 16, () => { this.key(k.RHYTHM, 1); this.tap({ keep: k.F4, back: k.F3, undo: k.F2 }[c.act]); this.key(k.RHYTHM, 0); }]];
      case 'clear': return [[C - 16, () => { this.key(k.MASTER, 1); this.hit(c.track); this.tap(k.STOP); this.key(k.MASTER, 0); }]];
      case 'metro': return [[C - 8, () => { this.x.web_metro_phones(1); this.metro = 1; this.key(k.MASTER, 1); this.tap(k.TEMPO); this.key(k.MASTER, 0); }]];
      case 'pattern': return [[early, () => this.pattern(c.a)]];
      case 'line': return [[early, () => this.line(c.track, c.a)]];                // from the same boundary as a pattern
      case 'end': return [[C, () => { this.over = true; }]];
      default: return [];                                   // say: words only
    }
  }
  // Before each block: the score's time now, and what is due in this block. While stopped the score goes on at the tempo, as a player counts
  block(ms) {
    if (!this.piece) return;
    this.ms = ms;
    const since = this.info(I.SINCE), step = BLK * this.info(I.BPM10) * 4 * ONE / (600 * this.fs);
    this.T = since >= 0 ? this.base + since : this.T + step;
    const end = this.T + step;
    while (this.todo.length && this.todo[0].t <= end) { const a = this.todo.shift(); this.cue = Math.max(this.cue, a.i); a.f(); }
    this.rides = this.rides.filter(r => { const u = Math.min(1, (end - r.C) / (r.U - r.C)); this.fader(r.f, r.from + (r.to - r.from) * u); return u < 1; });
    if (this.over && !this.todo.length) this.stop();
  }
  get playing() { return !!this.piece; }
  get bar() { return this.T / ONE / 16; }
}
