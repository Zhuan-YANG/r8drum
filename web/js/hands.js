// Two rubber hands: where they are, which fingers are down and on what, and how the rubber stretches, gets twisted and springs back. Nothing
// here draws or listens, so that it can be tested without a browser: js/gamepad.js feeds it, js/handmesh.js draws it.
//
// A hand has a cursor, the place where its next finger will land. Fingers go down in a fixed order and come up in the reverse order, so a
// combination works like brackets. A finger that is down stays pinned to its control while the hand goes on; the finger gets longer.
// A hand can also be shaken, the way one shakes off water: once a tap, or held, on every beat. That is also what gets a finger out of a cat.
import * as P from './panel.js';
const { wx, wz, px, py } = P;

export const N = 14, HZ = 120, STEP = 1 / HZ;               // points of a finger; steps a second
// In the order in which they go down. The right hand, seen from above, palm down, fingers away from the player: k = knuckle, d = direction
// of the finger, from the middle of the palm. The left hand is its mirror image.
export const FINGERS = [
  { name: 'index', k: [-0.66, 0.04, -0.86], d: [-0.12, 0, -1], len: 2.3, r: 0.235 },
  { name: 'middle', k: [-0.22, 0.07, -0.98], d: [-0.02, 0, -1], len: 2.5, r: 0.24 },
  { name: 'ring', k: [0.23, 0.04, -0.92], d: [0.09, 0, -1], len: 2.3, r: 0.235 },
  { name: 'little', k: [0.64, -0.02, -0.76], d: [0.24, 0, -1], len: 1.85, r: 0.205 },
  { name: 'thumb', k: [-0.76, -0.1, 0.12], d: [-0.85, 0, -0.75], len: 1.75, r: 0.26 },
];
export const ARM = { name: 'arm', k: [0, 0, 1.0], d: [0, 0, 1], len: 1.4, r: 0.46 };
const TAU = 2 * Math.PI, clamp = (v, a, b) => v < a ? a : v > b ? b : v, smooth = (a, b, v) => { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); };
const HOVER = 0.62, SPEED = 9.5;                            // height of the waiting finger; units a second at full stick
const DEAD = 1.2, TURNS = 2.5 * TAU;                        // how far round a pinned finger the hand goes before it turns with it; the most it turns
export const twistOf = w => { const a = Math.max(0, Math.abs(w) - DEAD); return Math.sign(w) * TURNS * Math.tanh(a / TURNS); };

// the top of a control, where a finger rests
const topOf = c => !c ? 0 : c.kind === 'pad' || c.white ? 0.17 : c.kind === 'fader' ? 0.32 : c.kind === 'wheel' ? 0.21 : c.kind === 'knob' || c.kind === 'idle' ? 0.5 : c.kind === 'switch' ? 0.26 : c.round ? 0.17 : c.kind === 'power' ? 0.19 : 0.15;

class Strand {                                              // a finger or an arm: N points from the hand to the tip, each pulled towards a guide
  constructor(spec, side) {
    this.spec = spec; this.k = [spec.k[0] * side, spec.k[1], spec.k[2]]; const d = spec.d, l = Math.hypot(...d); this.d = [d[0] * side / l, d[1] / l, d[2] / l];
    this.x = new Float64Array(3 * N); this.o = new Float64Array(3 * N); this.v = new Float64Array(3 * N); this.g = new Float64Array(3 * N);
    this.pin = null; this.bite = null; this.L = spec.len; this.seq = 0; this.r = spec.r; this.grip = 0;          // bite: a point [x, y, z] that a cat holds the tip at, moved by the cat
  }
  length() { let l = 0; const x = this.x; for (let i = 3; i < 3 * N; i += 3) l += Math.hypot(x[i] - x[i - 3], x[i + 1] - x[i - 2], x[i + 2] - x[i - 1]); return l; }
}
const FINE = 24, bx = new Float64Array(3 * (FINE + 1)), bl = new Float64Array(FINE + 1);
// N points at equal distances on a Bezier curve
function curve(g, a, b, c, d) {
  for (let i = 0; i <= FINE; i++) {
    const t = i / FINE, u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t, j = 3 * i;
    for (let k = 0; k < 3; k++) bx[j + k] = A * a[k] + B * b[k] + C * c[k] + D * d[k];
    bl[i] = i ? bl[i - 1] + Math.hypot(bx[j] - bx[j - 3], bx[j + 1] - bx[j - 2], bx[j + 2] - bx[j - 1]) : 0;
  }
  for (let i = 0, f = 0; i < N; i++) {
    const want = bl[FINE] * i / (N - 1); while (f < FINE - 1 && bl[f + 1] < want) f++;
    const t = clamp((want - bl[f]) / Math.max(1e-9, bl[f + 1] - bl[f]), 0, 1); for (let k = 0; k < 3; k++) g[3 * i + k] = bx[3 * f + k] + t * (bx[3 * f + 3 + k] - bx[3 * f + k]);
  }
}

