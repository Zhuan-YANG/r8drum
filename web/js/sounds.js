// The sounds that R8DRUM brings along, to listen to without touching what is being made on the Play page: a second instrument of the same kind
// runs for that. The pictures of the sounds are the sounds, played by a third one faster than one can hear.
import { Disk } from './disk.js';
import { INFO } from './machine.js';
import { t, pick, onLang } from './strings.js';

const D = (zh, en) => [zh, en];
// what each is like and good for, in the order of kit_name and fm_preset_name in kit.c
const DRUMS = [D('短促、低沉的底鼓。', 'A short, deep kick.'), D('鼓皮加响弦的军鼓。', 'A snare: skin and wires.'), D('闭镲。和开镲互相切断。', 'The closed hat. It cuts the open one off.'), D('开镲，敲闭镲就停。', 'The open hat, until the closed one is hit.'), D('几层叠起来的拍手。', 'Hands, several layers.'), D('圆的通鼓，调音高可以当贝斯。', 'A round tom. Tuned down it makes a bass.'), D('很短的鼓边，适合填缝。', 'A very short rim, for the gaps.'), D('两个方波的牛铃。', 'A cowbell from two square waves.')];
const FM = [D('音高往下掉的底鼓。', 'A kick with a falling pitch.'), D('更硬、带一点失真的底鼓。', 'Harder, with some drive.'), D('反馈开满就是噪声：军鼓。', 'Full feedback is noise: a snare.'), D('金属闭镲。', 'A metallic closed hat.'), D('同一个镲，长一些。', 'The same hat, longer.'), D('有音高的通鼓。', 'A tom with a pitch.'), D('不和谐的金属声。', 'Metal that fits no chord.'), D('FM 做的牛铃。', 'A cowbell from FM.'), D('慢慢消失的钟，可以弹和弦。', 'A slow bell. Play chords on it.'), D('按住不放就一直响的贝斯。', 'A bass that stays while you hold it.'), D('两个调制器的硬贝斯。', 'A hard bass with two modulators.'), D('电钢琴，开头亮，后面变柔。', 'An electric piano: a bright start that softens.'), D('短的拨弦。', 'A short pluck.'), D('起音很慢的铺底，按住听。', 'A pad that takes its time. Hold it.')];
// fm.c: who modulates operators 2, 1 and 0, and who is heard, as bits
const M2 = [8, 8, 0, 8, 8, 0, 8, 0], M1 = [4, 0, 12, 8, 4, 8, 0, 0], M0 = [2, 6, 2, 6, 0, 6, 2, 0], HEARD = [1, 1, 1, 1, 3, 1, 5, 15], OP = ['C', 'A', 'B1', 'B2'];
const KEYS = ['KeyA', 'KeyW', 'KeyS', 'KeyE', 'KeyD', 'KeyF', 'KeyT', 'KeyG', 'KeyY', 'KeyH', 'KeyU', 'KeyJ', 'KeyK', 'KeyO', 'KeyL', 'KeyP', 'Semicolon'], BLACK = new Set([1, 3, 6, 8, 10]);
const FS = 44100;

function diagram(a) {                                       // an algorithm: who bends whose phase, from above; the lowest row is heard
  const into = [M0[a], M1[a], M2[a], 0], deep = [0, 0, 0, 0]; for (let r = 0; r < 4; r++) for (let o = 0; o < 4; o++) for (let m = 0; m < 4; m++) if (into[o] >> m & 1) deep[m] = Math.max(deep[m], deep[o] + 1);
  const rows = [0, 1, 2, 3].map(d => [0, 1, 2, 3].filter(o => deep[o] === d)), high = Math.max(...deep), at = o => { const r = rows[deep[o]], i = r.indexOf(o); return [100 + (i - (r.length - 1) / 2) * 52, 24 + (high - deep[o]) * 42]; }; let s = '';
  for (let o = 0; o < 4; o++) { const [x, y] = at(o); for (let m = 0; m < 4; m++) if (into[o] >> m & 1) { const [u, v] = at(m); s += `<path d="M${u} ${v}L${x} ${y}"/>`; } if (HEARD[a] >> o & 1) s += `<path class="out" d="M${x} ${y}v34"/>`; }
  const [bx, by] = at(3); s += `<path d="M${bx + 14} ${by - 6}c22 -20 22 32 0 14"/>`; for (let o = 0; o < 4; o++) { const [x, y] = at(o); s += `<rect class="${HEARD[a] >> o & 1 ? 'car' : ''}" x="${x - 17}" y="${y - 13}" width="34" height="26" rx="4"/><text x="${x}" y="${y + 5}">${OP[o]}</text>`; }
  return `<svg viewBox="0 0 200 ${70 + high * 42}" role="img" aria-label="${t('算法', 'Algorithm')} ${a + 1}">${s}</svg>`;
}

