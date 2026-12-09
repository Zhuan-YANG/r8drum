// The sound lessons of the factory pieces: how each track's sound is made, page by page on the panel, from an empty track or from the pattern
// it grows out of, and then the pattern's effects. cbuild/drum/factory writes them (out/factory/factory.json, "sound" of each piece). One
// function, next(), says what the hands do now, from what the panel shows: the lesson panel (js/coach.js) says it and points at the control,
// test/pieces.mjs does it, through the panel alone, and compares every value with FACTORY's afterwards.
import { KEY, PG, whereOf } from './perform.js';
import * as zh from './pieces.zh.js';

export const DM = 48;                                       // DM_PARAMS: an effect's id for web_shown follows the track's parameters
const V_FX = 128;                                           // ui.c: what ui_where's refine says for an effect's parameter
const SOFT = { SRC1: 0, SRC2: 0, FLT: 1, AMP: 2, FX: 3, LFO: 3 }, SECOND = { SRC2: 1, LFO: 1 }, KEYS = ['SRC', 'FLT', 'AMP', 'FX'], EFF = ['CHO', 'DLY', 'REV', 'CMP'];
const LEFT = 0x17, RIGHT = 0x16;
const b = s => `<b>${s}</b>`, btn = s => `<b class="btn">${s}</b>`;  // a key of the R8, a button of the page
const KIT = ['KICK', 'SNARE', 'CL HAT', 'OP HAT', 'CLAP', 'TOM', 'RIM', 'COWBELL'];         // kit.c kit_name: what a new pattern has on each track
export const index = name => (name.charCodeAt(0) - 65) * 8 + Number(name.slice(1)) - 1;          // 'A1' -> 0
const both = (map, s) => s ? [map[s] || s, s] : ['', ''];
export const name = s => both(zh.name, s), idea = s => both(zh.idea, s), why = s => both(zh.why, s);

// A piece's lessons, one after the other: each pattern's tracks, then its effects. start: the pattern whose sound it starts from, -1 a new one
export function parts(p) {
  const out = [];
  for (const P of p.sound || []) {
    const at = index(P.pattern);
    for (const t of P.tracks) out.push({ kind: 'track', pattern: P.pattern, at, trk: t.track - 1, name: t.name, idea: t.idea, start: t.start === 'empty' ? -1 : index(t.start), from: t.start, steps: t.steps, locks: t.locks });
    if (P.effects.length) out.push({ kind: 'fx', pattern: P.pattern, at, trk: -1, start: P.from ? index(P.from) : -1, from: P.from, steps: P.effects, locks: [] });
  }
  return out;
}
// What a step changes, for web_shown: a track's parameter, an effect's (from DM), -1 the FM preset; null the engine
export const vid = (part, st) => st.do === 'engine' ? null : st.param === 'PRESET' ? -1 : part.kind === 'fx' ? DM + st.id : st.id;
const isFM = (s, t) => !!(s.fm >> t & 1);

// s, what the panel shows: where (ui_where), track (the selected one), fm (a bit per FM track), value(id) { text, raw } of the part's track,
// fader(f) where the cap is (-1: not known), presets (their names)
export function reached(part, st, s) {
  if (st.do === 'engine') return isFM(s, part.trk) === (st.to === 'FM');
  if (st.param === 'PRESET' && !isFM(s, part.trk)) return false;
  const v = s.value(vid(part, st)); return !!v && v.text === st.show;
}
// Which way the wheel goes: by the stored value, by the cents for a sample's TUNE (its semitones and cents are one control), by the list of presets
function way(part, st, s, v) {
  if (st.param === 'PRESET') return Math.sign(st.raw - s.presets.indexOf(v.text)) || 1;
  if (part.kind === 'track' && st.id === 1 && !isFM(s, part.trk)) return Math.sign(parseFloat(st.show) - parseFloat(v.text)) || 1;
  return Math.sign(st.raw - v.raw) || 1;
}

