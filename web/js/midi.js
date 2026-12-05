// The MIDI page: the player's own assignment of a controller, kept in the project (cbuild/drum/midimap.h: 64 entries of 8 bytes, type, channel,
// number, target, track, id, lo, hi). Choose what an entry does, press Learn and move the control. Without a controller, the one drawn on the
// page sends the same messages. A controller found here plays the instrument on every page.
import { INFO } from './machine.js';
import * as P from './panel.js';
import { t, pick, onLang } from './strings.js';

const D = (zh, en) => [zh, en], ANY = 16, ALL = 128, SEL = 8, N = 64, PARAMS = 48;
export const CC = 1, NOTE = 2, BEND = 3;
const TYPE = [null, D('CC', 'CC'), D('音符', 'Note'), D('弯音', 'Bend')];
// what an entry can do, and which of its fields mean something there: trk, id (from which list), a range (1: of the value, 2: of tempo)
export const TO = [
  { name: D('轨道参数', 'Track parameter'), trk: 1, id: 'param', range: 1 }, { name: D('效果参数', 'Effect parameter'), id: 'fx', range: 1 },
  { name: D('敲响轨道', 'Play a track'), trk: 1 }, { name: D('把轨道当键盘', 'Track as a keyboard'), trk: 1 }, { name: D('静音开关', 'Mute on and off'), trk: 1 },
  { name: D('排队 pattern', 'Queue a pattern'), id: 'pattern' }, { name: D('速度', 'Tempo'), range: 2 }, { name: D('R8 的按键', 'A key of the R8'), id: 'key' },
  { name: D('R8 的推子', 'A fader of the R8'), id: 'fader' }, { name: D('转轮', 'The wheel') },
];
const KEYS = P.controls.filter(c => c.kind === 'key' && c.id !== undefined);
const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'], note = n => NOTES[n % 12] + (Math.floor(n / 12) - 1);
export const packet = (st, a, b = 0) => ((st >> 4) | st << 8 | a << 16 | b << 24) >>> 0;          // as USB carries it, and ctl_midi_in reads it
// what a message is for an entry: [type, channel, number, value], or nothing
export function kind([st, a, b]) {
  const k = st & 0xF0, ch = st & 15;
  if (k === 0x90 && b) return [NOTE, ch, a, b]; if (k === 0x80 || k === 0x90) return [NOTE, ch, a, 0]; if (k === 0xB0 && a < 120) return [CC, ch, a, b]; if (k === 0xE0) return [BEND, ch, 0, b]; return null;
}
const option = (v, s, on) => `<option value="${v}"${on ? ' selected' : ''}>${s}</option>`;

