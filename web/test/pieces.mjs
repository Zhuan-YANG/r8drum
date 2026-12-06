// The factory pieces in the browser build (jsc): the project from cbuild/drum/factory on the card, the samples made by the wasm the same as by
// the factory tool, and each piece played by js/perform.js through the panel alone. After every cue, what it should have done is checked, and
// in the end each bar is as loud as when the factory tool plays the score on the engine itself (out/render, made by test.sh). Then every sound
// lesson is done through the panel as js/sound.js tells a player, and each pattern's values read as FACTORY's again.
import { Disk } from '../js/disk.js';
import { Performer, ACTS, PG, KEY } from '../js/perform.js';
import { parts, next, index } from '../js/sound.js';
import * as zh from '../js/pieces.zh.js';
const F = '../cbuild/drum/factory/out/';
const wasm = readFile('out/drum.wasm', 'binary'), score = JSON.parse(readFile('out/factory/factory.json'));
let fails = 0; const check = (n, c) => { print((c ? 'PASS ' : 'FAIL ') + n); if (!c) fails++; };
const disk = new Disk(); disk.put('FACTORY', readFile(F + 'card/R8DRUM/PROJECTS/FACTORY.R8D', 'binary'));
const x = new WebAssembly.Instance(new WebAssembly.Module(wasm), { env: disk.imports() }).exports; disk.attach(x.memory); x.web_init(44100);
const str = (p, s, n) => { const b = new Uint8Array(x.memory.buffer, p, n); b.fill(0); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); };
const text = p => { const b = new Uint8Array(x.memory.buffer); let s = ''; while (b[p]) s += String.fromCharCode(b[p++]); return s; };
const info = i => new Int32Array(x.memory.buffer, x.web_info(), 14)[i];
let ms = 0, blocks = 0; const run = () => { ms = Math.floor(++blocks * 32000 / 44100); perf.block(ms); x.web_poll(ms); return x.web_render(); };

// ---- the samples: what web.c makes when FACTORY/... is read, byte for byte the factory tool's files
{
  const paths = ['DRUMS/BD DEEP.WAV', 'BREAKS/BRK 170A.WAV', 'TONES/EP CHORD.WAV', 'TEXTURE/VINYL.WAV'];
  const same = paths.every(p => { str(x.web_path(), 'FACTORY/' + p, 48); const n = x.web_wav(), want = readFile(F + 'card/R8DRUM/SAMPLES/FACTORY/' + p, 'binary'), got = new Uint8Array(x.memory.buffer, x.web_wav_at(), n);
    return n === want.length && got.every((v, i) => v === want[i]); });
  check(`the factory samples are made in the browser, the same bytes as the factory tool's (${paths.length} of them, a break and a chord among them)`, same);
}
// ---- the project
str(x.web_name(), 'FACTORY', 9);
check('the project FACTORY opens, with the factory samples on its tracks', x.web_open(1) === 1 && text(x.web_project()) === 'FACTORY' && text(x.web_sample_name(8)) !== '');
const perf = new Performer(x), known = new Set(ACTS);
check('the performer knows every action of the scores', score.pieces.every(p => p.cues.every(c => known.has(c.act))));
{ // the lessons speak Chinese too: what each piece is, and every line of what is heard (js/pieces.zh.js). The titles, Demo 1-8, are the same in both
  const said = p => (p.sound || []).flatMap(P => [...P.tracks.flatMap(t => [['name', t.name], ['idea', t.idea], ...[...t.steps, ...t.locks].map(s => ['why', s.why])]), ...P.effects.map(e => ['why', e.why])]).filter(([, s]) => s);
  const miss = score.pieces.flatMap(p => [...(zh.about[p.n]?.startsWith(`${p.bpm} BPM`) || zh.about[p.n]?.includes(`，${p.bpm} BPM`) ? [] : [`about ${p.n} (with its tempo)`]), ...p.cues.filter(c => c.hear && !zh.hear[c.hear]).map(c => `${p.n}: ${c.hear}`),
    ...said(p).filter(([k, s]) => !zh[k][s]).map(([k, s]) => `${p.n} ${k}: ${s}`)]);
  check(`every text of the pieces is in Chinese too${miss.length ? ': missing ' + miss.slice(0, 3).join(' | ') + (miss.length > 3 ? ` and ${miss.length - 3} more` : '') : ''}`, !miss.length);
}

