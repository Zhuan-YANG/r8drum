// The rubber hands without a picture (jsc): what they do to the instrument, and that the rubber behaves. The instrument is the real one.
import { Hands, N, STEP, FINGERS, twistOf } from '../js/hands.js';
import { Controls, Trigger, stick, velocity } from '../js/gamepad.js';
import { Disk } from '../js/disk.js';
import * as P from '../js/panel.js';
const { wx, wz } = P; let fails = 0; const check = (n, c) => { print((c ? 'PASS ' : 'FAIL ') + n); if (!c) fails++; };

// js/machine.js without a browser: the same calls, straight into the engine
class Box {
  constructor() {
    const d = new Disk(), env = { ...d.imports(), pio_ready: () => 0 }, x = this.x = new WebAssembly.Instance(new WebAssembly.Module(readFile('out/drum.wasm', 'binary')), { env }).exports; d.attach(x.memory); x.web_init(44100);
    this.ms = 0; this.faders = Array(9).fill(100); this.balance = 0; this.metro = 0; this.turned = 0; this.down = new Map(); this.pads = new Map(); this.said = [];
  }
  run(dt) { for (this.t = (this.t || 0) + dt; this.t > 0; this.t -= 32 / 44100) { this.ms += 1000 * 32 / 44100; this.x.web_poll(this.ms | 0); this.x.web_render(); } }
  count(map, k, d) { const n = (map.get(k) || 0) + d; if (n < 0) throw new Error('let go of something that was not held'); if (n) map.set(k, n); else map.delete(k); return d > 0 ? n === 1 : n === 0; }
  press(c, down, vel = 65) {
    this.said.push((down ? '+' : '-') + c.name + (c.kind === 'pad' && down ? ':' + vel : ''));
    if (c.kind === 'key') { if (this.count(this.down, c.id, down ? 1 : -1)) this.x.web_key(c.id, down ? 1 : 0, this.ms | 0); } else if (this.count(this.pads, c.pad, down ? 1 : -1)) this.x.web_pad(c.pad, down ? vel : 0, this.ms | 0);
  }
  held(c) { return c.kind === 'key' ? this.down.has(c.id) : c.kind === 'pad' && this.pads.has(c.pad); }
  fader(f, v) { v = Math.round(v); if (v !== this.faders[f]) { this.faders[f] = v; this.x.web_fader(f, v); } } wheel(d) { this.turned += d; this.x.web_wheel(d); } setBalance(v) { this.balance = Math.round(v); } setMetro(v) { this.metro = v; }
}
const tell = []; const fresh = () => { const m = new Box(); tell.length = 0; return [m, new Hands(m, t => tell.push(t))]; };
const run = (m, w, s) => { for (let i = 0; i < Math.round(s * 120); i++) { w.step(STEP); m.run(STEP); } };
// bring a hand to a control with nothing but its stick, like a player
function go(m, w, h, name) {
  const c = P.byName[name], X = wx(c.x), Z = c.kind === 'fader' ? wz(P.faderY(m.faders[c.fader])) : wz(c.y); let n = 0;
  for (; n < 600; n++) { const dx = X - h.cur[0], dz = Z - h.cur[1], d = Math.hypot(dx, dz); if (d < 0.1) break; const k = Math.min(1, 0.25 + d * 0.5) / d; h.stick = [dx * k, dz * k]; w.step(STEP); m.run(STEP); }
  h.stick = [0, 0]; run(m, w, 0.15); return n / 120;
}
{
  const [m, w] = fresh(), [L, R] = w.hands;
  // a step held by one hand, a fader pushed by the other: the lock of SPEC 6
  go(m, w, R, 'SOFT1'); R.press(); run(m, w, 0.1); R.lift(); go(m, w, R, 'PAD1'); R.press(80); run(m, w, 0.1); R.lift(); const s0 = m.said.splice(0);
  check('the next finger presses what is under the cursor: ' + s0.join(' '), s0.join(' ') === '+SOFT1 -SOFT1 +PAD1:80 -PAD1');
  const way = go(m, w, L, 'ST1'), had = m.x.web_trig(0, 0); L.press(); run(m, w, 0.4); go(m, w, R, 'FADER1'); R.press(); const v0 = m.faders[0]; R.stick = [0, 0.5]; run(m, w, 0.8); R.stick = [0, 0]; run(m, w, 0.1); R.lift(); L.lift(); run(m, w, 0.1);
  const lock = m.x.web_lock(0, 0, 1), others = [1, 2, 3].map(i => m.x.web_lock(0, i, 1)); check(`hold STEP 1, push FADER 1 from ${v0} to ${m.faders[0]}: a lock on that step only (${lock}; ${others}), and the step stays`, m.faders[0] < v0 - 10 && lock !== others[0] && others[0] === others[1] && m.x.web_trig(0, 0) === had);
  check(`from STEP 3 to STEP 1 in ${way.toFixed(2)} s`, way < 0.6); check('nothing is held at the end', m.down.size === 0 && m.pads.size === 0);
}
{
  const [m, w] = fresh(), [L] = w.hands; const names = ['ST1', 'ST2', 'ST3', 'ST4', 'ST5']; for (const n of names) { go(m, w, L, n); L.press(); }
  check('five fingers on five keys: ' + L.stack.map(f => f.spec.name), L.stack.length === 5 && m.down.size === 5 && L.stack.every((f, i) => f.spec === FINGERS[i]));
  const n = m.said.length; check('a sixth press only shakes the hand', L.press() === null && m.said.length === n && tell.at(-1) === 'full' && L.shake > 0);
  m.said.length = 0; run(m, w, 0.1); L.lift(); L.lift(); check('the last one down comes up first: ' + m.said.join(' '), m.said.join(' ') === '-ST5 -ST4'); L.liftAll(); check('all at once: ' + m.said.join(' '), m.down.size === 0 && m.said.length === 5);
  go(m, w, L, 'ST1'); L.cur = [wx(1150), wz(450)]; w.step(STEP); check('beside a control the finger sticks to the body', L.on === null && L.press() && L.stack[0].pin.c === null && m.down.size === 0); L.lift();
  go(m, w, L, 'ST6'); L.press(); L.press(); run(m, w, 0.3); const [a, b] = L.stack; check('two fingers on one key lie side by side and count once', m.down.size === 1 && Math.abs(a.pin.x - b.pin.x) > 0.1); L.lift(); check('and it is down until both are up', m.down.size === 1); L.lift(); check('then it is up', m.down.size === 0);
}
{
  const [m, w] = fresh(), [, R] = w.hands; go(m, w, R, 'WHEEL'); R.press(); for (let i = 0; i < 240; i++) { const a = i / 240 * 4 * Math.PI; R.stick = [Math.cos(a), Math.sin(a)]; w.step(STEP); } check(`a finger on the wheel, two circles of the stick: ${m.turned} clicks`, Math.abs(m.turned - 48) <= 1); R.stick = [0, 0]; R.lift();
  go(m, w, R, 'FADER3'); R.press(); go2(R, 1); R.press(); const before = [...m.faders]; R.stick = [0, 0.6]; run(m, w, 0.4); R.stick = [0, 0]; check(`two faders held by one hand move together: ${before.slice(2, 4)} to ${m.faders.slice(2, 4)}`, R.stack[1].pin.c?.name === 'FADER4' && m.faders[2] < before[2] - 10 && Math.abs(m.faders[2] - m.faders[3]) < 2); R.liftAll();
  function go2(h, n) { const X = wx(P.byName['FADER' + (3 + n)].x); while (Math.abs(h.cur[0] - X) > 0.1) { h.stick = [0.5 * Math.sign(X - h.cur[0]), 0]; w.step(STEP); } h.stick = [0, 0]; run(m, w, 0.1); }
}
{
  // twisted: two fingers down, the stick goes round them
  const [m, w] = fresh(), [L] = w.hands; go(m, w, L, 'ST3'); L.press(); go(m, w, L, 'ST4'); L.press(); const C = [(L.stack[0].pin.x + L.stack[1].pin.x) / 2, L.cur[1]];
  for (let i = 0; i < 1200 && L.wind < 4 * Math.PI; i++) { const a = Math.atan2(-(L.cur[1] - C[1]), L.cur[0] - C[0]) + 0.5, X = C[0] + 1.4 * Math.cos(a), Z = C[1] - 1.4 * Math.sin(a), d = Math.hypot(X - L.cur[0], Z - L.cur[1]); L.stick = [(X - L.cur[0]) / d * 0.8, (Z - L.cur[1]) / d * 0.8]; w.step(STEP); }
  L.stick = [0, 0]; run(m, w, 1); check(`two turns round the held fingers: the hand has turned ${(L.twist * 180 / Math.PI).toFixed(0)} degrees and stays so`, L.twist > 8 && L.yaw > 7 && twistOf(1e9) < 16);
  // how often do the two pinned fingers cross, seen from above?
  let cross = 0; const [a, b] = L.stack.map(f => f.x); for (let i = 3; i < 3 * N; i += 3) for (let j = 3; j < 3 * N; j += 3) { const o = (p, q, r, s, t, u) => (r - p) * (u - q) - (s - q) * (t - p), A = [a[i - 3], a[i - 1], a[i], a[i + 2]], B = [b[j - 3], b[j - 1], b[j], b[j + 2]]; if (o(...A, B[0], B[1]) * o(...A, B[2], B[3]) < 0 && o(...B, A[0], A[1]) * o(...B, A[2], A[3]) < 0) cross++; }
  check(`and the fingers are wound round each other: ${cross} crossings`, cross >= 2); check('both keys are still down', m.down.size === 2);
  L.liftAll(); let top = 0; for (let i = 0; i < 360; i++) { w.step(STEP); top = Math.min(top, L.wind); } check(`let go: it untwists, past the middle (${top.toFixed(1)}) and back`, top < -0.5 && Math.abs(L.wind) < 0.05);
}
{
  // stretched over the whole panel, and back
  const [m, w] = fresh(), [L] = w.hands; go(m, w, L, 'PAD1'); L.press(); const t = go(m, w, L, 'PROJECT'), f = L.stack[0]; run(m, w, 0.5); check(`a finger from PAD 1 to PROJECT is ${f.L.toFixed(1)} long (${FINGERS[0].len} at rest), thinner (${f.thin.toFixed(2)}), took ${t.toFixed(1)} s, and has not let go`, f.L > 9 && f.thin < 0.6 && t < 4 && m.pads.size === 1 && Math.hypot(f.x[39] - f.pin.x, f.x[41] - f.pin.z) < 0.02);
  L.lift(); let d = 0; for (let i = 0; i < 12; i++) w.step(STEP); for (let i = 0; i < 120; i++) { w.step(STEP); d = Math.max(d, f.L); } run(m, w, 1.5); check(`it springs back (${f.L.toFixed(2)})`, f.L < 4);
}
{
  // ten minutes of somebody hammering on a gamepad
  const m = new Box(); m.x = new Proxy({}, { get: () => () => 0 }); const w = new Hands(m), c = new Controls(w); let seed = 7; const rnd = () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
  const pad = { connected: true, index: 0, axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ value: 0, pressed: false })) }; let far = 0, fast = 0, most = 0, bad = 0, t = 0; const t0 = Date.now();
  for (let i = 0; i < 600 * 60; i++) {
    t += 1000 / 60; if (rnd() < 0.08) { const k = rnd() * 2 | 0, h = w.hands[k], c = P.controls[rnd() * P.controls.length | 0], a = rnd() < 0.3 ? rnd() * 7 : Math.atan2(wz(c.y) - h.cur[1], wx(c.x) - h.cur[0]), r = rnd() * 1.2; pad.axes[2 * k] = r * Math.cos(a); pad.axes[2 * k + 1] = r * Math.sin(a); } if (rnd() < 0.02) pad.axes.fill(0); for (const k of [4, 5, 6, 7, 10, 11]) if (rnd() < 0.09) { const v = rnd() < (k < 6 ? 0.7 : 0.5) ? 0 : rnd(); pad.buttons[k] = { value: v, pressed: v > 0.5 }; }
    c.poll([pad], t); w.advance(1 / 60);
    for (const h of w.hands) { most = Math.max(most, h.stack.length); for (const f of h.fingers) { for (let j = 0; j < 3 * N; j++) { const q = f.x[j]; if (!(Math.abs(q) < 40)) bad++; far = Math.max(far, Math.abs(q)); fast = Math.max(fast, Math.abs(f.v[j])); } } }
  }
  const cost = (Date.now() - t0) / 36000; check(`ten minutes of random input: at most ${most} fingers a hand, nothing further than ${far.toFixed(1)}, ${m.said.length} presses and releases, ${cost.toFixed(2)} ms a frame`, most === 5 && bad === 0 && far < 25 && m.said.length > 300 && cost < 1.5);
  pad.axes.fill(0); for (const k of [4, 5, 6, 7, 10, 11]) pad.buttons[k] = { value: 0, pressed: false }; c.poll([pad], t += 16); pad.buttons[4] = pad.buttons[5] = { value: 1, pressed: true }; c.poll([pad], t += 16); c.poll([pad], t += 401);
  const held = w.hands.map(h => h.stack.length); check('the upper buttons held for 0.4 s let go of everything', !held[0] && !held[1] && m.down.size === 0 && m.pads.size === 0);
  for (let i = 0; i < 600; i++) w.step(STEP); let e = 0; for (const h of w.hands) for (const f of h.fingers) for (const q of f.v) e = Math.max(e, Math.abs(q)); check(`and after five seconds the hands are quiet (${e.toFixed(2)})`, e < 0.6);
  pad.buttons[4] = pad.buttons[5] = { value: 0, pressed: false }; pad.buttons[6] = { value: 1, pressed: true }; c.poll([pad], t += 16); const one = w.hands[0].stack.length; c.poll([], t += 16); check('a gamepad that is unplugged lets go', one === 1 && w.hands[0].stack.length === 0);
}
{
  // a shake: a tap once; held, on every beat while the music plays, else on and on; and it gets a finger out of a cat's mouth
  const [m, w] = fresh(), [L, R] = w.hands, flicks = () => tell.filter(t => t === 'flick').length; run(m, w, 0.5); let big = 0;
  R.wave(true); R.wave(false); for (let i = 0; i < 60; i++) { w.step(STEP); big = Math.max(big, Math.abs(R.wag)); } check(`a tap shakes once (${flicks()}): the hand turns ${big.toFixed(2)} and back`, flicks() === 1 && big > 0.5);
  run(m, w, 1.5); check(`and it rings out (${Math.abs(R.wag).toFixed(4)})`, Math.abs(R.wag) < 0.005);
  tell.length = 0; R.wave(true); run(m, w, 1); R.wave(false); const free = flicks(); run(m, w, 0.5); check(`held for a second without music: ${free} shakes, and none after`, free >= 7 && free <= 12 && flicks() === free);
  let beat = 0.5; w.beat = () => beat; tell.length = 0; R.wave(true); for (let i = 0; i < 250; i++) { beat += 2 / 120; w.step(STEP); } R.wave(false); w.beat = null; check(`held for two seconds at 120 BPM: ${flicks()} shakes, one at once and one on each beat`, flicks() === 5);
  const f = L.fingers[4], tip = () => [f.x[3 * N - 3], f.x[3 * N - 2], f.x[3 * N - 1]], to = b => Math.hypot(...tip().map((v, i) => v - b[i])), b = [L.pos[0] - 3, 3.5, L.pos[2] - 4]; run(m, w, 0.5);
  f.bite = b; run(m, w, 0.6); const d0 = to(b); b[1] = 6; b[2] -= 1; run(m, w, 0.4); const d1 = to(b);
  check(`a thumb in a cat's mouth goes where the mouth goes (${d0.toFixed(2)}, ${d1.toFixed(2)}) and stretches to ${f.L.toFixed(1)}`, d0 < 0.2 && d1 < 0.2 && f.L > 2 * FINGERS[4].len);
  tell.length = 0; L.wave(true); L.wave(false); run(m, w, 1.5); check(`one shake and it is out (${tell.join()}), back at the hand: ${f.L.toFixed(2)} long`, f.bite === null && tell.includes('free') && f.L < 1.2 * FINGERS[4].len && to(b) > 4);
  const c = new Controls(w); c.key('KeyY', true, 0); const on = R.vibe; c.key('KeyY', true, 20); c.key('KeyY', false, 40); check('Y shakes the right hand while it is down, R the left', on && !R.vibe && c.key('KeyR', true, 60) && L.vibe && !R.vibe);
  check('none of it pressed anything', m.said.length === 0);
}
{
  const pull = ms => { const t = new Trigger(); t.poll(0, 0); let v = 0; for (let n = 8; n <= ms + 16; n += 8) v = t.poll(Math.min(1, n / ms), n) || v; return v; }, v = [15, 60, 200, 500].map(pull); check(`a trigger pulled in 15, 60, 200, 500 ms: velocity ${v}`, v[0] >= 110 && v[0] > v[1] && v[1] > v[2] && v[2] > v[3] - 1 && v[3] >= 20);
  const t = new Trigger(); let n = 0; for (const x of [0, 0.5, 0.35, 0.5, 0.3, 0.45, 0.1, 0.5]) if (t.poll(x, n += 8)) n += 1000; check('it has to be let go before it counts again', (n / 1000 | 0) === 2); const d = new Trigger(); check('one that only knows on and off: 90', d.poll(0, 0) === 0 && d.poll(1, 4) === 90);
  check('the stick has a dead zone and reaches the end', stick(0.1, 0.05)[0] === 0 && Math.abs(Math.hypot(...stick(0.7, 0.7)) - 1) < 0.01 && velocity(0) === 118);
}
if (fails) throw new Error(fails + ' failed');