// The next move, or { do: 'done' }. Moves: key (tapped, with hold held), pad (hit, with hold held), fader (to, through via first if it
// has to pass the value to take it over), wheel (d). Each with say [zh, en] and point (controls of js/panel.js).
export function next(part, st, s) {
  if (reached(part, st, s)) return { do: 'done' };
  const w = s.where, n = part.trk + 1, fx = part.kind === 'fx', inEff = w.mix > 2 || (w.page === PG.EFF && !w.mix);
  const key = (id, point, say, hold) => ({ do: 'key', id, hold, point, say });
  // pages whose keys under the display do something else: back from them
  if (!w.mix && w.page === PG.PROJ) return key(KEY.PROJECT, ['PROJECT'], [`按 ${b('PROJECT')}，回到音色页。`, `Press ${b('PROJECT')} to go back to the sound pages.`]);
  if (!w.mix && w.page === PG.SMP) return key(KEY.ON1, ['ON1'], [`按 ${b('ON/OFF 1')}，回到音色页。`, `Press ${b('ON/OFF 1')} to go back to the sound pages.`]);
  if (!w.mix && w.page === PG.SONG) return key(KEY.RHYTHM, ['MASTER', 'RHYTHM'], [`${b('FUNC')} + ${b('PATTERN')}：回到音色页。`, `${b('FUNC')} + ${b('PATTERN')} to go back to the sound pages.`], KEY.MASTER);
  if (!fx) {
    if (s.track !== part.trk) return { do: 'pad', pad: part.trk, hold: KEY.MASTER, point: ['MASTER', 'PAD' + n], say: [`${b('FUNC')} + ${b('PAD ' + n)}：选中第 ${n} 轨。`, `${b('FUNC')} + ${b('PAD ' + n)} to select track ${n}.`] };
    if (inEff) return key(KEY.EFFECT, ['EFFECT'], [`按 ${b('EFFECTS')}，离开效果页。`, `Press ${b('EFFECTS')} to leave the effects.`]);
    if (st.do === 'engine') {
      const fm = st.to === 'FM';
      return key(KEY.SOFT1, ['MASTER', 'SOFT1'], [`${b('FUNC')} + ${b('SRC')}：第 ${n} 轨换成 ${fm ? 'FM 合成' : '采样'}${st.loads ? `，先装上 preset ${b(st.loads)}` : ''}。`,
        `${b('FUNC')} + ${b('SRC')}: track ${n} becomes ${fm ? 'FM' : 'a sample'}${st.loads ? `, starting from the preset ${b(st.loads)}` : ''}.`], KEY.MASTER);
    }
    if (w.page !== PG[st.page] || w.mix) {
      const k = SOFT[st.page], again = SECOND[st.page] && w.page === PG[st.page] - 1 && !w.mix;
      return key(KEY.SOFT1 + k, ['SOFT' + (k + 1)], again ? [`再按一次 ${b(KEYS[k])}：第二页，${b(st.page)}。`, `${b(KEYS[k])} again: its second page, ${b(st.page)}.`]
        : [`按屏幕下的 ${b(KEYS[k])}：${b(st.page)} 页${SECOND[st.page] ? `（${KEYS[k]} 的第二页：按两次）` : ''}。`, `Press ${b(KEYS[k])} under the display: the ${b(st.page)} page${SECOND[st.page] ? ` (the second page of ${KEYS[k]}: press it twice)` : ''}.`]);
    }
  } else {
    const k = EFF.indexOf(st.effect);
    if (!inEff) return key(KEY.EFFECT, ['EFFECT'], [`按 ${b('EFFECTS')}：效果页。`, `Press ${b('EFFECTS')}: the effects.`]);
    if (w.eff !== k || (k < 3 && !w.sound)) return key(KEY.SOFT1 + k, ['SOFT' + (k + 1)], w.eff === k ? [`再按一次 ${b(EFF[k])}：它自己的声音。`, `${b(EFF[k])} again: its own sound.`]
      : [`按屏幕下的 ${b(EFF[k])}${k < 3 ? '，按两次：第一次是各轨送进去多少，第二次是它自己的声音' : ''}。`, `Press ${b(EFF[k])} under the display${k < 3 ? ' twice: first what the tracks send into it, then its own sound' : ''}.`]);
  }
  const v = s.value(vid(part, st)), now = v ? v.text : '?', P = b(st.param), S = b(st.show);
  if (st.list) {                                            // the page's list: the cursor keys choose the line, the wheel the value
    const li = st.list - 1;
    if (w.refine >= 0 || w.list !== li) {
      const r = w.list <= li;
      return key(r ? RIGHT : LEFT, [r ? 'RIGHT' : 'LEFT'], w.refine >= 0 ? [`按一下 ${b(r ? '▶' : '◀')}：转轮回到列表。`, `Press ${b(r ? '▶' : '◀')} once: the wheel goes back to the list.`]
        : [`按 ${b(r ? '▶' : '◀')}，在列表里选 ${P}。`, `Press ${b(r ? '▶' : '◀')} to choose ${P} in the list.`]);
    }
    const d = way(part, st, s, v);
    return { do: 'wheel', d, point: ['WHEEL'], say: [`转 ${b('转轮')}${d > 0 ? '向右' : '向左'}，${P} 转到 ${S}（现在是 ${now}）。`, `Turn the ${b('WHEEL')} ${d > 0 ? 'right' : 'left'}: ${P} to ${S} (now ${now}).`] };
  }
  // A fader that stands where it should has the value if it is as far from its position as the wheel takes it, a TUNE's cents a semitone
  const f = st.fader - 1, F = 'FADER' + st.fader, cap = s.fader(f), rid = fx ? V_FX + st.id : st.id;
  const tune = part.kind === 'track' && st.id === 1 && !isFM(s, part.trk), has = v && Math.abs(v.raw - st.pos * 129) <= 2 * 129 + (tune ? 400 : 16 * Math.abs(st.wheel || 0));
  if (cap === st.pos && has) {
    if (w.refine !== rid) return { do: 'fader', f, to: st.pos, nudge: true, point: [F], say: [`动一下 ${b('推子 ' + st.fader)}：转轮就微调 ${P}。`, `Move ${b('FADER ' + st.fader)} a little: the wheel then fine-tunes ${P}.`] };
    const d = way(part, st, s, v);
    return { do: 'wheel', d, point: ['WHEEL'], say: [`转 ${b('转轮')}${d > 0 ? '向右' : '向左'}微调，${P} 到 ${S}（现在是 ${now}）。`, `Turn the ${b('WHEEL')} ${d > 0 ? 'right' : 'left'} to fine-tune ${P} to ${S} (now ${now}).`] };
  }
  // the fader takes the value over once it reaches it or passes it (ui.c ui_fader): if the way to pos does not, through it first
  const c = Math.round((v ? v.raw : 0) / 129), via = cap === st.pos || (cap >= 0 && (cap - c) * (st.pos - c) > 0 && Math.abs(st.pos - c) > 1) ? c : -1;
  const fine = st.wheel ? ['，再用转轮微调', ', then the wheel fine-tunes it'] : ['', ''];
  return { do: 'fader', f, to: st.pos, via, point: [F], say: [`${b('推子 ' + st.fader)} 推到 ${st.pos} 左右：${P} ${S}${fine[0]}。${via >= 0 ? `推子先要碰到现在的值（${c} 左右）才接管。` : ''}`,
    `${b('FADER ' + st.fader)} to about ${st.pos}: ${P} ${S}${fine[1]}.${via >= 0 ? ` The fader takes over once it meets the value (about ${c}).` : ''}`] };
}

