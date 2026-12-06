// The desk under the R8, and what stands on it. The surfaces are painted once by the graphics card; the things are made of simple shapes, can be
// pushed about with the mouse, and listen: the coffee trembles, the plant nods, the cat waves in time, the lights run with the steps. The black cat comes
// and goes on its own (js/tuxedo.js). 1 unit is 16 mm, as on the panel.
import * as T from '../vendor/three/three.module.js';
import { INFO } from './machine.js';
import * as P from './panel.js';
import { tuxedo } from './tuxedo.js';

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
const KNIT = `vec4 paint(vec2 p) {                          // a Norwegian sweater: stitches of two strands, eight-petalled stars between rows
    vec2 q = p / vec2(.24, .2); float col = floor(q.x), u = abs(fract(q.x) - .5) * 2., v = q.y - .62 * u, row = floor(v), f = fract(v);
    float c = mod(col + 11., 23.) - 11., r = mod(row + 13., 27.) - 13., a = max(abs(c), abs(r)), b = min(abs(c), abs(r)), m = abs(r);
    float on = step(.5, b) * step(.5, a - b) * step(a - b, 4.5) * step(b, 4.5); on = max(on, step(11.5 - abs(c) + m, 2.6)); on = max(on, step(11.5, m) * step(m, 12.5)); on = max(on, step(10.5, m) * step(m, 11.5) * mod(col, 2.));
    float h = sqrt(max(0., 1. - pow(abs(f * 2. - 1.), 2.2))) * smoothstep(0., .16, u) * smoothstep(0., .12, 1. - u), wool = fbm(vec2(q.x * 3. + v * 2., v * 9.));
    vec3 k = mix(m > 12.5 ? vec3(.030, .105, .055) : vec3(.36, .018, .026), vec3(.74, .69, .59), on); return vec4(k * (.30 + .75 * h) * (.78 + .44 * wool), .15 + .7 * h + .15 * wool); }`;
