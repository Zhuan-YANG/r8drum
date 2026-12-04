import { Machine } from './machine.js';
import { Scene, keyLabel } from './scene.js';
import { Input } from './input.js';
import { Coach } from './coach.js';
import * as P from './panel.js';
import { lang, setLang, onLang, t } from './strings.js';

const $ = s => document.querySelector(s), test = new URLSearchParams(location.search).has('test');
const m = new Machine(), scene = new Scene($('#panel'), m, { lang, keep: test }), input = new Input(scene, m), coach = new Coach($('#coach'), m, scene);
Object.assign(globalThis, { r8: { m, scene, input, coach, P } });           // for the curious, and for the tests

// ---- language, pages
$('#lang').onclick = () => setLang(lang === 'zh' ? 'en' : 'zh');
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

// ---- the name of what the mouse is on
const tip = $('#tip');
input.addEventListener('hover', ({ detail: c }) => {
  tip.hidden = !c || !P.fn(c, lang); if (tip.hidden) return;
  const own = P.fn(c, lang), printed = c.text && c.text.toUpperCase() !== own.toUpperCase() ? `<small>${c.text}</small>` : ''; tip.innerHTML = own + printed + (c.code ? `<kbd>${keyLabel(c.code)}</kbd>` : '');
  const [x, y] = scene.screen((c.x - 800) / 100, 0.3, ((c.kind === 'fader' ? P.faderY(m.faders[c.fader]) - 62 : c.y - c.h / 2) - 560) / 100); tip.style.left = Math.max(60, Math.min(scene.el.clientWidth - 60, x)) + 'px'; tip.style.top = Math.max(30, y - 6) + 'px';
});
input.addEventListener('dead', () => scene.point([])); // the ring comes back with the next tick of the coach
input.addEventListener('dead', () => setTimeout(() => coach.tick(), 120));

// ---- the desk
const pressed = () => { for (const b of $('#out').children) b.setAttribute('aria-pressed', b.value === m.monitor); };
$('#out').onclick = e => { if (e.target.value) { m.listen(e.target.value); pressed(); } }; pressed();
$('#vol').oninput = e => { m.volume = e.target.value ** 2; m.listen(m.monitor); }; m.volume = $('#vol').value ** 2;
$('#tape').onchange = e => scene.reprint({ tape: e.target.checked }); $('#letters').onchange = e => scene.reprint({ letters: e.target.checked }); $('#hold').onchange = e => { input.lockMode = e.target.checked; if (!input.lockMode) input.release(); };

// ---- every frame
let last = performance.now();
function frame(now) { const dt = Math.min(0.1, (now - last) / 1000); last = now; if (!scene.el.closest('.page').hidden) scene.frame(dt); requestAnimationFrame(frame); }
new ResizeObserver(() => scene.resize()).observe(scene.el.parentElement);
page(); show(); requestAnimationFrame(frame);
