// The factory pieces in the browser build (jsc): the project from cbuild/drum/factory on the card, the samples made by the wasm the same as by
// the factory tool, and each piece played by js/perform.js through the panel alone. After every cue, what it should have done is checked, and
// in the end each bar is as loud as when the factory tool plays the score on the engine itself (out/render, made by test.sh).
import { Disk } from '../js/disk.js';
import { Performer, ACTS, PG } from '../js/perform.js';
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
{ // the lessons speak Chinese too: every title, what each piece is, and every line of what is heard (js/pieces.zh.js)
  const miss = score.pieces.flatMap(p => [...(zh.title[p.n] ? [] : [`title ${p.n}`]), ...(zh.about[p.n] ? [] : [`about ${p.n}`]), ...p.cues.filter(c => c.hear && !zh.hear[c.hear]).map(c => `${p.n}: ${c.hear}`)]);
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