export const SURFACES = {
  mat: { name: ['切割垫', 'Cutting mat'], rough: 0.72, bump: 0.25, chip: 'linear-gradient(#ffffff30 1px, #0000 1px) 0 0/8px 8px, linear-gradient(90deg, #ffffff30 1px, #0000 1px) 0 0/8px 8px, #2d5a48' },
  walnut: { name: ['胡桃木', 'Walnut'], rough: 0.66, bump: 0.5, chip: 'repeating-linear-gradient(3deg, #4a2c1c 0 3px, #6a4128 4px 7px, #55331f 8px 10px)' },
  birch: { name: ['桦木', 'Birch'], rough: 0.55, bump: 0.3, chip: 'repeating-linear-gradient(-3deg, #d9b98a 0 4px, #cda877 5px 6px, #dfc296 7px 11px)' },
  terrazzo: { name: ['水磨石', 'Terrazzo'], rough: 0.46, bump: 0, chip: 'radial-gradient(circle at 25% 30%, #3d3f40 0 3px, #0000 4px), radial-gradient(circle at 70% 25%, #b4664a 0 3px, #0000 4px), radial-gradient(circle at 60% 72%, #7f9480 0 4px, #0000 5px), radial-gradient(circle at 20% 78%, #c79a4c 0 2px, #0000 3px), #cfcac1' },
  knit: { name: ['圣诞毛衣', 'Sweater'], rough: 1, bump: 1.6, chip: 'radial-gradient(circle at 50% 50%, #efe4cf 0 5px, #0000 6px) 0 0/21px 22px, repeating-linear-gradient(45deg, #a51d25 0 2px, #8d161e 2px 4px)' },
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
  const coin = part(lathe([[0, 0], [0.8, 0], [0.85, 0.05], [0.8, 0.1], [0, 0.1]], 32), gold, -0.22, 1.25, 1.55, body); coin.rotation.x = 1.15; coin.scale.z = 1.3;          // 恭喜發財 on the coin it holds, in two rows
  const mark = new T.Mesh(new T.PlaneGeometry(1.2, 1.2), new T.MeshBasicMaterial({ transparent: true, map: draw(256, 256, g => { g.fillStyle = '#6a3d02'; g.font = '900 116px "Songti TC", "PingFang TC", "Microsoft JhengHei", "Noto Serif CJK TC", "Noto Sans CJK TC", serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.strokeStyle = g.fillStyle; g.lineWidth = 5; g.lineJoin = 'round'; [...'恭喜發財'].forEach((c, i) => { const x = 70 + 116 * (i % 2), y = 72 + 114 * (i >> 1); g.fillText(c, x, y); g.strokeText(c, x, y); }); }) })); mark.position.y = 0.11; mark.rotation.x = -Math.PI / 2; mark.scale.y = 1.25 / 1.3; coin.add(mark);
  const holds = part(new T.CapsuleGeometry(0.3, 0.7, 8, 16), white, -0.95, 1.55, 0.85, body); holds.rotation.set(1.0, 0, 0.5); const arm = new T.Group(); arm.position.set(1.12, 2.0, 0.15); body.add(arm); part(new T.CapsuleGeometry(0.31, 1.5, 8, 16), white, 0.12, 0.85, 0, arm); const paw = part(new T.SphereGeometry(0.4, 24, 16), white, 0.14, 1.85, 0.1, arm); paw.scale.set(1, 0.95, 1.1); for (const s of [-1, 0, 1]) part(new T.SphereGeometry(0.1, 10, 8), pink, 0.14 + 0.17 * s, 1.98 - 0.05 * Math.abs(s), 0.46, arm);
  const tail = new T.CatmullRomCurve3([[0, 0.5, -1.3], [0.7, 0.7, -1.75], [1.2, 1.3, -1.6]].map(p => new T.Vector3(...p))); part(new T.TubeGeometry(tail, 14, 0.24, 12), white, 0, 0, 0, body); part(new T.SphereGeometry(0.24, 14, 10), black, 1.2, 1.3, -1.6, body);
  let swing = 0; o.rotation.y = 0.7; return { o, r: 2.1, go(dt, e) { const to = e.play ? 0.5 + 0.5 * Math.cos(2 * Math.PI * e.beat) : 0; swing += (to - swing) * Math.min(1, dt * (e.play ? 22 : 4)); arm.rotation.x = 0.12 + 0.95 * swing; head.rotation.z = 0.05 * Math.sin(Math.PI * 2 * e.beat / 2) * (e.play ? 1 : 0); } };
}
// ---- Christmas
const FAIRY = [0xff4436, 0xffc12e, 0x35d06a, 0x3f8cff, 0xff6fc0];
const halo = draw(64, 64, g => { const a = g.createRadialGradient(32, 32, 0, 32, 32, 32); a.addColorStop(0, '#fff'); a.addColorStop(0.16, '#e8e8e8'); a.addColorStop(0.34, '#9a9a9a'); a.addColorStop(0.62, '#4c4c4c'); a.addColorStop(1, '#000'); g.fillStyle = a; g.fillRect(0, 0, 64, 64); });
function bulbs(at, r, to) {                                 // many little lamps in two drawings: set(i, how bright). The size of their glow is 12 r, as the camera's narrow angle makes points smaller
  const base = at.map((_, i) => new T.Color(FAIRY[i % 5])), c = new T.Color(), m = new T.InstancedMesh(new T.SphereGeometry(r, 10, 8), new T.MeshBasicMaterial({ toneMapped: false }), at.length), M = new T.Matrix4(), g = new T.BufferGeometry(), col = new Float32Array(3 * at.length); at.forEach((p, i) => { m.setMatrixAt(i, M.makeScale(1, 1.3, 1).setPosition(...p)); m.setColorAt(i, base[i]); });
  g.setAttribute('position', new T.Float32BufferAttribute(at.flat(), 3)); g.setAttribute('color', new T.BufferAttribute(col, 3)); const p = new T.Points(g, new T.PointsMaterial({ size: r * 52, map: halo, vertexColors: true, transparent: true, depthWrite: false, blending: T.AdditiveBlending, toneMapped: false })); p.raycast = () => { }; p.renderOrder = 4; m.frustumCulled = p.frustumCulled = false; to.add(m, p);
  return { n: at.length, set(i, k) { m.setColorAt(i, c.copy(base[i]).multiplyScalar(0.3 + 0.8 * k)); col.set([base[i].r * k, base[i].g * k, base[i].b * k], 3 * i); }, done() { m.instanceColor.needsUpdate = g.attributes.color.needsUpdate = true; } };
}
const twinkle = (i, t) => 0.35 + 0.4 * Math.sin(t * 1.3 + i * 2.4) ** 2;
function tree() {                                           // paper-like tiers with snow on their tips; its lights run on with every step, the star beats
  const o = new T.Group(), top = new T.Group(); part(lathe([[0, 0], [1.0, 0], [1.2, 1.0], [1.28, 1.02], [1.28, 1.25], [0, 1.25]], 8), new T.MeshStandardMaterial({ color: 0xb3202a, roughness: 0.7, flatShading: true }), 0, 0, 0, o); part(new T.CylinderGeometry(0.28, 0.36, 1.4, 7), soft(0x5a3a22, 0.9), 0, 1.5, 0, o); top.position.y = 1.5; o.add(top);
  const fir = new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.85, flatShading: true }), lamps = [], balls = [], dark = new T.Color(0x14502f), light = new T.Color(0x2f8a4c), snow = new T.Color(0xf3f8f6);
  for (let k = 0; k < 5; k++) {
    const n = 11 - k, R = 2.45 - 0.46 * k, y = 0.1 + 0.82 * k, H = 1.5 - 0.08 * k, p = [], c = [], rim = i => { const a = (i / 2 + k * 0.37) / n * 2 * Math.PI, tip = !(i & 1), r = R * (tip ? 1 + 0.06 * Math.sin(i * 5 + k) : 0.74); return [r * Math.cos(a), y + (tip ? -0.12 : 0.16), r * Math.sin(a)]; }, inner = i => { const q = rim(i); return [q[0] * 0.62, y + 0.45, q[2] * 0.62]; };
    const tri = (A, B, C, a, b, d) => { p.push(...A, ...B, ...C); for (const q of [a, b, d]) c.push(q.r, q.g, q.b); }, apex = [0, y + H, 0];
    for (let i = 0; i < 2 * n; i++) { const a = rim(i), b = rim(i + 1), ia = inner(i), ib = inner(i + 1), tint = (i & 1) ? dark : light, A = i & 1 ? light : snow, B = i & 1 ? snow : light; tri(apex, ib, ia, tint, tint, tint); tri(ia, ib, a, tint, tint, A); tri(a, ib, b, A, tint, B); if (!(i & 1)) (i / 2 % 2 ? balls : lamps).push([a[0] * 0.93, a[1] + 0.02 - (i / 2 % 2 ? 0.16 : -0.1), a[2] * 0.93]); }
    const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setAttribute('color', new T.Float32BufferAttribute(c, 3)); g.computeVertexNormals(); fir.side = T.DoubleSide; part(g, fir, 0, 0, 0, top);
  }
  const ball = new T.InstancedMesh(new T.IcosahedronGeometry(0.2, 1), new T.MeshStandardMaterial({ metalness: 0.6, roughness: 0.25 }), balls.length), M = new T.Matrix4(); balls.forEach((p, i) => { ball.setMatrixAt(i, M.makeTranslation(...p)); ball.setColorAt(i, new T.Color([0xd3202c, 0xf0b93a, 0xe9e6df][i % 3])); }); ball.castShadow = true; top.add(ball); const L = bulbs(lamps, 0.12, top);
  const s = new T.Shape(); for (let i = 0; i < 10; i++) { const a = i * Math.PI / 5, r = i & 1 ? 0.3 : 0.72; s[i ? 'lineTo' : 'moveTo'](r * Math.sin(a), r * Math.cos(a)); } s.closePath(); const sg = new T.ExtrudeGeometry(s, { depth: 0.02, bevelSize: 0.22, bevelThickness: 0.2, bevelOffset: -0.22, bevelSegments: 1 }); sg.translate(0, 0, -0.01); const star = part(sg, new T.MeshStandardMaterial({ color: 0xffcb45, metalness: 0.4, roughness: 0.35, emissive: 0xff9d1e, emissiveIntensity: 0.5, flatShading: true }), 0, 5.15, 0, top); star.rotation.x = -0.95;
  let nod = 0, v = 0; return { o, r: 2.4, go(dt, e) { const step = Math.floor(e.beat * 4), k = Math.exp(-5 * (e.beat * 4 - step)); for (let i = 0; i < L.n; i++) L.set(i, e.play ? ((i - step) % 4 + 4) % 4 === 0 ? 0.4 + 0.6 * k : 0.1 : twinkle(i, e.time)); L.done(); v += ((e.low * 0.5 - nod) * 200 - 8 * v) * dt; nod += v * dt; top.rotation.z = nod * 0.07 * Math.sin(Math.PI * e.beat); top.scale.y = 1 - 0.05 * nod; star.rotation.z = 0.15 * Math.sin(e.time * 0.7); star.scale.setScalar(1 + 0.5 * nod); star.material.emissiveIntensity = 0.45 + 1.2 * e.low; } };
}
function gifts() {                                          // three boxes whose lids jump with the kick, and a candy cane
  const o = new T.Group(), lids = [], paper = (a, f) => soft(0xffffff, 0.6, { map: Object.assign(draw(128, 128, g => { g.fillStyle = a; g.fillRect(0, 0, 128, 128); f(g); }), {}) }), dots = c => g => { g.fillStyle = c; for (const [x, y] of [[32, 32], [96, 96]]) { g.beginPath(); g.arc(x, y, 11, 0, 7); g.fill(); } }, bars = c => g => { g.fillStyle = c; for (let i = 0; i < 4; i++) g.fillRect(i * 32, 0, 12, 128); }, plain = () => { };
  const box = (w, h, d, m, rib, x, z, a) => {
    const b = new T.Group(), lid = new T.Group(); b.position.set(x, 0, z); b.rotation.y = a; o.add(b); part(new T.BoxGeometry(w, h, d), m, 0, h / 2, 0, b); part(new T.BoxGeometry(w * 0.2, h, d + 0.03), rib, 0, h / 2, 0, b); part(new T.BoxGeometry(w + 0.03, h, d * 0.2), rib, 0, h / 2, 0, b);
    lid.position.y = h; b.add(lid); part(new T.BoxGeometry(w + 0.14, 0.34, d + 0.14), m, 0, 0.1, 0, lid); part(new T.BoxGeometry(w * 0.2, 0.36, d + 0.18), rib, 0, 0.11, 0, lid); part(new T.BoxGeometry(w + 0.18, 0.36, d * 0.2), rib, 0, 0.11, 0, lid); part(new T.IcosahedronGeometry(w * 0.11, 0), rib, 0, 0.38, 0, lid);
    for (const q of [0.5, 2.1, 3.6, 5.2]) { const l = part(new T.TorusGeometry(w * 0.17, w * 0.055, 4, 8), rib, Math.cos(q) * w * 0.2, 0.4, Math.sin(q) * w * 0.2, lid); l.rotation.set(Math.PI / 2 - 0.5, 0, -q, 'YXZ'); l.rotation.y = -q; l.rotation.z = 0; l.scale.y = 0.7; } lids.push({ o: lid, y: h, v: 0, h: 0, k: 1.6 / w });
  };
  const gold = soft(0xe7b340, 0.35, { metalness: 0.4, flatShading: true }), white = soft(0xf4efe4, 0.5, { flatShading: true }), red = soft(0xc21f2b, 0.45, { flatShading: true }); box(2.3, 1.35, 2.0, paper('#b81e2a', dots('#f1e6cf')), gold, -0.5, -0.55, 0.2); box(1.35, 1.15, 1.35, paper('#1f6b45', bars('#2c8658')), white, 1.5, 0.75, -0.35); box(1.0, 0.75, 1.0, paper('#f1e9d8', plain), red, -0.15, 1.45, 0.6);
  const stripe = draw(64, 64, g => { g.fillStyle = '#f7f3ea'; g.fillRect(0, 0, 64, 64); g.fillStyle = '#c8202c'; for (const k of [-64, 0, 64]) { g.beginPath(); g.moveTo(k, 64); g.lineTo(k + 30, 64); g.lineTo(k + 94, 0); g.lineTo(k + 64, 0); g.fill(); } }); stripe.wrapS = stripe.wrapT = T.RepeatWrapping; stripe.repeat.set(9, 1);
  const c = new T.CatmullRomCurve3([[0, 0, 1.5], [0, 0, 0.5], [0, 0, -0.5], [0.08, 0, -1.1], [0.5, 0, -1.42], [0.92, 0, -1.1], [0.95, 0, -0.75]].map(q => new T.Vector3(...q))), cane = part(new T.TubeGeometry(c, 40, 0.17, 10), soft(0xffffff, 0.2, { map: stripe, clearcoat: 1 }), -1.9, 0.5, 1.3, o); cane.rotation.set(0.25, 0.5, 0.0);
  o.rotation.y = 0.15; let was = 0; return { o, r: 2.4, go(dt, e) { const hit = e.low > was + 0.06; was = e.low; lids.forEach((l, i) => { if (hit && l.h < 0.05) l.v = (1.6 + 5 * e.low) * (0.8 + 0.2 * i); l.v -= 26 * dt; l.h += l.v * dt; if (l.h < 0) { l.h = 0; l.v = l.v < -1 ? -0.25 * l.v : 0; } l.o.position.y = l.y + l.h; l.o.rotation.z = l.h * 0.25 * (i - 1); l.o.rotation.x = l.h * 0.12; }); } };
}
function lights() {                                         // round the R8, two lamps for each step of a bar, from the left over the back to the right
  const o = new T.Group(), B = P.BODY, l = P.wx(B.x) - 0.75, r = P.wx(B.x + B.w) + 0.75, back = P.wz(B.y) - 0.7, front = P.wz(B.y + B.h) - 0.9, p = [], line = (x0, z0, x1, z1, n) => { for (let i = 0; i < n; i++) { const t = i / n, w = 0.2 * Math.sin(i * 2.1); p.push(new T.Vector3(x0 + (x1 - x0) * t + (x0 === x1 ? w : 0), 0.1 + 0.05 * Math.cos(i * 3), z0 + (z1 - z0) * t + (z0 === z1 ? w : 0))); } };
  line(l, front, l, back, 8); line(l, back, r, back, 13); line(r, back, r, front, 9); const c = new T.CatmullRomCurve3(p), wire = part(new T.TubeGeometry(c, 260, 0.045, 5), soft(0x14301f, 0.7), 0, 0, 0, o), N = 32; wire.castShadow = false;
  const at = Array.from({ length: N }, (_, i) => { const q = c.getPointAt((i + 0.5) / N), s = i & 1 ? 1 : -1, t = c.getTangentAt((i + 0.5) / N); return [q.x - t.z * 0.2 * s, 0.17, q.z + t.x * 0.2 * s]; }), L = bulbs(at, 0.13, o);
  return { o, r: 0, fixed: true, go(dt, e) { const s = e.beat * 4, step = (Math.floor(s) % 16 + 16) % 16; for (let i = 0; i < N; i++) { const d = ((step - (i >> 1)) % 16 + 16) % 16 + (s - Math.floor(s)); L.set(i, e.play ? Math.max(0.16, 1.15 * Math.exp(-d * 1.1), (i >> 1) % 4 === 0 ? 0.3 : 0) : twinkle(i, e.time)); } L.done(); } };
}
function snow() {                                           // everywhere but in front of the R8
  const o = new T.Group(), n = 420, a = new Float32Array(3 * n), B = P.BODY; for (let i = 0; i < 3 * n; i++) a[i] = Math.random(); const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(a, 3)); const u = { time: { value: 0 }, px: { value: 1 } };
  const m = new T.ShaderMaterial({ uniforms: u, transparent: true, depthWrite: false, toneMapped: false, vertexShader: `uniform float time, px; varying float a; void main() {
      float s = .6 + position.x * .8, y = fract(position.y - time * .055 * s); vec3 w = vec3((position.x - .5) * 34. + .7 * sin(time * .5 * s + position.z * 40.), ${(FLOOR).toFixed(2)} + y * 9., (position.z - .5) * 24. - 2. + .5 * cos(time * .4 + position.x * 50.));
      vec3 c = cameraPosition, q = w.y > 0. ? c + (w - c) * (c.y / (c.y - w.y)) : w; vec2 d = abs(q.xz - vec2(${((P.wx(B.x) + P.wx(B.x + B.w)) / 2).toFixed(2)}, ${((P.wz(B.y) + P.wz(B.y + B.h)) / 2).toFixed(2)})) - vec2(${(B.w / 200).toFixed(2)}, ${(B.h / 200).toFixed(2)});
      a = smoothstep(.0, .9, max(d.x, d.y)) * smoothstep(0., .06, y) * (1. - smoothstep(.85, 1., y)) * .85; vec4 v = viewMatrix * vec4(w, 1.); gl_Position = projectionMatrix * v; gl_PointSize = px * (.09 + .12 * fract(position.z * 17.)) * projectionMatrix[1][1] / -v.z; }`,
    fragmentShader: 'varying float a; void main() { float r = length(gl_PointCoord - .5) * 2.; if (a < .01 || r > 1.) discard; gl_FragColor = vec4(vec3(.97, .98, 1.), a * (1. - smoothstep(.35, 1., r))); }' });
  const p = new T.Points(g, m); p.frustumCulled = false; p.renderOrder = 5; p.raycast = () => { }; p.onBeforeRender = r => { u.px.value = r.domElement.height / 2; }; o.add(p); let t = 0; return { o, r: 0, fixed: true, go(dt, e) { t += dt * (1 + 2.5 * e.low); u.time.value = t; } };
}
function card() {                                           // the one that everything lives on
  const o = new T.Group(), s = new T.Shape(); s.moveTo(-0.75, -1); s.lineTo(0.75, -1); s.lineTo(0.75, 0.72); s.lineTo(0.47, 1); s.lineTo(-0.75, 1); s.closePath(); const g = new T.ExtrudeGeometry(s, { depth: 0.09, bevelSize: 0.02, bevelThickness: 0.02, bevelSegments: 2 }); g.rotateX(-Math.PI / 2); part(g, soft(0x1d3f78, 0.5), 0, 0.02, 0, o);
  const l = part(new T.PlaneGeometry(1.2, 1.25).rotateX(-Math.PI / 2), soft(0xffffff, 0.8, { map: draw(240, 250, g => { g.fillStyle = '#efe6c4'; g.fillRect(0, 0, 240, 250); g.fillStyle = '#23211a'; g.textAlign = 'center'; g.font = 'italic 800 52px "Avenir Next Condensed", "Arial Narrow", sans-serif'; g.fillText('R8DRUM', 120, 92); g.font = '600 30px "Avenir Next Condensed", "Arial Narrow", sans-serif'; g.fillText('P01 – P99', 120, 150); g.fillText('SD 2 GB', 120, 200); }) }), 0, 0.145, 0.22, o); l.castShadow = false;
  o.rotation.y = 0.5; return { o, r: 1.3, go() { } };
}
export const THINGS = {
  coffee: { name: ['咖啡', 'Coffee'], make: coffee, size: 0.68, at: [10.9, 2.6] }, plant: { name: ['盆栽', 'Plant'], make: plant, size: 0.66, at: [11.1, -2.6] }, cat: { name: ['招财猫', 'Lucky cat'], make: cat, size: 0.74, at: [-10.6, 1.6] }, card: { name: ['SD 卡', 'SD card'], make: card, size: 1, at: [-9.6, 4.6] },
  tuxedo: { name: ['奶牛猫', 'Tuxedo cat'], make: d => tuxedo(d, FLOOR), size: 1, at: [0, 0] },          // it comes and goes: see js/tuxedo.js
  tree: { name: ['圣诞树', 'Christmas tree'], make: tree, size: 0.66, at: [-10.3, -2.7] }, gifts: { name: ['礼物', 'Presents'], make: gifts, size: 0.72, at: [-10.4, 2.0] }, lights: { name: ['彩灯', 'Fairy lights'], make: lights, size: 1, at: [0, 0] }, snow: { name: ['下雪', 'Snow'], make: snow, size: 1, at: [0, 0] },
};
const SPOTS = [[-10.3, -2.7], [-10.3, 1.9], [11, -2.6], [10.9, 2.6], [-10.6, 5.4], [10.6, 5.6], [-12.6, -0.4], [12.8, 0]];              // where else a thing can go if its place is taken
export const SETS = {                                       // a whole desk with one click
  plain: { name: ['平时', 'Everyday'], surface: 'mat', on: ['coffee', 'plant', 'cat', 'tuxedo'] }, xmas: { name: ['圣诞', 'Christmas'], surface: 'knit', on: ['tree', 'gifts', 'plant', 'coffee', 'lights', 'snow', 'tuxedo'] }, spring: { name: ['新年', 'New Year'], surface: 'walnut', on: ['cat', 'plant', 'coffee', 'lights', 'tuxedo'] },
};

export class Decor {
  constructor(scene, machine) {
    this.s = scene; this.m = machine; this.time = 0; this.low = 0; this.beat = 0; this.wait = 0; this.things = {}; this.still = matchMedia('(prefers-reduced-motion: reduce)').matches; this.store = { surface: 'mat', on: { coffee: 1, plant: 1, cat: 1, tree: 1, tuxedo: 1 }, at: {} };
    this.touched = performance.now(); this.calm = null; this.hands = null; this.play = false;          // when the player last did something; whether the cat should wait; the rubber hands, if they are out
    for (const n of ['key', 'pad', 'fader', 'wheel']) machine.addEventListener(n, e => { if (!e.detail?.by) this.touched = performance.now(); });
    try { const s = JSON.parse(localStorage.getItem('desk')); if (s) this.store = { ...this.store, ...s, on: { ...this.store.on, ...s.on } }; } catch { /* as new */ }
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
        fragmentShader: `uniform vec3 tone, lines; varying vec2 v; ${NOISE} ${WOOD} ${PAINT[name] || KNIT} void main() { vec4 c = paint((v - .5) * vec2(${SIZE.map(x => x.toFixed(1))})); gl_FragColor = ${height ? 'vec4(vec3(c.a), 1.)' : 'vec4(c.rgb, 1.)'}; }` });
      const q = new T.Mesh(new T.PlaneGeometry(2, 2), m); q.frustumCulled = false; const sc = new T.Scene(); sc.add(q); const was = r.getRenderTarget(); r.setRenderTarget(rt); r.render(sc, new T.Camera()); r.setRenderTarget(was); m.dispose(); q.geometry.dispose(); return rt.texture;
    });
    const m = this.mat; m.map = p[0]; m.bumpMap = s.bump ? p[1] : null; m.bumpScale = s.bump * 2; m.roughness = s.rough; m.needsUpdate = true; this.s.dirty = true; this.save();
  }
  put(name, on) {
    this.store.on[name] = on ? 1 : 0; let t = this.things[name];
    if (on && !t) { t = this.things[name] = THINGS[name].make(this); t.name = name; t.o.scale.setScalar(THINGS[name].size); t.r *= THINGS[name].size; this.s.s.add(t.o); t.o.traverse(o => { o.thing = t; }); }
    if (!on) delete this.store.at[name]; else { const [x, z] = (!t.fixed && this.store.at[name]) || this.spot(t, THINGS[name].at); t.o.position.set(x, FLOOR, z); }          // put away and fetched again: where it was at first
    if (t && !on) t.away?.(); if (t) t.o.visible = !!on; this.s.dirty = true; this.save();
  }
  spot(t, at) {                                             // its own place, or the one with the most room round it
    if (t.fixed) return at; const room = ([x, z]) => Math.min(9, ...Object.values(this.things).filter(q => q !== t && q.o.visible && !q.fixed).map(q => Math.hypot(q.o.position.x - x, q.o.position.z - z) - q.r - t.r)); return room(at) > -0.3 ? at : SPOTS.reduce((a, b) => room(b) > room(a) + 0.01 ? b : a);
  }
  release() { for (const t of Object.values(this.things)) t.release?.(); }      // the page is left: nothing stays pressed
  dress(name) { const s = SETS[name]; for (const k in THINGS) this.put(k, false); this.surface(s.surface); for (const k of s.on) this.put(k, true); }
  dressed(name) { const s = SETS[name]; return this.store.surface === s.surface && Object.keys(THINGS).every(k => !!this.store.on[k] === s.on.includes(k)); }
  cables() {                                                // out of the jacks at the back and away
    const m = soft(0x151517, 0.55), tube = (p, r, mat = m) => part(new T.TubeGeometry(new T.CatmullRomCurve3(p.map(q => new T.Vector3(...q))), 60, r, 10), mat, 0, 0, 0, this.s.s), y = FLOOR + 0.14, plug = soft(0x8d9196, 0.3, { metalness: 0.8 });
    for (const [x, d, e] of [[-1.35, -0.5, -2.2], [-0.35, 0.2, -1.5]]) { part(new T.CylinderGeometry(0.2, 0.2, 0.9, 20).rotateX(Math.PI / 2), plug, x, -0.7, -5.55, this.s.s); part(new T.CylinderGeometry(0.24, 0.16, 0.8, 20).rotateX(-Math.PI / 2), m, x, -0.7, -6.3, this.s.s); tube([[x, -0.7, -6.4], [x + 0.1 * d, -0.75, -7.1], [x + d, y, -8.4], [x + e * 0.6, y, -10.5], [x + e, y, -14]], 0.13); }
    tube([[4.9, -0.8, -5.2], [4.95, -0.9, -6.1], [5.4, y, -7.4], [6.6, y, -8.8], [6.0, y, -10.4], [7.2, y, -14]], 0.1);
  }
  // ---- pushed about with the mouse; not onto the R8
  hit(e) { const b = this.s.el.getBoundingClientRect(), v = new T.Vector2((e.clientX - b.left) / b.width * 2 - 1, 1 - (e.clientY - b.top) / b.height * 2), r = this.s.ray; r.setFromCamera(v, this.s.cam); const h = r.intersectObjects(Object.values(this.things).filter(t => t.o.visible && !t.fixed).map(t => t.o), true)[0]; return h ? h.object.thing : null; }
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
    const i = this.m.state.info, play = this.play = this.m.on && i[INFO.PLAYING] > 0;
    if (play) { this.beat += dt * i[INFO.BPM10] / 600; const p = i[INFO.POS] / 4, d = p - Math.floor(p) - (this.beat - Math.floor(this.beat)), e = d - Math.round(d); if (i[INFO.POS] >= 0 && Math.abs(e) > 0.26) this.beat += e; }          // the panel says which step it is, the clock what lies between
    if (this.still) return; const l = Math.max(...this.m.state.level); this.time += dt; this.low = Math.max(l * (play || l > 0.02 ? 1 : 0), this.low * Math.exp(-dt * 9));
    this.wait += dt; if (!this.s.dirty && this.wait < 1 / 31 && !Object.values(this.things).some(t => t.busy && t.o.visible)) return; const e = { time: this.time, low: this.low, beat: this.beat, play }; let any = false; for (const t of Object.values(this.things)) if (t.o.visible) { t.go(this.wait, e); any = true; } this.wait = 0; if (any) this.s.dirty = true;          // 31 times a second is enough, but not for a cat that walks
  }
}
