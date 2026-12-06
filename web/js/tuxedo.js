// A black cat with white socks and a white tie, as big as a real one: its back is about as high as the R8 is wide. It does not live on the desk
// but comes by. Now and then, when nobody has touched the R8 for a while, or when it is let onto the desk, it walks in from one side, over the
// R8 and out at the other, the way a cat crosses a desk in front of somebody. On the way it may stop and knead the pads with a fore paw, or,
// when the rubber hands are out, lower its head, bite a finger and tug at it until that hand is shaken. The camera is about as high as its
// back, so what the player sees is legs, paws and belly going by, a head that comes down into the picture, never the whole cat.
// A paw that comes down on pads plays them, softly: each paw is as wide as two or three of them. Of the rest only STOP gives way under it, so
// that a cat can change the music for a moment, or stop it, but not what has been made.
// The cat is drawn in its own units, 1 = 16 cm (its frame: +z ahead, +x on its left, y up from the desk); the desk's units are 16 mm.
import * as T from '../vendor/three/three.module.js';
import * as P from './panel.js';
import { INFO } from './machine.js';
import { N } from './hands.js';

const clamp = (v, a, b) => v < a ? a : v > b ? b : v, smooth = (a, b, v) => { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }, mix = (a, b, t) => a + (b - a) * t;
const turn = (a, b) => { const d = b - a; return d - 2 * Math.PI * Math.round(d / (2 * Math.PI)); };          // from one angle to another, the short way round
const S = 10, EDGE = P.BODY.w / 200, FRONT = P.wz(P.BODY.y + P.BODY.h), BACK = P.wz(P.BODY.y), ON = 0.02;    // the cat's units in the desk's; the R8's sides; its top
const L1 = 0.52, L2 = 0.5, HIGH = 1.1, PAW = 0.065, WIDE = 0.15, SOCK = 0.11;              // the two parts of a leg; the body's middle when it stands; a paw's height; how far beside the line; how high the white goes
const STRIDE = 1.15, DUTY = 0.62, FAST = 1.4, SWING = (1 - DUTY) * STRIDE / FAST;                             // a walk: each paw is down 62 % of a stride
const KNEAD = 3.2, UP = 0.6, BITE = 6;                      // kneading: how long, and the part of each press in the air; how long it holds a finger at most
// the legs in the order in which they lift: left hind, left fore, right hind, right fore. j: the joint in the body; at: the paw ahead of the middle
const LEGS = [[1, 0, 0], [1, 1, 0.25], [-1, 0, 0.5], [-1, 1, 0.75]].map(([s, f, off]) => ({ s, f: !!f, off, j: f ? [0.16 * s, -0.14, 0.66] : [0.17 * s, -0.08, -0.7], at: f ? 0.66 : -0.7 }));
const TOP = { pad: 0.17, key: 0.15, wheel: 0.21, fader: 0.32, knob: 0.5, idle: 0.5, switch: 0.26, power: 0.19 };    // what a paw stands on, on the R8
const MOUTH = new T.Vector3(0, -0.13, 0.24);                // in the head
const STOP = P.byName.STOP;

// What a paw at x, z presses: the pads under its soft part, and STOP. STOP only while no key is held, so that it is always a plain stop: held
// together with a step, FUNC, RHYTHM or EFFECT it would clear. Nor while a piece plays itself (m.perf), which holds EFFECT or F1 for a while
// inside the instrument, where m.down does not see it.
export const under = (m, x, z) => P.controls.filter(c => (c.kind === 'pad' || c === STOP && !m.down.size && !m.perf) && Math.hypot(Math.max(0, Math.abs(P.wx(c.x) - x) - c.w / 200) / 0.85, Math.max(0, Math.abs(P.wz(c.y) - z) - c.h / 200) / 0.7) < 1);

const mat = (c, r, o = {}) => new T.MeshPhysicalMaterial({ color: c, roughness: r, ...o });
const part = (g, m, to, x = 0, y = 0, z = 0) => { const q = new T.Mesh(g, m); q.position.set(x, y, z); q.castShadow = q.receiveShadow = true; to.add(q); return q; };
const ball = (r, w = 28, h = 20) => new T.SphereGeometry(r, w, h);