export class Sounds {
  constructor(el, machine) { this.el = el; this.m = machine; this.on = false; this.sel = { fm: 1, n: 11 }; this.down = new Map(); this.trk = 0; this.pics = new Map(); this.listen(); onLang(() => { if (this.x) this.draw(); }); }
  // ---- the one that only computes
  async start() {
    if (this.x || this.wait) return this.wait; return this.wait = (async () => {
      const b = this.wasm = await (await fetch(new URL('../out/drum.wasm', import.meta.url))).arrayBuffer(), d = new Disk(), x = (await WebAssembly.instantiate(b, { env: { ...d.imports(), pio_ready: () => 0 } })).instance.exports; d.attach(x.memory); x.web_init(FS); this.x = x;
      const text = this.text = p => { const b = new Uint8Array(x.memory.buffer); let s = ''; while (b[p]) s += String.fromCharCode(b[p++]); return s; }; this.names = [Array.from({ length: 8 }, (_, i) => text(x.web_sample_name(i))), Array.from({ length: x.web_presets() }, (_, i) => text(x.web_preset_name(i)))];
      this.draw(); for (const fm of [0, 1]) for (let n = 0; n < this.names[fm].length; n++) { await new Promise(r => setTimeout(r)); this.picture(fm, n); }
    })();
  }
  render(fm, n, hold = 1.1, sec = 1.6, pitch = 0) {
    const x = this.x, out = new Float32Array(Math.ceil(sec * FS / 32) * 32); fm ? x.web_preset(0, n) : x.web_sample(0, n); for (let i = 0; i < 700; i++) x.web_render();          // what was there before rings out
    x.web_note(0, 60, pitch, 100); for (let o = 0, off = false; o < out.length; o += 32) { if (!off && o >= hold * FS) { off = true; x.web_note(0, 60, 0, 0); } out.set(new Float32Array(x.memory.buffer, x.web_render(), 32), o); }
    x.web_note(0, 60, 0, 0); return out;
  }
  picture(fm, n) {                                          // a wave coloured by how bright it sounds
    const a = this.render(fm, n); let end = a.length; while (end > 4000 && Math.abs(a[end - 1]) < 0.004) end--; end = Math.max(end, FS * 0.16); const W = 240, col = []; let top = 0.05;
    for (let i = 0; i < W; i++) { const p = Math.floor(i * end / W), q = Math.max(p + 8, Math.floor((i + 1) * end / W)); let lo = 0, hi = 0, e = 1e-9, d = 0; for (let k = p; k < q && k < end; k++) { lo = Math.min(lo, a[k]); hi = Math.max(hi, a[k]); if (k) { e += a[k] * a[k]; d += (a[k] - a[k - 1]) ** 2; } } top = Math.max(top, -lo, hi); col.push([lo, hi, Math.min(1, Math.max(0, (Math.log2(Math.sqrt(d / e) * FS / 6.283) - 6) / 7))]); }
    this.pics.set(fm * 100 + n, { col, top, sec: end / FS }); for (const c of this.el.querySelectorAll(`canvas[data-k="${fm * 100 + n}"]`)) this.paint(c);
  }
  paint(c) {
    const p = this.pics.get(+c.dataset.k), g = c.getContext('2d'), w = c.width, h = c.height; g.clearRect(0, 0, w, h); if (!p) return;
    p.col.forEach(([lo, hi, b], i) => { g.fillStyle = `hsl(${16 + 34 * b} ${70 + 25 * b}% ${22 + 30 * b}%)`; const y = h / 2 * (1 - hi / p.top * 0.95), z = h / 2 * (1 - lo / p.top * 0.95); g.fillRect(i * w / p.col.length, y, w / p.col.length + 0.5, Math.max(1.5, z - y)); });
  }
  // ---- the one that is heard
  async voice() {
    if (this.node) { if (this.ctx.state === 'suspended') await this.ctx.resume(); return; } return this.up ??= (async () => {
      const ctx = this.ctx = new AudioContext({ sampleRate: FS, latencyHint: 'interactive' }); ctx.resume(); await Promise.all([ctx.audioWorklet.addModule(new URL('./worklet.js', import.meta.url)), this.start()]);
      this.node = new AudioWorkletNode(ctx, 'r8drum', { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { wasm: this.wasm, project: false } }); this.vol = ctx.createGain(); this.node.connect(this.vol).connect(ctx.destination); this.level = 0; this.node.port.onmessage = e => { if (e.data.t === 'state') this.level = Math.max(...e.data.level); };
    })();
  }
  async hit(key, pitch, vel = 100, sound = this.sel) {      // key: whatever holds it down
    if (this.down.has(key)) return; const v = { note: 60 + pitch, trk: 0, up: false }; this.down.set(key, v); this.mark(); await this.voice(); if (v.up) { /* a click shorter than it takes to start: let it sound all the same */ setTimeout(() => this.node.port.postMessage({ t: 'note', trk: v.trk, note: v.note, pitch: 0, vel: 0 }), 120); }
    const k = sound.fm * 100 + sound.n; if (this.loaded !== k) { this.loaded = k; this.trk = (this.trk + 1) % 8; this.node.port.postMessage({ t: sound.fm ? 'preset' : 'sample', trk: this.trk, n: sound.n }); }          // another track, so that the last sound can ring out
    this.vol.gain.value = this.m.volume; v.trk = this.trk; this.node.port.postMessage({ t: 'note', trk: v.trk, note: v.note, pitch, vel });
  }
  let(key) { const v = this.down.get(key); if (!v) return; this.down.delete(key); v.up = true; this.mark(); if (this.node) this.node.port.postMessage({ t: 'note', trk: v.trk, note: v.note, pitch: 0, vel: 0 }); }
  choose(fm, n) { this.sel = { fm, n }; this.detail(); for (const b of this.el.querySelectorAll('.tile')) b.setAttribute('aria-pressed', b.dataset.k == fm * 100 + n); }
  // ---- the page
  draw() {
    const tile = fm => (s, n) => `<button type="button" class="tile" data-k="${fm * 100 + n}"><span>${s}</span><canvas data-k="${fm * 100 + n}" width="240" height="84"></canvas></button>`;
    this.el.innerHTML = `<section class="lib"><h2>${t('鼓', 'Drums')}<small>${t('开机时算出来的，不是录音', 'computed when the machine starts, no recordings')}</small></h2><div class="tiles eight">${this.names[0].map(tile(0)).join('')}</div>
      <h2>FM<small>${t('四个正弦波互相弯折', 'four sine waves that bend each other')}</small></h2><div class="tiles seven">${this.names[1].map(tile(1)).join('')}</div></section><aside class="one"></aside><section class="keys"></section>`;
    for (const b of this.el.querySelectorAll('.tile')) { const k = +b.dataset.k, fm = k >= 100 ? 1 : 0, n = k % 100; b.onpointerdown = e => { b.setPointerCapture(e.pointerId); this.choose(fm, n); this.hit('m' + e.pointerId, 0); }; b.onpointerup = b.onpointercancel = e => this.let('m' + e.pointerId); b.onkeydown = e => { if (e.code === 'Enter' && !e.repeat) { this.choose(fm, n); this.hit('enter', 0); } }; b.onkeyup = e => { if (e.code === 'Enter') this.let('enter'); }; }
    const p = this.el.querySelector('.keys'); let white = 0; p.innerHTML = Array.from({ length: 25 }, (_, i) => { const s = i - 12, b = BLACK.has((s + 12) % 12), x = b ? white - 0.31 : white; if (!b) white++; return `<button type="button" tabindex="-1" class="${b ? 'b' : 'w'}" data-p="${s}" style="left: calc(${x} * 100% / 15)"><span>${KEYS[s] ? KEYS[s].replace('Key', '').replace('Semicolon', ';') : s === -12 ? 'C' : ''}</span></button>`; }).join('');
    for (const b of p.children) { b.onpointerdown = e => { b.releasePointerCapture(e.pointerId); this.glide = true; this.hit('m' + e.pointerId, +b.dataset.p, this.force(e, b)); }; b.onpointerenter = e => { if (e.buttons && this.glide) { this.let('m' + e.pointerId); this.hit('m' + e.pointerId, +b.dataset.p, this.force(e, b)); } }; b.onpointerup = b.onpointercancel = e => this.let('m' + e.pointerId); }
    this.choose(this.sel.fm, this.sel.n); for (const c of this.el.querySelectorAll('canvas')) this.paint(c);
  }
  force(e, b) { const r = b.getBoundingClientRect(); return Math.round(45 + 75 * Math.min(1, Math.max(0, (e.clientY - r.top) / r.height))); }           // like the pads: nearer is harder
  detail() {
    const { fm, n } = this.sel, x = this.x, k = fm * 100 + n; fm ? x.web_preset(0, n) : x.web_sample(0, n); const v = i => this.text(x.web_text(0, i)), a = fm ? x.web_algo(0) : -1, now = this.m.on ? this.m.state.info[INFO.TRACK] : -1;
    const rows = fm ? [['RATIO C', v(1)], ['RATIO A', v(2)], ['RATIO B', v(3)], ['LEVEL A', v(6)], ['LEVEL B', v(7)], ['FEEDBK', v(5)], ['DECAY', v(25)], ['VOICE', v(31)]] : [];
    this.el.querySelector('.one').innerHTML = `<h1>${this.names[fm][n]}</h1><p>${pick((fm ? FM : DRUMS)[n])}</p><canvas data-k="${k}" width="640" height="200"></canvas>
      ${fm ? `<div class="made">${diagram(a)}<dl>${rows.map(([a, b]) => `<div><dt>${a}</dt><dd>${b}</dd></div>`).join('')}</dl></div>` : ''}
      <div class="put"><b>${t('放到轨道', 'Put on track')}</b><span>${[0, 1, 2, 3, 4, 5, 6, 7].map(i => `<button type="button" value="${i}" ${i === now ? 'class="now"' : ''}>${i + 1}</button>`).join('')}</span><p class="note" aria-live="polite">${t('步进和电平不变，只换声音。', 'The steps and the level stay, only the sound changes.')}</p></div>`;
    this.paint(this.el.querySelector('.one canvas')); for (const b of this.el.querySelectorAll('.put button')) b.onclick = () => this.put(+b.value);
  }
  async put(trk) {
    const { fm, n } = this.sel, say = s => { const e = this.el.querySelector('.put .note'); if (e) e.innerHTML = s; }; if (!this.m.on) { say('……'); await this.m.power(true); await new Promise(r => setTimeout(r, 150)); }
    this.m.send({ t: 'put', trk, fm, n }); say(t(`轨道 ${trk + 1} 现在是 ${this.names[fm][n]}。<a href="#play">去演奏</a>。不要了就按住 PATTERN 按 F2。`, `Track ${trk + 1} plays ${this.names[fm][n]} now. <a href="#play">Go and play</a>. PATTERN + F2 takes it back.`));
  }
  mark() { const on = new Set([...this.down.values()].map(v => v.note - 60)); for (const b of this.el.querySelectorAll('.keys button')) b.toggleAttribute('data-on', on.has(+b.dataset.p)); }
  listen() {
    const up = () => { for (const k of [...this.down.keys()]) this.let(k); }; addEventListener('pointerup', () => { this.glide = false; }); addEventListener('blur', up);
    addEventListener('page', e => { this.on = e.detail === 'sounds'; if (this.on) { this.start().catch(() => { }); if (this.x) this.detail(); } else { up(); setTimeout(() => { if (!this.on) this.ctx?.suspend(); }, 2500); } });
    addEventListener('keydown', e => {
      if (!this.on || !this.x || e.metaKey || e.ctrlKey || e.altKey) return; const i = KEYS.indexOf(e.code), all = this.names[0].length + this.names[1].length;
      if (i >= 0) { e.preventDefault(); if (!e.repeat) this.hit(e.code, i); return; } if (e.code === 'Space' && !e.target.closest?.('button, a, input')) { e.preventDefault(); if (!e.repeat) this.hit('Space', 0); return; }
      const d = { ArrowRight: 1, ArrowLeft: -1, ArrowDown: 7, ArrowUp: -7 }[e.code]; if (d) { e.preventDefault(); const at = this.sel.fm ? 8 + this.sel.n : this.sel.n, to = Math.max(0, Math.min(all - 1, at + (Math.abs(d) === 7 && (at < 8 && d > 0 || at + d < 8 && d < 0) ? Math.sign(d) * 8 : d))); this.choose(to >= 8 ? 1 : 0, to >= 8 ? to - 8 : to); this.let('arrow'); this.hit('arrow', 0); setTimeout(() => this.let('arrow'), 350); }
    });
    addEventListener('keyup', e => { if (this.down.has(e.code)) this.let(e.code); });
  }
}
