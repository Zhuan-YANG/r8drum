import { Machine } from './machine.js';
import { Scene, keyLabel } from './scene.js';
import { Input } from './input.js';
import { Coach } from './coach.js';
import { Hands } from './hands.js';
import { HandsView, LOOKS } from './handmesh.js';
import { Controls } from './gamepad.js';
import { Decor, SETS, SURFACES, THINGS } from './decor.js';
import { Sounds } from './sounds.js';
import { Files } from './files.js';
import { Midi } from './midi.js';
import { Install } from './install.js';
import { setting } from './store.js';
import * as P from './panel.js';
import { lang, setLang, onLang, t, pick } from './strings.js';

const $ = s => document.querySelector(s), test = new URLSearchParams(location.search).has('test');
const m = new Machine(), scene = new Scene($('#panel'), m, { lang, keep: test }), input = new Input(scene, m), coach = new Coach($('#coach'), m, scene);
const hands = new Hands(m), view = new HandsView(scene, hands), pads = new Controls(hands), decor = new Decor(scene, m), sounds = new Sounds($('#sounds'), m), files = new Files($('#files'), m), midi = new Midi($('#midi'), m), install = new Install($('#install'));
Object.assign(globalThis, { r8: { sounds, files, midi, install, decor, hands, view, pads, m, scene, input, coach, P } });           // for the curious, and for the tests

// ---- language, pages
$('#lang').onclick = () => setLang(lang === 'zh' ? 'en' : 'zh');
$('#source').hidden = !$('#source').getAttribute('href');           // R8DRUM's repository, once index.html has its address
onLang(() => { $('#lang').textContent = lang === 'zh' ? 'English' : '中文'; scene.reprint({ lang }); });
setLang(lang);
function page() {
  const id = location.hash.slice(1) || 'play', all = [...document.querySelectorAll('.page')], now = all.find(p => p.id === id) || all[0];
  for (const p of all) p.hidden = p !== now; for (const a of document.querySelectorAll('#tabs a')) a.toggleAttribute('aria-current', a.hash === '#' + now.id);
  for (const a of document.querySelectorAll('#tabs a[aria-current]')) a.setAttribute('aria-current', 'page');
  scene.resize(); dispatchEvent(new CustomEvent('page', { detail: now.id }));
}
addEventListener('hashchange', page);

// ---- what the machine shows
const lcd = $('#lcd').getContext('2d'), picture = new ImageData(132, 68), small = new OffscreenCanvas(132, 68), sg = small.getContext('2d');
function screen() {
  const on = m.on, d = picture.data, f = m.state.screen, bg = on ? [255, 179, 10] : [87, 83, 58], ink = [59, 34, 0];
  for (let y = 0; y < 68; y++) for (let x = 0; x < 132; x++) {
    const X = x - 2, Y = y - 2, a = on && X >= 0 && X < 128 && Y >= 0 && Y < 64 && f[(Y >> 3) * 128 + X] >> (Y & 7) & 1, c = a ? ink : bg, i = 4 * (y * 132 + x); d[i] = c[0]; d[i + 1] = c[1]; d[i + 2] = c[2]; d[i + 3] = 255;
  }
  sg.putImageData(picture, 0, 0); lcd.imageSmoothingEnabled = false; lcd.drawImage(small, 0, 0, 396, 204);
}
let seen = -1; const show = () => { scene.update(); if (seen !== m.seq) { seen = m.seq; screen(); } };
m.addEventListener('state', show); m.addEventListener('power', () => { seen = -1; show(); });
m.addEventListener('error', e => { $('#fault').hidden = false; $('#fault').textContent = t('启动不了：', 'It did not start: ') + e.detail; });