// ---- the lesson. A part starts when the player asks: the track's sound, or the effects, become what the part starts from (web_sound_from,
// web_fx_from); steps and locks stay. Each step is done when the display has shown its value for a second, so that turning through it is not
// enough; at the end every value is looked at again.
const HOLD = 1000, HOLD_KEY = 300;                          // ms that a value has to stay; the engine, which a key switches
export class SoundLesson {
  constructor(piece) { this.p = piece; this.parts = parts(piece); this.k = 0; this.finished = new Set(); this.restart(); }
  restart() { this.i = 0; this.started = false; this.since = 0; this.back = false; }
  choose(k) { this.k = Math.max(0, Math.min(this.parts.length - 1, k)); this.restart(); }
  get part() { return this.parts[this.k]; }
  // what the worklet has to look at besides the panel's state (js/worklet.js 'look'): the part's track and every value its steps change
  look() { const P = this.part; return P?.steps.length ? { trk: Math.max(0, P.trk), ids: [...new Set(P.steps.map(st => vid(P, st)).filter(id => id !== null))] } : null; }
  start(m) {                                                // the sound back where the part starts
    const P = this.part; if (!P?.steps.length) return;
    m.send(P.kind === 'fx' ? { t: 'fx-from', from: P.start } : { t: 'sound-from', trk: P.trk, from: P.start });
    this.started = true; this.i = 0; this.since = 0;
  }
  snap(m) {
    const s = m.state, i = s.info, L = s.look, P = this.part, v = L && L.trk === Math.max(0, P.trk) ? L.v : {};
    return { where: L?.where && whereOf(L.where), track: i[3], fm: i[11], pattern: i[2], presets: m.presets || [], fader: f => m.faders[f] ?? -1,
      value: id => v[id] ? { text: v[id][0], raw: v[id][1] } : null };
  }
  live(m) {
    const s = m.state, i = s.info, P = this.part, n = P ? P.trk + 1 : 0;
    if (!P) return { say: ['这首曲子还没有音色课。', 'This piece has no sound lesson yet.'], point: [] };
    if (m.perf) return { say: [`它正在自己演奏。按 ${btn('停')}，再一步一步做音色。`, `It is playing by itself. Press ${btn('Stop')}, then make the sounds step by step.`], point: [] };
    if (s.project !== 'FACTORY') return { say: [`音色课在项目 ${b('FACTORY')} 里做。按 ${btn('打开 FACTORY')}。`, `The sound lessons happen in the project ${b('FACTORY')}. Press ${btn('Open FACTORY')}.`], point: [] };
    if (i[2] !== P.at) {
      const bank = P.at >> 3, pad = P.at % 8 + 1, held = m.down.has(KEY.RHYTHM);
      return { say: [`这一课在 pattern ${b(P.pattern)}。按住 ${b('PATTERN')}${bank !== i[2] >> 3 ? `，按 ${b('STEP ' + (bank + 1))}` : ''}，再敲 ${b('PAD ' + pad)}。`, `This lesson is in pattern ${b(P.pattern)}. Hold ${b('PATTERN')}${bank !== i[2] >> 3 ? `, press ${b('STEP ' + (bank + 1))}` : ''} and hit ${b('PAD ' + pad)}.`],
        why: ['在演奏时，它到 pattern 结尾才换；停着就马上换。', 'While it plays, it changes at the end of the pattern; stopped, at once.'], point: held ? ['ST' + (bank + 1), 'PAD' + pad] : ['RHYTHM'] };
    }
    if (P.kind === 'track' && s.look?.trk === P.trk && s.look.apart) {          // its line comes from another pattern (D39): what is edited would be that one
      const pad = P.at % 8 + 1;
      return { say: [`第 ${n} 轨现在放的是别的 pattern 里的那一条。按住 ${b('PATTERN')} 敲 ${b('PAD ' + pad)}（${P.pattern} 自己）：每条轨都回到 ${P.pattern} 里的那一条。`, `Track ${n} plays its line from another pattern now. Hold ${b('PATTERN')} and hit ${b('PAD ' + pad)} (${P.pattern} itself): every track goes back to its line in ${P.pattern}.`],
        why: ['在演奏时，它到 pattern 结尾才回来；停着就马上回来。', 'While it plays, they come back at the end of the pattern; stopped, at once.'], point: m.down.has(KEY.RHYTHM) ? ['PAD' + pad] : ['RHYTHM'] };
    }
    const what = P.kind === 'fx' ? [`${P.pattern} 的效果`, `The effects of ${P.pattern}`] : [`第 ${n} 轨，${name(P.name)[0]}`, `Track ${n}, ${name(P.name)[1]}`];
    const about = P.idea ? idea(P.idea) : ['', ''];
    if (!P.steps.length) return { say: [`${what[0]}：没有要做的音色，只有步骤上的 lock。`, `${what[1]}: no sound to make here, only locks on its steps.`], why: this.locks(), point: [] };
    if (!this.started) {                                    // what Start does, and that it is the page's: the R8 has no key that resets only a sound
      const k = P.steps.length, wipe = P.kind === 'fx'
        ? [`下面的 ${btn('开始')} 按钮先把四个效果都恢复成默认。在 R8 上要一个一个来：按住 ${b('EFFECTS')}，按屏幕下这个效果的键，再按 ${b('STOP')}。`,
          `The ${btn('Start')} button below first puts all four effects back to their defaults. On the R8 that goes one effect at a time: hold ${b('EFFECTS')}, press the effect's key under the display, then ${b('STOP')}.`]
        : P.start < 0 ? [`下面的 ${btn('开始')} 按钮先把第 ${n} 轨的声音清空，变回新 pattern 里第 ${n} 轨的样子：一个原样的 ${KIT[P.trk]} 采样。音符和 lock 不动。R8 上没有只清空声音的键，这个按钮是课程自己的。`,
          `The ${btn('Start')} button below first wipes track ${n}'s sound: it becomes what a new pattern has on track ${n}, the plain ${KIT[P.trk]} sample. Its notes and locks stay. The R8 has no key that wipes only a sound; this button is the lesson's own.`]
        : [`下面的 ${btn('开始')} 按钮先把第 ${n} 轨的声音换回它在 ${P.from} 里的样子。音符和 lock 不动。R8 上没有只换声音的键，这个按钮是课程自己的。`,
          `The ${btn('Start')} button below first puts back the sound track ${n} has in ${P.from}. Its notes and locks stay. The R8 has no key that changes only a sound; this button is the lesson's own.`];
      const play = i[0] > 0 ? ['', ''] : [`先按 ${b('PLAY')}，边听边做。`, `Press ${b('PLAY')} first, and listen while you build it. `];
      return { say: [`${what[0]}。${about[0]}`, `${what[1]}. ${about[1]}`], start: true,
        why: [`${wipe[0]}<br>然后在 R8 上用 ${k} 步把声音做出来。${play[0]}<br>做完就和出厂的一样；想马上回到出厂的声音：按住 ${b('PATTERN')} 按 ${b('F3')}。`,
          `${wipe[1]}<br>Then ${k} steps on the R8 build it. ${play[1]}<br>It ends as the factory made it; to get that back at once, hold ${b('PATTERN')} and press ${b('F3')}.`], point: [] };
    }
    const sn = this.snap(m); if (!sn.where || this.look().ids.some(id => !sn.value(id))) return { say: ['……', '…'], point: [] };
    // at the end every step is looked at again (the last of each value): the first that no longer shows its value is done again
    if (this.i >= P.steps.length) {
      const bad = P.steps.findIndex((st, j) => !reached(P, st, sn) && (vid(P, st) === null || !P.steps.slice(j + 1).some(t => vid(P, t) === vid(P, st))));
      if (bad < 0) return { say: [`${what[0]}：做好了。`, `${what[1]}: done.`], why: this.locks(), end: true, point: [], mood: 'ok' };
      this.i = bad; this.back = true;
    }
    const st = P.steps[this.i], mv = this.move = next(P, st, sn);                // the move is kept for test/page.py
    if (mv.do === 'done') {
      if (!this.since) this.since = s.ms;
      if (s.ms - this.since >= (st.do === 'engine' ? HOLD_KEY : HOLD)) { this.i++; this.since = 0; this.back = false; return this.live(m); }
      const it = `${b(st.param || st.to)} ${st.show || ''}`;
      return st.do === 'engine' ? { say: [it + ' ✓', it + ' ✓'], why: why(st.why), point: [], mood: 'ok' }
        : { say: [`✓ ${it}：停在这里。`, `✓ ${it}: leave it there.`], why: ['停一秒，这一步就做好了。', 'A second there, and this step is done.'], point: [], mood: 'ok' };
    }
    this.since = 0;
    const again = this.back ? ['这个值后来变了：', 'This one changed again: '] : ['', ''];
    return { say: [again[0] + mv.say[0], again[1] + mv.say[1]], why: st.why ? why(st.why) : about, point: mv.point, mood: this.back ? 'miss' : '' };
  }
  locks() {                                                 // what the part's steps keep: the first few, with what they are for
    const L = this.part.locks; if (!L.length) return ['', ''];
    const seen = new Set(), lines = []; for (const l of L) { const k = l.why || l.param; if (!seen.has(k)) { seen.add(k); lines.push(l); } }
    const one = (l, z) => `${z ? '第' : 'step '}${l.step}${z ? ' 步' : ''} ${l.param} ${l.show}${l.why ? (z ? '：' : ': ') + why(l.why)[z ? 0 : 1] : ''}`;
    return [`这条轨的步骤上还有 ${L.length} 个 lock，它们一直在：${lines.slice(0, 3).map(l => one(l, 1)).join('；')}${lines.length > 3 ? '……' : '。'}`,
      `This track's steps also carry ${L.length} locks, which stay: ${lines.slice(0, 3).map(l => one(l, 0)).join('; ')}${lines.length > 3 ? '…' : '.'}`];
  }
  get done() { const P = this.part; return P?.steps.length ? Math.min(1, this.i / P.steps.length) : 0; }
}
