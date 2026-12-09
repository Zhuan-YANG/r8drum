// The R8's front panel: every control that R8DRUM uses, and what is printed around it. One table for the 3D model, the pictures in the
// tutorials, the MIDI view and the hands. Positions are pixels of images/r8.jpg (1600 x 1077), straightened a little; y grows towards the player.
// id: for keys, what the panel sends (writeup, appendix A; ui.h). fn: what it does in R8DRUM, [zh, en]. code: the computer key that works it.
export const W = 1600, H = 1077, BODY = { x: 18, y: 42, w: 1564, h: 1004 };
export const wx = x => (x - 800) / 100, wz = y => (y - 560) / 100;         // photo -> world of the 3D model, where a unit is 100 pixels
export const px = X => X * 100 + 800, py = Z => Z * 100 + 560;             // and back
export const col = k => 180 + 89 * k;                       // the nine columns: faders 1-8, MASTER

const C = [];
const add = (name, kind, x, y, w, h, more = {}) => C.push({ name, kind, x, y, w, h, ...more });
const key = (name, id, x, y, w, h, fn, more = {}) => add(name, 'key', x, y, w, h, { id, fn, ...more });

// the keys under the display
['Q', 'W', 'E', 'R'].forEach((c, k) => key('SOFT' + (k + 1), 0x23 + k, 722 + 81.4 * k, 437, 38, 36, [['SRC · CHO'], ['FLT · DLY'], ['AMP · REV'], ['FX · CMP']][k], { code: 'Key' + c }));
// status keys with their two-colour LEDs
for (let k = 0; k < 8; k++) key('ST' + (k + 1), k < 4 ? 0x0F + k : 0x15 + k, col(k) + 12, 540, 36, 38, ['STEP ' + (k + 1)], { code: 'Digit' + (k + 1), led: [col(k) - 27, 540], text: String(k + 1) });
key('MASTER', 0x1D, col(8) + 12, 540, 36, 38, ['FUNC'], { code: 'ShiftLeft', led: [col(8) - 27, 540], text: 'MASTER' });
// the upper right
key('EFFECT', 0x01, 1143, 245, 40, 40, ['效果', 'EFFECTS'], { code: 'KeyA', text: 'EFFECT', above: true });
key('USB', 0x02, 1225, 245, 40, 40, ['USB'], { text: 'USB', above: true });
key('TOOL', 0x03, 1307, 245, 40, 40, ['设置', 'SETUP'], { code: 'KeyS', text: 'TOOL', above: true });
key('PROJECT', 0x04, 1389, 245, 40, 40, ['项目', 'PROJECT'], { code: 'KeyD', text: 'PROJECT', above: true });
key('TEMPO', 0x28, 1143, 349, 40, 40, ['TAP'], { code: 'KeyF', text: 'TEMPO', above: true, lamp: [1098, 349] });
key('RHYTHM', 0x07, 1225, 349, 40, 40, ['PATTERN'], { code: 'KeyG', text: 'RHYTHM', above: true });
key('TRACK', 0x08, 1307, 349, 40, 40, ['MIXER'], { code: 'KeyH', text: 'TRACK', above: true });
key('PAN', 0x09, 1389, 349, 40, 40, ['PAN'], { code: 'KeyJ', text: 'PAN/EQ', above: true });
// F1-F5 and the transport
[['AUTO PUNCH I/O', ['FILL'], 'T'], ['A-B REPEAT', ['KEYS'], 'Y'], ['|◀◀', ['◀ 页', '◀ PAGE'], 'U'], ['▶▶|', ['页 ▶', 'PAGE ▶'], 'I'], ['MARK/CLEAR', ['清锁', 'UNLOCK'], 'O']]
  .forEach(([text, fn, c], k) => key('F' + (k + 1), 0x0A + k, 1024 + 90.6 * k, 545, 78, 38, fn, { code: 'Key' + c, text, above: true, tag: 'F' + (k + 1) }));
[['REW', 0x1E, '◀◀'], ['FF', 0x1F, '▶▶'], ['STOP', 0x20, '■', 'Backspace'], ['PLAY', 0x21, '▶', 'Space'], ['REC', 0x22, '●', 'KeyP']]
  .forEach(([text, id, sign, code], k) => key(text, id, 1027 + 91 * k, 643, 82, 60, [text], { text, sign, code, big: true }));
