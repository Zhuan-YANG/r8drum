// What the hands of js/hands.js look like. One hand is sculpted as a distance field (palm, five tapered fingers and a forearm melted into each
// other), turned into a mesh once, and every point of the skin remembers where it sits on which finger. From then on the skin follows the
// strands of the simulation: long thin fingers in the middle, fingertips and armour that keep their shape.
import * as T from '../vendor/three/three.module.js';
import { FINGERS, ARM, N } from './hands.js';
import { wx, wz, faderY } from './panel.js';

const clamp = (v, a, b) => v < a ? a : v > b ? b : v, smooth = (a, b, v) => { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }, mix = (a, b, t) => a + (b - a) * t;
const smin = (a, b, k) => { const h = Math.max(k - Math.abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * 0.25; };
const ARMLEN = 2.4;                                         // of the forearm in the sculpture; the simulation makes it as long as it has to be

// paint: what the shader draws on the skin, so that it stays sharp. p is the place in the sculpture (y up, z towards the arm), t how far along
// its finger (of balloons: how far from the line between finger and palm). Both stay with the skin when it stretches; c is the colour.
// nails: painted ones, in the colour of NAILS, which the player chooses
export const LOOKS = {
  // light pink, cut into facets, with a tinted shadow and a line round it like in an anime. Nothing of real skin but painted nails: no creases
  rubber: { name: ['樱花粉', 'Sakura pink'], nails: true, fat: 1.16, melt: 0.14, skin: 0xffdfe7, deep: 0xff9dbb, blush: 0.75, cells: [0.21, 0.2, 0.19], toon: [[0.74, 0.4, 0.64], [1.74, 1.66, 1.7]], line: 0xc4698c },
  // red and black leather with dark armour. The red is there so that the hand can be told from the black panel
  biker: { name: ['机车手套', 'Biker glove'], fat: 1.3, melt: 0.12, skin: 0xc81a24, cells: [0.15, 0.13, 0.14], toon: [[0.4, 0.26, 0.44], [1.5, 1.4, 1.36]], line: 0x120a0e, cuff: true, arm: 0.36, plates: [0x5b5f6c, 0xe9e5da], paint: `
      vec3 black = vec3(.026, .026, .034), white = vec3(.8, .78, .72);
      float y = p.y + .05 * p.z, side = abs(p.x); bool hand = p.z < .72; if (y < -.03 || t > .86) c = black; else if (t > 0. && abs(t - .5) < .06) c = fract(t * 36.) < .5 ? black : c * .5;       // the palm, the fingertips, and ribs where a finger bends
      float v = p.z + side * 1.1; bool back = hand && y > .05 && p.x > -.78; if (back && v > .42) c = black; if (back && abs(v - .36) < .016) c = white;                                   // a black field on the back, with a white edge
      if (abs(y - .025) < .010 && hand && fract((p.x + p.z) * 8.) < .6) c = white;                                                                                                        // stitches
      if (!hand) c = black; if (p.z > .78 && p.z < .95) c = black * 2.6; if (p.z > 1.36 && p.z < 1.50) c = diffuseColor.rgb; if (p.z > 1.66 && p.y > 0. && side > .05 && side < .17) c = diffuseColor.rgb;          // strap, cuff, sleeve` },
  // a hand of long balloons, each of its own colour and twisted off where a finger has its joints
  balloon: { name: ['气球', 'Balloons'], fat: 1.3, melt: 0.03, skin: 0xff86b8, cells: [0.075, 0.075, 0.075], paint: `c = mix(vec3(SKIN), c, smoothstep(-.008, .008, t)) * (1. - .45 * exp(-t * t * 500.));`, balloons: [0xff4d57, 0xffc21f, 0x35c98a, 0x3d9dff, 0x9a6cf2, 0xff86b8], arm: 0.44, material: { roughness: 0.16, clearcoat: 1, clearcoatRoughness: 0.03 } },
};

export const NAILS = { color: { value: new T.Color(0xe0245e) }, on: { value: 1 } };            // shared by every hand, so that a new colour needs no new shader
// A nail on the back of each fingertip: x along the finger from the end of its straight part, y across it, z up, all in its radius. Inside the
// outline it is the colour, at its edge darker, with a streak of light
const NAIL = `if (nailOn > .5 && vNail.z > .1) { float a = abs(vNail.y), l = vNail.x, e = min(min(.6 - a, l + 1.15 - .9 * a * a), .62 - .8 * a * a - l);
    if (e > 0.) { c = e < .07 ? nailColor * .5 : nailColor; if (vNail.y > .1 && vNail.y < .25 && l > -.85 && l < .05) c = mix(c, vec3(1.), .6); } }`;

// ---- the sculpture. Fingers are spread wide here so that they don't melt together; the simulation closes the hand
const SPREAD = [-0.36, -0.1, 0.16, 0.46, null];
function bones(look) {
  return FINGERS.map((f, i) => {
    const a = SPREAD[i], l = Math.hypot(...f.d), d = a === null ? f.d.map(v => v / l) : [Math.sin(a), 0, -Math.cos(a)], r = f.r * look.fat, len = f.len;
    return { k: f.k, d, r, len, side: [-d[2], 0, d[0]] };
  }).concat([{ k: ARM.k, d: [0, 0, 1], r: look.arm ?? ARM.r, len: ARMLEN, side: [-1, 0, 0] }]);
}
const joint = (t, at, w) => { const x = (t - at) / w; return Math.exp(-x * x); };
const TWISTS = [-0.14, 0.34, 0.68, 1], LINKS = [0, 0.3, 0.75, 1.25, 1.75, 2.25, 2.75, 3.4];              // where the balloons of a finger and of an arm are twisted off
function radius(look, b, i, t) {                            // along a finger, t from 0 at the knuckle to 1
  if (look.balloons) { const at = i === 5 ? LINKS : TWISTS, s = i === 5 ? t * b.len : t; let k = 0; while (k < at.length - 2 && s > at[k + 1]) k++; const u = clamp(2 * (s - at[k]) / (at[k + 1] - at[k]) - 1, -1, 1); return b.r * (0.26 + 0.74 * Math.sqrt(1 - Math.abs(u) ** (i === 5 ? 3 : 3.4))); }
  if (i === 5) return b.r * (b.r < 0.4 ? 1 : mix(1.0, 0.92, clamp(t, 0, 1)));
  return b.r * (1.1 - 0.16 * smooth(0, 0.35, t) + 0.07 * joint(t, 0.43, 0.09) + 0.05 * joint(t, 0.72, 0.07) + 0.07 * smooth(0.78, 0.95, t));
}
function field(look) {
  const B = bones(look), K = look.melt, fat = look.fat;
  const ell = (x, y, z, cx, cy, cz, a, b, c) => { x = (x - cx) / a; y = (y - cy) / b; z = (z - cz) / c; const q = Math.hypot(x, y, z), g = Math.hypot(x / a, y / b, z / c); return g > 1e-9 ? q * (q - 1) / g : -Math.min(a, b, c); };
  const box = (x, y, z, cx, cy, cz, a, b, c, r) => { x = Math.abs(x - cx) - a + r; y = Math.abs(y - cy) - b + r; z = Math.abs(z - cz) - c + r; return Math.hypot(Math.max(x, 0), Math.max(y, 0), Math.max(z, 0)) + Math.min(Math.max(x, y, z), 0) - r; };
  const f = (x, y, z) => {
    const w = 1 + 0.12 * (-z), bag = look.balloons; let d;  // the palm is wider at the knuckles
    if (bag) d = ell(x / (w + 0.02), y, z, 0, 0, 0.06, 0.88, 0.46, 1.04);
    else { d = box(x / w, y, z, 0, 0, 0.02, 0.83, 0.31 * mix(1, fat, 0.6), 0.96, 0.29); d = smin(d, ell(x, y, z, -0.44, -0.13, 0.36, 0.47, 0.33, 0.62), 0.22); d = smin(d, ell(x, y, z, 0.5, -0.1, 0.4, 0.38, 0.32, 0.6), 0.22); d = smin(d, ell(x, y, z, 0.02, 0.16, -0.2, 0.7, 0.26, 0.75), 0.25); }
    let best = 9; const palm = d;                           // the nearest finger, and how much nearer than the palm it is
    for (let i = 0; i < 6; i++) {
      const b = B[i], px = x - b.k[0], py = y - b.k[1], pz = z - b.k[2], t = clamp(px * b.d[0] + py * b.d[1] + pz * b.d[2], i === 5 ? (bag ? 0 : -0.5) : bag ? -0.14 * b.len : -0.12, b.len), q = Math.hypot(px - t * b.d[0], (py - t * b.d[1]) * (bag ? 1 : i === 5 ? 1.12 : 1.04), pz - t * b.d[2]) - radius(look, b, i, t / b.len);
      if (q < best) { best = q; f.of = i; } d = smin(d, q, i === 5 && !bag ? (look.cuff ? 0.12 : 0.5) : K);
    }
    f.edge = palm - best;
    if (look.cuff) { const R = Math.hypot(x, y * 1.12), a = R - mix(0.5, 0.74, clamp((z - 0.8) / 0.75, 0, 1)), b = Math.abs(z - 1.2) - 0.36; d = smin(d, Math.hypot(Math.max(a, 0), Math.max(b, 0)) + Math.min(Math.max(a, b), 0) - 0.05, 0.08); }
    return d;
  };
  return { f, B };
}
// Surface nets: one point in every cell that the surface passes through, moved onto the surface
function sculpt(look) {
  const { f, B } = field(look), H = look.cells || [0.06, 0.06, 0.06], h = H[0], lo = [-2.55, -0.72, -3.75], hi = [2.0, 0.72, ARM.k[2] + ARMLEN + 0.75], n = [0, 1, 2].map(i => Math.ceil((hi[i] - lo[i]) / H[i]) + 1), [nx, ny, nz] = n, D = new Float32Array(nx * ny * nz), at = (i, j, k) => i + nx * (j + ny * k);
  for (let k = 0; k < nz; k += 1) for (let j = 0; j < ny; j++) for (let i = 0; i < nx;) {                       // a distance tells how many points ahead are just as clear
    const d = D[at(i, j, k)] = f(lo[0] + i * h, lo[1] + j * H[1], lo[2] + k * H[2]), skip = Math.floor((Math.abs(d) * 0.7 - 2 * h) / h); i++; for (let s = 0; s < skip && i < nx; s++, i++) D[at(i, j, k)] = d;
  }
  const id = new Int32Array(nx * ny * nz).fill(-1), pos = [], tri = [];
  for (let k = 0; k < nz - 1; k++) for (let j = 0; j < ny - 1; j++) for (let i = 0; i < nx - 1; i++) {
    let c = 0, x = 0, y = 0, z = 0; const v = (a, b, e) => D[at(i + a, j + b, k + e)];
    const edge = (a, b, e, p, q, r) => { const s = v(a, b, e), t = v(p, q, r); if (s < 0 !== t < 0) { const u = s / (s - t); x += mix(a, p, u); y += mix(b, q, u); z += mix(e, r, u); c++; } };
    for (const a of [0, 1]) for (const b of [0, 1]) { edge(0, a, b, 1, a, b); edge(a, 0, b, a, 1, b); edge(a, b, 0, a, b, 1); }
    if (!c) continue; let X = lo[0] + (i + x / c) * h, Y = lo[1] + (j + y / c) * H[1], Z = lo[2] + (k + z / c) * H[2];
    for (let it = 0; it < (look.balloons ? 5 : 2); it++) { const e = 0.01, d = f(X, Y, Z), gx = f(X + e, Y, Z) - d, gy = f(X, Y + e, Z) - d, gz = f(X, Y, Z + e) - d, g = Math.hypot(gx, gy, gz) || 1, q = clamp(d * e / g, -h, h) * 0.9; X -= gx / g * q * 1; Y -= gy / g * q; Z -= gz / g * q; }
    id[at(i, j, k)] = pos.length / 3; pos.push(X, Y, Z);
  }
  const quad = (a, b, c, d, flip) => { if (a < 0 || b < 0 || c < 0 || d < 0) return; if (flip) tri.push(a, c, b, a, d, c); else tri.push(a, b, c, a, c, d); };
  for (let k = 1; k < nz - 1; k++) for (let j = 1; j < ny - 1; j++) for (let i = 1; i < nx - 1; i++) {
    const s = D[at(i, j, k)] < 0;
    if (s !== D[at(i + 1, j, k)] < 0) quad(id[at(i, j - 1, k - 1)], id[at(i, j, k - 1)], id[at(i, j, k)], id[at(i, j - 1, k)], !s);
    if (s !== D[at(i, j + 1, k)] < 0) quad(id[at(i - 1, j, k - 1)], id[at(i - 1, j, k)], id[at(i, j, k)], id[at(i, j, k - 1)], !s);
    if (s !== D[at(i, j, k + 1)] < 0) quad(id[at(i - 1, j - 1, k)], id[at(i, j - 1, k)], id[at(i, j, k)], id[at(i - 1, j, k)], !s);
  }
  const of = new Int8Array(pos.length / 3), edge = new Float32Array(of.length); for (let i = 0; i < of.length; i++) { f(pos[3 * i], pos[3 * i + 1], pos[3 * i + 2]); of[i] = f.of; edge[i] = f.edge; }
  return { pos: new Float32Array(pos), tri, B, of, edge };
}

// ---- the skin
const FINE = 40;                                            // frames along a strand
export class HandMesh {
  constructor(hand, look, shared) {
    this.hand = hand; this.look = look; const side = hand.side, { pos, tri, B, of, edge } = shared, V = pos.length / 3; this.B = B; this.V = V; this.rest = new Float32Array(pos);
    for (let i = 0; i < V; i++) this.rest[3 * i] *= side; const index = new Uint32Array(tri); if (side < 0) for (let i = 0; i < index.length; i += 3) { const q = index[i + 1]; index[i + 1] = index[i + 2]; index[i + 2] = q; }
    // each point: weight on the palm and on up to two strands, its place along each and beside it
    const b = this.b = { s0: new Uint8Array(V), s1: new Uint8Array(V), w0: new Float32Array(V), w1: new Float32Array(V), t0: new Float32Array(V), t1: new Float32Array(V), a0: new Float32Array(V), a1: new Float32Array(V), u0: new Float32Array(V), u1: new Float32Array(V) };
    const col = new Float32Array(3 * V), info = new Float32Array(V), nail = new Float32Array(3 * V).fill(-9), skin = new T.Color(look.skin), deep = new T.Color(look.deep ?? look.skin), bag = look.balloons?.map(q => new T.Color(q)), c = new T.Color();
    for (let i = 0; i < V; i++) {
      const x = pos[3 * i], y = pos[3 * i + 1], z = pos[3 * i + 2], got = [];
      B.forEach((q, s) => {
        const X = x - q.k[0], Y = y - q.k[1], Z = z - q.k[2], t = X * q.d[0] + Y * q.d[1] + Z * q.d[2], a = X * q.side[0] + Z * q.side[2], far = Math.hypot(a, Y) / q.r;
        const grow = s === 5 ? smooth(0.05, 0.8, t) : smooth(-0.1, 0.55, t), near = s === 5 ? (t > 0 ? 1 : 0) : 1 - smooth(1.25, 2.1, far); if (grow * near > 0.002 && (s < 5 || z > ARM.k[2])) got.push([grow * near, s, t, a, Y, Math.max(0.3, far) ** -9]);
      });
      got.sort((p, q) => q[5] - p[5]); const [p, q] = got, sum = (p?.[5] || 0) + (q?.[5] || 0);           // between two fingers, the nearer one has it
      if (p) { b.w0[i] = p[0] * p[5] / sum; b.s0[i] = p[1]; b.t0[i] = p[2]; b.a0[i] = p[3] * side; b.u0[i] = p[4]; } if (q) { b.w1[i] = q[0] * q[5] / sum; b.s1[i] = q[1]; b.t1[i] = q[2]; b.a1[i] = q[3] * side; b.u1[i] = q[4]; }
      const s = p ? p[1] : -1, t = p ? p[2] / B[s].len : 0;
      if (bag) c.copy(bag[of[i]]); else c.copy(skin).lerp(deep, (s >= 0 && s < 5 ? smooth(0.55, 1.02, t) * 0.55 : 0.12 * smooth(0.1, -0.5, y)) * (look.blush ?? 0));
      col[3 * i] = c.r; col[3 * i + 1] = c.g; col[3 * i + 2] = c.b; info[i] = bag ? edge[i] : s >= 0 && s < 5 ? t * (p[0] > 0.5 ? 1 : 0) : -1;
      if (look.nails && s >= 0 && s < 5 && p[0] > 0.5) { const r = B[s].r; nail[3 * i] = (p[2] - B[s].len) / r; nail[3 * i + 1] = p[3] * side / r; nail[3 * i + 2] = p[4] / r; }
    }
    const g = this.g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(new Float32Array(3 * V), 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('normal', new T.BufferAttribute(new Float32Array(3 * V), 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('color', new T.BufferAttribute(col, 3)); if (look.paint) { g.setAttribute('info', new T.BufferAttribute(info, 1)); g.setAttribute('place', new T.BufferAttribute(pos, 3)); } if (look.nails) g.setAttribute('nail', new T.BufferAttribute(nail, 3)); g.setIndex(new T.BufferAttribute(index, 1));
    this.mesh = new T.Mesh(g, skinMaterial(look)); this.mesh.castShadow = true; this.mesh.receiveShadow = !look.toon; this.mesh.frustumCulled = false; this.o = new T.Group(); this.o.add(this.mesh);
    if (look.line) { const o = new T.Mesh(g, lineMaterial(look.line)); o.frustumCulled = false; this.o.add(o); }
    this.F = B.map(() => ({ p: new Float64Array(3 * (FINE + 1)), t: new Float64Array(3 * (FINE + 1)), n: new Float64Array(3 * (FINE + 1)), b: new Float64Array(3 * (FINE + 1)), L: 1 }));
    if (look.plates) this.armour(look);
  }
  // hard plates on the back of the hand and on the fingers, one shape in many sizes: { on which finger or -1 for the palm, place, size, colour }
  armour(look) {
    const P = this.plates = []; this.B.forEach((q, s) => { if (s === 5) return; for (const [t, l] of s === 4 ? [[0.56, 0.3]] : [[0.27, 0.3], [0.69, 0.22]]) P.push({ s, at: t * q.len, w: q.r * 0.94, h: q.r * 1.06, l, c: 0 }); if (s < 4) P.push({ s: -1, at: [q.k[0] * 0.98, q.k[1] + 0.13, q.k[2] + 0.14], w: 0.235, h: 0.33, l: 0.27, c: 0 }); });
    P.push({ s: -1, at: [0.14, 0.27, 0.86], w: 0.2, h: 0.2, l: 0.13, c: 1 });
    const g = plate(), o = this.hard = new T.InstancedMesh(g, toonMaterial(look, {}), P.length), e = this.edge = new T.InstancedMesh(g, lineMaterial(look.line, 0.09), P.length); e.instanceMatrix = o.instanceMatrix; P.forEach((q, i) => o.setColorAt(i, new T.Color(look.plates[q.c])));
    o.castShadow = true; o.frustumCulled = e.frustumCulled = false; this.o.add(o, e);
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
    this.plates?.forEach((q, n) => {
      const m = this.hard.instanceMatrix.array, o = 16 * n; let k = 1, r, p, i = 0, f;
      if (q.s < 0) { const x = q.at[0] * h.side, [, y, z] = q.at; for (let a = 0; a < 3; a++) { m[o + a] = M[a] * q.w; m[o + 4 + a] = M[3 + a] * q.h; m[o + 8 + a] = M[6 + a] * q.l; m[o + 12 + a] = P[a] + M[a] * x + M[3 + a] * y + M[6 + a] * z; } }
      else { f = F[q.s]; [p, r] = this.fit(q.s, q.at); k = mix(1, r, 0.9); i = 3 * Math.min(FINE, Math.round(p / f.L * FINE)); for (let a = 0; a < 3; a++) { m[o + a] = f.b[i + a] * q.w * k; m[o + 4 + a] = f.n[i + a] * q.h * k; m[o + 8 + a] = -f.t[i + a] * q.l; m[o + 12 + a] = f.p[i + a]; } }
      m[o + 15] = 1;
    });
    if (this.hard) this.hard.instanceMatrix.needsUpdate = true;
  }
  dispose() { this.g.dispose(); this.o.traverse(o => o.material?.dispose()); this.hard?.geometry.dispose(); this.hard?.dispose(); this.edge?.dispose(); }
}
function plate() {                                          // bent round a finger of radius 1: a rim, a slope, and a flat top with a crest
  const p = [], t = [], ring = [[0.86, -0.06], [0.8, 0.16], [0.5, 0.3]], n = 8; for (const [s, up] of ring) for (let i = 0; i < n; i++) { const a = (i + 0.5) / n * 2 * Math.PI, x = Math.cos(a) * s * 1.08, z = Math.sin(a) * s * 1.2; p.push(x, Math.sqrt(1 - x * x * 0.82) + up, z); } p.push(0, 1.34, 0);
  for (let r = 0; r < 3; r++) for (let i = 0; i < n; i++) { const a = r * n + i, b = r * n + (i + 1) % n; if (r < 2) t.push(a, a + n, b, b, a + n, b + n); else t.push(a, 3 * n, b); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setIndex(t); g.computeVertexNormals(); return g;
}
// what a look draws on its skin
function painted(look, s) {
  const { paint, nails } = look; if (!paint && !nails) return; if (nails) Object.assign(s.uniforms, { nailColor: NAILS.color, nailOn: NAILS.on });
  s.vertexShader = (paint ? 'attribute float info; attribute vec3 place; varying float vInfo; varying vec3 vPlace;\n' : '') + (nails ? 'attribute vec3 nail; varying vec3 vNail;\n' : '') + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n' + (paint ? ' vInfo = info; vPlace = place;' : '') + (nails ? ' vNail = nail;' : ''));
  s.fragmentShader = (paint ? 'varying float vInfo; varying vec3 vPlace;\n' : '') + (nails ? 'varying vec3 vNail; uniform vec3 nailColor; uniform float nailOn;\n' : '') + s.fragmentShader.replace('#include <color_fragment>', `#include <color_fragment>\n { vec3 c = diffuseColor.rgb; ${paint ? `vec3 p = vPlace; float t = vInfo; ${paint.replace('SKIN', new T.Color(look.skin).toArray().map(v => v.toFixed(4)).join())}` : ''}\n ${nails ? NAIL : ''}\n diffuseColor.rgb = c; }`);
}
// One tone for every facet, from a tinted shadow to the light, without the grey that real light leaves in between
function toonMaterial(look, more, skin = false) {
  const m = new T.MeshToonMaterial({ ...more }); m.flatShading = true; const v = look.toon.map(c => `vec3(${c.map(x => x.toFixed(3)).join()})`);
  m.onBeforeCompile = s => { if (skin) painted(look, s); s.fragmentShader = s.fragmentShader.replace('#include <gradientmap_pars_fragment>', `vec3 getGradientIrradiance(vec3 normal, vec3 lightDirection) { return mix(${v[0]}, ${v[1]}, smoothstep(.1, 1.06, dot(normal, lightDirection))); }`); };
  m.customProgramCacheKey = () => 'toon' + skin + v.join() + (skin && look.nails ? 'nails' : ''); return m;
}
// the line round it: the same shape a little fatter, seen from inside
function lineMaterial(color, w = 0.022) {
  const m = new T.MeshBasicMaterial({ color, side: T.BackSide, toneMapped: false });
  m.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <begin_vertex>', `vec3 transformed = position + normal * ${w.toFixed(3)};`); }; m.customProgramCacheKey = () => 'line' + w; return m;
}
function skinMaterial(look) {
  if (look.toon) return toonMaterial(look, { vertexColors: true }, true);
  const m = new T.MeshPhysicalMaterial({ vertexColors: true, ...look.material });             // thin rubber with light inside: it glows a little, and has the deepest colour where one looks along it
  m.onBeforeCompile = s => { painted(look, s); s.fragmentShader = s.fragmentShader.replace('#include <transmission_fragment>', `#include <transmission_fragment>
        { float rim = 1. - abs(dot(normal, normalize(vViewPosition))); totalDiffuse = totalDiffuse * mix(vec3(1.), diffuseColor.rgb * 1.1, rim * rim) + diffuseColor.rgb * (.2 + .25 * rim * rim); }`); };
  m.customProgramCacheKey = () => 'balloon' + (look.nails ? 'nails' : ''); return m;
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
    const s = this.cache[name] ??= sculpt(look); this.both = this.hands.hands.map(h => new HandMesh(h, look, s)); for (const h of this.both) this.o.add(h.o);
  }
  show(look) { if (look) this.wear(look); this.o.visible = !!look; this.scene.dirty = true; }
  nails(color) { NAILS.on.value = color ? 1 : 0; if (color) NAILS.color.value.set(color); this.scene.dirty = true; }          // '#rrggbb', or '' for none
  update() {
    if (!this.o.visible) return; for (const h of this.both) h.update(); this.scene.dirty = true;
    this.hands.hands.forEach((h, i) => {
      const o = this.marks[i], c = h.on, k = c ? c.name : ''; if (o.name !== k || !o.was) { o.name = k; o.was = true; o.geometry = this.outline[k] ??= c ? this.scene.ring(c, 0.07).geometry : new T.RingGeometry(0.15, 0.2, 32).rotateX(-Math.PI / 2); }
      o.visible = !!h.next; o.position.set(c ? wx(c.x) : h.cur[0], c ? 0.3 : 0.05, c ? (c.kind === 'fader' ? wz(faderY(this.scene.m.faders[c.fader])) : wz(c.y)) : h.cur[1]);
    });
  }
}
