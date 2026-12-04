// The R8 in three dimensions, made from js/panel.js. World units are 100 pixels of the photo: x right, y up out of the panel (its surface is
// y = 0), z towards the player.
import * as T from '../vendor/three/three.module.js';
import * as P from './panel.js';

export const wx = x => (x - 800) / 100, wz = y => (y - 560) / 100;         // photo -> world
export const px = X => X * 100 + 800, py = Z => Z * 100 + 560;             // and back
const INK = '#d9d9d4', TAPE = '#efe6c4';

function rounded(w, h, r) {
  const s = new T.Shape(), x = -w / 2, y = -h / 2; r = Math.min(r, w / 2, h / 2);
  s.moveTo(x + r, y); s.lineTo(x + w - r, y); s.absarc(x + w - r, y + r, r, -Math.PI / 2, 0); s.lineTo(x + w, y + h - r); s.absarc(x + w - r, y + h - r, r, 0, Math.PI / 2);
  s.lineTo(x + r, y + h); s.absarc(x + r, y + h - r, r, Math.PI / 2, Math.PI); s.lineTo(x, y + r); s.absarc(x + r, y + r, r, Math.PI, 1.5 * Math.PI); return s;
}
// a block with soft edges standing on y = 0: w along x, d along z
function block(w, d, h, r = 0.05, bevel = 0.03, shape = null) {
  const g = new T.ExtrudeGeometry(shape || rounded(w - 2 * bevel, d - 2 * bevel, r), { depth: h - 2 * bevel, bevelThickness: bevel, bevelSize: bevel, bevelSegments: 3, curveSegments: 10 });
  g.translate(0, 0, bevel); g.rotateX(-Math.PI / 2); return g;
}
const canvas = (w, h, draw) => { const c = document.createElement('canvas'); c.width = w; c.height = h; draw(c.getContext('2d'), c); return c; };
function texture(c, max = 8) { const t = new T.CanvasTexture(c); t.colorSpace = T.SRGBColorSpace; t.anisotropy = max; return t; }
const COND = '"Avenir Next Condensed", "Helvetica Neue Condensed Bold", "Roboto Condensed", "Arial Narrow", "PingFang SC", "Noto Sans SC", sans-serif';

