// The desk under the R8, and what stands on it. The surfaces are painted once by the graphics card; the things are made of simple shapes, can be
// pushed about with the mouse, and listen: the coffee trembles, the plant nods, the cat waves in time. 1 unit is 16 mm, as on the panel.
import * as T from '../vendor/three/three.module.js';
import { INFO } from './machine.js';
import * as P from './panel.js';

export const FLOOR = -1.55, SIZE = [44, 33];                // the desk's height and the part of it that is painted
const NOISE = `
  float h1(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
  vec2 h2(vec2 p) { float n = h1(p); return vec2(n, h1(p + n + 7.1)); }
  float vn(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h1(i), h1(i + vec2(1, 0)), f.x), mix(h1(i + vec2(0, 1)), h1(i + vec2(1, 1)), f.x), f.y); }
  float fbm(vec2 p) { float a = .5, s = 0.; for (int i = 0; i < 6; i++) { s += a * vn(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p; a *= .5; } return s; }
  float line(float x, float every, float w) { float d = abs(fract(x / every + .5) - .5) * every; return 1. - smoothstep(w, w + .016, d); }`;
// each returns the colour (linear) and a height for the light to catch
const PAINT = {
  mat: `vec4 paint(vec2 p) {
    vec3 c = tone * (.94 + .1 * fbm(p * 9.)); float g = max(line(p.x, .625, .008), line(p.y, .625, .008)) * .30, b = max(line(p.x, 3.125, .016), line(p.y, 3.125, .016)) * .62;
    float d = max(line((p.x * .866 - p.y * .5) - 1.1, 60., .014), line((p.x * .707 + p.y * .707) + 2.4, 60., .014)) * .5; c = mix(c, lines, max(max(g, b), d));
    float cut = 0.; for (int i = 0; i < 9; i++) { float a = h1(vec2(i, 3)) * 3.1; vec2 o = (h2(vec2(i, 9)) - .5) * vec2(40, 30), q = mat2(cos(a), -sin(a), sin(a), cos(a)) * (p - o); cut = max(cut, (1. - smoothstep(.006, .022, abs(q.y + .03 * sin(q.x * .7)))) * (1. - smoothstep(1.5, 3.5, abs(q.x)))); }
    return vec4(c * (1. - .35 * cut), .5 + .2 * fbm(p * 60.) - .6 * cut); }`,
  walnut: `vec4 paint(vec2 p) { return wood(p, 4.2, vec3(.034, .0130, .0050), vec3(.165, .069, .027), 1.); }`,
  birch: `vec4 paint(vec2 p) { return wood(p * .8 + 40., 400., vec3(.46, .28, .13), vec3(.68, .50, .29), .45); }`,
  terrazzo: `vec4 paint(vec2 p) {
    vec3 c = vec3(.47, .445, .405) * (.93 + .12 * fbm(p * 14.)); float h = .5;
    for (int l = 0; l < 3; l++) {
      float s = l == 0 ? 1.5 : l == 1 ? 3.1 : 7.; vec2 q = p * s + float(l) * 31.7 + .25 * (vec2(vn(p * s * 2.), vn(p * s * 2. + 9.)) - .5), i = floor(q), f = fract(q), mg, mr; float md = 9.;
      for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { vec2 g = vec2(x, y), r = g + h2(i + g) - f; float d = dot(r, r); if (d < md) { md = d; mr = r; mg = g; } }
      float e = 9.; for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { vec2 g = mg + vec2(x, y), r = g + h2(i + g) - f; if (dot(mr - r, mr - r) > 1e-5) e = min(e, dot(.5 * (mr + r), normalize(r - mr))); }
      float n = h1(i + mg + 3.3), on = step(n, l == 0 ? .16 : l == 1 ? .24 : .34) * smoothstep(.07, .07 + .02 * s, e), k = h1(i + mg + 8.8);
      vec3 a = k < .22 ? vec3(.10, .105, .11) : k < .38 ? vec3(.40, .17, .11) : k < .5 ? vec3(.46, .32, .14) : k < .72 ? vec3(.24, .31, .25) : vec3(.74, .72, .68);
      c = mix(c, a * (.85 + .3 * vn(p * 30.)), on);
    }
    return vec4(c, h); }`,
  felt: `vec4 paint(vec2 p) {
    float f = 0., w = 0.; for (int i = 0; i < 7; i++) { float a = float(i) * .9 + .3; vec2 q = mat2(cos(a), -sin(a), sin(a), cos(a)) * p + float(i) * 13.; q.y += .25 * vn(q * vec2(1.2, 1.2)); float n = vn(q * vec2(3.2, 34.)); f += smoothstep(.55, .95, n); w += n; }
    float s = fbm(p * 1.3); vec3 c = mix(vec3(.105, .112, .122), vec3(.235, .243, .25), f / 3.2 * .8 + .25 * s); c = mix(c, vec3(.5, .5, .48), .35 * smoothstep(.9, .97, vn(p * vec2(23., 9.)) )); return vec4(c, w / 7.); }`,
};
const WOOD = `vec4 wood(vec2 p, float board, vec3 dark, vec3 light, float pores) {
    float id = floor(p.y / board), y = fract(p.y / board) * board, r = h1(vec2(id, 5.)); vec2 q = vec2(p.x + r * 90., p.y + r * 37.);
    float bend = fbm(vec2(q.x * .085, q.y * .34)) * 3.4 + .25 * fbm(q * vec2(.5, 2.)), v = q.y * .55 + bend, ring = fract(v * 2.1), late = smoothstep(.15, .95, ring) * (1. - smoothstep(.95, 1., ring));
    float fibre = fbm(vec2(q.x * .9, q.y * 34.)), fine = vn(vec2(q.x * 3., q.y * 120.)), pore = smoothstep(.74, .86, vn(vec2(q.x * 2.4, q.y * 74.))) * pores;
    float t = clamp(.62 - .5 * late + .62 * (fibre - .5) + .12 * (fine - .5) + .25 * (fbm(q * .22) - .5), 0., 1.); vec3 c = mix(dark, light, t) * (.86 + .28 * r);
    c *= 1. - .5 * pore; float seam = board < 100. ? smoothstep(.0, .03, y) * smoothstep(.0, .03, board - y) : 1.; return vec4(c * mix(.25, 1., seam), .5 + .18 * fibre - .3 * pore - .5 * (1. - seam)); }`;
