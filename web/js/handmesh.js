// What the hands of js/hands.js look like. One hand is sculpted as a distance field (palm, five tapered fingers and a forearm melted into each
// other), turned into a mesh once, and every point of the skin remembers where it sits on which finger. From then on the skin follows the
// strands of the simulation: long thin fingers in the middle, fingertips and nails that keep their shape.
import * as T from '../vendor/three/three.module.js';
import { FINGERS, ARM, N } from './hands.js';
import { wx, wz, faderY } from './panel.js';

const clamp = (v, a, b) => v < a ? a : v > b ? b : v, smooth = (a, b, v) => { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }, mix = (a, b, t) => a + (b - a) * t;
const smin = (a, b, k) => { const h = Math.max(k - Math.abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * 0.25; };
const ARMLEN = 2.4;                                         // of the forearm in the sculpture; the simulation makes it as long as it has to be

export const LOOKS = {
  rubber: { name: ['粉色橡胶', 'Pink rubber'], fat: 1, melt: 0.2, skin: 0xe8707c, deep: 0xb93f57, nail: 0xffc9c4, crease: 0.5, material: { roughness: 0.42, clearcoat: 0.55, clearcoatRoughness: 0.28, sheen: 0.4, sheenColor: 0xff9aa0, sheenRoughness: 0.5 } },
  glove: { name: ['老动画手套', 'Cartoon glove'], fat: 1.22, melt: 0.15, skin: 0xf6f3ea, deep: 0xd9d3c6, nail: 0, crease: 0, cuff: true, arm: 0x141416, material: { roughness: 0.75 } },
  jelly: { mat: { value: new T.Color(0x24352e) }, name: ['果冻', 'Jelly'], fat: 1.06, melt: 0.3, skin: 0xb6f04a, deep: 0x6fd12a, nail: 0, crease: 0, glow: 0.2, material: { roughness: 0.1, transmission: 0.9, thickness: 0.7, ior: 1.3, attenuationColor: 0xa6ee3c, attenuationDistance: 2.2, clearcoat: 1, clearcoatRoughness: 0.04 } },
};

// ---- the sculpture. Fingers are spread wide here so that they don't melt together; the simulation closes the hand
const SPREAD = [-0.36, -0.1, 0.16, 0.46, null];
function bones(look) {
  return FINGERS.map((f, i) => {
    const a = SPREAD[i], l = Math.hypot(...f.d), d = a === null ? f.d.map(v => v / l) : [Math.sin(a), 0, -Math.cos(a)], r = f.r * look.fat, len = f.len;
    return { k: f.k, d, r, len, side: [-d[2], 0, d[0]] };
  }).concat([{ k: ARM.k, d: [0, 0, 1], r: look.arm ? 0.25 : ARM.r, len: ARMLEN, side: [-1, 0, 0] }]);
}
const joint = (t, at, w) => { const x = (t - at) / w; return Math.exp(-x * x); };
function radius(b, i, t) {                                  // along a finger, t from 0 at the knuckle to 1
  if (i === 5) return b.r * (b.r < 0.3 ? 1 : mix(1.0, 0.92, clamp(t, 0, 1)));
  return b.r * (1.1 - 0.16 * smooth(0, 0.35, t) + 0.07 * joint(t, 0.43, 0.09) + 0.05 * joint(t, 0.72, 0.07) + 0.07 * smooth(0.78, 0.95, t));
}
function field(look) {
  const B = bones(look), K = look.melt, fat = look.fat;
  const ell = (x, y, z, cx, cy, cz, a, b, c) => { x = (x - cx) / a; y = (y - cy) / b; z = (z - cz) / c; const q = Math.hypot(x, y, z), g = Math.hypot(x / a, y / b, z / c); return g > 1e-9 ? q * (q - 1) / g : -Math.min(a, b, c); };
  const box = (x, y, z, cx, cy, cz, a, b, c, r) => { x = Math.abs(x - cx) - a + r; y = Math.abs(y - cy) - b + r; z = Math.abs(z - cz) - c + r; return Math.hypot(Math.max(x, 0), Math.max(y, 0), Math.max(z, 0)) + Math.min(Math.max(x, y, z), 0) - r; };
  const f = (x, y, z) => {
    const w = 1 + 0.12 * (-z) ;                             // the palm is wider at the knuckles
    let d = box(x / w, y, z, 0, 0, 0.02, 0.83, 0.31 * mix(1, fat, 0.6), 0.96, 0.29);
    d = smin(d, ell(x, y, z, -0.44, -0.13, 0.36, 0.47, 0.33, 0.62), 0.22); d = smin(d, ell(x, y, z, 0.5, -0.1, 0.4, 0.38, 0.32, 0.6), 0.22); d = smin(d, ell(x, y, z, 0.02, 0.16, -0.2, 0.7, 0.26, 0.75), 0.25);
    for (let i = 0; i < 6; i++) {
      const b = B[i], px = x - b.k[0], py = y - b.k[1], pz = z - b.k[2], t = clamp(px * b.d[0] + py * b.d[1] + pz * b.d[2], i === 5 ? -0.5 : -0.12, b.len), q = Math.hypot(px - t * b.d[0], (py - t * b.d[1]) * (i === 5 ? 1.12 : 1.04), pz - t * b.d[2]) - radius(b, i, t / b.len);
      d = smin(d, q, i === 5 ? (look.cuff ? 0.12 : 0.5) : K);
      if (i < 4 && look.crease) d = smin(d, ell(x, y, z, b.k[0] + b.d[0] * 0.02, b.k[1] + 0.17, b.k[2] + 0.06, 0.17, 0.13, 0.2), 0.16);          // knuckles
    }
    if (look.cuff) { const R = Math.hypot(x, y * 1.15), a = R - 0.5, b = Math.abs(z - 1.2) - 0.06; d = smin(d, Math.hypot(Math.max(a, 0), Math.max(b, 0)) + Math.min(Math.max(a, b), 0) - 0.14, 0.1); const c = Math.hypot(Math.max(R - 0.4, 0), Math.max(Math.abs(z - 1.0) - 0.2, 0)) - 0.05; d = smin(d, c, 0.2); }
    return d;
  };
  return { f, B };
}
// Surface nets: one point in every cell that the surface passes through, moved onto the surface
function sculpt(look, h = 0.06) {
  const { f, B } = field(look), lo = [-2.55, -0.72, -3.75], hi = [2.0, 0.72, ARM.k[2] + ARMLEN + 0.75], n = [0, 1, 2].map(i => Math.ceil((hi[i] - lo[i]) / h) + 1), [nx, ny, nz] = n, D = new Float32Array(nx * ny * nz), at = (i, j, k) => i + nx * (j + ny * k);
  for (let k = 0; k < nz; k += 1) for (let j = 0; j < ny; j++) for (let i = 0; i < nx;) {                       // a distance tells how many points ahead are just as clear
    const d = D[at(i, j, k)] = f(lo[0] + i * h, lo[1] + j * h, lo[2] + k * h), skip = Math.floor((Math.abs(d) * 0.7 - 2 * h) / h); i++; for (let s = 0; s < skip && i < nx; s++, i++) D[at(i, j, k)] = d;
  }
  const id = new Int32Array(nx * ny * nz).fill(-1), pos = [], tri = [];
  for (let k = 0; k < nz - 1; k++) for (let j = 0; j < ny - 1; j++) for (let i = 0; i < nx - 1; i++) {
    let c = 0, x = 0, y = 0, z = 0; const v = (a, b, e) => D[at(i + a, j + b, k + e)];
    const edge = (a, b, e, p, q, r) => { const s = v(a, b, e), t = v(p, q, r); if (s < 0 !== t < 0) { const u = s / (s - t); x += mix(a, p, u); y += mix(b, q, u); z += mix(e, r, u); c++; } };
    for (const a of [0, 1]) for (const b of [0, 1]) { edge(0, a, b, 1, a, b); edge(a, 0, b, a, 1, b); edge(a, b, 0, a, b, 1); }
    if (!c) continue; let X = lo[0] + (i + x / c) * h, Y = lo[1] + (j + y / c) * h, Z = lo[2] + (k + z / c) * h;
    for (let it = 0; it < 2; it++) { const e = 0.01, d = f(X, Y, Z), gx = f(X + e, Y, Z) - d, gy = f(X, Y + e, Z) - d, gz = f(X, Y, Z + e) - d, g = Math.hypot(gx, gy, gz) || 1, q = clamp(d * e / g, -h, h) * 0.9; X -= gx / g * q * 1; Y -= gy / g * q; Z -= gz / g * q; }
    id[at(i, j, k)] = pos.length / 3; pos.push(X, Y, Z);
  }
  const quad = (a, b, c, d, flip) => { if (a < 0 || b < 0 || c < 0 || d < 0) return; if (flip) tri.push(a, c, b, a, d, c); else tri.push(a, b, c, a, c, d); };
  for (let k = 1; k < nz - 1; k++) for (let j = 1; j < ny - 1; j++) for (let i = 1; i < nx - 1; i++) {
    const s = D[at(i, j, k)] < 0;
    if (s !== D[at(i + 1, j, k)] < 0) quad(id[at(i, j - 1, k - 1)], id[at(i, j, k - 1)], id[at(i, j, k)], id[at(i, j - 1, k)], !s);
    if (s !== D[at(i, j + 1, k)] < 0) quad(id[at(i - 1, j, k - 1)], id[at(i - 1, j, k)], id[at(i, j, k)], id[at(i, j, k - 1)], !s);
    if (s !== D[at(i, j, k + 1)] < 0) quad(id[at(i - 1, j - 1, k)], id[at(i, j - 1, k)], id[at(i, j, k)], id[at(i - 1, j, k)], !s);
  }
  return { pos: new Float32Array(pos), tri, B };
}

// ---- the skin
const FINE = 40;                                            // frames along a strand
export class HandMesh {
  constructor(hand, look, shared) {
    this.hand = hand; this.look = look; const side = hand.side, { pos, tri, B } = shared, V = pos.length / 3; this.B = B; this.V = V; this.rest = new Float32Array(pos);
    for (let i = 0; i < V; i++) this.rest[3 * i] *= side; const index = new Uint32Array(tri); if (side < 0) for (let i = 0; i < index.length; i += 3) { const q = index[i + 1]; index[i + 1] = index[i + 2]; index[i + 2] = q; }
    // each point: weight on the palm and on up to two strands, its place along each and beside it
    const b = this.b = { s0: new Uint8Array(V), s1: new Uint8Array(V), w0: new Float32Array(V), w1: new Float32Array(V), t0: new Float32Array(V), t1: new Float32Array(V), a0: new Float32Array(V), a1: new Float32Array(V), u0: new Float32Array(V), u1: new Float32Array(V) };
    const col = new Float32Array(3 * V), info = new Float32Array(4 * V), skin = new T.Color(look.skin), deep = new T.Color(look.deep), arm = new T.Color(look.arm ?? look.skin), c = new T.Color();
    for (let i = 0; i < V; i++) {
      const x = pos[3 * i], y = pos[3 * i + 1], z = pos[3 * i + 2], got = [];
      B.forEach((q, s) => {
        const X = x - q.k[0], Y = y - q.k[1], Z = z - q.k[2], t = X * q.d[0] + Y * q.d[1] + Z * q.d[2], a = X * q.side[0] + Z * q.side[2], far = Math.hypot(a, Y) / q.r;
        const grow = s === 5 ? smooth(0.05, 0.8, t) : smooth(-0.1, 0.55, t), near = s === 5 ? (t > 0 ? 1 : 0) : 1 - smooth(1.25, 2.1, far); if (grow * near > 0.002 && (s < 5 || z > ARM.k[2])) got.push([grow * near, s, t, a, Y, Math.max(0.3, far) ** -9]);
      });
      got.sort((p, q) => q[5] - p[5]); const [p, q] = got, sum = (p?.[5] || 0) + (q?.[5] || 0);           // between two fingers, the nearer one has it
      if (p) { b.w0[i] = p[0] * p[5] / sum; b.s0[i] = p[1]; b.t0[i] = p[2]; b.a0[i] = p[3] * side; b.u0[i] = p[4]; } if (q) { b.w1[i] = q[0] * q[5] / sum; b.s1[i] = q[1]; b.t1[i] = q[2]; b.a1[i] = q[3] * side; b.u1[i] = q[4]; }
      const s = p ? p[1] : -1, t = p ? p[2] / B[s].len : 0;
      c.copy(skin); if (look.arm && z > ARM.k[2] + 0.42) c.copy(arm); else { const red = s >= 0 && s < 5 ? smooth(0.55, 1.02, t) * 0.55 : 0.12 * smooth(0.1, -0.5, y); c.lerp(deep, look.crease ? red : red * 0.35); }
      col[3 * i] = c.r; col[3 * i + 1] = c.g; col[3 * i + 2] = c.b; info.set([s >= 0 && s < 5 ? t * (p[0] > 0.5 ? 1 : 0) : -1, p ? p[4] / B[s].r : 0, x, z], 4 * i);
    }
    const g = this.g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(new Float32Array(3 * V), 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('normal', new T.BufferAttribute(new Float32Array(3 * V), 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('color', new T.BufferAttribute(col, 3)); g.setAttribute('info', new T.BufferAttribute(info, 4)); g.setIndex(new T.BufferAttribute(index, 1));
    this.mesh = new T.Mesh(g, skinMaterial(look)); this.mesh.castShadow = this.mesh.receiveShadow = true; this.mesh.frustumCulled = false; this.o = new T.Group(); this.o.add(this.mesh);
    this.F = B.map(() => ({ p: new Float64Array(3 * (FINE + 1)), t: new Float64Array(3 * (FINE + 1)), n: new Float64Array(3 * (FINE + 1)), b: new Float64Array(3 * (FINE + 1)), L: 1 }));
    if (look.nail) this.nails = B.slice(0, 5).map(q => { const o = new T.Mesh(nail(q.r), new T.MeshPhysicalMaterial({ color: look.nail, roughness: 0.22, clearcoat: 1, clearcoatRoughness: 0.12 })); o.matrixAutoUpdate = false; o.castShadow = false; o.receiveShadow = true; this.o.add(o); return o; });
  }
  // positions and axes at equal distances along a strand. The axes are carried along from the palm without turning about the strand
  along(strand, F, up) {
    const x = strand.x, cr = (a, b, c, d, t) => 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t), M = 4 * (N - 1), q = this.q ??= new Float64Array(3 * (M + 1)), l = this.l ??= new Float64Array(M + 1);
    for (let i = 0; i <= M; i++) { const s = Math.min(N - 2, i >> 2), t = i / 4 - s, a = Math.max(0, s - 1), d = Math.min(N - 1, s + 2); for (let k = 0; k < 3; k++) q[3 * i + k] = cr(x[3 * a + k], x[3 * s + k], x[3 * s + 3 + k], x[3 * d + k], t); l[i] = i ? l[i - 1] + Math.hypot(q[3 * i] - q[3 * i - 3], q[3 * i + 1] - q[3 * i - 2], q[3 * i + 2] - q[3 * i - 1]) : 0; }
    const L = F.L = l[M]; let j = 0, { p, t, n, b } = F;
    for (let i = 0; i <= FINE; i++) { const w = L * i / FINE; while (j < M - 1 && l[j + 1] < w) j++; const u = clamp((w - l[j]) / Math.max(1e-9, l[j + 1] - l[j]), 0, 1); for (let k = 0; k < 3; k++) p[3 * i + k] = mix(q[3 * j + k], q[3 * j + 3 + k], u); }
    let [nx, ny, nz] = up;
    for (let i = 0; i <= FINE; i++) {
      const a = 3 * Math.max(0, i - 1), c = 3 * Math.min(FINE, i + 1); let tx = p[c] - p[a], ty = p[c + 1] - p[a + 1], tz = p[c + 2] - p[a + 2], m = Math.hypot(tx, ty, tz) || 1; tx /= m; ty /= m; tz /= m;
      const d = nx * tx + ny * ty + nz * tz; nx -= d * tx; ny -= d * ty; nz -= d * tz; m = Math.hypot(nx, ny, nz) || 1; nx /= m; ny /= m; nz /= m; const o = 3 * i; t[o] = tx; t[o + 1] = ty; t[o + 2] = tz; n[o] = nx; n[o + 1] = ny; n[o + 2] = nz;
      b[o] = ty * nz - tz * ny; b[o + 1] = tz * nx - tx * nz; b[o + 2] = tx * ny - ty * nx;
    }
  }
  // place along the sculpted finger -> distance along the strand, and how thick: the fingertip stays a fingertip, the rest gives
  fit(s, t) {
    const len = this.B[s].len, L = this.F[s].L; if (t <= 0) return [t, 1]; const tip = Math.min(0.62, 0.3 * len), rest = len - tip;
    if (s === 5) { const u = clamp((t - 0.6) / (len - 0.6), 0, 1); return [t + (L - len) * u * mix(u, 1, 0.12), 1]; } const k = (L - tip) / rest, thin = clamp(Math.sqrt(1 / k), 0.4, 1.16), u = clamp(t / rest, 0, 1), m = smooth(0, 0.28, u) * (1 - smooth(0.74, 1.04, u)); return [t < rest ? t * k : L - tip + (t - rest), mix(mix(1, thin, 0.25), thin, m) * (s < 5 && this.hand.fingers[s].pin ? 1 + 0.12 * smooth(rest, len, t) * this.hand.fingers[s].grip : 1)];
  }
  update() {
    const h = this.hand, M = h.M, P = h.pos, up = [M[3], M[4], M[5]], { rest, b, F, V } = this; h.fingers.forEach((f, i) => this.along(f, F[i], up)); this.along(h.arm, F[5], up);
    // tables along each strand instead of one calculation for each point of the skin
    const Q = 64, tab = this.tab ??= this.B.map(() => new Float32Array(2 * (Q + 1))); this.B.forEach((q, s) => { for (let i = 0; i <= Q; i++) { const [a, r] = this.fit(s, q.len * i / Q); tab[s][2 * i] = a; tab[s][2 * i + 1] = r; } });
    const X = this.g.attributes.position.array, out = [0, 0, 0];
    const put = (s, t, a, u) => {
      const len = this.B[s].len, f = F[s], tb = tab[s]; let w, r, over = 0; if (t <= 0) { w = 0; over = t; r = tb[1]; } else if (t >= len) { w = f.L; over = t - len; r = tb[2 * Q + 1]; } else { const q = t / len * Q, i = q | 0, e = q - i; w = tb[2 * i] + (tb[2 * i + 2] - tb[2 * i]) * e; r = tb[2 * i + 1] + (tb[2 * i + 3] - tb[2 * i + 1]) * e; }
      const q = clamp(w / f.L * FINE, 0, FINE - 1e-6), i = 3 * (q | 0), e = q - (q | 0), { p, t: T0, n, b: B0 } = f; a *= r; u *= r; if (t >= len) over *= r;
      for (let k = 0; k < 3; k++) out[k] = p[i + k] + (p[i + 3 + k] - p[i + k]) * e + over * (T0[i + k] + (T0[i + 3 + k] - T0[i + k]) * e) + a * (B0[i + k] + (B0[i + 3 + k] - B0[i + k]) * e) + u * (n[i + k] + (n[i + 3 + k] - n[i + k]) * e);
    };
    for (let i = 0, j = 0; i < V; i++, j += 3) {
      const x = rest[j], y = rest[j + 1], z = rest[j + 2], w0 = b.w0[i], w1 = b.w1[i], w = 1 - w0 - w1; let a = 0, c = 0, d = 0;
      if (w > 0) { a = w * (P[0] + M[0] * x + M[3] * y + M[6] * z); c = w * (P[1] + M[1] * x + M[4] * y + M[7] * z); d = w * (P[2] + M[2] * x + M[5] * y + M[8] * z); }
      if (w0) { put(b.s0[i], b.t0[i], b.a0[i], b.u0[i]); a += w0 * out[0]; c += w0 * out[1]; d += w0 * out[2]; } if (w1) { put(b.s1[i], b.t1[i], b.a1[i], b.u1[i]); a += w1 * out[0]; c += w1 * out[1]; d += w1 * out[2]; }
      X[j] = a; X[j + 1] = c; X[j + 2] = d;
    }
    const nn = this.g.attributes.normal.array, I = this.g.index.array; nn.fill(0);
    for (let i = 0; i < I.length; i += 3) { const a = 3 * I[i], c = 3 * I[i + 1], d = 3 * I[i + 2], ux = X[c] - X[a], uy = X[c + 1] - X[a + 1], uz = X[c + 2] - X[a + 2], vx = X[d] - X[a], vy = X[d + 1] - X[a + 1], vz = X[d + 2] - X[a + 2], x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx; nn[a] += x; nn[a + 1] += y; nn[a + 2] += z; nn[c] += x; nn[c + 1] += y; nn[c + 2] += z; nn[d] += x; nn[d + 1] += y; nn[d + 2] += z; }
    for (let i = 0; i < nn.length; i += 3) { const l = 1 / (Math.hypot(nn[i], nn[i + 1], nn[i + 2]) || 1); nn[i] *= l; nn[i + 1] *= l; nn[i + 2] *= l; }
    this.g.attributes.position.needsUpdate = this.g.attributes.normal.needsUpdate = true;
    this.nails?.forEach((o, s) => { const f = F[s], [w] = this.fit(s, this.B[s].len - 0.05), i = 3 * Math.min(FINE, Math.round(w / f.L * FINE)), m = o.matrix.elements; for (let k = 0; k < 3; k++) { m[k] = f.b[i + k]; m[4 + k] = f.n[i + k]; m[8 + k] = -f.t[i + k]; m[12 + k] = f.p[i + k]; } m[3] = m[7] = m[11] = 0; m[15] = 1; o.matrixWorldNeedsUpdate = true; });
  }
  dispose() { this.g.dispose(); this.mesh.material.dispose(); this.nails?.forEach(n => { n.geometry.dispose(); n.material.dispose(); }); }
}
function nail(r) {                                          // a curved plate on top of the fingertip
  const g = new T.SphereGeometry(1, 28, 20), p = g.attributes.position; for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), q = s => Math.sign(s) * Math.abs(s) ** 0.8, X = q(x) * 0.62, Z = q(z) * 0.74; p.setXYZ(i, X * r, (Math.sqrt(Math.max(0.1, 1.12 - X * X * 0.95)) + 0.07 * y - 0.05 * Z * Z - 0.035) * r, Z * r + 0.02); }
  g.computeVertexNormals(); return g;
}
function skinMaterial(look) {
  const m = new T.MeshPhysicalMaterial({ vertexColors: true, ...look.material });
  for (const k of ['sheenColor', 'attenuationColor']) if (look.material[k] !== undefined) m[k] = new T.Color(look.material[k]);
  m.onBeforeCompile = s => {                                // creases over the joints, or the three seams on the back of a glove: drawn, so that they stay fine
    s.vertexShader = 'attribute vec4 info; varying vec4 vInfo;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n vInfo = info;');
    s.fragmentShader = 'varying vec4 vInfo;\n' + s.fragmentShader.replace('#include <color_fragment>', `#include <color_fragment>
      { float t = vInfo.x, up = vInfo.y, d = 0.;
        ${look.crease ? `for (int i = 0; i < 2; i++) { float c = i == 0 ? .43 : .72; for (int k = -1; k < 2; k++) { float e = (t - c - float(k) * .03 - .006 * float(k) * up) / .006; d += exp(-e * e) * (k == 0 ? 1. : .6); } } d *= smoothstep(.1, .6, abs(up)) * ${look.crease.toFixed(2)}; diffuseColor.rgb *= 1. - .55 * min(1., d);` : ''}
        ${look.cuff ? `float s = 0.; for (int i = 0; i < 3; i++) { float x = float(i - 1) * .36; vec2 a = vec2(x * 1.08, -.62), b = vec2(x * .8, .22), p = vInfo.zw, ab = b - a; float h = clamp(dot(p - a, ab) / dot(ab, ab), 0., 1.); float w = .028 + .022 * sin(3.14 * h); s = max(s, 1. - smoothstep(w, w + .018, distance(p, a + h * ab))); } if (vInfo.y > -1.5 && vN > 0.) diffuseColor.rgb = mix(diffuseColor.rgb, vec3(.02), s);` : ''} }`);
    if (look.glow) {                                        // light gets caught in it, most where it is seen edge on; and where there is only the page behind, the colour of the page
      s.uniforms.mat = look.mat; s.fragmentShader = 'uniform vec3 mat;\n' + s.fragmentShader.replace('#include <transmission_fragment>', `#include <transmission_fragment>
        totalDiffuse += mat * (1. - transmitted.a) * diffuseColor.rgb * .3; material.transmissionAlpha = 1.; { float rim = 1. - abs(dot(normal, normalize(vViewPosition))); totalDiffuse += diffuseColor.rgb * (${look.glow.toFixed(2)} + .45 * rim * rim); }`);
    }
    if (look.cuff) { s.vertexShader = 'attribute float back; varying float vN;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n vN = back;'); s.fragmentShader = 'varying float vN;\n' + s.fragmentShader; }
  };
  m.customProgramCacheKey = () => 'hand' + (look.crease ? 'c' : '') + (look.cuff ? 'g' : '') + (look.glow ? 'j' : ''); return m;
}