// ---- each piece, played through the panel
const trigs = t => { let n = 0; for (let s = 0; s < 64; s++) n += x.web_trig(t, s); return n; };
for (const p of score.pieces) {
  perf.start(p, ms); const bad = []; let want = 0, peak = 0, played = 0; const E = new Float64Array(p.bars + 1), N = new Float64Array(p.bars + 1);
  const due = p.cues.map(c => ({ c, t: c.act === 'ride' ? c.until * 256 - 32 : c.at * 256 + 24 })).sort((a, b) => a.t - b.t), full = trigs(0);       // a ride just before its end
  for (const c of p.cues) if (c.act === 'mute') { c.want = want ^= c.mask; }
  let k = 0, guard = 0;
  while (perf.playing && guard++ < 44100 * 400 / 32) {
    const b = new Float32Array(x.memory.buffer, run(), 64), bar = Math.floor(perf.T / 4096); played++;
    for (let i = 0; i < 64; i++) { peak = Math.max(peak, Math.abs(b[i])); if (bar >= 0 && bar < E.length) { E[bar] += b[i] * b[i]; N[bar]++; } }
    for (; k < due.length && due[k].t <= perf.T; k++) {
      const { c } = due[k], w = perf.where(), where = `bar ${c.bar} ${c.act}`;
      const ok = { play: () => info(0) === 1, stop: () => info(0) === 0, mute: () => info(7) === c.want, tempo: () => info(1) === c.a,
        ride: () => Math.abs((c.track < 0 ? x.web_fx(c.a) : x.web_param(c.track, c.a)) - c.c) <= 2 * 129,
        throw: () => (info(12) >> c.track & 1) === 1, keys: () => c.a < 0 ? !w.keys : w.keys && w.scale === c.a && w.oct === c.b,
        clear: () => trigs(c.track) === 0, back: () => trigs(0) === full }[c.act];
      if (ok && !ok()) bad.push(where + (c.act === 'ride' ? ` (${c.track < 0 ? x.web_fx(c.a) : x.web_param(c.track, c.a)}, not ${c.c})` : ''));
    }
  }
  check(`${p.n} ${p.title}: ${p.cues.length} cues played through the panel in ${(played * 32 / 44100).toFixed(0)} s, each one doing what it says${bad.length ? ': not ' + bad.slice(0, 4).join(', ') : ''}`, !bad.length && !perf.playing && info(0) === 0);
  const d = bars(p, E, N).sort((a, b) => a - b), med = d[d.length >> 1], p90 = d[Math.floor(d.length * 0.9)];
  check(`   and it sounded as the factory tool plays it: peak ${peak.toFixed(2)}, ${d.length} bars, half of them within ${med.toFixed(2)} dB, nine in ten within ${p90.toFixed(2)} dB`, peak > 0.1 && peak <= 1 && d.length >= p.bars - 2 && med <= 0.5 && p90 <= 2);
}
// ---- each piece's sound lesson. The robot below only does what next() says, on the panel; what it sees is what the page sees. A new
// instrument with the project as the factory made it: the pieces above have moved its faders
{
  const disk = new Disk(); disk.put('FACTORY', readFile(F + 'card/R8DRUM/PROJECTS/FACTORY.R8D', 'binary'));
  const x = new WebAssembly.Instance(new WebAssembly.Module(wasm), { env: disk.imports() }).exports; disk.attach(x.memory); x.web_init(44100);
  const text = p => { const b = new Uint8Array(x.memory.buffer); let s = ''; while (b[p]) s += String.fromCharCode(b[p++]); return s; };
  const info = i => new Int32Array(x.memory.buffer, x.web_info(), 14)[i], perf = new Performer(x);
  new Uint8Array(x.memory.buffer, x.web_name(), 9).set([...'FACTORY\0\0'].map(c => c.charCodeAt(0))); x.web_open(1);
  const presets = Array.from({ length: x.web_presets() }, (_, i) => text(x.web_preset_name(i))), FX_N = x.web_params() - 48, caps = Array(8).fill(100);
  let ms = 10; const tick = () => { ms += 60; x.web_poll(ms); };                                         // slow enough for the wheel not to speed up
  for (let f = 0; f < 8; f++) x.web_fader(f, 100);                                                          // as the page does when it starts
  const key = (id, down) => { x.web_key(id, down, ms); tick(); }, hit = p => { x.web_pad(p, 100, ms); tick(); x.web_pad(p, 0, ms); tick(); };
  const robot = {
    key: mv => { if (mv.hold !== undefined) key(mv.hold, 1); key(mv.id, 1); key(mv.id, 0); if (mv.hold !== undefined) key(mv.hold, 0); },
    pad: mv => { key(mv.hold, 1); hit(mv.pad); key(mv.hold, 0); },
    fader: mv => { const go = v => { x.web_fader(mv.f, v); caps[mv.f] = v; tick(); }; if (mv.nudge) go(mv.to + (mv.to < 127 ? 1 : -1)); else if (mv.via >= 0) go(mv.via); go(mv.to); },
    wheel: mv => { x.web_wheel(mv.d); tick(); },
  };
  const panel = trk => ({ where: perf.where(), track: info(3), fm: info(11), presets, fader: f => caps[f],
    value: id => ({ text: text(x.web_shown(trk, id)), raw: id < 0 ? 0 : id >= 48 ? x.web_fx(id - 48) : x.web_param(trk, id) }) });
  // every value as the display writes it; a sample's FINE is not one of them, its cents are part of TUNE
  const values = () => [...Array.from({ length: 8 * 48 }, (_, k) => (k % 48 === 2 && !(info(11) >> (k / 48 | 0) & 1)) ? '' : text(x.web_shown(k / 48 | 0, k % 48))), ...Array.from({ length: FX_N }, (_, k) => text(x.web_shown(0, 48 + k)))];
  const what = k => k < 8 * 48 ? `T${(k / 48 | 0) + 1} ${text(x.web_param_name(info(11) >> (k / 48 | 0) & 1, k % 48))}` : text(x.web_param_name(0, k - 8 * 48 + 48));
  const pick = n => { key(KEY.RHYTHM, 1); if (perf.where().bank !== n >> 3) { key(KEY.ST(n >> 3), 1); key(KEY.ST(n >> 3), 0); } hit(n & 7); key(KEY.RHYTHM, 0); };
  for (const p of score.pieces) {
    const all = parts(p), bad = []; let steps = 0, moves = 0;
    for (const P of p.sound || []) {
      pick(index(P.pattern)); const want = values();
      for (const part of all.filter(q => q.pattern === P.pattern && q.steps.length)) {
        if (part.kind === 'fx') x.web_fx_from(part.start); else x.web_sound_from(part.trk, part.start);
        for (const st of part.steps) {
          let mv, n = 0; steps++;
          while ((mv = next(part, st, panel(Math.max(0, part.trk)))).do !== 'done' && n++ < 1500) robot[mv.do](mv);
          moves += n; if (mv.do !== 'done') { bad.push(`${part.pattern} ${part.kind === 'fx' ? st.effect : 'T' + (part.trk + 1)} ${st.param || st.to} ${st.show || ''}: ${mv.say[1].slice(0, 80)}`); break; }
        }
      }
      values().forEach((g, k) => { if (g !== want[k]) bad.push(`${P.pattern} ${what(k)} ${g}, not ${want[k]}`); });
    }
    check(`${p.n} ${p.title}: its sound lesson done through the panel, ${all.length} parts, ${steps} steps in ${moves} moves; every value of its patterns reads as FACTORY's again${bad.length ? ': not ' + bad.slice(0, 4).join(' | ') + (bad.length > 4 ? ` and ${bad.length - 4} more` : '') : ''}`, !bad.length && steps > 0);
  }
}