export class Hand {
  constructor(side, world) {                                // side -1 left, 1 right
    this.side = side; this.w = world; this.m = world.m; this.stick = [0, 0]; this.vel = [0, 0];
    const c = P.byName[side < 0 ? 'ST3' : 'PLAY']; this.cur = [wx(c.x), wz(c.y)]; this.on = c;
    this.fingers = FINGERS.map(f => new Strand(f, side)); this.arm = new Strand(ARM, side); this.stack = [];
    this.yaw0 = side * 0.2; this.yaw = this.yaw0; this.yawV = 0; this.wind = 0; this.windV = 0; this.twist = 0; this.angle = null;      // radians, counted on over full turns
    this.pos = [this.cur[0] + side * 0.4, 1.7, this.cur[1] + 2.8]; this.posV = [0, 0, 0]; this.pitch = -0.25; this.roll = 0; this.M = new Float64Array(9); this.shake = 0; this.stretch = 1; this.ang0 = null; this.rest = 0;
    this.wag = 0; this.wagV = 0; this.wagDir = 1; this.wagX = [0, 0]; this.vibe = false; this.vibeT = 0; this.flicked = -9; this.beatSeen = null;          // the shake: a turn about the forearm that rings out
    this.frame(); this.guides(); for (const f of [...this.fingers, this.arm]) f.x.set(f.g);
  }
  // ---- what the player does
  get next() { return this.fingers[this.stack.length] || null; }
  press(vel = 65) {                                         // the next finger goes down where the cursor is
    const f = this.next, m = this.m; if (!f) { this.shake = 1; this.w.tell('full', this); return null; }
    const c = this.on, spot = this.spot(c); f.pin = { c, x: spot[0], y: topOf(c), z: spot[1], a: 0 }; f.seq = ++this.w.seq; f.grip = 0; f.bite = null; this.stack.push(f);
    if (!c) { /* on the body: it sticks there all the same */ }
    else if (c.kind === 'key' || c.kind === 'pad') m.press(c, true, vel);
    else if (c.kind === 'fader') f.pin.v = f.pin.v0 = m.faders[c.fader];
    else if (c.kind === 'knob') f.pin.v = f.pin.v0 = m.balance;
    else if (c.kind === 'wheel') { f.pin.a = Math.atan2(f.pin.z - wz(c.y), f.pin.x - wx(c.x)); f.pin.R = clamp(Math.hypot(f.pin.z - wz(c.y), f.pin.x - wx(c.x)), 0.35, 0.95); f.pin.t0 = m.turned || 0; this.ang0 = null; this.rest = 0; }
    else if (c.kind === 'switch') m.setMetro(m.metro ? 0 : 1);
    else if (c.kind === 'power') this.w.tell('power', this);
    this.angle = null; this.w.tell('press', this); return f;
  }
  lift() {                                                  // the finger that went down last comes up
    const f = this.stack.pop(); if (!f) return null;
    const c = f.pin.c; if (c && (c.kind === 'key' || c.kind === 'pad')) this.m.press(c, false);
    f.pin = null; this.angle = null; this.w.tell('lift', this); return f;
  }
  liftAll() { while (this.stack.length) this.lift(); }
  // one shake: the hand turns hard about the forearm and dips; the rubber fingers whip after it, and a finger in a cat's mouth comes out
  flick(k = 1) {
    this.wagDir = -this.wagDir; this.wagV += 36 * k * this.wagDir; this.posV[1] -= 5 * k; this.flicked = this.w.time;
    for (const f of this.fingers) if (f.bite) { f.bite = null; this.w.tell('free', this); }
    this.w.tell('flick', this);
  }
  wave(on) { if (on && !this.vibe) { this.flick(); this.vibeT = this.w.time; this.beatSeen = null; } this.vibe = !!on; }          // the shake key, down or up
  vibing() {                                                // held: on every beat while music plays, else on and on, as fast as a hand shakes
    if (!this.vibe) return; const t = this.w.time, b = this.w.beat?.();
    if (b != null) { const k = Math.floor(b); if (this.beatSeen === null) this.beatSeen = k; else if (k !== this.beatSeen) { this.beatSeen = k; if (t - this.flicked > 0.2) this.flick(0.8); } }
    else if (t - this.vibeT > 0.25 && t - this.flicked >= 1 / 11) this.flick(0.3);
  }
  // where on a control the finger lands: where the cursor is, but on the control, and beside a finger that is there already
  spot(c) {
    let [x, z] = this.cur; if (!c) return [x, z];
    if (c.kind === 'fader') { x = wx(c.x); z = wz(P.faderY(this.m.faders[c.fader])); }
    else if (c.kind === 'wheel') { const X = wx(c.x), Z = wz(c.y), d = Math.hypot(x - X, z - Z), k = d > 0.95 ? 0.95 / d : 1; return [X + (x - X) * k, Z + (z - Z) * k]; }
    else { const w = Math.max(0, c.w / 200 - 0.16), h = Math.max(0, c.h / 200 - 0.14); x = clamp(x, wx(c.x) - w, wx(c.x) + w); z = clamp(z, wz(c.y) - h, wz(c.y) + h); }
    let n = 0; for (const h of this.w.hands) for (const f of h.stack) if (f.pin.c === c) n++;
    return n ? [x + (n & 1 ? 1 : -1) * 0.2 * ((n + 1) >> 1), z + 0.05 * n] : [x, z];
  }
  control(dt) {
    let [x, y] = this.stick, mag = Math.hypot(x, y); const m = this.m, last = this.stack.at(-1), held = this.stack.filter(f => f.pin.c && (f.pin.c.kind === 'fader' || f.pin.c.kind === 'knob'));
    if (last?.pin.c?.kind === 'wheel') {                    // round and round: 24 clicks a turn, like the wheel
      if (mag > 0.55) {
        const a = Math.atan2(y, x); if (this.ang0 !== null) { let d = a - this.ang0; d -= TAU * Math.round(d / TAU); this.rest += d * 24 / TAU; const n = Math.trunc(this.rest); if (n) { this.rest -= n; m.wheel(n); } }
        this.ang0 = a;
      } else this.ang0 = null;
      this.vel[0] = this.vel[1] = 0;
    } else {
      const go = mag * mag * SPEED / Math.max(mag, 1e-6); let vx = x * go, vz = y * go;
      if (held.length) {                                    // up and down is the faders': all that this hand holds
        for (const f of held) { const c = f.pin.c; f.pin.v = clamp(f.pin.v - y * mag * dt * 190, 0, 127); if (c.kind === 'fader') m.fader(c.fader, f.pin.v); else m.setBalance(f.pin.v); }
        vz = 0;
      }
      let slow = 1;                                         // rubber pulls: the further from what it holds, the slower, but it always gets there
      for (const f of this.stack) { const dx = this.cur[0] - f.pin.x, dz = this.cur[1] - f.pin.z, d = Math.hypot(dx, dz); if (d > 1.5 && dx * vx + dz * vz > 0) slow = Math.min(slow, 1 / (1 + (d - 1.5) * 0.16)); }
      if (this.on && mag < 0.75) slow *= 0.75;
      const e = 1 - Math.exp(-dt * 30); this.vel[0] += (vx * Math.max(0.35, slow) - this.vel[0]) * e; this.vel[1] += (vz * Math.max(0.35, slow) - this.vel[1]) * e;
      this.cur[0] = clamp(this.cur[0] + this.vel[0] * dt, -7.7, 7.7); this.cur[1] = clamp(this.cur[1] + this.vel[1] * dt, -5.1, 4.8);
      if (held.length) { const c = held.at(-1).pin.c; if (c.kind === 'fader') { const z = wz(P.faderY(m.faders[c.fader])); this.cur[1] += (z - this.cur[1]) * (1 - Math.exp(-dt * 25)); } }
    }
    const c = this.on = P.at(px(this.cur[0]), py(this.cur[1]), 20);
    if (c && c.kind !== 'wheel' && mag < 0.3 && !held.length && last?.pin.c !== c) {          // a control close by draws the resting hand to its middle
      const X = wx(c.x), Z = c.kind === 'fader' ? wz(P.faderY(m.faders[c.fader])) : wz(c.y), e = (1 - Math.exp(-dt * 13)) * (1 - mag / 0.3); this.cur[0] += (X - this.cur[0]) * e; this.cur[1] += (Z - this.cur[1]) * e;
    }
    // how far the hand has gone round what it holds
    if (this.stack.length) {
      let X = 0, Z = 0; for (const f of this.stack) { X += f.pin.x; Z += f.pin.z; } X = this.cur[0] - X / this.stack.length; Z = this.cur[1] - Z / this.stack.length;
      if (Math.hypot(X, Z) > 0.45) { const a = Math.atan2(-Z, X); if (this.angle !== null) { let d = a - this.angle; d -= TAU * Math.round(d / TAU); this.wind = clamp(this.wind + d, -30, 30); } this.angle = a; } else this.angle = null;
      this.windV = 0;
    } else { this.windV += (-42 * this.wind - 4.2 * this.windV) * dt; this.wind += this.windV * dt; if (Math.abs(this.wind) + Math.abs(this.windV) < 1e-3) this.wind = this.windV = 0; }        // nothing held: it untwists, and overshoots
  }
  // ---- how the hand follows
  palm(dt) {
    const n = this.stack.length, f = this.next || this.fingers[1]; this.twist = twistOf(this.wind);
    let lean = 0; for (const p of this.stack) lean += Math.atan2(-(p.pin.x - this.pos[0]), Math.max(0.8, this.pos[2] - p.pin.z)) / n;
    const want = this.yaw0 + clamp(lean, -0.6, 0.6) * 0.5 * (1 - smooth(0, 1.5, Math.abs(this.twist))) + this.twist; this.yawV += (150 * (want - this.yaw) - 17 * this.yawV) * dt; this.yaw += this.yawV * dt;
    const c = Math.cos(this.yaw), s = Math.sin(this.yaw), ox = f.k[0] + f.d[0] * f.spec.len * 0.74, oz = f.k[2] + f.d[2] * f.spec.len * 0.74;            // from the palm to above the cursor
    let X = this.cur[0] - (c * ox + s * oz), Z = this.cur[1] - (-s * ox + c * oz);
    if (n) { let gx = 0, gz = 0; for (const p of this.stack) { const ax = p.k[0] + p.d[0] * p.spec.len * 0.7, az = p.k[2] + p.d[2] * p.spec.len * 0.7; gx += p.pin.x - (c * ax + s * az); gz += p.pin.z - (-s * ax + c * az); } gx = gx / n - X; gz = gz / n - Z; const d = Math.hypot(gx, gz), k = 0.12 + 0.2 * smooth(1, 7, d); X += gx * k; Z += gz * k; }
    const t = this.w.time, wound = smooth(0.5, 5, Math.abs(this.twist)); X += s * 1.5 * wound; Z += c * 1.5 * wound;           // wound fingers need room to show it
    let up = 0; for (const f of this.fingers) if (f.bite) { const b = f.bite, dx = b[0] - X, dz = b[2] - Z, k = 0.3 * smooth(2, 9, Math.hypot(dx, dz)); X += dx * k; Z += dz * k; up = clamp((b[1] - 1.75) * 0.25, 0, 1.5); }          // a cat that tugs pulls the hand a little
    const Y = up + 1.75 - 0.1 * Math.min(3, n) + 0.035 * Math.sin(t * 1.9 + this.side) + 0.5 * wound, p = this.pos, v = this.posV;
    if (this.shake > 0.01) { X += 0.35 * this.shake * Math.sin(t * 70); this.shake *= Math.exp(-dt * 7); } else this.shake = 0;
    const W = 2 * Math.PI * 5.5; this.wagV += (-W * W * this.wag - 2 * 0.13 * W * this.wagV) * dt; this.wag = clamp(this.wag + this.wagV * dt, -1.2, 1.2); if (Math.abs(this.wag) + Math.abs(this.wagV) < 1e-4) this.wag = this.wagV = 0;
    const jx = 0.8 * this.wag * c, jz = -0.8 * this.wag * s; p[0] += jx - this.wagX[0]; p[2] += jz - this.wagX[1]; this.wagX = [jx, jz];          // a shake swings the hand from side to side, too
    const to = [X + jx, Y, Z + jz]; for (let i = 0; i < 3; i++) { v[i] += ((to[i] - p[i]) * 420 - v[i] * 33) * dt; p[i] += v[i] * dt; }
    const e = 1 - Math.exp(-dt * 12), fwd = -s * v[0] - c * v[2], sideways = c * v[0] - s * v[2]; this.pitch += (-0.3 - clamp(fwd * 0.03, -0.35, 0.35) - this.pitch) * e; this.roll += (clamp(-sideways * 0.035, -0.45, 0.45) - this.roll) * e;
  }
  frame() {                                                 // the palm's axes in the world, as columns: right, up, towards the wrist
    const a = this.yaw + 0.6 * this.wag, b = this.pitch - 0.25 * Math.abs(this.wag), r = this.roll + this.wag, ca = Math.cos(a), sa = Math.sin(a), cb = Math.cos(b), sb = Math.sin(b), cr = Math.cos(r), sr = Math.sin(r), M = this.M;
    M[0] = ca * cr + sa * sb * sr; M[3] = -ca * sr + sa * sb * cr; M[6] = sa * cb; M[1] = cb * sr; M[4] = cb * cr; M[7] = -sb; M[2] = -sa * cr + ca * sb * sr; M[5] = sa * sr + ca * sb * cr; M[8] = ca * cb;
  }
  out(l, dir = false) { const M = this.M, p = this.pos, k = dir ? 0 : 1; return [k * p[0] + M[0] * l[0] + M[3] * l[1] + M[6] * l[2], k * p[1] + M[1] * l[0] + M[4] * l[1] + M[7] * l[2], k * p[2] + M[2] * l[0] + M[5] * l[1] + M[8] * l[2]]; }
  reach(f, T, lift, tip = 0.75) {                           // a bent finger from its knuckle down to T
    const K = this.out(f.k), d = this.out(f.d, true), dx = T[0] - K[0], dy = T[1] - K[1], dz = T[2] - K[2], D = Math.hypot(dx, dy, dz), slack = Math.max(0, f.spec.len - D), h = Math.hypot(dx, dz) || 1, a = 0.36 * Math.min(D, 5) + 0.12 * slack;
    curve(f.g, K, [K[0] + d[0] * a, K[1] + d[1] * a + 0.55 * slack + lift, K[2] + d[2] * a], [T[0] - dx / h * 0.3, T[1] + tip + 0.45 * slack + lift, T[2] - dz / h * 0.3], T);
  }
  guides() {                                                // what each finger would look like if rubber were not rubber
    const next = this.next, t = this.w.time, live = [];
    for (let i = 0; i < 5; i++) {
      const f = this.fingers[i];
      if (f.pin) { this.reach(f, [f.pin.x, f.pin.y + f.r * 0.8, f.pin.z], 0.16 * i); live.push(f); }
      else if (f.bite) this.reach(f, f.bite, 0.3, 0.4);
      else if (f === next && this.w.time - this.flicked > 0.4) { this.reach(f, [this.cur[0], HOVER + 0.05 * Math.sin(t * 3 + this.side), this.cur[1]], 0.12, 0.9); if (this.stack.length) live.push(f); }
      else {                                                // at ease, or shaken: three joints, a little more bent for each finger
        const thumb = i === 4, c0 = thumb ? 0.1 : 0.02 + 0.07 * i, c1 = thumb ? 0.25 : 0.5 + 0.08 * i, c2 = thumb ? 0.3 : 0.45, w = 0.04 * Math.sin(t * 1.3 + i), D = this.out(f.d, true), U = this.out([0, 1, 0], true), K = this.out(f.k), seg = f.spec.len / (N - 1), g = f.g;
        g[0] = K[0]; g[1] = K[1]; g[2] = K[2];
        for (let j = 1; j < N; j++) { const s = (j - 0.5) / (N - 1), b = c0 + w + c1 * smooth(0.3, 0.5, s) + c2 * smooth(0.6, 0.78, s), cb = Math.cos(b), sb = Math.sin(b); for (let k = 0; k < 3; k++) g[3 * j + k] = g[3 * j - 3 + k] + seg * (D[k] * cb - U[k] * sb); }
      }
    }
    if (live.length > 1) this.braid(live);
    const a = this.arm, K = this.out(a.k), d = this.out(a.d, true), S = [this.side * 5.2 + this.pos[0] * 0.25, 1.2, 11], far = Math.hypot(S[0] - K[0], S[2] - K[2]), back = smooth(0.5, -0.7, d[2]), up = 1.2 * back, wide = this.side * back * Math.max(0, 9 - this.side * K[0]) * 1.1;          // a hand that has turned round has its arm outside the machine, not across it
    curve(a.g, K, [K[0] + d[0] * far * 0.4 * (1 - 0.5 * back) + wide * 0.75, K[1] + d[1] * 0.6 + up, K[2] + d[2] * far * 0.4 * (1 - 0.45 * back)], [S[0] + wide, S[1] + 0.6 + up, S[2] - far * 0.35], S);
  }
  braid(live) {                                             // fingers of a hand that has turned wind around each other
    const W = this.twist, tight = smooth(0.5, 3, Math.abs(W)), n = live.length; if (tight <= 0) return;
    const c = new Float64Array(3 * N); for (const f of live) for (let i = 0; i < 3 * N; i++) c[i] += f.g[i] / n;
    let u = this.out([1, 0, 0], true); let r = 0; for (const f of live) r += f.r / n; const R = r * [0, 0, 1.0, 1.17, 1.42, 1.72][n];
    for (let j = 1; j < N - 1; j++) {
      const s = j / (N - 1), a = 3 * j, t = [c[a + 3] - c[a - 3], c[a + 4] - c[a - 2], c[a + 5] - c[a - 1]], l = Math.hypot(...t) || 1; t[0] /= l; t[1] /= l; t[2] /= l;
      const q = u[0] * t[0] + u[1] * t[1] + u[2] * t[2]; u = [u[0] - q * t[0], u[1] - q * t[1], u[2] - q * t[2]]; const ul = Math.hypot(...u) || 1; u = [u[0] / ul, u[1] / ul, u[2] / ul];
      const v = [t[1] * u[2] - t[2] * u[1], t[2] * u[0] - t[0] * u[2], t[0] * u[1] - t[1] * u[0]], k = tight * smooth(0.02, 0.26, s) * (1 - smooth(0.72, 0.97, s)), turn = W * clamp((s - 0.06) / 0.88, 0, 1);
      for (let i = 0; i < n; i++) { const A = TAU * i / n + turn, x = R * Math.cos(A), y = R * Math.sin(A), g = live[i].g; for (let m = 0; m < 3; m++) g[a + m] += (c[a + m] + x * u[m] + y * v[m] - g[a + m]) * k; }
    }
  }
  move(dt) {                                                // every point swings towards its guide
    for (const f of this.fingers) {
      const { x, v, g, o } = f, held = f.pin || f.bite ? 1 : 0; o.set(x); f.grip = held ? Math.min(1, f.grip + dt * 22) : 0;
      for (let j = 0; j < N; j++) {
        const s = j / (N - 1), w = held ? 34 + 30 * Math.abs(2 * s - 1) : f === this.next ? 34 : 30 - 8 * s, z = held ? 0.3 : 0.24, a = 3 * j;
        for (let k = 0; k < 3; k++) { v[a + k] += (w * w * (g[a + k] - x[a + k]) - 2 * z * w * v[a + k]) * dt; x[a + k] += v[a + k] * dt; }
      }
      for (let k = 0; k < 3; k++) { x[k] = g[k]; x[3 + k] += (g[3 + k] - x[3 + k]) * 0.7; if (held) { const a = 3 * N - 3 + k, e = f.grip; x[a] += (g[a] - x[a]) * e; x[a - 3] += (g[a - 3] - x[a - 3]) * e * 0.6; } }
    }
    const { x, v, g } = this.arm; for (let j = 0; j < N; j++) { const w = j < 2 ? 60 : 26, a = 3 * j; for (let k = 0; k < 3; k++) { v[a + k] += (w * w * (g[a + k] - x[a + k]) - 0.6 * w * v[a + k]) * dt; x[a + k] += v[a + k] * dt; } } for (let k = 0; k < 3; k++) x[k] = g[k];
  }
  pins(dt) {                                                // what moves takes the finger with it
    for (const f of this.stack) {
      const p = f.pin, c = p.c; if (!c) continue;
      if (c.kind === 'fader') p.z = wz(P.faderY(this.m.faders[c.fader]));
      else if (c.kind === 'wheel') { const a = p.a + ((this.m.turned || 0) - p.t0) * TAU / 24; p.x = wx(c.x) + Math.cos(a) * p.R; p.z = wz(c.y) + Math.sin(a) * p.R; if (f === this.stack.at(-1)) { this.cur[0] += (p.x - this.cur[0]) * 0.1; this.cur[1] += (p.z - this.cur[1]) * 0.1; } }
      else p.y = topOf(c) - (this.m.held(c) ? 0.06 : 0);
    }
  }
}

