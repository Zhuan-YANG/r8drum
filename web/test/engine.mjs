// The engine in the browser build (jsc, or any shell with readFile): the performance of cbuild/drum/GUIDE.md plus a lock, an FM track and effects must
// come out exactly as from test/native.c. Then: a project is saved, read back by a fresh machine, and its file is what project.c expects.
import { Disk } from '../js/disk.js';
const wasm = readFile('out/drum.wasm', 'binary'), script = readFile('test/perform.txt').trim().split('\n'), want = readFile('out/native.bin', 'binary');
let fails = 0, told = 0; const check = (n, c) => { print((c ? 'PASS ' : 'FAIL ') + n); if (!c) fails++; };
function machine(disk) {
  const mod = new WebAssembly.Module(wasm), need = WebAssembly.Module.imports(mod).map(i => i.name), env = disk.imports();
  if (!told++ || !need.every(n => n in env)) check('the engine needs nothing but a card: ' + need.join(' '), need.every(n => n in env));
  const x = new WebAssembly.Instance(mod, { env }).exports; disk.attach(x.memory); x.web_init(44100); return x;
}
const none = new Disk(); Object.assign(none, { imports: () => ({ ...new Disk().imports(), pio_ready: () => 0, pio_open: () => 1, pio_create: () => 1, pio_list: () => -1, pio_read: () => -1, pio_write: () => -1, pio_busy: () => -1, pj_random: () => 1, wav_list: () => -1, wav_read: () => 1, wav_new: () => 1 }) });
const x = machine(none), total = +script[0], ev = script.slice(1).map(l => l.split(' ')); let at = 0, bad = -1, w = 0, peak = 0;
const same = (p, n) => { const a = new Uint8Array(x.memory.buffer, p, n); for (let i = 0; i < n; i++) if (a[i] !== want[w + i]) { w += n; return false; } w += n; return true; };
const t0 = Date.now();
for (let b = 0; b < total; b++) {
  const ms = Math.floor(b * 32 * 1000 / 44100);
  for (; at < ev.length && +ev[at][0] <= b; at++) { const [, k, p, q] = ev[at]; if (k === 'K') x.web_key(+p, +q, ms); if (k === 'P') x.web_pad(+p, +q, ms); if (k === 'F') x.web_fader(+p, +q); if (k === 'W') x.web_wheel(+p); if (k === 'B') x.web_balance(+p); }
  x.web_poll(ms); const p = x.web_render(); if (!same(p, 512) && bad < 0) bad = b;
  if (b % 64 === 0) for (const v of new Float32Array(x.memory.buffer, p, 128)) peak = Math.max(peak, Math.abs(v));
  if (b % 1000 === 999) { x.web_draw(0); if (!same(x.web_screen(), 1024) && bad < 0) bad = b; if (!same(x.web_lights(ms), 10) && bad < 0) bad = b; }
}
check(`${total} blocks: sound, screen and lights are the same bytes as the native build${bad < 0 ? '' : ', first difference in block ' + bad}`, bad < 0 && w === want.length);
check(`there was sound (peak ${peak.toFixed(2)}), ${(total * 32 / 44100 / ((Date.now() - t0) / 1000)).toFixed(0)} times as fast as it plays`, peak > 0.2 && peak <= 1);