// ---- the name of what the mouse is on: R8DRUM's, or before it runs (c/stock.c) what is printed on the R8, also without the tape
const named = c => m.state.boot && c.kind === 'key' && (c.text || c.face) || P.fn(c, lang);
m.addEventListener('state', () => { const tape = !m.state.boot && $('#tape').checked; if (tape !== scene.opts.tape) scene.reprint({ tape }); });
const tip = $('#tip');
input.addEventListener('hover', ({ detail: c }) => {
  tip.hidden = !c || (view.o.visible && pads.used === 'pad') || !named(c); if (tip.hidden) return;
  const own = named(c), printed = c.text && c.text.toUpperCase() !== own.toUpperCase() ? `<small>${c.text}</small>` : ''; tip.innerHTML = own + printed + (c.code ? `<kbd>${keyLabel(c.code)}</kbd>` : '');
  const [x, y] = scene.screen((c.x - 800) / 100, 0.3, ((c.kind === 'fader' ? P.faderY(m.faders[c.fader]) - 62 : c.y - c.h / 2) - 560) / 100); tip.style.left = Math.max(60, Math.min(scene.el.clientWidth - 60, x)) + 'px'; tip.style.top = Math.max(30, y - 6) + 'px';
});
input.addEventListener('dead', () => scene.point([])); // the ring comes back with the next tick of the coach
input.addEventListener('dead', () => setTimeout(() => coach.tick(), 120));

// ---- the rubber hands: from the list, with the first button of a gamepad, or with their lesson
const marks = ['#atl', '#atr'].map($), look = $('#look'); let poll = 0, here = true;
hands.tell = (what, h) => {
  const i = hands.hands.indexOf(h); if (what === 'full') pads.rumble(i);
  if (what === 'power') m.power().catch(() => {}); if (what === 'press' && h.stack.at(-1).pin.c) input.used(h.stack.at(-1).pin.c); if (what === 'flick') pads.rumble(i, 0.35, 50);
};
function wear(name) {
  const on = !!name, was = view.o.visible; look.value = name; view.show(name); nailed(name); input.first = on ? (code, down) => here && pads.key(code, down, performance.now()) : null; $('#legend').hidden = !on; tip.hidden = true;
  if (!on) { pads.clear(); for (const e of marks) e.hidden = true; } if (on !== was) input.release();
  clearInterval(poll); poll = on ? setInterval(() => { if (here) pads.poll(navigator.getGamepads?.() || [], performance.now()); }, 4) : 0;              // more often than the picture, for the sake of the rhythm
  if (on) setting.set('hands', name);
}
// the colour of the nails, kept like the hands
const NAILS = [['', ['不涂', 'None']], ['#e0245e', ['樱桃红', 'Cherry']], ['#ff8a5c', ['珊瑚', 'Coral']], ['#b48cff', ['薰衣草', 'Lavender']], ['#5fd3b0', ['薄荷', 'Mint']], ['#4aa3ff', ['天蓝', 'Sky blue']], ['#26222b', ['黑', 'Black']]];
const nails = $('#nails'), own = Object.assign(document.createElement('input'), { type: 'color' });
function polish(c) {
  view.nails(c); setting.set('nails', c);
  for (const b of nails.querySelectorAll('button')) b.setAttribute('aria-pressed', b.value === c); own.classList.toggle('on', !!c && !NAILS.some(([v]) => v === c)); if (c) own.value = c;
}
function nailed(name) { const has = !!LOOKS[name]?.nails; $('#nailrow').hidden = !name; $('#gloved').hidden = !name || has; for (const b of nails.children) b.disabled = !has; }
for (const [c] of NAILS) { const b = document.createElement('button'); b.type = 'button'; b.value = c; if (c) b.style.setProperty('--c', c); b.onclick = () => polish(c); nails.append(b); }
own.oninput = () => polish(own.value); nails.append(own);
onLang(() => { [...nails.querySelectorAll('button')].forEach((b, i) => { b.title = pick(NAILS[i][1]); b.setAttribute('aria-label', b.title); }); own.title = t('自己调一个颜色', 'A colour of your own'); own.setAttribute('aria-label', own.title); });
polish(setting.get('nails') ?? NAILS[1][0]);
const favourite = () => { const n = setting.get('hands'); return n in LOOKS ? n : 'rubber'; };
for (const [k, l] of Object.entries(LOOKS)) look.add(new Option('', k)); onLang(() => { [...look.options].forEach(o => { o.text = o.value ? pick(LOOKS[o.value].name) : t('不用', 'Off'); }); });
look.onchange = () => { wear(look.value); look.blur(); };
addEventListener('gamepadconnected', () => { if (!view.o.visible && here) wear(favourite()); });
addEventListener('blur', () => { pads.clear(); decor.release(); }); addEventListener('page', e => { here = e.detail === 'play'; input.enabled = here; if (!here) { pads.clear(); input.release(); decor.release(); } });
$('#projects').onclick = () => files.show();
coach.hands = hands; coach.wear = () => { if (!view.o.visible) wear(favourite()); }; decor.calm = () => test || coach.busy;          // the cat does not walk over a lesson
hands.beat = () => decor.play ? decor.beat : null; decor.hands = () => view.o.visible ? hands : null;           // the hands shake with the music; the cat bites them
function label(h, e) {                                      // beside the ring: what the finger would press, or what it moves
  const c = h.on, f = h.stack.at(-1), moving = f && f.pin.c && /fader|knob|wheel/.test(f.pin.c.kind), s = !h.next ? t('手指用完了', 'No finger left') : c && named(c) ? named(c) + (moving && c === f.pin.c && c.kind === 'fader' ? ' ' + m.faders[c.fader] : '') : '';
  e.hidden = !s; if (!s) return; if (e.textContent !== s) e.textContent = s;
  const [x, y] = scene.screen(c ? P.wx(c.x) : h.cur[0], 0.3, c ? c.kind === 'fader' ? P.wz(P.faderY(m.faders[c.fader])) - 0.75 : P.wz(c.y - c.h / 2) - 0.1 : h.cur[1] - 0.3); e.style.transform = `translate(${x}px, ${Math.max(26, y)}px) translate(-50%, -100%)`;
}