export class Midi {
  constructor(el, m) {
    this.el = el; this.m = m; this.map = new Uint8Array(512); this.undo = null; this.learn = -1; this.left = 0; this.skip = ''; this.heard = []; this.ports = null; this.out = '';
    m.addEventListener('map', () => { this.map = m.state.map.slice(); this.rows(); });
    m.addEventListener('seen', e => this.seen(e.detail)); m.addEventListener('midi', e => this.send(e.detail)); m.addEventListener('up', () => this.rows());
    m.addEventListener('power', () => { if (!m.on) this.stop(); this.status(); this.rows(); }); m.addEventListener('state', () => { if (this.here) this.lcd.drawImage(document.querySelector('#lcd'), 0, 0); });
    addEventListener('page', e => { this.here = e.detail === 'midi'; if (!this.here) this.stop(); });
    addEventListener('keydown', e => { if (e.key === 'Escape' && this.learn >= 0) this.stop(); });
    navigator.permissions?.query({ name: 'midi' }).then(p => { if (p.state === 'granted') this.connect(); }, () => { });           // asked before: no need to click again
    onLang(() => this.draw());
  }
  draw() {
    this.el.innerHTML = `<section class="mside">
      <h1>MIDI</h1><p>${t('用你自己的 MIDI 控制器演奏 R8DRUM。分配保存在项目里，带到 R8 上也一样用。', 'Play R8DRUM with a MIDI controller of your own. The assignment is kept in the project, and works the same on the R8.')}</p>
      <div class="ports"><button type="button" class="connect"></button><span class="found"></span><label>${t('输出', 'Out')} <select class="mout"></select></label></div>
      <canvas class="mlcd" width="396" height="204" aria-hidden="true"></canvas>
      <h2>${t('网页上的控制器', 'A controller on the page')}</h2>
      <p class="small">${t('旋钮：第 16 通道 CC 1–8，没有分配时什么也不做。打击垫：第 10 通道音符 36–43。琴键：第 1 通道。', 'Knobs: channel 16, CC 1–8, which do nothing until assigned. Pads: channel 10, notes 36–43. Keys: channel 1.')}</p>
      <div class="vk">${Array.from({ length: 8 }, (_, k) => `<label><input type="range" min="0" max="127" value="0" data-cc="${k + 1}"><span>CC ${k + 1}</span></label>`).join('')}</div>
      <div class="vp">${Array.from({ length: 8 }, (_, k) => `<button type="button" data-note="${36 + k}">${36 + k}</button>`).join('')}</div>
      <div class="vkeys">${Array.from({ length: 24 }, (_, k) => `<button type="button" data-key="${48 + k}" class="${[1, 3, 6, 8, 10].includes(k % 12) ? 'b' : 'w'}" aria-label="${note(48 + k)}"></button>`).join('')}</div>
      <h2>${t('收到的', 'Received')}</h2><ol class="heard"></ol>
    </section>
    <section class="mmain">
      <div class="bar"><button type="button" class="new">${t('+ 新的分配', '+ New entry')}</button><label class="check"><input type="checkbox" class="group">${t('一次学 8 个', 'Learn eight in a row')}</label>
        <button type="button" class="undo">${t('撤销', 'Undo')}</button><button type="button" class="example">${t('示例：旋钮 → 选中轨道', 'Example: knobs to the selected track')}</button></div>
      <p class="hint" role="status"></p>
      <div class="off" hidden><p>${t('R8DRUM 关着。分配保存在项目里，要先开机。', 'R8DRUM is off. The assignment lives in the project, so it has to be on.')}</p><button type="button" class="power">${t('开机', 'Switch on')}</button></div>
      <table class="entries"><thead><tr><th></th><th>${t('收到', 'When')}</th><th>${t('通道', 'Ch')}</th><th>${t('编号', 'Number')}</th><th>${t('执行', 'Then')}</th><th></th><th></th><th>${t('范围', 'Range')}</th><th></th></tr></thead><tbody></tbody></table>
      <details class="fixed"><summary>${t('没有分配的消息照旧', 'Messages without an entry do what they always did')}</summary><table>
        <tr><td>${t('第 1–8 通道的音符', 'Notes on channels 1–8')}</td><td>${t('演奏轨道 1–8，音符 60 是轨道自己的音高', 'play tracks 1–8; note 60 is the track’s own pitch')}</td></tr>
        <tr><td>${t('第 10 通道音符 36–43', 'Channel 10, notes 36–43')}</td><td>${t('敲响轨道 1–8', 'play tracks 1–8')}</td></tr>
        <tr><td>${t('第 1–8 通道 CC 16–63', 'CC 16–63 on channels 1–8')}</td><td>${t('轨道的 48 个参数', 'the track’s 48 parameters')}</td></tr>
        <tr><td>${t('第 16 通道 Program change', 'Program change on channel 16')}</td><td>${t('排队 pattern 1–64', 'queues pattern 1–64')}</td></tr>
        <tr><td>Clock, Start, Stop, Continue</td><td>${t('时钟来源设为 USB 时跟随', 'followed when the clock source is USB')}</td></tr></table></details>
    </section>`;
    const $ = s => this.el.querySelector(s); this.body = $('tbody'); this.lcd = $('.mlcd').getContext('2d'); this.hint = $('.hint');
    $('.connect').onclick = () => this.connect(); $('.mout').onchange = e => { this.out = e.target.value; }; $('.power').onclick = () => this.m.power().catch(() => { });
    $('.new').onclick = () => this.add(); $('.undo').onclick = () => { if (this.undo) { const u = this.undo; this.commit(m => m.set(u)); this.undo = null; this.say(t('撤销了。', 'Undone.')); } }; $('.example').onclick = () => this.example();
    $('.group').onchange = e => { this.group = e.target.checked; };
    for (const k of this.el.querySelectorAll('.vk input')) k.oninput = () => this.input([0xBF, +k.dataset.cc, +k.value]);
    const hold = (sel, on, off) => { for (const b of this.el.querySelectorAll(sel)) { b.onpointerdown = e => { b.setPointerCapture(e.pointerId); b.dataset.on = ''; on(b); }; b.onpointerup = b.onpointercancel = () => { if (b.dataset.on === undefined) return; delete b.dataset.on; off(b); }; } };
    hold('.vp button', b => this.input([0x99, +b.dataset.note, 100]), b => this.input([0x89, +b.dataset.note, 0])); hold('.vkeys button', b => this.input([0x90, +b.dataset.key, 100]), b => this.input([0x80, +b.dataset.key, 0]));
    this.body.onchange = e => this.edit(e.target); this.body.onclick = e => { const b = e.target.closest('button'); if (!b) return; const i = +b.closest('tr').dataset.i; if (b.value === 'learn') this.learn === i ? this.stop() : this.start(i); else this.drop(i); };
    this.status(); this.rows(); this.listHeard();
  }