export function tuxedo(d, floor) {
  const m = d.m, o = new T.Group(), C = new T.Group(), B = new T.Group(), H0 = new T.Group(), H = new T.Group(), jaw = new T.Group(); o.add(C); C.add(B, H0); H0.add(H); H.add(jaw); C.visible = false; C.scale.setScalar(S);
  const hair = document.createElement('canvas'); hair.width = hair.height = 512; { const g = hair.getContext('2d'); g.fillStyle = '#808080'; g.fillRect(0, 0, 512, 512);          // fine strands, along the body
    for (let i = 0; i < 9000; i++) { const x = Math.random() * 512, y = Math.random() * 512, l = 6 + 14 * Math.random(), a = 0.25 * (Math.random() - 0.5); g.strokeStyle = `hsl(0 0% ${30 + 45 * Math.random()}%)`; g.lineWidth = 0.6 + Math.random(); g.beginPath(); g.moveTo(x, y); g.lineTo(x + l * Math.sin(a), y + l * Math.cos(a)); g.stroke(); } }
  const strands = new T.CanvasTexture(hair); strands.wrapS = strands.wrapT = T.RepeatWrapping; strands.repeat.set(3, 2); strands.anisotropy = 8;
  const sheen = { sheen: 1, sheenRoughness: 0.45, sheenColor: new T.Color(0x9aa0b8) }, fur = mat(0x1d1c21, 0.62, { ...sheen, bumpMap: strands, bumpScale: 1.4, roughnessMap: strands }), white = mat(0xf2efe8, 0.75, { sheen: 0.4, sheenColor: new T.Color(0xffffff) });
  // ---- the body: one long round piece, the hips, a chest that carries the tie; the neck between chest and head is stretched every frame
  const torso = part(new T.CapsuleGeometry(0.34, 1.3, 10, 24).rotateX(Math.PI / 2), fur, B); torso.scale.y = 1.15; part(ball(0.37), fur, B, 0, 0.02, -0.66).scale.set(1, 1.02, 1.1);
  const tie = document.createElement('canvas'); tie.width = 512; tie.height = 256; { const g = tie.getContext('2d'), X = 128; g.fillStyle = '#1a191d'; g.fillRect(0, 0, 512, 256); g.filter = 'blur(1.2px)'; g.fillStyle = '#f2efe8';      // the front of the sphere is at a quarter of its width
    g.beginPath(); g.moveTo(X - 15, 78); g.lineTo(X + 15, 78); g.lineTo(X + 9, 101); g.lineTo(X - 9, 101); g.fill();                            // the knot, under the chin
    g.beginPath(); g.moveTo(X - 7, 100); g.lineTo(X + 7, 100); g.lineTo(X + 27, 170); g.lineTo(X, 204); g.lineTo(X - 27, 170); g.fill(); }       // and the blade
  const tex = new T.CanvasTexture(tie); tex.colorSpace = T.SRGBColorSpace; tex.anisotropy = 8;
  const chest = part(ball(0.37, 40, 28), mat(0xffffff, 0.6, { map: tex, ...sheen }), B, 0, -0.03, 0.62), neck = part(new T.CapsuleGeometry(0.2, 0.3, 8, 16), fur, C);
  part(ball(0.28, 40, 28), fur, H).scale.set(1.15, 0.95, 1.05); for (const s of [-1, 1]) part(ball(0.11), fur, H, 0.073 * s, -0.095, 0.2).scale.set(1.1, 0.85, 0.9);
  part(ball(0.028, 16, 10), mat(0xd38a96, 0.5), H, 0, -0.035, 0.28).scale.set(1.4, 0.8, 0.9);
  jaw.position.set(0, -0.1, 0.1); part(ball(0.085), fur, jaw, 0, -0.035, 0.08).scale.set(0.85, 0.42, 1.05); part(ball(0.07, 16, 10), mat(0x7a2f3c, 0.5), jaw, 0, -0.012, 0.07).scale.set(0.8, 0.3, 1);
  const eyes = [-1, 1].map(s => {                           // yellow-green, with slits; they blink and squint
    const e = new T.Group(); e.position.set(0.112 * s, 0.03, 0.25); e.rotation.y = 0.28 * s; H.add(e);
    part(ball(0.065, 24, 16), new T.MeshStandardMaterial({ color: 0xd2de48, emissive: 0x2c3806, roughness: 0.2 }), e).scale.set(1, 1, 0.55); part(ball(0.065, 16, 12), mat(0x050505, 0.1, { clearcoat: 1 }), e, 0, 0, 0.025).scale.set(0.28, 0.9, 0.3);
    part(ball(0.014, 8, 6), new T.MeshBasicMaterial({ color: 0xffffff }), e, 0.02, 0.025, 0.042); return e;
  });
  const ears = [-1, 1].map(s => { const e = new T.Group(); e.position.set(0.17 * s, 0.2, -0.01); e.rotation.set(-0.15, 0, -0.38 * s); H.add(e); part(new T.ConeGeometry(0.13, 0.24, 24), fur, e, 0, 0.11, 0).scale.z = 0.42; part(new T.ConeGeometry(0.085, 0.17, 16), mat(0x6b4048, 0.7), e, 0, 0.09, 0.025).scale.z = 0.25; return e; });          // thin, like an ear, not a horn
  const wg = new T.BufferGeometry(); wg.setAttribute('position', new T.Float32BufferAttribute([-1, 1].flatMap(s => [-1, 0, 1].flatMap(k => [0.09 * s, -0.09, 0.235, 0.45 * s, -0.06 + 0.035 * k, 0.2 - 0.02 * Math.abs(k)])), 3)); H.add(new T.LineSegments(wg, new T.LineBasicMaterial({ color: 0xdedede, transparent: true, opacity: 0.8 })));
  // ---- legs: two parts each, thick at the body and thin at the paw, closed by round joints; white only just above the paw. Placed every frame
  // from the joint in the body to the paw. The tail: many balls close together, drawn at once
  const cone = (r0, r1) => new T.CylinderGeometry(r1, r0, 1, 18, 1, true);           // r0 at its start, r1 at its end, one unit long
  const legs = LEGS.map(l => ({ ...l, p: [0, 0, 0], from: [0, 0, 0], to: [0, 0, 0], u: 1, dur: SWING, on: [], ph: 0,
    g: { up: part(cone(l.f ? 0.11 : 0.16, l.f ? 0.07 : 0.085), fur, C), knee: part(ball(l.f ? 0.07 : 0.085, 16, 12), fur, C), low: part(cone(l.f ? 0.068 : 0.075, 0.056), fur, C),
      sock: part(cone(0.061, 0.052), white, C), ankle: part(ball(0.06, 16, 12), white, C), paw: part(ball(1, 20, 14), white, C) } }));
  for (const l of legs) l.g.paw.scale.set(0.11, 0.065, 0.14);
  const TAIL = 64, tail = new T.InstancedMesh(ball(1, 12, 8), fur, TAIL), tm = new T.Matrix4(), tq = new T.Quaternion(), tv = new T.Vector3(), ts = new T.Vector3(); tail.castShadow = true; tail.frustumCulled = false; C.add(tail);

  // ---- where it is and what it does. Paws that stand are kept in the desk's units, so that they stay where they are while the body goes on
  let mode = 'away', t = 0, since = 0, yaw = 0, tilt = 0, base = 0, crouch = 0, pitch = 0, lean = 0, blink = 3, look = 0, lookUp = 0, twitch = 0, reach = 0, gape = 0, aim = null, flick = 0;
  let route = null, s = 0, v = 0, cyc = 0, act = null, hurry = 1;
  const local = p => { const x = p[0] - C.position.x, z = p[2] - C.position.z, c = Math.cos(yaw), q = Math.sin(yaw); return [(x * c - z * q) / S, (p[1] - floor) / S, (x * q + z * c) / S]; };
  const on = (x, z) => Math.abs(x) < EDGE - 0.08 && z > BACK + 0.08 && z < FRONT - 0.08;
  const ground = (x, z) => { if (!on(x, z)) return floor; const c = P.at(P.px(x), P.py(z)); return (c ? TOP[c.kind] ?? ON : ON) - (c && m.held(c) ? 0.05 : 0); };
  const land = l => { if (l.p[1] < floor + 1 || l.on.length) return; l.on = under(m, l.p[0], l.p[2]); for (const c of l.on) m.press(c, true, 25 + Math.floor(Math.random() * 45), 'cat'); };
  const lift = l => { for (const c of l.on) m.press(c, false, 0, 'cat'); l.on = []; };
  const letGo = () => { const b = route?.stops.find(q => q.bite)?.bite; if (b && b.f.bite === b.mark) b.f.bite = null; };
  const release = () => { legs.forEach(lift); letGo(); };

  // ---- the way: in from one side, over the R8, out at the other; on the way perhaps a stop. Its near side is towards the player
  function plan() {
    const hs = d.hands?.(), dir = Math.random() < 0.5 ? -1 : 1; let stop = null, z = 1.2 + 2 * Math.random();
    if (hs) {                                               // the hands are out: it goes for the last free finger of one of them, with its head
      const h = hs.hands[Math.random() < 0.5 ? 0 : 1], f = [...h.fingers].reverse().find(f => !f.pin && !f.bite);
      if (f) { const x = f.x[3 * N - 3], q = f.x[3 * N - 1]; z = clamp(q - 3, -3.4, 3.2); stop = { bite: { h, f, mark: null, tip: [x, q] }, at: [x - dir * 9, z] }; }
    }
    if (!stop && Math.random() < 0.75) { z = P.wz(973) - WIDE * S; stop = { knead: true, at: [-5.4 + 5 * Math.random() - dir * LEGS[1].at * S, z] }; }      // the near fore paw on the pads
    const pts = [[-dir * 46, z + 3 * (Math.random() - 0.5)], stop ? stop.at : [8 * (Math.random() - 0.5), z], [dir * 46, z + 3 * (Math.random() - 0.5)]], at = [0];
    for (let n = 1; n < pts.length; n++) at.push(at[n - 1] + Math.hypot(pts[n][0] - pts[n - 1][0], pts[n][1] - pts[n - 1][1]));
    const stops = [{ s: at[2], end: true }]; if (stop) { stop.s = at[1]; stops.unshift(stop); } return { pts, at, stops, k: 0 };
  }
  function pose(q) {                                        // where on the way: [x, z, direction]
    const { pts, at } = route; let i = 1; while (i < pts.length - 1 && at[i] < q) i++;
    const a = pts[i - 1], b = pts[i], l = at[i] - at[i - 1] || 1, u = clamp((q - at[i - 1]) / l, 0, 1); return [mix(a[0], b[0], u), mix(a[1], b[1], u), Math.atan2(b[0] - a[0], b[1] - a[1])];
  }
  function stand(l, q) {                                    // where a paw goes when the body is at q on the way
    const [x, z] = pose(q), w = pose(q + 1e-3)[2], c = Math.cos(w), n = Math.sin(w), X = l.s * WIDE * S, Z = l.at * S;
    const px = x + X * c + Z * n + 0.3 * (Math.random() - 0.5), pz = z - X * n + Z * c + 0.3 * (Math.random() - 0.5); return [px, ground(px, pz) + PAW * S, pz];
  }
  const step = (l, to, dur) => { lift(l); l.from = [...l.p]; l.to = to; l.u = 0; l.dur = dur; };
  const planted = () => legs.every(l => l.u >= 1);

  function come() {
    if (mode !== 'away') return; route = plan(); mode = 'walk'; act = 'go'; s = 0; cyc = 0; v = FAST * S * 0.8; hurry = 1; reach = gape = crouch = pitch = 0; aim = null; since = 0;
    const [x, z, w] = pose(0); C.position.set(x, 0, z); yaw = w; for (const l of legs) { l.p = stand(l, 0); l.u = 1; l.on = []; } C.visible = true;
  }
  function away() { release(); mode = 'away'; route = null; C.visible = false; since = 0; }

  function tick(dt) {
    t += dt; since += dt;
    if (mode === 'away') { if (since > 40 && Math.random() < dt / 30 && !d.calm?.() && m.on && performance.now() - d.touched > 20000 && !(m.state.info[INFO.REC] > 0)) come(); return; }
    const stop = route.stops[route.k];
    if (act === 'go') {
      const left = stop.s - s, top = FAST * S * hurry, want = stop.end ? top : Math.min(top, Math.sqrt(2 * 2.4 * S * Math.max(0, left))); v = v < want ? Math.min(want, v + 2.8 * S * dt) : want;
      const ds = Math.min(v * dt, Math.max(0, left)), c0 = cyc; s += ds; cyc += ds / (STRIDE * S);
      for (const l of legs) if (l.u >= 1 && Math.floor(c0 - l.off) !== Math.floor(cyc - l.off)) step(l, stand(l, Math.min(stop.s, s + S * STRIDE * ((1 - DUTY) * v / (FAST * S) + DUTY / 2))), SWING / hurry);
      if (left <= 1e-4) { if (stop.end) return away(); act = 'settle'; v = 0; }
    } else if (act === 'settle' && planted()) {           // the paws it left behind come under it, one by one
      const l = legs.find(l => { const q = stand(l, s); return Math.hypot(q[0] - l.p[0], q[2] - l.p[2]) > 0.25 * S; });
      if (l) step(l, stand(l, s), 0.25); else { act = stop.knead ? 'knead' : 'bite'; lean = 0; if (stop.knead) for (const l of legs) if (l.f) { l.ph = l.s > 0 ? UP : 0.1; if (l.ph < UP) lift(l); } }
    } else if (act === 'knead') {                         // the fore paws in turn, never both down at once, so that every press is heard; eyes nearly shut
      lean += dt; crouch = 0.12 * smooth(0, 0.5, lean); pitch = -0.08 * smooth(0, 0.5, lean); let up = false;
      for (const l of legs) if (l.f) {
        if (lean < KNEAD || l.ph < UP) { const q = l.ph + dt * 1.3; if (l.ph < UP && q >= UP) land(l); if (q < 1) l.ph = q; else if (lean < KNEAD) { lift(l); l.ph = q - 1; } else l.ph = UP; }
        if (l.ph < UP) up = true;
      }
      if (lean >= KNEAD && !up) { route.k++; act = 'go'; v = 0; }
    } else if (act === 'bite') {                          // down to the finger, mouth open, shut; then it tugs, and shakes it, until the hand shakes it off
      lean += dt; const b = stop.bite, f = b.f, tip = [f.x[3 * N - 3], f.x[3 * N - 2], f.x[3 * N - 1]]; crouch = 0.55 * smooth(0, 0.8, lean); pitch = -0.4 * smooth(0, 0.8, lean);
      if (!b.mark) {
        const gone = f.pin || f.bite || Math.hypot(tip[0] - b.tip[0], tip[2] - b.tip[1]) > 0.6 * S;
        if (gone && lean > 0.2) { b.done = true; aim = null; }
        else if (lean < 1) { aim = [tip[0], tip[1] + 0.9, tip[2] - 0.5]; reach = smooth(0, 1, lean); }
        else if (lean < 1.35) { aim = tip; gape = 1; }
        else { b.mark = f.bite = [...tip]; b.at = lean; gape = 0; b.grip = [...tip]; }
      } else if (f.bite !== b.mark) { b.done = true; hurry = 1.6; twitch = 1; aim = null; }       // shaken off: it gives up, in a hurry
      else {
        const u = lean - b.at, pull = smooth(0, 1.2, u), side = 0.5 * Math.sin(u * 23) * smooth(0.6, 1, u), c = Math.cos(yaw), n = Math.sin(yaw);
        aim = [b.grip[0] - n * 2.5 * pull + c * side, b.grip[1] + 4 * pull, b.grip[2] - c * 2.5 * pull - n * side]; b.mark[0] = aim[0]; b.mark[1] = aim[1]; b.mark[2] = aim[2];
        if (u > BITE) { f.bite = null; b.done = true; aim = null; }
      }
      if (b.done) { reach = Math.max(0, reach - dt * 2); crouch = 0.55 * reach; pitch = -0.4 * reach; if (!reach) { route.k++; act = 'go'; v = 0; } }
    }
    const [x, z] = pose(s), w = pose(s + 1e-3)[2]; C.position.x = x; C.position.z = z; yaw += turn(yaw, w) * (1 - Math.exp(-dt * (act === 'go' ? 4 : 2)));
    for (const l of legs) if (l.u < 1) { l.u = Math.min(1, l.u + dt / l.dur); const e = smooth(0, 1, l.u); for (const i of [0, 2]) l.p[i] = mix(l.from[i], l.to[i], e); l.p[1] = mix(l.from[1], l.to[1], e) + 0.12 * S * Math.sin(Math.PI * l.u); if (l.u >= 1) { l.p = [...l.to]; land(l); } }
      else l.p[1] = ground(l.p[0], l.p[2]) + PAW * S;
    const fy = (legs[1].p[1] + legs[3].p[1]) / 2, hy = (legs[0].p[1] + legs[2].p[1]) / 2, want = ((fy + hy) / 2 - PAW * S - floor) / S;      // on the R8 with two paws, on the desk with two
    base += (want - base) * (1 - Math.exp(-dt * 8)); route.tilt = Math.atan2(fy - hy, (LEGS[1].at - LEGS[0].at) * S); C.rotation.y = yaw;
  }

  // ---- the pose of the moment, from the state above, in the cat's own units
  const J = [0, 0, 0], Y = new T.Vector3(0, 1, 0), dir = new T.Vector3(), mo = new T.Vector3();
  function bone(mesh, a, b, len) { dir.set(b[0] - a[0], b[1] - a[1], b[2] - a[2]); const l = dir.length() || 1; mesh.position.set((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2); mesh.quaternion.setFromUnitVectors(Y, dir.divideScalar(l)); if (len) mesh.scale.y = l / len; }
  function place(e) {
    const p = pitch + (route?.tilt || 0), by = base + HIGH - crouch + 0.02 * Math.sin(4 * Math.PI * cyc), c = Math.cos(p), n = Math.sin(p), kneading = act === 'knead', at = (y, z) => [0, by + y * c + z * n, -y * n + z * c];
    B.position.set(0, by, 0); B.rotation.x = -p; chest.rotation.x = p * 0.7; torso.scale.y = 1.15 * (1 + 0.02 * Math.sin(t * 2.3));          // it breathes
    // the head: level, ahead of the chest, or down at a finger with its mouth on it
    const cam = d.s.cam.position, camYaw = turn(yaw, Math.atan2(cam.x - C.position.x, cam.z - C.position.z));
    const q = aim && local(aim), toward = q ? clamp(Math.atan2(q[0], q[2] - 0.6), -1.2, 1.2) : 0;           // a head that goes for a finger turns to it
    look += ((aim ? toward : kneading ? clamp(camYaw, -0.6, 0.6) : 0.3 * Math.sin(t * 0.6)) - look) * (1 - Math.exp(-e.dt * 4));
    lookUp += ((aim ? -0.7 : kneading ? 0.15 : -0.1) - lookUp) * (1 - Math.exp(-e.dt * 4)); tilt += ((aim ? 0.5 * Math.sign(local([cam.x, cam.y, cam.z])[0] || 1) : 0) - tilt) * (1 - Math.exp(-e.dt * 4));          // it bites from the side, its face turned up
    H0.rotation.set(-lookUp, look, tilt + 0.06 * Math.sin(t * 0.9), 'YXZ'); jaw.rotation.x += (gape * 0.55 - jaw.rotation.x) * Math.min(1, e.dt * 14);
    const rest = at(0.42, 1.12); let hp = rest;
    if (aim || reach > 0) { if (q) { mo.copy(MOUTH).applyEuler(H0.rotation); route.head = [q[0] - mo.x, q[1] - mo.y, q[2] - mo.z]; } if (route.head) hp = rest.map((v, i) => mix(v, route.head[i], smooth(0, 1, reach))); }
    H0.position.set(...hp); bone(neck, at(0.16, 0.78), [hp[0], hp[1] - 0.05, hp[2] - 0.12], 0.7);
    blink -= e.dt; if (blink < -0.14) blink = 2.5 + 4 * Math.random(); const shut = kneading ? 0.3 : blink < 0 ? 0.1 : 1; for (const q of eyes) q.scale.y += (shut - q.scale.y) * Math.min(1, e.dt * 25);
    twitch = Math.max(0, twitch - e.dt * 4); if (Math.random() < e.dt / 6) twitch = 1; ears.forEach((q, i) => { q.rotation.z = (i ? -0.38 : 0.38) + (i ? -1 : 1) * 0.28 * Math.sin(twitch * Math.PI); });
    // the legs: two bones from the joint to the ankle, elbows back, knees forward
    for (const l of legs) {
      [J[0], J[1], J[2]] = at(l.j[1], l.j[2]); J[0] = l.j[0];
      const w = local(l.p); if (kneading && l.f && l.ph < UP) { const h = Math.sin(Math.PI * l.ph / UP); w[1] += 0.1 * h; w[2] -= 0.04 * h; }
      let dx = w[0] - J[0], dy = w[1] + 0.035 - J[1], dz = w[2] - 0.04 - J[2], D = Math.hypot(dx, dy, dz); const max = L1 + L2 - 1e-3; if (D > max) { const f = max / D; dx *= f; dy *= f; dz *= f; D = max; }
      D = Math.max(D, 0.05); const ux = dx / D, uy = dy / D, uz = dz / D, a = (L1 * L1 - L2 * L2 + D * D) / (2 * D), h = Math.sqrt(Math.max(0, L1 * L1 - a * a));
      let qx = 0, qy = 0, qz = l.f ? -1 : 1; const dq = qz * uz; qx -= dq * ux; qy -= dq * uy; qz -= dq * uz; const ql = Math.hypot(qx, qy, qz) || 1;
      const K = [J[0] + ux * a + qx / ql * h, J[1] + uy * a + qy / ql * h, J[2] + uz * a + qz / ql * h], A = [J[0] + dx, J[1] + dy, J[2] + dz];
      bone(l.g.up, J, K, 1); l.g.knee.position.set(...K); bone(l.g.low, K, A, 1); l.g.ankle.position.set(...A); const k = SOCK / L2; bone(l.g.sock, A, [A[0] + (K[0] - A[0]) * k, A[1] + (K[1] - A[1]) * k, A[2] + (K[2] - A[2]) * k], 1);
      l.g.paw.position.set(A[0], A[1] - 0.035, A[2] + 0.04);
    }
    // the tail, up like a question mark, swaying; the tip keeps the beat
    flick = e.play ? Math.exp(-7 * (e.beat - Math.floor(e.beat))) : 0; let [, y, z] = at(0.1, -0.98), x = 0; const ds = 1.9 / (TAIL - 1);
    for (let i = 0; i < TAIL; i++) { const u = i / (TAIL - 1), el = 0.35 + 1.5 * u ** 1.3 + 0.3 * flick * u; if (i) { x += 0.4 * ds * Math.sin(t * 2.2 - u * 2.5) * u; y += ds * Math.sin(el); z -= ds * Math.cos(el); } tail.setMatrixAt(i, tm.compose(tv.set(x, y, z), tq, ts.setScalar(mix(0.08, 0.045, u)))); }
    tail.instanceMatrix.needsUpdate = true;
  }

  const me = {
    o, r: 0, fixed: true,
    get busy() { return mode !== 'away'; },
    get doing() { return mode === 'walk' ? act : mode; },          // away, go, settle, knead, bite
    go(dt, e) { if (mode === 'away' && dt > 0) { tick(Math.min(dt, 0.1)); if (mode === 'away') return; } else for (let left = Math.min(dt, 0.1); left > 1e-6; left -= 1 / 60) tick(Math.min(left, 1 / 60)); if (mode !== 'away') place({ ...e, dt: Math.min(dt, 0.1) }); },
    poke: come, arrive: come, away, release,
  };
  return me;
}