// ---- some browsers don't take a gamepad's button for the click that they want before there is sound
const wake = () => m.ctx?.resume(); for (const n of ['pointerdown', 'keydown']) addEventListener(n, () => { if (m.ctx?.state === 'suspended') wake(); });
m.addEventListener('power', () => setTimeout(() => { if (m.on && m.ctx.state === 'suspended') { const f = $('#fault'); f.hidden = false; f.textContent = t('浏览器要你先点一下页面，才会出声。', 'The browser wants one click on the page before it plays sound.'); m.ctx.onstatechange = () => { if (m.ctx.state === 'running') f.hidden = true; }; } }, 600));

// ---- the desk
const pressed = () => { for (const b of $('#out').children) b.setAttribute('aria-pressed', b.value === m.monitor); };
$('#out').onclick = e => { if (e.target.value) { m.listen(e.target.value); pressed(); } }; pressed();
$('#vol').oninput = e => { m.volume = e.target.value ** 2; m.listen(m.monitor); }; m.volume = $('#vol').value ** 2;
$('#tape').onchange = e => scene.reprint({ tape: e.target.checked }); $('#letters').onchange = e => scene.reprint({ letters: e.target.checked }); $('#hold').onchange = e => { input.lockMode = e.target.checked; if (!input.lockMode) input.release(); };

// ---- the table it lies on, and what stands there
const sets = $('#sets'), table = $('#table'), things = $('#things');
for (const k in SETS) { const b = document.createElement('button'); b.type = 'button'; b.value = k; b.onclick = () => { decor.dress(k); desk(); }; sets.append(b); }
for (const [k, s] of Object.entries(SURFACES)) { const b = document.createElement('button'); b.type = 'button'; b.value = k; b.innerHTML = `<i style="background: ${s.chip}"></i><span></span>`; b.onclick = () => { decor.surface(k); desk(); }; table.append(b); }
for (const k in THINGS) { const b = document.createElement('button'); b.type = 'button'; b.value = k; b.onclick = () => { decor.put(k, !decor.store.on[k]); if (decor.store.on[k]) decor.things[k].arrive?.(); desk(); }; things.append(b); }          // a cat that is let in comes by at once
function desk() { for (const b of sets.children) { b.setAttribute('aria-pressed', decor.dressed(b.value)); b.textContent = pick(SETS[b.value].name); } for (const b of table.children) { b.setAttribute('aria-pressed', b.value === decor.store.surface); b.lastChild.textContent = pick(SURFACES[b.value].name); } for (const b of things.children) { b.setAttribute('aria-pressed', !!decor.store.on[b.value]); b.textContent = pick(THINGS[b.value].name); } }
onLang(desk);

// ---- every frame
let last = performance.now();
function frame(now) { const dt = Math.min(0.1, (now - last) / 1000); last = now; if (here) { if (view.o.visible) { pads.tick(dt, now); hands.advance(dt); view.update(); hands.hands.forEach((h, i) => label(h, marks[i])); } decor.frame(dt); scene.frame(dt); } requestAnimationFrame(frame); }
new ResizeObserver(() => scene.resize()).observe(scene.el.parentElement);
page(); show(); requestAnimationFrame(frame);
