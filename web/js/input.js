// Mouse, touch and computer keyboard on the panel. A press lasts as long as the button or the finger; the right button (or a long touch with
// `lock` on) locks a key down, so that one pointer can work combinations. Faders are dragged, the wheel is turned round or scrolled.
import * as P from './panel.js';

export class Input extends EventTarget {
  constructor(scene, machine) {
    super(); this.s = scene; this.m = machine; this.p = new Map(); this.locked = new Set(); this.keys = new Map(); this.enabled = true; this.lockMode = false; this.first = null;
    const el = scene.el; el.style.touchAction = 'none';
    el.addEventListener('pointerdown', e => this.begin(e)); el.addEventListener('pointermove', e => this.move(e));
    for (const n of ['pointerup', 'pointercancel']) el.addEventListener(n, e => this.end(e));
    el.addEventListener('pointerleave', () => this.over(null)); el.addEventListener('contextmenu', e => e.preventDefault());
    el.addEventListener('wheel', e => { if (!this.enabled) return; e.preventDefault(); this.scroll(e); }, { passive: false });
    addEventListener('keydown', e => this.key(e, true)); addEventListener('keyup', e => this.key(e, false)); addEventListener('blur', () => this.release());
    this.codes = new Map(P.controls.filter(c => c.code).map(c => [c.code, c]));
  }
  hit(e) { const [x, y] = this.s.pick(e.clientX, e.clientY); return [P.at(x, y, e.pointerType === 'touch' ? 14 : 5), x, y]; }
  over(c) { if (c !== this.hover) { this.hover = c; this.dispatchEvent(new CustomEvent('hover', { detail: c })); } this.s.el.style.cursor = !c ? 'default' : c.kind === 'fader' || c.kind === 'wheel' || c.kind === 'knob' ? 'grab' : 'pointer'; }
  used(c) { this.dispatchEvent(new CustomEvent('used', { detail: c })); }
  begin(e) {
    if (!this.enabled) return;
    const [c, x, y] = this.hit(e); if (!c) return;
    const m = this.m; this.s.el.setPointerCapture(e.pointerId); this.used(c);
    if (c.kind === 'power') { m.power(); return; }
    if (c.kind === 'switch') { m.setMetro(m.metro ? 0 : 1); return; }
    if (!m.on && c.kind !== 'fader' && c.kind !== 'knob') { this.dispatchEvent(new CustomEvent('dead')); return; }
    if (c.kind === 'key' && (e.button === 2 || this.lockMode)) { this.lock(c); return; }
    const g = { c, x, y, v: c.kind === 'fader' ? m.faders[c.fader] : m.balance, a: Math.atan2(y - c.y, x - c.x), rest: 0 };
    if (c.kind === 'pad') m.press(c, true, Math.round(25 + 83 * Math.max(0, Math.min(1, (y - c.y) / c.h + 0.5))));         // nearer to the player: harder
    else if (c.kind === 'key') { if (this.locked.has(c)) { this.lock(c); return; } m.press(c, true); }
    this.p.set(e.pointerId, g);
  }
  move(e) {
    const g = this.p.get(e.pointerId), [c, x, y] = this.hit(e);
    if (!g) { this.over(c); return; }
    if (g.c.kind === 'fader') this.m.fader(g.c.fader, g.v + (y - g.y) / (P.TRAVEL.top - P.TRAVEL.bottom) * 127);
    else if (g.c.kind === 'knob') this.m.setBalance(g.v + (g.y - y) * 0.7 + (x - g.x) * 0.7);
    else if (g.c.kind === 'wheel') {
      const a = Math.atan2(y - g.c.y, x - g.c.x); let d = a - g.a; if (d > Math.PI) d -= 2 * Math.PI; if (d < -Math.PI) d += 2 * Math.PI;
      g.a = a; if (Math.hypot(x - g.c.x, y - g.c.y) > 15) g.rest += d * 12 / Math.PI; const n = Math.trunc(g.rest); g.rest -= n; this.m.wheel(n);       // 24 clicks a turn
    }
  }
  end(e) { const g = this.p.get(e.pointerId); if (g) { this.p.delete(e.pointerId); this.m.press(g.c, false); } }
  lock(c) { const on = !this.locked.has(c); if (on) this.locked.add(c); else this.locked.delete(c); this.m.press(c, on); this.dispatchEvent(new CustomEvent('lock')); }
  scroll(e) {
    const [c] = this.hit(e); let d = e.deltaMode ? e.deltaY * 30 : e.deltaY;
    if (c?.kind === 'fader') { this.m.fader(c.fader, this.m.faders[c.fader] - Math.sign(d)); return; }
    this.roll = (this.roll || 0) - d / 24; const n = Math.trunc(this.roll); this.roll -= n; this.m.wheel(n);                // anywhere else: the wheel
  }
  key(e, down) {
    const on = e.target, own = on.matches?.('input[type=checkbox], button, a, summary') ? /^(Enter|Space)$/ : on.matches?.('input[type=range], select') ? /^(Arrow|Enter|Space|Home|End|Page)/ : on.matches?.('input, textarea') ? /./ : null;
    if (e.metaKey || e.ctrlKey || e.altKey || own?.test(e.code)) return;                                                // what the focus is on needs that key itself
    if (this.enabled && this.first?.(e.code, down)) { e.preventDefault(); return; }                                     // the hands have their keys before the panel
    if (!down) { const c = this.keys.get(e.code); if (c) { this.keys.delete(e.code); this.m.press(c, false); } return; }
    if (!this.enabled) return;
    if (e.code === 'BracketLeft' || e.code === 'BracketRight') { this.m.wheel(e.code === 'BracketLeft' ? -1 : 1); e.preventDefault(); return; }
    let c = this.codes.get(e.code); if (!c) return;
    e.preventDefault(); if (e.repeat || this.keys.has(e.code)) return;
    if (!this.m.on) { if (e.code === 'Space') this.m.power(true); return; }
    if (e.code === 'Space' && this.m.state.info[0] > 0 && !this.m.down.has(0x1D) && !this.m.down.has(0x07)) c = P.byName.STOP;         // the space bar starts and stops, as everywhere
    this.keys.set(e.code, c); this.m.press(c, true, 80); this.used(c);
  }
  release() {                                               // nothing may stay held when the window loses the keyboard
    for (const c of this.keys.values()) this.m.press(c, false); this.keys.clear();
    for (const g of this.p.values()) this.m.press(g.c, false); this.p.clear();
    for (const c of this.locked) this.m.press(c, false); if (this.locked.size) { this.locked.clear(); this.dispatchEvent(new CustomEvent('lock')); }
  }
}