export class HandsView {                                    // both hands in a scene, in one of the looks
  constructor(scene, hands) {
    this.scene = scene; this.hands = hands; this.o = new T.Group(); this.o.visible = false; scene.s.add(this.o); this.cache = {}; this.both = []; this.look = '';
    // where the next finger will land: the outline of the control, or a small ring on the body
    this.mat = new T.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: 0.95, depthTest: false, depthWrite: false, toneMapped: false }); this.outline = {};
    this.marks = hands.hands.map(() => { const o = new T.Mesh(new T.BufferGeometry(), this.mat); o.renderOrder = 6; this.o.add(o); return o; });
  }
  wear(name) {
    if (name === this.look) return; const look = LOOKS[name]; this.look = name; for (const h of this.both) { this.o.remove(h.o); h.dispose(); }
    const s = this.cache[name] ??= sculpt(look); this.both = this.hands.hands.map(h => new HandMesh(h, look, s)); for (const h of this.both) { if (look.cuff) { const b = new Float32Array(h.V); for (let i = 0; i < h.V; i++) b[i] = h.rest[3 * i + 1] > 0.1 ? 1 : 0; h.g.setAttribute('back', new T.BufferAttribute(b, 1)); } this.o.add(h.o); }
  }
  show(look) { if (look) this.wear(look); this.o.visible = !!look; this.scene.dirty = true; }
  update() {
    if (!this.o.visible) return; for (const h of this.both) h.update(); this.scene.dirty = true;
    this.hands.hands.forEach((h, i) => {
      const o = this.marks[i], c = h.on, k = c ? c.name : ''; if (o.name !== k || !o.was) { o.name = k; o.was = true; o.geometry = this.outline[k] ??= c ? this.scene.ring(c, 0.07).geometry : new T.RingGeometry(0.15, 0.2, 32).rotateX(-Math.PI / 2); }
      o.visible = !!h.next; o.position.set(c ? wx(c.x) : h.cur[0], c ? 0.3 : 0.05, c ? (c.kind === 'fader' ? wz(faderY(this.scene.m.faders[c.fader])) : wz(c.y)) : h.cur[1]);
    });
  }
}