// How much each bar's loudness differs from out/render/NN.wav, in dB. The factory tool's score clock runs at the tempo, which tempo cues change.
// Chance steps make bars differ a little (IDM): the random numbers are where the pieces before left them.
function bars(p, E, N) {
  const w = readFile(`out/render/${String(p.n).padStart(2, '0')}.wav`, 'binary'), v = new DataView(w.buffer); let o = 12;
  while (String.fromCharCode(...w.slice(o, o + 4)) !== 'data') o += 8 + v.getUint32(o + 4, true);
  o += 8; const n = (w.length - o) >> 2, F = new Float64Array(E.length), M = new Float64Array(E.length), tempo = p.cues.filter(c => c.act === 'tempo');
  for (let s = 0, T = 0, bpm = p.bpm * 10, k = 0; s < n; s++) {
    while (k < tempo.length && T >= tempo[k].at * 256) bpm = tempo[k++].a;
    const bar = Math.floor(T / 4096); if (bar < F.length) for (let c = 0; c < 2; c++) { const a = v.getInt16(o + 4 * s + 2 * c, true) / 32768; F[bar] += a * a; M[bar]++; }
    T += bpm * 4 * 256 / (600 * 44100);
  }
  const db = e => 10 * Math.log10(e + 1e-12), d = [];
  for (let k = 0; k < p.bars; k++) if (N[k] && M[k]) d.push(Math.abs(db(E[k] / N[k]) - db(F[k] / M[k])));
  return d;
}
if (fails) throw new Error(fails + ' failed');