key('EXIT', 0x13, 1214, 761, 60, 60, ['EXIT'], { round: true, face: 'EXIT', code: 'Escape' });
const ring = { cx: 1089, cy: 890, r0: 44, r1: 100 };
key('UP', 0x14, 1089, 817, 92, 50, ['▲'], { ring, dir: 0, code: 'ArrowUp' });
key('RIGHT', 0x16, 1162, 890, 50, 92, ['▶'], { ring, dir: 1, code: 'ArrowRight' });
key('DOWN', 0x15, 1089, 963, 92, 50, ['▼'], { ring, dir: 2, code: 'ArrowDown' });
key('LEFT', 0x17, 1016, 890, 50, 92, ['◀'], { ring, dir: 3, code: 'ArrowLeft' });
key('ENTER', 0x18, 1089, 890, 74, 74, ['STEP 页', 'STEP PAGE'], { round: true, face: 'ENTER', code: 'Enter' });
add('WHEEL', 'wheel', 1348, 891, 234, 234, { r: 117, fn: ['转轮', 'WHEEL'] });
// pads and REPEAT/STOP
['KICK', 'SNARE', 'CLOSED HAT', 'OPEN HAT', 'CRASH', 'RIDE', 'TOM1', 'TOM2'].forEach((text, k) =>
  add('PAD' + (k + 1), 'pad', col(k), 973, 66, 64, { pad: k, fn: ['PAD ' + (k + 1)], text, code: ['KeyZ', 'KeyX', 'KeyC', 'KeyV', 'KeyB', 'KeyN', 'KeyM', 'Comma'][k] }));
key('REPEAT', 0x27, col(8), 973, 66, 64, ['MUTE'], { text: 'REPEAT/STOP', white: true, code: 'Period' });
// faders: travel from top (127) to bottom (0) is where the cap's line can be
export const TRAVEL = { top: 657, bottom: 838 };
for (let k = 0; k < 9; k++) add(k < 8 ? 'FADER' + (k + 1) : 'FADERM', 'fader', col(k), (TRAVEL.top + TRAVEL.bottom) / 2, 62, 290, { fader: k, fn: k < 8 ? ['推子 ' + (k + 1), 'FADER ' + (k + 1)] : ['MASTER'] });
export const faderY = v => TRAVEL.bottom + (TRAVEL.top - TRAVEL.bottom) * v / 127;
// the rest that can be moved
add('BALANCE', 'knob', 537, 323, 92, 92, { r: 46, fn: ['耳机混合', 'PHONES MIX'] });
add('METRO', 'switch', 541, 230, 40, 34, { fn: ['节拍器去向', 'METRONOME TO'] });
add('POWER', 'power', 1262, 62, 74, 24, { fn: ['电源', 'POWER'] });
// not used by the drum machine: there to look right, and for somebody who tries them
add('GAIN1', 'idle', 235, 335, 92, 92, { r: 46 }); add('GAIN2', 'idle', 382, 335, 92, 92, { r: 46 });
key('ON1', 0x00, 232, 441, 36, 38, ['ON/OFF 1'], { text: 'ON/OFF', above: true, lamp: [189, 441] });
key('ON2', 0x05, 381, 441, 36, 38, ['ON/OFF 2'], { text: 'ON/OFF', above: true, lamp: [338, 441] });

export const controls = C;
export const byName = Object.fromEntries(C.map(c => [c.name, c]));
export const byId = Object.fromEntries(C.filter(c => c.kind === 'key').map(c => [c.id, c]));
export const LCD = { x: 720, y: 185, w: 247, h: 175 }, BEZEL = { x: 640, y: 150, w: 416, h: 262 };
export const fn = (c, lang) => c.fn ? c.fn[lang === 'zh' ? 0 : c.fn.length - 1] : '';

// what lies at a point, or close to it: the control, else null. Faders take their whole slot.
export function at(x, y, reach = 0) {
  let best = null, d0 = reach;
  for (const c of C) {
    if (c.kind === 'idle') continue;
    let d;
    if (c.ring) {                                           // a quarter of the cursor ring
      const dx = x - c.ring.cx, dy = y - c.ring.cy, r = Math.hypot(dx, dy), q = Math.abs(dx) > Math.abs(dy) ? (dx > 0 ? 1 : 3) : dy < 0 ? 0 : 2;
      if (q !== c.dir) continue;
      d = r < c.ring.r0 ? c.ring.r0 - r : Math.max(0, r - c.ring.r1);
      if (r < 37) continue;                                 // ENTER
    } else if (c.round || c.r) d = Math.max(0, Math.hypot(x - c.x, y - c.y) - c.w / 2);
    else d = Math.hypot(Math.max(0, Math.abs(x - c.x) - c.w / 2), Math.max(0, Math.abs(y - c.y) - c.h / 2));
    if (d < d0 || (d === 0 && d0 === 0)) { best = c; d0 = d; if (d === 0) return c; }
  }
  return best;
}
// LED bits of the panel's message (bytes 0-7): status k red and green, PLAY, STOP, REC
export const led = {
  status: (b, k) => (k < 8 ? b[2 * (k & 3)] >> (k >> 2) & 1 : b[0] >> 2 & 1) | (k < 8 ? b[2 * (k & 3) + 1] >> (k >> 2) & 1 : b[1] >> 2 & 1) << 1,      // 1 red, 2 green, 3 orange
  play: b => b[2] >> 2 & 1, stop: b => b[3] >> 2 & 1, rec: b => b[4] >> 2 & 1, on1: b => b[5] >> 2 & 1, on2: b => b[6] >> 2 & 1,
};