// what is printed on the panel, and the tape with R8DRUM's names over it
function print(g, { tape, lang, letters }) {
  const S = g.canvas.width / P.W; g.setTransform(S, 0, 0, S, 0, 0); g.clearRect(0, 0, P.W, P.H);
  const base = g.createLinearGradient(0, 0, 0, P.H); base.addColorStop(0, '#26282a'); base.addColorStop(1, '#1b1c1e'); g.fillStyle = base; g.fillRect(0, 0, P.W, P.H);
  g.textAlign = 'center'; g.textBaseline = 'middle';
  const text = (s, x, y, size = 17, o = {}) => { g.font = `${o.w || 600} ${size}px ${COND}`; g.fillStyle = o.c || INK; g.textAlign = o.a || 'center'; g.fillText(s, x, y); g.textAlign = 'center'; };
  const line = (x0, y0, x1, y1, w = 1.6, c = INK) => { g.strokeStyle = c; g.lineWidth = w; g.beginPath(); g.moveTo(x0, y0); g.lineTo(x1, y1); g.stroke(); };
  const well = (x, y, w, h, r = 6) => { g.fillStyle = '#0c0d0e'; g.beginPath(); g.roundRect(x - w / 2 - 4, y - h / 2 - 4, w + 8, h + 8, r); g.fill(); g.strokeStyle = 'rgba(255,255,255,.13)'; g.lineWidth = 1.2; g.stroke(); };
  // groove between the two halves
  line(150, 470, 1424, 470, 5, '#111214'); line(150, 474, 1424, 474, 1.5, 'rgba(255,255,255,.12)');
  // back edge
  const Y = 72; text('INPUT 1', 228, Y, 17); text('INPUT 2', 383, Y, 17); text('OUTPUT', 798, Y, 16); line(590, Y, 606, Y); text('L', 614, Y, 15); line(624, Y, 700, Y); text('R', 712, Y, 15); line(724, Y, 762, Y); line(834, Y, 850, Y);
  text('PHONES', 980, Y, 16); line(898, Y, 946, Y); line(1014, Y, 1060, Y); text('CONTROL IN', 1128, Y, 16); text('OFF', 1204, 62, 14); text('ON', 1320, 62, 14); text('POWER', 1262, 88, 14);
  // instead of the maker's name
  g.font = `800 italic 44px ${COND}`; g.textAlign = 'left'; g.fillStyle = '#e9e9e4'; g.fillText('R8DRUM', 174, 118);
  text(lang === 'zh' ? '非官方 · 为 ZOOM R8 而做' : 'UNOFFICIAL · MADE FOR THE ZOOM R8', 1428, 144, 15, { a: 'right', c: '#8f918f' });
  text(lang === 'zh' ? '八轨鼓机' : 'EIGHT-TRACK DRUM MACHINE', 1428, 121, 20, { a: 'right', c: '#b9bab6' });
  // inputs, knobs
  text('1', 243, 166, 20); text('2', 391, 164, 20); line(317, 150, 310, 404, 2, '#9a9b98'); line(466, 146, 460, 406, 2, '#9a9b98');
  [[235, 187], [382, 336]].forEach(([x, peak]) => { text('GAIN', x + 8, 272, 15); text('PEAK', peak, 272, 14); text('LINE', x - 43, 390, 14); text('MIC', x + 42, 388, 14); });
  text('PHANTOM', 541, 116, 15); text('OFF', 505, 147, 13); text('ON', 574, 147, 13); line(521, 180, 557, 180, 1.4, '#9a9b98'); text('METRONOME', 540, 198, 15);
  text('OUTPUT', 496, 221, 12); text('+ PHONES', 494, 236, 12); text('PHONES', 586, 224, 12); text('ONLY', 586, 238, 12); text('BALANCE', 538, 262, 15); text('MASTER', 488, 386, 14); text('CLICK', 584, 386, 14);
  for (const c of P.controls) {
    if (c.kind === 'knob' || c.kind === 'idle') { g.strokeStyle = '#8f918f'; g.lineWidth = 2; g.beginPath(); g.arc(c.x, c.y, c.r + 8, .75 * Math.PI, 2.25 * Math.PI); g.stroke(); }
    if (c.kind === 'fader') {
      well(c.x, 748, 8, 226, 5);
      if (c.fader < 8) for (const [v, big] of [[657, 0], [682, 0], [697, 1], [723, 0], [751, 0], [779, 0], [808, 0], [838, 0]]) for (const s of [-1, 1]) { g.fillStyle = INK; g.fillRect(c.x + s * 44 - (big ? 11 : 7), v - (big ? 4 : 1.7), big ? 22 : 14, big ? 8 : 3.4); }
      continue;
    }
    if (c.ring || c.kind === 'power') continue;
    if (c.kind === 'key' && !c.round) well(c.x, c.y, c.w, c.h);
    if (c.kind === 'pad') well(c.x, c.y, c.w, c.h, 9);
  }
  [['+12', 657], ['+6', 682], ['0', 697], ['5', 723], ['10', 751], ['20', 779], ['40', 808], ['∞', 838]].forEach(([s, y]) => { text(s, 118, y, 15); text(s, 948, y, 15); });
  g.fillStyle = '#101113'; g.beginPath(); g.arc(1089, 890, 110, 0, 7); g.fill(); g.beginPath(); g.arc(1348, 891, 127, 0, 7); g.fill(); g.beginPath(); g.arc(1214, 761, 36, 0, 7); g.fill();
  g.strokeStyle = 'rgba(255,255,255,.16)'; g.lineWidth = 1.5; for (const [x, y, r] of [[1089, 890, 110], [1348, 891, 127]]) { g.beginPath(); g.arc(x, y, r, 0, 7); g.stroke(); }
  line(1100, 292, 1420, 292, 1.6, '#9a9b98');
  for (let k = 0; k < 9; k++) line(P.col(k) - 18, 540, P.col(k) - 7, 540, 1.6, '#9a9b98');
  // words, and the tape over those that mean something else here
  const sticker = (s, x, y, w = 0) => {
    g.save(); g.translate(x, y); g.rotate(((x * 7 + y * 3) % 5 - 2) * 0.006); g.font = `700 16px ${COND}`;
    const ww = Math.max(w, g.measureText(s).width + 14); g.shadowColor = 'rgba(0,0,0,.5)'; g.shadowBlur = 4; g.shadowOffsetY = 1; g.fillStyle = TAPE; g.fillRect(-ww / 2, -11, ww, 22); g.shadowColor = 'transparent';
    g.fillStyle = 'rgba(120,100,40,.12)'; g.fillRect(-ww / 2, -11, ww, 3); g.fillStyle = '#23211a'; g.fillText(s, 0, 1); g.restore();
  };
  for (const c of P.controls) {
    if (!c.text) continue;
    const fn = P.fn(c, lang), other = tape && fn && fn.toUpperCase() !== c.text;
    if (c.name.startsWith('ST')) { if (c.big) text(c.text, c.x, 688, 17); else text(c.text, c.x, 575, 21); continue; }
    if (c.name === 'MASTER') { text(c.text, c.x, 575, 18); if (tape) sticker(fn, c.x, 505); continue; }
    if (c.kind === 'pad') { if (tape) sticker(fn, c.x, 925, 60); else text(c.text, c.x, 925, 17); continue; }
    if (c.white) { if (tape) sticker(fn, c.x, 925, 60); else text(c.text, c.x, 925, 17); continue; }
    if (c.big) { text(c.text, c.x, 688, 17); continue; }
    if (c.name.startsWith('ON')) { text(c.text, c.x - 8, c.y - 29, 14); continue; }
    const y = c.y - c.h / 2 - (c.tag ? 15 : 17);
    if (c.tag) { if (other) sticker(fn, c.x, y, 70); else text(c.text, c.x, y, 13); g.strokeStyle = '#9a9b98'; g.lineWidth = 1.3; g.strokeRect(c.x - 22, 574, 44, 16); text(c.tag, c.x, 582.5, 14); continue; }
    if (other) sticker(fn, c.x, y, 62); else text(c.text, c.x, y, 16);
  }
  if (tape) sticker(lang === 'zh' ? '8 个 STEP：按 = 加减音，按住 = 编辑' : '8 STEPS: press = note on / off, hold = edit', 490, 498);
  if (letters) for (const c of P.controls) if (c.code) {      // the computer's keys, as small key tops beside the controls
    const s = keyLabel(c.code), [x, y] = c.ring ? [c.ring.cx + (c.x - c.ring.cx) * 1.72, c.ring.cy + (c.y - c.ring.cy) * 1.72] : c.kind === 'pad' || c.white ? [c.x, 1021] : c.face === 'ENTER' ? [1003, 978] : c.round ? [c.x + 48, c.y] : c.big ? [c.x + 37, 688] : c.tag ? [c.x + 40, 582] : c.name.startsWith('ST') ? [c.x + 26, 575] : c.name === 'MASTER' ? [c.x, 598] : c.name.startsWith('SOFT') ? [c.x, 470 - 4] : [c.x + 35, c.y];
    g.font = `700 14px ${COND}`; const w = Math.max(20, g.measureText(s).width + 10); g.fillStyle = '#ffb60a'; g.beginPath(); g.roundRect(x - w / 2, y - 10, w, 20, 4); g.fill(); g.fillStyle = '#1a1200'; g.fillText(s, x, y + 1);
  }
}
export const keyLabel = c => ({ Space: '␣', Backspace: '⌫', ShiftLeft: '⇧', Enter: '⏎', Escape: 'esc', ArrowUp: '↑', ArrowDown: '↓', ArrowLeft: '←', ArrowRight: '→', Comma: ',', Period: '.' })[c] || c.replace(/^Key|^Digit/, '');