  // ---- controllers: the browser's, and the one on the page
  async connect() {
    if (!navigator.requestMIDIAccess) return this.status();
    try { this.ports = await navigator.requestMIDIAccess(); } catch { this.ports = false; return this.status(); }
    const watch = () => { for (const i of this.ports.inputs.values()) i.onmidimessage = e => this.input([...e.data]); this.status(); }; this.ports.onstatechange = watch; watch();
  }
  status() {
    const $ = s => this.el.querySelector(s), c = $('.connect'), f = $('.found'), o = $('.mout'); if (!c) return; $('.off').hidden = this.m.on; for (const b of this.el.querySelectorAll('.bar button')) b.disabled = !this.m.on;
    if (!navigator.requestMIDIAccess) { c.hidden = true; o.parentElement.hidden = true; f.textContent = t('这个浏览器不支持 Web MIDI（Safari 就没有）。网页上的控制器照样能用；接真的控制器请用 Chrome、Edge 或 Firefox。', 'This browser has no Web MIDI (Safari has none). The controller on the page works all the same; for a real one use Chrome, Edge or Firefox.'); return; }
    c.hidden = !!this.ports; c.textContent = t('连接 MIDI 设备', 'Connect MIDI devices');
    if (this.ports === false) { f.textContent = t('浏览器没有允许使用 MIDI。', 'The browser did not allow MIDI.'); return; }
    if (!this.ports) { f.textContent = ''; o.parentElement.hidden = true; return; }
    const ins = [...this.ports.inputs.values()].map(i => i.name), outs = [...this.ports.outputs.values()]; f.textContent = ins.length ? t('输入：', 'In: ') + ins.join(', ') : t('没有找到 MIDI 输入。', 'No MIDI input found.');
    o.parentElement.hidden = !outs.length; o.innerHTML = option('', t('不发送', 'none'), !this.out) + outs.map(p => option(p.id, p.name, p.id === this.out)).join('');
  }
  send(list) {                                              // what the instrument sends: clock, notes, faders
    const p = this.out && this.ports?.outputs.get(this.out); if (!p) return;
    for (const q of list) { const st = q >> 8 & 255, n = st >= 0xF8 || st === 0xFA || st === 0xFB || st === 0xFC ? 1 : (st & 0xF0) === 0xC0 || (st & 0xF0) === 0xD0 || st === 0xF3 ? 2 : 3; p.send([st, q >> 16 & 127, q >>> 24 & 127].slice(0, n)); }
  }
  input(b) {
    if (b[0] >= 0xF8) { if (this.m.on) this.m.send({ t: 'midi', p: packet(b[0], 0, 0) }); return; }                                  // clock: not for the list
    const k = kind(b); if (k) { this.heard.unshift(k); this.heard.length = Math.min(this.heard.length, 8); this.listHeard(); }
    if (k && this.learn >= 0 && (k[0] !== NOTE || k[3]) && k.slice(0, 3).join() !== this.skip) return this.got(k);
    if (this.m.on) this.m.send({ t: 'midi', p: packet(b[0], b[1] ?? 0, b[2] ?? 0) });
  }
  listHeard() { const l = this.el.querySelector('.heard'); if (l) l.innerHTML = this.heard.map(([y, ch, n, v]) => `<li>${t('通道', 'ch')} ${ch + 1} · ${y === CC ? 'CC ' + n : y === NOTE ? note(n) + ` (${n})` : t('弯音', 'bend')} = ${v}</li>`).join(''); }