export class Hands {
  constructor(machine, tell = () => {}) { this.m = machine; this.tell = tell; this.beat = null; this.time = 0;          // beat: () => where the music is, in beats, or null when it does not play
    this.seq = 0; this.left = 0; this.hands = []; this.hands.push(new Hand(-1, this), new Hand(1, this)); }
  advance(dt) { this.left = Math.min(0.1, this.left + dt); while (this.left >= STEP) { this.left -= STEP; this.step(STEP); } }
  step(dt) {
    this.time += dt; for (const h of this.hands) { h.control(dt); h.pins(dt); h.vibing(); h.palm(dt); h.frame(); h.guides(); h.move(dt); }
    this.collide(); for (const h of this.hands) { let s = 1; for (const f of h.fingers) { const { x, o, v } = f; for (let i = 0; i < 3 * N; i++) { const q = (x[i] - o[i]) / dt; v[i] = clamp(q, -120, 120); } f.L = f.length(); f.thin = clamp(Math.sqrt(f.spec.len / f.L), 0.42, 1.18); s = Math.max(s, f.L / f.spec.len); } h.stretch = s; }
  }
  collide() {                                               // no finger goes through another; the one that went down later lies on top
    const all = []; for (const h of this.hands) for (const f of h.fingers) all.push(f);
    for (const f of all) {
      const x = f.x; let a = 1e9, b = -1e9, c = 1e9, d = -1e9; for (let i = 0; i < 3 * N; i += 3) { if (x[i] < a) a = x[i]; if (x[i] > b) b = x[i]; if (x[i + 2] < c) c = x[i + 2]; if (x[i + 2] > d) d = x[i + 2]; } f.box = [a - 0.3, b + 0.3, c - 0.3, d + 0.3];
      for (let j = 2; j < N; j++) { const y = 0.16 + 0.8 * f.r * (f.thin || 1); if (x[3 * j + 1] < y && !(f.pin && j > N - 3)) x[3 * j + 1] = y; }
    }
    for (let i = 0; i < all.length; i++) for (let j = i + 1; j < all.length; j++) {
      const A = all[i], B = all[j], p = A.box, q = B.box; if (p[0] > q[1] || q[0] > p[1] || p[2] > q[3] || q[2] > p[3]) continue;
      const same = (i < 5) === (j < 5); this.pair(A, B, same ? 4 : 1);
    }
  }
  pair(A, B, from) {
    const a = A.x, b = B.x, R = (A.r * (A.thin || 1) + B.r * (B.thin || 1)) * 0.94, R2 = R * R;
    for (let i = from; i < N; i++) for (let j = from; j < N; j++) {
      const I = 3 * i, J = 3 * j, ax = a[I - 3], ay = a[I - 2], az = a[I - 1], ux = a[I] - ax, uy = a[I + 1] - ay, uz = a[I + 2] - az, bX = b[J - 3], bY = b[J - 2], bZ = b[J - 1], vx = b[J] - bX, vy = b[J + 1] - bY, vz = b[J + 2] - bZ, wx0 = ax - bX, wy0 = ay - bY, wz0 = az - bZ;
      const uu = ux * ux + uy * uy + uz * uz, vv = vx * vx + vy * vy + vz * vz, far = wx0 * wx0 + wy0 * wy0 + wz0 * wz0, lim = R + Math.sqrt(uu) + Math.sqrt(vv); if (far > lim * lim) continue;
      const uv = ux * vx + uy * vy + uz * vz, uw = ux * wx0 + uy * wy0 + uz * wz0, vw = vx * wx0 + vy * wy0 + vz * wz0, D = uu * vv - uv * uv;         // the closest points of two segments
      let s = D > 1e-9 ? clamp((uv * vw - vv * uw) / D, 0, 1) : 0.5, t = vv > 1e-12 ? clamp((uv * s + vw) / vv, 0, 1) : 0; s = uu > 1e-12 ? clamp((uv * t - uw) / uu, 0, 1) : 0;
      let dx = wx0 + s * ux - t * vx, dy = wy0 + s * uy - t * vy, dz = wz0 + s * uz - t * vz, d2 = dx * dx + dy * dy + dz * dz; if (d2 >= R2) continue;
      let d = Math.sqrt(d2); const top = A.seq > B.seq ? 1 : -1; if (d < 0.3 * R) { dy += top * 0.3 * R; d = Math.hypot(dx, dy, dz) || 1e-6; d2 = 0; }
      const push = (R - Math.min(R, d2 ? d : 0.5 * R)) * 0.28 / d, wa = (A.pin || A.bite) && i > N - 3 ? 0.15 : 1, wb = (B.pin || B.bite) && j > N - 3 ? 0.15 : 1, pa = push * wa, pb = push * wb;
      a[I - 3] += dx * pa * (1 - s); a[I - 2] += dy * pa * (1 - s); a[I - 1] += dz * pa * (1 - s); a[I] += dx * pa * s; a[I + 1] += dy * pa * s; a[I + 2] += dz * pa * s;
      b[J - 3] -= dx * pb * (1 - t); b[J - 2] -= dy * pb * (1 - t); b[J - 1] -= dz * pb * (1 - t); b[J] -= dx * pb * t; b[J + 1] -= dy * pb * t; b[J + 2] -= dz * pb * t;
    }
  }
  release() { for (const h of this.hands) { h.stick = [0, 0]; h.vibe = false; h.liftAll(); } }
}