export const SURFACES = {
  mat: { name: ['切割垫', 'Cutting mat'], rough: 0.72, bump: 0.25, chip: 'linear-gradient(#ffffff30 1px, #0000 1px) 0 0/8px 8px, linear-gradient(90deg, #ffffff30 1px, #0000 1px) 0 0/8px 8px, #2d5a48' },
  walnut: { name: ['胡桃木', 'Walnut'], rough: 0.66, bump: 0.5, chip: 'repeating-linear-gradient(3deg, #4a2c1c 0 3px, #6a4128 4px 7px, #55331f 8px 10px)' },
  birch: { name: ['桦木', 'Birch'], rough: 0.55, bump: 0.3, chip: 'repeating-linear-gradient(-3deg, #d9b98a 0 4px, #cda877 5px 6px, #dfc296 7px 11px)' },
  terrazzo: { name: ['水磨石', 'Terrazzo'], rough: 0.46, bump: 0, chip: 'radial-gradient(circle at 25% 30%, #3d3f40 0 3px, #0000 4px), radial-gradient(circle at 70% 25%, #b4664a 0 3px, #0000 4px), radial-gradient(circle at 60% 72%, #7f9480 0 4px, #0000 5px), radial-gradient(circle at 20% 78%, #c79a4c 0 2px, #0000 3px), #cfcac1' },
  felt: { name: ['灰毛毡', 'Grey felt'], rough: 1, bump: 1.2, chip: 'repeating-linear-gradient(45deg, #6b7074 0 1px, #7c8185 2px 3px), #74797d' },
};

const soft = (c, r = 0.5, o = {}) => new T.MeshPhysicalMaterial({ color: c, roughness: r, ...o }), lathe = (p, n = 48) => new T.LatheGeometry(p.map(q => new T.Vector2(...q)), n);
const part = (g, m, x = 0, y = 0, z = 0, to = null) => { const o = new T.Mesh(g, m); o.position.set(x, y, z); o.castShadow = o.receiveShadow = true; to?.add(o); return o; };
const draw = (w, h, f) => { const c = document.createElement('canvas'); c.width = w; c.height = h; f(c.getContext('2d'), w, h); const t = new T.CanvasTexture(c); t.colorSpace = T.SRGBColorSpace; t.anisotropy = 8; return t; };