export class Scene {
  constructor(el, machine, opts = {}) {
    this.m = machine; this.opts = { tape: true, letters: false, lang: 'zh', ...opts }; this.el = el;
    const r = this.r = new T.WebGLRenderer({ canvas: el, antialias: true, alpha: true, powerPreference: 'high-performance', preserveDrawingBuffer: !!opts.keep });
    r.shadowMap.enabled = true; r.shadowMap.type = T.PCFShadowMap; r.toneMapping = T.NeutralToneMapping; r.toneMappingExposure = 1.05;
    this.s = new T.Scene(); this.cam = new T.PerspectiveCamera(26, 1, 1, 80); this.ray = new T.Raycaster(); this.parts = {}; this.lamps = []; this.dirty = true;
    this.light(); this.body(); this.buttons(); this.display(); this.marks();
    this.pulse = 0; this.hot = new Set(); this.update();
  }
  light() {
    const pm = new T.PMREMGenerator(this.r), room = new T.Scene(); room.background = new T.Color(0x6f7672);
    const lamp = (x, y, z, w, h, i) => { const m = new T.Mesh(new T.PlaneGeometry(w, h), new T.MeshBasicMaterial({ color: new T.Color(i, i, i), side: T.DoubleSide })); m.position.set(x, y, z); m.lookAt(0, 0, 0); room.add(m); };
    lamp(-5, 8, -6, 7, 3, 9); lamp(6, 7, 3, 2, 7, 4); lamp(0, 9, 5, 9, 1, 3);
    this.s.environment = pm.fromScene(room, 0.03).texture; this.s.environmentIntensity = 0.55; pm.dispose();
    const sun = this.sun = new T.DirectionalLight(0xfff4e2, 2.1); sun.position.set(-6, 15, -5); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); sun.shadow.radius = 5; sun.shadow.bias = -0.0006; sun.shadow.normalBias = 0.02;
    Object.assign(sun.shadow.camera, { left: -11, right: 11, top: 9, bottom: -9, near: 4, far: 34 }); this.s.add(sun, new T.HemisphereLight(0xdfe9e4, 0x3a3733, 0.75));
  }
  mesh(g, m, x = 0, y = 0, z = 0, cast = true) { const o = new T.Mesh(g, m); o.position.set(x, y, z); o.castShadow = cast; o.receiveShadow = true; this.s.add(o); return o; }
  body() {
    const B = P.BODY, w = B.w / 100, d = B.h / 100, cx = wx(B.x + B.w / 2), cz = wz(B.y + B.h / 2), dark = new T.MeshStandardMaterial({ color: 0x151618, roughness: 0.42 });
    this.mesh(block(w, d, 1.5, 0.45, 0.12), dark, cx, -1.52, cz);
    const top = new T.ShapeGeometry(rounded(w - 0.5, d - 0.12, 0.3), 12), uv = top.attributes.uv, p = top.attributes.position;
    for (let i = 0; i < uv.count; i++) uv.setXY(i, px(p.getX(i) + cx) / P.W, 1 - py(-p.getY(i) + cz) / P.H);
    top.rotateX(-Math.PI / 2);
    this.paper = canvas(P.W * 2, P.H * 2, () => {}); this.printing = texture(this.paper, this.r.capabilities.getMaxAnisotropy());
    this.mesh(top, new T.MeshStandardMaterial({ map: this.printing, roughness: 0.62 }), cx, 0, cz, false);
    for (const s of [-1, 1]) {                              // the cheeks, wider towards the player
      const sh = new T.Shape(); sh.moveTo(0, -d / 2 + 0.1); sh.bezierCurveTo(0.5 * s, -d / 2 + 0.1, 0.62 * s, -d / 2 + 0.2, 0.6 * s, -d / 4); sh.lineTo(0.42 * s, d / 2 - 0.35); sh.quadraticCurveTo(0.4 * s, d / 2, 0.1 * s, d / 2); sh.lineTo(0, d / 2);
      const g = block(0, 0, 0.3, 0, 0.07, sh); this.mesh(g, dark, cx + s * (w / 2) - s * 0.63 + (s > 0 ? 0 : 0), -0.16, cz).scale.set(1, 1, 1);
    }
    const desk = this.mesh(new T.PlaneGeometry(80, 60), new T.ShadowMaterial({ opacity: 0.34 }), 0, -1.55, 0, false); desk.rotation.x = -Math.PI / 2;
    this.reprint();
  }
  reprint(o = {}) { Object.assign(this.opts, o); print(this.paper.getContext('2d'), this.opts); this.printing.needsUpdate = true; this.dirty = true; }
  face(draw, w, h, lit) {                                    // something drawn on top of a key
    const c = canvas(Math.ceil(w * 256), Math.ceil(h * 256), (g, c) => { g.scale(256, 256); g.translate(w / 2, h / 2); g.fillStyle = g.strokeStyle = '#fff'; g.textAlign = 'center'; g.textBaseline = 'middle'; draw(g); });
    const m = new T.MeshBasicMaterial({ map: texture(c), transparent: true, color: lit || 0xc9c9c4, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, toneMapped: !lit });
    const o = new T.Mesh(new T.PlaneGeometry(w, h), m); o.rotation.x = -Math.PI / 2; return o;
  }
  led(x, z, r = 0.1) {
    const m = new T.MeshStandardMaterial({ color: 0x8c8d86, roughness: 0.25, emissive: 0 }), o = this.mesh(new T.SphereGeometry(r, 20, 10, 0, 7, 0, Math.PI / 2), m, x, 0, z, false); o.scale.y = 0.75;
    this.glowMap ??= texture(canvas(128, 128, g => { const a = g.createRadialGradient(64, 64, 4, 64, 64, 64); a.addColorStop(0, 'rgba(255,255,255,.9)'); a.addColorStop(0.25, 'rgba(255,255,255,.32)'); a.addColorStop(1, 'rgba(255,255,255,0)'); g.fillStyle = a; g.fillRect(0, 0, 128, 128); }));
    const glow = new T.Mesh(new T.PlaneGeometry(r * 9, r * 9), new T.MeshBasicMaterial({ map: this.glowMap, transparent: true, blending: T.AdditiveBlending, depthWrite: false, toneMapped: false })); glow.rotation.x = -Math.PI / 2; glow.position.set(x, 0.1, z); glow.visible = false; this.s.add(glow);
    const L = { was: -1, off: m.color.clone(), set: (c) => { if (c === L.was) return; L.was = c; if (c) { m.color.setHex(c); m.emissive.setHex(c); m.emissiveIntensity = 1.6; glow.material.color.setHex(c); } else { m.color.copy(L.off); m.emissive.setHex(0); } glow.visible = !!c; this.dirty = true; } };
    return L;
  }
  buttons() {
    const black = new T.MeshStandardMaterial({ color: 0x1d1e20, roughness: 0.33 }), soft = new T.MeshStandardMaterial({ color: 0x191a1c, roughness: 0.5 }), line = new T.MeshBasicMaterial({ color: 0xf4f4ee }), geo = new Map();
    const shared = (k, f) => { if (!geo.has(k)) geo.set(k, f()); return geo.get(k); };
    for (const c of P.controls) {
      const X = wx(c.x), Z = wz(c.y), w = c.w / 100, h = c.h / 100; let o, part = this.parts[c.name] = { c, y: 0, to: 0, travel: 0.07 };
      if (c.kind === 'key' && c.ring) {
        const s = new T.Shape(), a = [Math.PI / 2, 0, -Math.PI / 2, Math.PI][c.dir], q = Math.PI / 4 - 0.045; s.absarc(0, 0, c.ring.r1 / 100 - 0.03, a - q, a + q); s.absarc(0, 0, c.ring.r0 / 100 + 0.03, a + q, a - q, true);
        o = this.mesh(block(0, 0, 0.14, 0, 0.03, s), black, wx(c.ring.cx), 0, wz(c.ring.cy));
        const f = this.face(g => { g.rotate(c.dir * Math.PI / 2); g.beginPath(); g.moveTo(0, -0.07); g.lineTo(0.075, 0.07); g.lineTo(-0.075, 0.07); g.fill(); }, 0.26, 0.26); f.position.set(X - wx(c.ring.cx), 0.142, Z - wz(c.ring.cy)); o.add(f);
      } else if (c.kind === 'key' && c.round) {
        o = this.mesh(shared('r' + w, () => new T.LatheGeometry([[0, 0.17], [w / 2 - 0.06, 0.17], [w / 2 - 0.015, 0.145], [w / 2, 0.1], [w / 2, 0]].map(p => new T.Vector2(...p)), 40)), soft, X, 0, Z);
        const f = this.face(g => { g.font = `700 0.17px ${COND}`; g.fillText(c.face, 0, 0.01); }, w, 0.3); f.position.y = 0.172; o.add(f);
      } else if (c.kind === 'pad' || c.white) {
        part.mat = new T.MeshStandardMaterial({ color: 0xd6d6cf, roughness: 0.55, emissive: 0xffd98a, emissiveIntensity: 0 });
        o = this.mesh(shared('pad', () => block(w, h, 0.17, 0.09, 0.04)), part.mat, X, 0, Z); part.travel = 0.06;
      } else if (c.kind === 'key') {
        o = this.mesh(shared(`k${c.w}x${c.h}`, () => block(w, h, c.big ? 0.18 : 0.15, 0.05, 0.028)), black, X, 0, Z);
        if (c.sign) { const f = part.sign = this.face(g => { g.font = `700 0.26px ${COND}`; if (c.name === 'STOP') g.fillRect(-0.09, -0.09, 0.18, 0.18); else if (c.name === 'REC') { g.beginPath(); g.arc(0, 0, 0.09, 0, 7); g.fill(); } else { const t = (x, d) => { g.beginPath(); g.moveTo(x + 0.08 * d, 0); g.lineTo(x - 0.07 * d, -0.085); g.lineTo(x - 0.07 * d, 0.085); g.fill(); }, d = c.name === 'REW' ? -1 : 1; if (c.name === 'PLAY') t(0, 1); else { t(-0.085, d); t(0.085, d); } } }, 0.5, 0.36); f.position.y = 0.182; o.add(f); part.faint = 0x8a8b86; f.material.color.setHex(part.faint); }
      } else if (c.kind === 'fader') {
        const red = c.fader === 8, L = 0.6, hgt = t => 0.2 + 0.2 * Math.pow(Math.abs(t), 1.6);             // low in the middle, where the finger rests, and ribbed
        const s = new T.Shape(); s.moveTo(-L, 0); for (let i = 0; i <= 60; i++) { const t = i / 30 - 1; s.lineTo(L * t, hgt(t) + (Math.abs(t) > 0.07 && Math.abs(t) < 0.94 ? (i & 1 ? -0.018 : 0.012) : 0) - (Math.abs(t) > 0.97 ? 0.06 : 0)); } s.lineTo(L, 0);
        const g = shared('cap', () => { const g = new T.ExtrudeGeometry(s, { depth: 0.54, bevelThickness: 0.02, bevelSize: 0.02, bevelSegments: 2, curveSegments: 4 }); g.translate(0, 0, -0.27); g.rotateY(-Math.PI / 2); return g; });
        o = this.mesh(g, red ? new T.MeshStandardMaterial({ color: 0xb32f2a, roughness: 0.5 }) : soft, X, 0.1, Z); const l = new T.Mesh(shared('line', () => new T.BoxGeometry(0.56, 0.03, 0.06)), line); l.position.y = 0.222; o.add(l);
      } else if (c.kind === 'wheel') {
        const R = c.r / 100, g = new T.LatheGeometry([[0, 0.2], [R * 0.86, 0.22], [R * 0.93, 0.25], [R - 0.02, 0.22], [R, 0.15], [R, 0]].map(p => new T.Vector2(...p)), 90), p = g.attributes.position;
        for (let i = 0; i < p.count; i++) { const x = p.getX(i), z = p.getZ(i), r = Math.hypot(x, z); if (r > R * 0.9) { const k = 1 + 0.009 * Math.sign(Math.sin(Math.atan2(z, x) * 45)); p.setX(i, x * k); p.setZ(i, z * k); } }
        g.computeVertexNormals(); o = this.mesh(g, new T.MeshStandardMaterial({ color: 0x292b2e, roughness: 0.42 }), X, 0, Z);
        const dent = texture(canvas(128, 128, g => { const a = g.createRadialGradient(64, 88, 6, 64, 64, 60); a.addColorStop(0, '#4c4e52'); a.addColorStop(0.55, '#202225'); a.addColorStop(0.94, '#08090a'); a.addColorStop(1, 'rgba(8,9,10,0)'); g.fillStyle = a; g.fillRect(0, 0, 128, 128); }));
        for (const a of [-0.9, 2.25]) { const d = new T.Mesh(new T.CircleGeometry(0.3, 32), new T.MeshBasicMaterial({ map: dent, transparent: true })); d.rotation.x = -Math.PI / 2; d.position.set(Math.cos(a) * R * 0.58, 0.228, Math.sin(a) * R * 0.58); o.add(d); }
        part.round = true;
      } else if (c.kind === 'knob' || c.kind === 'idle') {
        const R = c.r / 100, g = new T.LatheGeometry([[0, 0.5], [R * 0.72, 0.5], [R * 0.8, 0.46], [R * 0.9, 0.12], [R, 0.06], [R, 0]].map(p => new T.Vector2(...p)), 48);
        o = this.mesh(g, new T.MeshStandardMaterial({ color: c.kind === 'knob' ? 0x6b747b : 0x2b2d30, roughness: 0.55 }), X, 0, Z); const l = new T.Mesh(new T.BoxGeometry(0.05, 0.02, R * 0.62), line); l.position.set(0, 0.505, -R * 0.36); o.add(l); if (c.kind === 'idle') o.rotation.y = -0.4;
      } else if (c.kind === 'switch') { o = this.mesh(new T.CylinderGeometry(0.12, 0.14, 0.26, 24), new T.MeshStandardMaterial({ color: 0x6d757c, roughness: 0.4 }), X, 0.13, Z); this.mesh(block(0.44, 0.3, 0.03, 0.14, 0.01), soft, X, 0, Z);
      } else if (c.kind === 'power') { this.mesh(block(0.78, 0.26, 0.04, 0.05, 0.01), soft, X, 0, Z); o = this.mesh(block(0.34, 0.2, 0.17, 0.04, 0.02), new T.MeshStandardMaterial({ color: 0xc9cac4, roughness: 0.45 }), X, 0.02, Z); }
      part.o = o; part.y0 = o.position.y; part.x0 = o.position.x;
      if (c.led) part.led = this.led(wx(c.led[0]), wz(c.led[1])); if (c.lamp) part.lamp = this.led(wx(c.lamp[0]), wz(c.lamp[1]));
      if (part.lamp) { part.lamp.off.setHex(0x5d1f1d); part.lamp.was = -1; part.lamp.set(0); }
      if (part.led) part.led.set(0);
    }
    for (const [x, y] of [[187, 292], [336, 291]]) { const l = this.led(wx(x), wz(y)); l.off.setHex(0x5d1f1d); l.set(0); }
    for (const [x, y] of [[240, 235], [390, 233], [537, 148]]) { this.mesh(new T.CylinderGeometry(0.12, 0.14, 0.24, 24), soft, wx(x), 0.12, wz(y)); }
  }
  display() {
    const b = P.BEZEL, L = P.LCD, hood = new T.MeshStandardMaterial({ color: 0x17181a, roughness: 0.5 });
    this.mesh(block(b.w / 100, b.h / 100 , 0.2, 0.3, 0.07), hood, wx(b.x + b.w / 2), 0, wz(b.y + b.h / 2));
    this.mesh(block(3.62, 2.42, 0.02, 0.05, 0.005), new T.MeshStandardMaterial({ color: 0x0b0b0c, roughness: 0.12 }), wx(845), 0.2, wz(275));
    this.lcd = new T.DataTexture(new Uint8Array(128 * 64), 128, 64, T.RedFormat); this.lcd.magFilter = T.LinearFilter; this.lcd.minFilter = T.LinearFilter; this.lcd.flipY = true;
    this.lcdMat = new T.ShaderMaterial({
      uniforms: { t: { value: this.lcd }, on: { value: 0 }, bg: { value: new T.Color(0xffb30a) }, ink: { value: new T.Color(0x3b2200) }, off: { value: new T.Color(0x57533a) } }, toneMapped: false,
      vertexShader: 'varying vec2 v; void main() { v = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }',
      fragmentShader: `uniform sampler2D t; uniform float on; uniform vec3 bg, ink, off; varying vec2 v;
        void main() {
          vec2 q = (v - .5) * vec2(1.055, 1.075) + .5, p = q * vec2(128., 64.), w = fwidth(p), c = floor(p + .5), s = c + clamp((p - c) / w, -.5, .5);
          float a = texture2D(t, s / vec2(128., 64.)).r * step(0., q.x) * step(q.x, 1.) * step(0., q.y) * step(q.y, 1.);
          vec2 g = smoothstep(vec2(0.), w + .06, abs(p - c) + .02); a *= mix(1., .72 + .28 * min(g.x, g.y), step(max(w.x, w.y), .5));       // the gaps between the dots, when they are large enough to see
          vec2 e = v - .5; vec3 back = mix(off, bg * (1.08 - .5 * dot(e, e)), on);
          gl_FragColor = vec4(mix(back, mix(off * .8, ink, on), a * on * .93), 1.);
          #include <colorspace_fragment>
        }` });
    const m = new T.Mesh(new T.PlaneGeometry(L.w / 100, L.h / 100), this.lcdMat); m.rotation.x = -Math.PI / 2; m.position.set(wx(L.x + L.w / 2), 0.226, wz(L.y + L.h / 2)); this.s.add(m);
    this.shine = new T.PointLight(0xffb030, 0, 5, 1.6); this.shine.position.set(wx(843), 0.9, wz(275)); this.s.add(this.shine);
  }
  marks() {                                                 // rings around controls that something points at
    this.ringMat = new T.MeshBasicMaterial({ color: 0xffb60a, transparent: true, depthTest: false, depthWrite: false, toneMapped: false }); this.rings = new T.Group(); this.rings.renderOrder = 5; this.s.add(this.rings);
  }
  ring(c, grow = 0.12) {
    const w = c.w / 100 + grow * 2, h = (c.kind === 'fader' ? 1.2 : c.h / 100) + grow * 2, round = c.r || c.round, out = rounded(w, h, round ? w : 0.16), t = 0.055;
    out.holes.push(rounded(w - 2 * t, h - 2 * t, round ? w : 0.12)); const g = new T.ShapeGeometry(out, 16); g.rotateX(-Math.PI / 2); const o = new T.Mesh(g, this.ringMat); o.renderOrder = 5;
    o.position.set(wx(c.x), 0.3, c.kind === 'fader' ? wz(P.faderY(this.m.faders[c.fader])) : wz(c.y)); return o;
  }
  point(names = []) {
    const k = names.join(); if (k === this.pointed) return; this.pointed = k;
    this.rings.traverse(o => o.geometry?.dispose()); this.rings.clear(); for (const n of names) if (P.byName[n]) this.rings.add(this.ring(P.byName[n])); this.dirty = true;
  }
  resize() {
    const w = this.el.clientWidth, h = this.el.clientHeight; if (!w || !h) return; this.r.setPixelRatio(Math.min(2, devicePixelRatio || 1)); this.r.setSize(w, h, false);
    const c = this.cam; c.aspect = w / h; const tilt = this.tilt ?? 0.42, half = Math.tan(c.fov * Math.PI / 360), fit = Math.max(5.35 / half, 8.6 / (half * c.aspect)) + 0.6; this.dist = fit;
    c.position.set(0, Math.cos(tilt) * fit, Math.sin(tilt) * fit); c.lookAt(0, 0, 0.16); c.updateProjectionMatrix(); c.updateMatrixWorld(); this.dirty = true;
  }
  // where a point of the window meets the panel, in photo pixels
  pick(cx, cy, y = 0.15) {
    const b = this.el.getBoundingClientRect(), v = new T.Vector2((cx - b.left) / b.width * 2 - 1, 1 - (cy - b.top) / b.height * 2); this.ray.setFromCamera(v, this.cam);
    const { origin: o, direction: d } = this.ray.ray, t = (y - o.y) / d.y; return [px(o.x + d.x * t), py(o.z + d.z * t)];
  }
  screen(X, Y, Z) { const v = new T.Vector3(X, Y, Z).project(this.cam), b = this.el; return [(v.x + 1) / 2 * b.clientWidth, (1 - v.y) / 2 * b.clientHeight]; }

  update() {                                                // what the machine shows
    const m = this.m, s = m.state, b = s.lights, G = 0x2fe04e, R = 0xff2f26, O = 0xff8a12, on = m.on;
    if (this.seen !== m.seq) {
      this.seen = m.seq; const d = this.lcd.image.data, f = s.screen; for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) d[y * 128 + x] = f[(y >> 3) * 128 + x] >> (y & 7) & 1 ? 255 : 0;
      this.lcd.needsUpdate = true; this.dirty = true;
    }
    const lit = on ? 1 : 0; if (this.lcdMat.uniforms.on.value !== lit) { this.lcdMat.uniforms.on.value = lit; this.shine.intensity = lit * 1.4; this.dirty = true; }
    for (let k = 0; k < 9; k++) this.parts[k < 8 ? 'ST' + (k + 1) : 'MASTER'].led.set([0, R, G, O][P.led.status(b, k)]);
    for (const [n, v, c] of [['PLAY', P.led.play(b), G], ['STOP', P.led.stop(b), G], ['REC', P.led.rec(b), R]]) { const q = this.parts[n], to = v ? c : q.faint; if (q.col !== to) { q.col = to; q.sign.material.color.setHex(to); q.sign.material.toneMapped = !v; q.sign.material.needsUpdate = true; this.dirty = true; } }
    this.parts.TEMPO.lamp.set(b[9] ? R : 0);
    for (let k = 0; k < 8; k++) { const q = this.parts['PAD' + (k + 1)], v = b[8] >> k & 1 ? 0.85 : 0; if (q.mat.emissiveIntensity !== v) { q.mat.emissiveIntensity = v; this.dirty = true; } }
  }
  frame(dt) {                                               // returns whether something was drawn
    const m = this.m;
    for (const q of Object.values(this.parts)) {
      const c = q.c; let y = q.y0, x = q.x0;
      if (c.kind === 'key' || c.kind === 'pad') y = q.y0 - (m.held(c) ? q.travel : 0);
      else if (c.kind === 'fader') { const z = wz(P.faderY(m.faders[c.fader])); if (Math.abs(q.o.position.z - z) > 1e-4) { q.o.position.z = z; this.dirty = true; } continue; }
      else if (c.kind === 'wheel') { const a = -(m.turned || 0) * Math.PI / 12; if (Math.abs(q.o.rotation.y - a) > 1e-3) { q.o.rotation.y += (a - q.o.rotation.y) * Math.min(1, dt * 30); this.dirty = true; } continue; }
      else if (c.kind === 'knob') { const a = (0.75 - 1.5 * m.balance / 127) * Math.PI; if (q.o.rotation.y !== a) { q.o.rotation.y = a; this.dirty = true; } continue; }
      else if (c.kind === 'switch') x = q.x0 + (m.metro ? 0.1 : -0.1);
      else if (c.kind === 'power') x = q.x0 + (m.on || m.starting ? 0.18 : -0.18);
      if (Math.abs(q.o.position.y - y) > 1e-4) { q.o.position.y += (y - q.o.position.y) * Math.min(1, dt * 60); if (Math.abs(q.o.position.y - y) < 2e-3) q.o.position.y = y; this.dirty = true; }
      if (q.o.position.x !== x) { q.o.position.x = Math.abs(q.o.position.x - x) < 0.004 ? x : q.o.position.x + (x - q.o.position.x) * Math.min(1, dt * 25); this.dirty = true; }
    }
    if (this.rings.children.length) { this.pulse += dt * 5; this.ringMat.opacity = 0.62 + 0.38 * Math.sin(this.pulse); this.dirty = true; }
    if (!this.dirty) return false;
    this.dirty = false; this.r.render(this.s, this.cam); return true;
  }
}
