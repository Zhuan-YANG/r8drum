// What works the two hands of js/hands.js: a gamepad, or the computer's keys in its place. Sticks move the hands; a trigger puts down the next
// finger, and how fast it is pulled is how hard a pad is hit; the button above it lifts the last finger, and held, all of them. Pressing a
// stick in shakes its hand: once, or held, on every beat.
const ALL = 400;                                            // ms that the upper button is held to let go of everything
export function stick(x, y, dead = 0.14) { const m = Math.hypot(x, y); if (m < dead) return [0, 0]; const k = Math.min(1, (m - dead) / (0.97 - dead)) / m; return [x * k, y * k]; }

export class Trigger {
  constructor() { this.was = 0; this.t = 0; this.from = null; this.ready = true; this.analog = false; }
  poll(v, now) {                                            // 0, or the velocity when the finger has to go down
    const { was, t } = this, when = l => v > was ? t + (now - t) * Math.max(0, Math.min(1, (l - was) / (v - was))) : now; let hit = 0;
    if (v > 0.03 && v < 0.97) this.analog = true; if (v < 0.2) this.ready = true;
    if (v < 0.06) this.from = null; else if (this.from === null) this.from = when(0.06);
    if (this.ready && v >= 0.4) { this.ready = false; hit = this.analog ? velocity(when(0.4) - this.from) : 90; }
    this.was = v; this.t = now; return hit;
  }
}
export const velocity = ms => Math.round(Math.max(20, Math.min(118, 118 - 98 * Math.log(Math.max(8, ms) / 8) / Math.log(15))));       // 8 ms or less: hard; 120 ms: soft

class Lift {
  constructor(hand) { this.h = hand; this.was = false; this.since = 0; this.all = false; }
  poll(down, now) { if (down && !this.was) { this.h.lift(); this.since = now; this.all = false; } if (down && !this.all && now - this.since >= ALL) { this.all = true; this.h.liftAll(); } this.was = down; }
}

export class Controls {
  constructor(hands) {
    this.hands = hands; this.pad = null; this.keys = new Set(); this.ramp = [0, 0]; this.last = 0; this.used = '';
    this.side = hands.hands.map(h => ({ h, trigger: new Trigger(), lift: new Lift(h), keyLift: new Lift(h), wave: false }));
  }
  // ---- a gamepad in the standard layout: axes 0-3, upper buttons 4 and 5, triggers 6 and 7, the sticks pressed in 10 and 11
  poll(pads, now) {
    const p = [...pads].find(p => p && p.connected && (p.index === this.pad?.index)) || [...pads].find(p => p && p.connected && p.axes.length >= 4 && p.buttons.length >= 8) || null;
    if (!p) { if (this.pad) { this.pad = null; this.hands.release(); } return false; }
    this.pad = p;
    this.side.forEach((s, i) => {
      const a = stick(p.axes[2 * i] || 0, p.axes[2 * i + 1] || 0); if (a[0] || a[1]) this.used = 'pad'; if (this.used === 'pad') s.h.stick = a;
      const v = s.trigger.poll(p.buttons[6 + i].value, now); if (v) { this.used = 'pad'; s.h.press(v); }
      s.lift.poll(p.buttons[4 + i].pressed, now);
      const w = !!p.buttons[10 + i]?.pressed; if (w !== s.wave) { s.wave = w; s.h.wave(w); if (w) this.used = 'pad'; }
    });
    return true;
  }
  rumble(i, k = 1, ms = 130) { const a = this.pad?.vibrationActuator; a?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: k * (i ? 0.2 : 0.8), weakMagnitude: k * (i ? 0.8 : 0.2) })?.catch?.(() => {}); }
  // ---- the keys: W A S D, E down, Q up, R shake; on the other side I J K L or the arrows, U down, O up, Y shake
  key(code, down, now) {                                    // true if the key means something here
    const s = KEYS[code]; if (!s) return false; const [i, what] = s, had = this.keys.has(code); if (down) this.keys.add(code); else this.keys.delete(code);
    if (down && !had) { if (what === 'down') this.hands.hands[i].press(80); this.used = 'keys'; }
    if (what === 'up') this.side[i].keyLift.poll(down, now); if (what === 'wave' && down !== had) this.hands.hands[i].wave(down); return true;
  }
  tick(dt, now) {                                           // keys know only on and off, so the hand starts slowly
    if (this.used !== 'keys') return;
    for (let i = 0; i < 2; i++) {
      let x = 0, y = 0; for (const k of this.keys) { const [j, d] = KEYS[k]; if (j === i && DIR[d]) { x += DIR[d][0]; y += DIR[d][1]; } }
      const m = Math.hypot(x, y); this.ramp[i] = m ? Math.min(0.9, Math.max(0.3, this.ramp[i]) + dt * 1.9) : 0; this.hands.hands[i].stick = m ? [x / m * this.ramp[i], y / m * this.ramp[i]] : [0, 0];
      if (this.side[i].keyLift.was) this.side[i].keyLift.poll(true, now);
    }
  }
  clear() { this.keys.clear(); for (const s of this.side) { s.lift.was = s.keyLift.was = s.wave = false; } this.hands.release(); }
}
const DIR = { left: [-1, 0], right: [1, 0], fwd: [0, -1], back: [0, 1] };
export const KEYS = {
  KeyW: [0, 'fwd'], KeyA: [0, 'left'], KeyS: [0, 'back'], KeyD: [0, 'right'], KeyE: [0, 'down'], KeyQ: [0, 'up'], KeyR: [0, 'wave'],
  KeyI: [1, 'fwd'], KeyJ: [1, 'left'], KeyK: [1, 'back'], KeyL: [1, 'right'], KeyU: [1, 'down'], KeyO: [1, 'up'], KeyY: [1, 'wave'],
  ArrowUp: [1, 'fwd'], ArrowLeft: [1, 'left'], ArrowDown: [1, 'back'], ArrowRight: [1, 'right'],
};