// ---- the things. Each gives an object and what it does with the music: go(dt, { time, low = how loud, beat = 0..1 within a beat, play })
function coffee() {
  const o = new T.Group(), glaze = soft(0xf2ede2, 0.22, { clearcoat: 0.6, clearcoatRoughness: 0.15, side: T.DoubleSide }), R = 1.75;
  part(lathe([[0, 0], [2.35, 0], [2.4, 0.06], [2.4, 0.24], [2.32, 0.3], [0, 0.3]]), soft(0xb98b5e, 0.75), 0, 0, 0, o);                      // a cork coaster
  part(lathe([[0, 0.3], [1.05, 0.3], [1.12, 0.36], [1.5, 0.9], [R, 1.9], [R + 0.03, 3.0], [R - 0.02, 3.08], [R - 0.12, 3.02], [R - 0.14, 1.95], [1.36, 1.0], [0.9, 0.55], [0, 0.5]], 64), glaze, 0, 0, 0, o);
  part(new T.TorusGeometry(R - 0.005, 0.055, 10, 64).rotateX(Math.PI / 2), soft(0x2f4f86, 0.25), 0, 3.04, 0, o);
  const c = new T.CatmullRomCurve3([[1.62, 2.55, 0], [2.35, 2.6, 0], [2.65, 2.0, 0], [2.3, 1.35, 0], [1.5, 1.2, 0]].map(p => new T.Vector3(...p))); part(new T.TubeGeometry(c, 30, 0.17, 12), glaze, 0, 0, 0, o);
  const u = { time: { value: 0 }, amp: { value: 0 } }, m = soft(0xffffff, 0.16, { clearcoat: 0.5, map: draw(256, 256, (g, w) => {
    g.fillStyle = '#2a1409'; g.fillRect(0, 0, w, w); const a = g.createRadialGradient(128, 128, 60, 128, 128, 128); a.addColorStop(0, 'rgba(120,70,30,0)'); a.addColorStop(0.75, 'rgba(150,92,44,.55)'); a.addColorStop(1, 'rgba(196,138,78,.95)'); g.fillStyle = a; g.fillRect(0, 0, w, w);
    for (let i = 0; i < 260; i++) { const t = i * 2.4, r = 40 + (i * 37 % 84); g.fillStyle = `rgba(206,150,90,${0.05 + (i % 7) / 50})`; g.beginPath(); g.ellipse(128 + r * Math.cos(t), 128 + r * Math.sin(t), 5 + i % 9, 1.6 + i % 3, t + 1.5, 0, 7); g.fill(); } }) });
  m.onBeforeCompile = s => { Object.assign(s.uniforms, u); s.fragmentShader = 'uniform float time, amp;\n' + s.fragmentShader.replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\n { vec2 q = vMapUv - .5; float r = length(q) * 2.; normal = normalize(normal + (viewMatrix * vec4(normalize(q + 1e-4).x, 0., -normalize(q + 1e-4).y, 0.)).xyz * sin(r * 34. - time * 22.) * amp * (.25 + r)); }'); };
  const top = part(new T.CircleGeometry(R - 0.1, 48).rotateX(-Math.PI / 2), m, 0, 2.62, 0, o); top.castShadow = false;
  const su = { time: u.time }, steam = new T.ShaderMaterial({ uniforms: su, transparent: true, depthWrite: false, side: T.DoubleSide, toneMapped: false, vertexShader: 'varying vec2 v; void main() { v = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }',
    fragmentShader: `uniform float time; varying vec2 v; ${NOISE} void main() { vec2 q = v; q.x += .16 * (vn(vec2(q.y * 2.6 - time * .35, time * .12)) - .5) * (1. + 2. * q.y); float a = smoothstep(.45, .85, fbm(vec2(q.x * 4.2, q.y * 2.1 - time * .28))) * smoothstep(.0, .25, v.y) * (1. - smoothstep(.35, 1., v.y)) * (1. - smoothstep(.18, .5, abs(v.x - .5))); gl_FragColor = vec4(vec3(.95), a * .34); }` });
  for (const a of [0.3, 1.4]) { const s = new T.Mesh(new T.PlaneGeometry(3.2, 4.6), steam); s.position.y = 4.8; s.rotation.y = a; s.renderOrder = 3; o.add(s); }
  return { o, r: 2.5, go(dt, e) { u.time.value = e.time; u.amp.value += (Math.min(0.16, e.low * 0.22) + 0.006 - u.amp.value) * Math.min(1, dt * (e.low * 0.22 > u.amp.value ? 30 : 3)); } };
}
function plant() {                                          // a small Pilea: round leaves on thin stalks
  const o = new T.Group(); part(lathe([[0, 0], [1.2, 0], [1.28, 0.06], [1.62, 2.1], [1.78, 2.14], [1.8, 2.7], [1.7, 2.76], [1.55, 2.7], [1.5, 2.3], [0, 2.3]], 56), soft(0xb4603c, 0.85), 0, 0, 0, o);
  const soil = new T.CircleGeometry(1.52, 30, 0, 2 * Math.PI).rotateX(-Math.PI / 2); part(soil, soft(0x2a1d15, 1), 0, 2.42, 0, o);
  const leaf = new T.SphereGeometry(1, 26, 8, 0, 2 * Math.PI, 0, 0.62), p = leaf.attributes.position; for (let i = 0; i < p.count; i++) { const x = p.getX(i), z = p.getZ(i), r = Math.hypot(x, z) / Math.sin(0.62), a = Math.atan2(z, x); p.setXYZ(i, x / Math.sin(0.62), -0.16 * r * r + 0.02 * Math.sin(a * 5) * r * r + 0.03, z / Math.sin(0.62)); } leaf.computeVertexNormals();
  const green = draw(128, 128, (g) => { const a = g.createLinearGradient(0, 0, 0, 128); a.addColorStop(0, '#9dbb7a'); a.addColorStop(0.1, '#5b8552'); a.addColorStop(1, '#446f45'); g.fillStyle = a; g.fillRect(0, 0, 128, 128); }), mats = [0xffffff, 0xdfe8cf, 0xc2d2b8].map(c => soft(c, 0.42, { map: green, side: T.DoubleSide, clearcoat: 0.25 })), stalk = soft(0x7c8a4a, 0.6), stems = [];
  for (let i = 0; i < 34; i++) {
    const k = i / 34, a = i * 2.39996, out = 0.5 + 2.3 * Math.sqrt(k) * (0.85 + 0.3 * ((i * 7) % 5) / 5), up = 3.3 - 2.5 * k * k + 0.25 * ((i * 3) % 4), g = new T.Group(); g.position.set(0.25 * Math.cos(a), 2.4, 0.25 * Math.sin(a)); g.rotation.y = -a; o.add(g); const tilt = new T.Group(); g.add(tilt);
    const c = new T.QuadraticBezierCurve3(new T.Vector3(), new T.Vector3(out * 0.25, up * 0.85, 0), new T.Vector3(out, up * 0.86, 0)); part(new T.TubeGeometry(c, 10, 0.045, 5), stalk, 0, 0, 0, tilt); const l = part(leaf, mats[i % 3], out, up * 0.86 + 0.02, 0, tilt), s = 0.34 + 0.3 * (1 - Math.abs(k - 0.5)) + 0.06 * (i % 3); l.scale.set(s, s, s); l.rotation.set(0.12 * ((i % 3) - 1), 0, -0.15 - 0.75 * k); stems.push({ t: tilt, l, w: 0.6 + 0.5 * k, ph: i * 1.7, r: l.rotation.z });
  }
  let nod = 0, v = 0; return { o, r: 2.2, go(dt, e) { v += ((e.low * 0.5 - nod) * 220 - 9 * v) * dt; nod += v * dt; for (const s of stems) { s.t.rotation.z = -nod * 0.22 * s.w + 0.012 * Math.sin(e.time * 1.1 + s.ph); s.t.rotation.x = nod * 0.1 * Math.sin(s.ph) + 0.01 * Math.sin(e.time * 0.8 + s.ph * 2); s.l.rotation.z = s.r - nod * 0.35 * s.w; } } };
}
function cat() {                                            // it waves once a beat, as long as something plays
  const o = new T.Group(), white = soft(0xf5f1e6, 0.28, { clearcoat: 0.7, clearcoatRoughness: 0.12 }), red = soft(0xb3202a, 0.5), gold = soft(0xe8b23a, 0.35, { metalness: 0.35 }), pink = soft(0xe89a94, 0.6), black = soft(0x1b1b1b, 0.4);
  part(lathe([[0, 0], [1.75, 0], [1.95, 0.14], [1.95, 0.34], [1.75, 0.5], [0, 0.5]]), red, 0, 0, 0, o); const body = new T.Group(); body.position.y = 0.42; o.add(body);
  part(lathe([[0, 0], [1.2, 0], [1.46, 0.3], [1.5, 0.8], [1.25, 1.6], [0.95, 2.2], [0.8, 2.6], [0, 2.7]]), white, 0, 0, 0, body); for (const s of [-1, 1]) { const f = part(new T.SphereGeometry(0.5, 24, 16), white, 0.72 * s, 0.2, 1.05, body); f.scale.set(0.95, 0.6, 1.25); }
  const face = draw(1024, 512, (g) => {                      // the sphere's texture, its middle in front
    g.fillStyle = '#f5f1e6'; g.fillRect(0, 0, 1024, 512); const X = 256, Y = 262; g.lineCap = 'round'; g.strokeStyle = '#1b1b1b'; g.lineWidth = 9; for (const s of [-1, 1]) { g.beginPath(); g.arc(X + 56 * s, Y - 4, 25, Math.PI * 1.1, Math.PI * 1.9); g.stroke(); }
    g.lineWidth = 5; g.beginPath(); g.arc(X - 13, Y + 34, 14, 0.1, 2.7); g.stroke(); g.beginPath(); g.arc(X + 13, Y + 34, 14, 0.45, 3.05); g.stroke(); g.fillStyle = '#d7605c'; g.beginPath(); g.ellipse(X, Y + 24, 11, 8, 0, 0, 7); g.fill(); g.fillStyle = 'rgba(226,110,104,.45)'; for (const s of [-1, 1]) { g.beginPath(); g.ellipse(X + 92 * s, Y + 30, 24, 14, 0, 0, 7); g.fill(); }
    g.lineWidth = 4; for (const s of [-1, 1]) for (const d of [-1, 0, 1]) { g.beginPath(); g.moveTo(X + 92 * s, Y + 22 + 13 * d); g.lineTo(X + 146 * s, Y + 16 + 22 * d); g.stroke(); } });
  const head = new T.Group(); head.position.set(0, 3.35, 0.1); head.rotation.x = -0.5; body.add(head); const h = part(new T.SphereGeometry(1.32, 48, 32), soft(0xffffff, 0.28, { map: face, clearcoat: 0.7, clearcoatRoughness: 0.12 }), 0, 0, 0, head); h.scale.set(1.12, 0.92, 1); for (const s of [-1, 1]) { const e = part(new T.ConeGeometry(0.55, 0.85, 24), white, 0.78 * s, 1.08, -0.1, head); e.rotation.z = -0.4 * s; const i = part(new T.ConeGeometry(0.36, 0.6, 20), pink, 0.76 * s, 1.06, 0.14, head); i.rotation.z = -0.4 * s; }
  part(new T.TorusGeometry(0.92, 0.12, 12, 40).rotateX(Math.PI / 2 + 0.12), red, 0, 2.5, 0.05, body); part(new T.SphereGeometry(0.24, 20, 14), gold, 0, 2.32, 1.02, body);
  const coin = part(lathe([[0, 0], [0.66, 0], [0.7, 0.05], [0.66, 0.1], [0, 0.1]]), gold, -0.25, 1.2, 1.5, body); coin.rotation.x = 1.15; coin.scale.z = 1.45; const mark = new T.Mesh(new T.PlaneGeometry(0.8, 1.2), new T.MeshBasicMaterial({ transparent: true, map: draw(128, 192, g => { g.fillStyle = '#5b3c05'; g.font = '700 74px "PingFang SC", "Hiragino Sans", "Noto Sans SC", sans-serif'; g.textAlign = 'center'; g.fillText('大', 64, 84); g.fillText('吉', 64, 168); }) })); mark.position.y = 0.11; mark.rotation.x = -Math.PI / 2; mark.scale.y = 0.72; coin.add(mark);
  const holds = part(new T.CapsuleGeometry(0.3, 0.7, 8, 16), white, -0.95, 1.55, 0.85, body); holds.rotation.set(1.0, 0, 0.5); const arm = new T.Group(); arm.position.set(1.12, 2.0, 0.15); body.add(arm); part(new T.CapsuleGeometry(0.31, 1.5, 8, 16), white, 0.12, 0.85, 0, arm); const paw = part(new T.SphereGeometry(0.4, 24, 16), white, 0.14, 1.85, 0.1, arm); paw.scale.set(1, 0.95, 1.1); for (const s of [-1, 0, 1]) part(new T.SphereGeometry(0.1, 10, 8), pink, 0.14 + 0.17 * s, 1.98 - 0.05 * Math.abs(s), 0.46, arm);
  const tail = new T.CatmullRomCurve3([[0, 0.5, -1.3], [0.7, 0.7, -1.75], [1.2, 1.3, -1.6]].map(p => new T.Vector3(...p))); part(new T.TubeGeometry(tail, 14, 0.24, 12), white, 0, 0, 0, body); part(new T.SphereGeometry(0.24, 14, 10), black, 1.2, 1.3, -1.6, body);
  let swing = 0; o.rotation.y = 0.7; return { o, r: 2.1, go(dt, e) { const to = e.play ? 0.5 + 0.5 * Math.cos(2 * Math.PI * e.beat) : 0; swing += (to - swing) * Math.min(1, dt * (e.play ? 22 : 4)); arm.rotation.x = 0.12 + 0.95 * swing; head.rotation.z = 0.05 * Math.sin(Math.PI * 2 * e.beat / 2) * (e.play ? 1 : 0); } };
}
function card() {                                           // the one that everything lives on
  const o = new T.Group(), s = new T.Shape(); s.moveTo(-0.75, -1); s.lineTo(0.75, -1); s.lineTo(0.75, 0.72); s.lineTo(0.47, 1); s.lineTo(-0.75, 1); s.closePath(); const g = new T.ExtrudeGeometry(s, { depth: 0.09, bevelSize: 0.02, bevelThickness: 0.02, bevelSegments: 2 }); g.rotateX(-Math.PI / 2); part(g, soft(0x1d3f78, 0.5), 0, 0.02, 0, o);
  const l = part(new T.PlaneGeometry(1.2, 1.25).rotateX(-Math.PI / 2), soft(0xffffff, 0.8, { map: draw(240, 250, g => { g.fillStyle = '#efe6c4'; g.fillRect(0, 0, 240, 250); g.fillStyle = '#23211a'; g.textAlign = 'center'; g.font = 'italic 800 52px "Avenir Next Condensed", "Arial Narrow", sans-serif'; g.fillText('R8DRUM', 120, 92); g.font = '600 30px "Avenir Next Condensed", "Arial Narrow", sans-serif'; g.fillText('P01 – P99', 120, 150); g.fillText('SD 2 GB', 120, 200); }) }), 0, 0.145, 0.22, o); l.castShadow = false;
  o.rotation.y = 0.5; return { o, r: 1.3, go() { } };
}
export const THINGS = { coffee: { name: ['咖啡', 'Coffee'], make: coffee, size: 0.68, at: [10.9, 2.6] }, plant: { name: ['盆栽', 'Plant'], make: plant, size: 0.66, at: [11.1, -2.6] }, cat: { name: ['招财猫', 'Lucky cat'], make: cat, size: 0.74, at: [-10.9, -1.2] }, card: { name: ['SD 卡', 'SD card'], make: card, size: 1, at: [-10.6, 3.6] } };

export class Decor {
  constructor(scene, machine) {
    this.s = scene; this.m = machine; this.time = 0; this.low = 0; this.beat = 0; this.wait = 0; this.things = {}; this.still = matchMedia('(prefers-reduced-motion: reduce)').matches; this.store = { surface: 'mat', on: { coffee: 1, plant: 1, cat: 1, card: 0 }, at: {} };
    try { const s = JSON.parse(localStorage.getItem('desk')); if (s) { Object.assign(this.store, s); this.store.on = { ...s.on }; } } catch { /* as new */ }
    this.mat = new T.MeshStandardMaterial({ color: 0xffffff }); this.plane = new T.Mesh(new T.PlaneGeometry(...SIZE).rotateX(-Math.PI / 2), this.mat); this.plane.position.y = FLOOR; this.plane.receiveShadow = true; scene.s.add(this.plane); this.painted = {};
    this.dark = matchMedia('(prefers-color-scheme: dark)'); this.dark.addEventListener('change', () => { delete this.painted.mat; if (this.store.surface === 'mat') this.surface('mat'); });
    this.surface(SURFACES[this.store.surface] ? this.store.surface : 'mat'); for (const k in THINGS) if (this.store.on[k]) this.put(k, true); this.cables(); this.drag();
  }
  save() { try { localStorage.setItem('desk', JSON.stringify(this.store)); } catch { /* private window */ } }
  surface(name) {
    const r = this.s.r, s = SURFACES[name], big = Math.min(4096, r.capabilities.maxTextureSize, innerWidth < 800 ? 2048 : 4096); this.store.surface = name;
    const p = this.painted[name] ??= [0, 1].map(height => {
      const rt = new T.WebGLRenderTarget(big >> height, (big * 3 / 4) >> height, { generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter, colorSpace: height ? T.NoColorSpace : T.SRGBColorSpace, depthBuffer: false, anisotropy: r.capabilities.getMaxAnisotropy() });
      const m = new T.ShaderMaterial({ toneMapped: false, depthTest: false, uniforms: { tone: { value: new T.Color(this.dark.matches ? 0x2a5444 : 0x4b8069) }, lines: { value: new T.Color(this.dark.matches ? 0x8fb8a4 : 0xcfe3d6) } }, vertexShader: 'varying vec2 v; void main() { v = uv; gl_Position = vec4(position.xy, 0., 1.); }',
        fragmentShader: `uniform vec3 tone, lines; varying vec2 v; ${NOISE} ${WOOD} ${PAINT[name]} void main() { vec4 c = paint((v - .5) * vec2(${SIZE.map(x => x.toFixed(1))})); gl_FragColor = ${height ? 'vec4(vec3(c.a), 1.)' : 'vec4(c.rgb, 1.)'}; }` });
      const q = new T.Mesh(new T.PlaneGeometry(2, 2), m); q.frustumCulled = false; const sc = new T.Scene(); sc.add(q); const was = r.getRenderTarget(); r.setRenderTarget(rt); r.render(sc, new T.Camera()); r.setRenderTarget(was); m.dispose(); q.geometry.dispose(); return rt.texture;
    });
    const m = this.mat; m.map = p[0]; m.bumpMap = s.bump ? p[1] : null; m.bumpScale = s.bump * 2; m.roughness = s.rough; m.needsUpdate = true; this.s.dirty = true; this.save();
  }
  put(name, on) {
    this.store.on[name] = on ? 1 : 0; let t = this.things[name];
    if (on && !t) { t = this.things[name] = THINGS[name].make(); t.name = name; t.o.scale.setScalar(THINGS[name].size); t.r *= THINGS[name].size; this.s.s.add(t.o); t.o.traverse(o => { o.thing = t; }); }
    if (!on) delete this.store.at[name]; else t.o.position.set(...(this.store.at[name] || THINGS[name].at).flatMap((v, i) => i ? [FLOOR, v] : [v]));            // put away and fetched again: where it was at first
    if (t) t.o.visible = !!on; this.s.dirty = true; this.save();
  }
  cables() {                                                // out of the jacks at the back and away
    const m = soft(0x151517, 0.55), tube = (p, r, mat = m) => part(new T.TubeGeometry(new T.CatmullRomCurve3(p.map(q => new T.Vector3(...q))), 60, r, 10), mat, 0, 0, 0, this.s.s), y = FLOOR + 0.14, plug = soft(0x8d9196, 0.3, { metalness: 0.8 });
    for (const [x, d, e] of [[-1.35, -0.5, -2.2], [-0.35, 0.2, -1.5]]) { part(new T.CylinderGeometry(0.2, 0.2, 0.9, 20).rotateX(Math.PI / 2), plug, x, -0.7, -5.55, this.s.s); part(new T.CylinderGeometry(0.24, 0.16, 0.8, 20).rotateX(-Math.PI / 2), m, x, -0.7, -6.3, this.s.s); tube([[x, -0.7, -6.4], [x + 0.1 * d, -0.75, -7.1], [x + d, y, -8.4], [x + e * 0.6, y, -10.5], [x + e, y, -14]], 0.13); }
    tube([[4.9, -0.8, -5.2], [4.95, -0.9, -6.1], [5.4, y, -7.4], [6.6, y, -8.8], [6.0, y, -10.4], [7.2, y, -14]], 0.1);
  }
  // ---- pushed about with the mouse; not onto the R8
  hit(e) { const b = this.s.el.getBoundingClientRect(), v = new T.Vector2((e.clientX - b.left) / b.width * 2 - 1, 1 - (e.clientY - b.top) / b.height * 2), r = this.s.ray; r.setFromCamera(v, this.s.cam); const h = r.intersectObjects(Object.values(this.things).filter(t => t.o.visible).map(t => t.o), true)[0]; return h ? h.object.thing : null; }
  ground(e) { const [x, z] = this.s.pick(e.clientX, e.clientY, FLOOR); return [P.wx(x), P.wz(z)]; }
  free(t, x, z) {
    const B = P.BODY, l = P.wx(B.x) - t.r, r = P.wx(B.x + B.w) + t.r, a = P.wz(B.y) - t.r, b = P.wz(B.y + B.h) + t.r; x = Math.max(-18, Math.min(18, x)); z = Math.max(-11, Math.min(7.5, z));
    if (x > l && x < r && z > a && z < b) { const el = this.s.el.getBoundingClientRect(), [, back] = this.ground({ clientX: el.left + el.width / 2, clientY: el.top }), [, front] = this.ground({ clientX: el.left + el.width / 2, clientY: el.bottom }), d = [x - l, r - x, a - t.r * 0.3 < back ? 99 : z - a, b + t.r * 0.3 > front ? 99 : b - z], k = d.indexOf(Math.min(...d));          // the nearest side, if one can see it there
      if (k === 0) x = l; else if (k === 1) x = r; else if (k === 2) z = a; else z = b; }
    return [x, z];
  }
  drag() {
    const el = this.s.el; let t = null, off = [0, 0];
    const over = e => { const [x, y] = this.s.pick(e.clientX, e.clientY); return P.at(x, y, 5) ? null : this.hit(e); };
    el.addEventListener('pointerdown', e => { t = over(e); if (!t) return; const [x, z] = this.ground(e); off = [t.o.position.x - x, t.o.position.z - z]; el.setPointerCapture(e.pointerId); el.style.cursor = 'grabbing'; });
    el.addEventListener('pointermove', e => { if (!t) { if (!e.buttons && over(e)) el.style.cursor = 'grab'; return; } const [x, z] = this.ground(e), [a, b] = this.free(t, x + off[0], z + off[1]); t.o.position.x = a; t.o.position.z = b; el.style.cursor = 'grabbing'; this.s.dirty = true; });
    for (const n of ['pointerup', 'pointercancel']) el.addEventListener(n, () => { if (!t) return; this.store.at[t.name] = [t.o.position.x, t.o.position.z].map(v => Math.round(v * 100) / 100); t = null; el.style.cursor = 'default'; this.save(); });
  }
  frame(dt) {
    if (this.still) return; const i = this.m.state.info, play = this.m.on && i[INFO.PLAYING] > 0, l = Math.max(...this.m.state.level); this.time += dt; this.low = Math.max(l * (play || l > 0.02 ? 1 : 0), this.low * Math.exp(-dt * 9));
    if (play) { this.beat += dt * i[INFO.BPM10] / 600; const p = i[INFO.POS] / 4, d = p - Math.floor(p) - (this.beat - Math.floor(this.beat)), e = d - Math.round(d); if (i[INFO.POS] >= 0 && Math.abs(e) > 0.26) this.beat += e; }          // the panel says which step it is, the clock what lies between
    this.wait += dt; if (!this.s.dirty && this.wait < 1 / 31) return; const e = { time: this.time, low: this.low, beat: this.beat, play }; let any = false; for (const t of Object.values(this.things)) if (t.o.visible) { t.go(this.wait, e); any = true; } this.wait = 0; if (any) this.s.dirty = true;
  }
}