  // ---- the entries
  at(i) { const m = this.map, o = 8 * i; return { type: m[o], ch: m[o + 1], num: m[o + 2], to: m[o + 3], trk: m[o + 4], id: m[o + 5], lo: m[o + 6], hi: m[o + 7] }; }
  put(map, i, e) { map.set([e.type, e.ch, e.num, e.to, e.trk, e.id, e.lo, e.hi], 8 * i); }
  commit(f) { if (!this.m.on) return; this.undo = this.map.slice(); f(this.map); this.m.send({ t: 'map', map: this.map.slice() }); this.rows(); }
  free() { for (let i = 0; i < N; i++) if (!this.map[8 * i]) return i; return -1; }
  add(e = { type: CC, ch: ANY, num: 0, to: 0, trk: SEL, id: 0, lo: 0, hi: 127 }) { const i = this.free(); if (i < 0) return this.say(t('64 个都用完了。', 'All 64 entries are in use.')); this.commit(m => this.put(m, i, e)); this.start(i); return i; }
  drop(i) { if (this.learn === i) this.stop(); this.commit(m => m.fill(0, 8 * i, 8 * i + 8)); }
  edit(el) {
    const i = +el.closest('tr').dataset.i, e = this.at(i), v = +el.value; e[el.name] = el.name === 'lo' || el.name === 'hi' ? Math.max(0, Math.min(e.to === 6 ? 255 : 127, v | 0)) : v;
    if (el.name === 'to') { const d = TO[v]; e.trk = d.trk ? e.trk : 0; e.id = 0; [e.lo, e.hi] = d.range === 2 ? [60, 180] : [0, 127]; if (v === 4 || v === 5 || v === 7) e.type = e.type === BEND ? CC : e.type; }
    if (el.name === 'type' && v === BEND) e.num = 0; this.commit(m => this.put(m, i, e));
  }
  example() {                                               // the knobs on the page, on the first eight parameters of whichever track is selected
    let n = 0; for (let k = 0; k < 8; k++) { const i = this.free(); if (i < 0) break; this.commit(m => this.put(m, i, { type: CC, ch: 15, num: k + 1, to: 0, trk: SEL, id: k, lo: 0, hi: 127 })); n++; }
    this.undo = null; this.say(t(`加了 ${n} 个：网页上的 8 个旋钮控制选中轨道的前 8 个参数。`, `Added ${n}: the eight knobs on the page set the first eight parameters of the selected track.`));
  }
  // learning: the next control that moves is taken. In a row of eight, each next one gets the next track (or parameter), and the control just
  // taken is passed over, since it is still being let go
  start(i) { this.stop(false); this.learn = i; this.left = this.group ? 7 : 0; this.skip = ''; this.say(t('动一下控制器上的一个旋钮、推子或键。Esc 停止。', 'Move a knob, fader or key of the controller. Esc stops.')); this.rows(); }
  stop(tell = true) { if (this.learn < 0) return; this.learn = -1; this.left = 0; if (tell) this.say(''); this.rows(); }
  got([type, ch, num]) {
    const i = this.learn, e = this.at(i); Object.assign(e, { type, ch, num }); this.commit(m => this.put(m, i, e)); this.skip = [type, ch, num].join();
    const d = TO[e.to], next = { ...e }, more = this.choices(e).findIndex((s, k) => k > e.id && s !== '-'); if (d.trk && e.trk < 7) next.trk++; else if (d.id && d.id !== 'key' && more >= 0) next.id = more; else this.left = 0;
    if (this.left-- > 0) { const j = this.free(); if (j >= 0) { this.commit(m => this.put(m, j, next)); this.learn = j; this.undo = null; this.rows(); return; } }
    this.learn = -1; this.say(t('学会了。', 'Learnt.')); this.rows();
  }
  say(s) { if (this.hint) this.hint.textContent = s; }
  choices(e) {                                              // what an entry's id can be
    const names = this.m.names || [[], []], fm = e.trk < 8 && this.m.state.info[INFO.FM] >> e.trk & 1;
    switch (TO[e.to]?.id) {
      case 'param': return Array.from({ length: PARAMS }, (_, k) => e.trk === SEL && names[0][k] !== names[1][k] ? `${names[0][k]} / ${names[1][k]}` : names[fm ? 1 : 0][k] || String(k + 1));
      case 'fx': return names[0].slice(PARAMS).map((s, k) => s === '-' ? s : `${k < 8 ? 'REV' : k < 17 ? 'DLY' : k < 25 ? 'CHO' : 'CMP'} ${s || k + 1}`);      // the four effects in the order of params.h
      case 'pattern': return Array.from({ length: 64 }, (_, k) => String.fromCharCode(65 + (k >> 3)) + (k % 8 + 1));
      case 'key': return KEYS.map(c => pick(c.fn) || c.text || c.name);
      case 'fader': return Array.from({ length: 8 }, (_, k) => t('推子 ', 'Fader ') + (k + 1));
    } return [];
  }
  rows() {
    if (!this.body) return; let h = '';
    for (let i = 0; i < N; i++) {
      const e = this.at(i); if (!e.type) continue; const d = TO[e.to] || TO[0], ids = this.choices(e), sel = (name, list, v) => `<select name="${name}">${list.map(([k, s]) => option(k, s, k === v)).join('')}</select>`;
      const nums = e.type === NOTE ? [[ALL, t('所有音符', 'every note')], ...Array.from({ length: 128 }, (_, n) => [n, `${n} ${note(n)}`])] : Array.from({ length: 120 }, (_, n) => [n, String(n)]), id = d.id === 'key' ? KEYS.map((c, k) => [c.id, ids[k]]) : ids.map((s, k) => [k, s]).filter(([k, s]) => s !== '-' || k === e.id);      // '-': a value no longer used
      h += `<tr data-i="${i}"${this.learn === i ? ' class="learning"' : ''}><td class="do"><button type="button" value="learn" aria-pressed="${this.learn === i}">${this.learn === i ? t('在听…', 'Listening…') : t('学', 'Learn')}</button><button type="button" value="drop" aria-label="${t('删除', 'Delete')}">×</button></td><td>${sel('type', [1, 2, 3].map(k => [k, pick(TYPE[k])]), e.type)}</td><td>${sel('ch', [[ANY, t('任意', 'any')], ...Array.from({ length: 16 }, (_, k) => [k, String(k + 1)])], e.ch)}</td>
        <td>${e.type === BEND ? '' : sel('num', nums, e.num)}</td><td>${sel('to', TO.map((q, k) => [k, pick(q.name)]), e.to)}</td><td>${d.trk ? sel('trk', [[SEL, t('选中的轨道', 'selected track')], ...Array.from({ length: 8 }, (_, k) => [k, t('轨道 ', 'Track ') + (k + 1)])], e.trk) : ''}</td>
        <td>${d.id ? sel('id', id, e.id) : ''}</td><td class="range">${d.range ? `<input name="lo" type="number" min="0" max="255" value="${e.lo}"> – <input name="hi" type="number" min="0" max="255" value="${e.hi}">${d.range === 2 ? ' BPM' : ''}` : ''}</td>
        <td><span class="meter"><i></i></span></td></tr>`;
    }
    this.body.innerHTML = h || `<tr><td colspan="10" class="none">${t('还没有分配。点“新的分配”，或者试试示例。', 'Nothing assigned yet. Press New entry, or try the example.')}</td></tr>`;
    this.el.querySelector('.undo') && (this.el.querySelector('.undo').disabled = !this.undo || !this.m.on);
  }
  seen(s) {                                                 // which entries were used just now, with the value that came last
    for (let i = 0; i < N; i++) { if (!s[i]) continue; const r = this.body?.querySelector(`tr[data-i="${i}"]`); if (!r) continue; r.querySelector('.meter i').style.width = ((s[i] - 128) / 1.27).toFixed(0) + '%'; r.classList.remove('used'); void r.offsetWidth; r.classList.add('used'); }
  }
}