// ---- projects
const saved = new Map(), disk = new Disk({ changed: (n, blocks, i, d) => saved.set(n + '/' + i, [n, blocks, i, d]) }), y = machine(disk);
let ms = 1000; const step = (m, n) => { for (let i = 0; i < n; i++) { ms += 1; m.web_poll(ms); m.web_render(); } }, press = (m, k) => { m.web_key(k, 1, ms); step(m, 20); m.web_key(k, 0, ms); step(m, 20); };
press(y, 0x04); press(y, 0x24); step(y, 3000);              // PROJECT, SAVE
press(y, 0x04); const before = y.web_trig(0, 2); press(y, 0x11); step(y, 9000);           // a step more: saved by itself
disk.flush(); const name = [...disk.files.keys()][0];
check(`PROJECT, SAVE makes ${name}, ${saved.size} pieces changed`, name === 'INIT' && saved.size > 0 && y.web_info && new Int32Array(y.memory.buffer, y.web_info(), 9)[5] === 1);
const again = new Disk(); for (const [n, blocks, i, d] of saved.values()) (again.files.get(n) || again.add(n, blocks)).pieces.set(i, d);
const z = machine(again); check('a fresh machine opens the project that was used last, with the step in it', z.web_open_last(5) === 1 && z.web_trig(0, 2) === (before ? 0 : 1));
const file = disk.get('INIT'), other = new Disk(); other.put('INIT', file); const q = machine(other);
check(`the file (${file.length} bytes) starts as on the R8's card and can be brought back whole`, String.fromCharCode(...file.slice(0, 4)) === 'R8DP' && q.web_open_last(5) === 1 && q.web_trig(0, 2) === (before ? 0 : 1));
// the page puts a sound on a track: the steps stay, the undo key brings the old sound back; and it opens a project by its name
{
  const d = new Disk(), m = machine(d); m.web_new_project(0); const trig = [0, 8, 16].map(k => m.web_trig(1, k)).join(), old = m.web_param(1, 0), lev = m.web_param(1, 28); m.web_put(1, 1, 9, 10);
  check('a sound is put on a track: FM, the same steps, the same level', m.web_algo(1) >= 0 && [0, 8, 16].map(k => m.web_trig(1, k)).join() === trig && m.web_param(1, 28) === lev);
  m.web_key(0x07, 1, 20); m.web_key(0x0B, 1, 21); m.web_key(0x0B, 0, 22); m.web_key(0x07, 0, 23); check('PATTERN + F2 takes it back', m.web_algo(1) === -1 && m.web_param(1, 0) === old);
  m.web_put(1, 0, 7, 30); check('and a sample', m.web_algo(1) === -1 && m.web_param(1, 0) !== old); m.web_off(40); d.flush(); const whole = d.get('INIT'); d.put('P02', whole); m.web_put(1, 1, 3, 50); const name = n => new Uint8Array(m.memory.buffer, m.web_name(), 9).set([...n.padEnd(9, '\0')].map(c => c.charCodeAt(0)));
  name('P02'); check('another project is opened, and the one before it was saved', m.web_open(60) === 1 && m.web_algo(1) === -1); name('INIT'); check('with its last change', m.web_open(70) === 1 && m.web_algo(1) >= 0); name('P55'); check('one that is not there is refused', m.web_open(80) === 0);
}
// the first visit to the page: a project is made at power-on, and what is in memory must stay there
const fresh = new Disk(), f = machine(fresh); check('at the first start a project is made and the demo still plays', f.web_open_last(0) === 0 && f.web_new_project(0) === 1);
f.web_key(0x21, 1, 1); let top = 0; for (let b = 0; b < 3000; b++) { f.web_poll(b >> 1); for (const v of new Float32Array(f.memory.buffer, f.web_render(), 128)) top = Math.max(top, Math.abs(v)); } check(`with sound (${top.toFixed(2)})`, top > 0.2);
f.web_off(5000); const back = machine(fresh); check('after the power switch it is there again', back.web_open_last(0) === 1 && [0, 4, 8, 12].some(k => back.web_trig(0, k)));

// ---- before R8DRUM runs (c/stock.c): the R8's firmware starts, TOOL > SD CARD > RUN APP, ENTER on DRUM.BIN. Stage and selection
{
  const s = machine(new Disk()); let ms = 0; const at = () => new Uint8Array(s.memory.buffer, s.web_stock_where(), 2).join(), wait = n => s.web_stock_poll(ms += n);
  const keys = (...k) => { for (const id of k) { s.web_stock_key(id, 1, ms); s.web_stock_key(id, 0, ms); } return at(); }, [TOOL, EXIT, UP, DOWN, ENTER] = [0x03, 0x13, 0x14, 0x15, 0x18];
  s.web_stock_on(0); const seen = [keys(TOOL), (wait(1499), at()), (wait(1), at()), keys(ENTER), keys(TOOL, UP), (s.web_stock_wheel(9), at()), keys(UP, ENTER), keys(DOWN, ENTER), keys(EXIT), keys(ENTER, DOWN, DOWN, DOWN, DOWN, DOWN, UP, ENTER)];
  check('the firmware starts, then only the way to RUN APP works, and the lists stop at their ends: ' + seen.join(' '), seen.join(' ') === '0,0 0,0 1,0 1,0 2,0 2,3 2,2 3,0 2,3 4,0');
  const top = (s.web_stock_on(ms), wait(1500), s.web_stock_draw()) && new Uint8Array(s.memory.buffer, s.web_stock_screen(), 1024).some(v => v);
  check('the top screen is drawn once, and not again while nothing changes', top && s.web_stock_draw() === 0);
  keys(TOOL); s.web_stock_wheel(3); keys(ENTER); s.web_stock_wheel(3); const r = keys(ENTER), early = keys(ENTER); wait(300); const out = (keys(EXIT), wait(299), at()), again = (wait(1), at()), up = (wait(1500), at());
  check('the chooser reads the card first; its EXIT restarts the firmware', r === '4,0' && early === '4,0' && out === '4,0' && again === '0,0' && up === '1,0');
  keys(TOOL); s.web_stock_wheel(3); keys(ENTER); s.web_stock_wheel(3); keys(ENTER); wait(300); keys(ENTER); const load = wait(499), run = wait(1);
  check('ENTER on DRUM.BIN: it loads, then R8DRUM runs', load === 5 && run === 6);
}
if (fails) throw new Error(fails + ' failed');
