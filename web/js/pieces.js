// The factory pieces as lessons (cbuild/drum/factory, out/factory/factory.json). A piece is a pattern of the project FACTORY and a score: what
// to do when, and what is heard. The lesson follows the music: it says the cue that is due and the next one, points at their controls, says
// whether each cue was done or missed, and corrects the mutes when they are not what the score has by then. Its time runs with the machine:
// a STOP that the score does not have waits where the pattern's round began, since PLAY starts the pattern from its first step. Listen lets
// the instrument play the piece by itself (js/perform.js).
import { pick } from './strings.js';
import { INFO } from './machine.js';
import { byName } from './panel.js';
import * as zh from './pieces.zh.js';

const BAR = 4096, BEAT = 1024;                              // score time: 1/256 steps
const EFF = ['CHO', 'DLY', 'REV', 'CMP'], PAGE = ['SRC', 'SRC', 'FLT', 'AMP', 'FX', 'FX'];
const b = s => `<b>${s}</b>`, btn = s => `<b class="btn">${s}</b>`, pads = m => [0, 1, 2, 3, 4, 5, 6, 7].filter(t => m >> t & 1).map(t => t + 1);

export const title = p => [p.title, p.title];             // Demo 1-8, in both languages (D42)
export const about = p => [zh.about[p.n] || p.about, p.about];
export const hear = c => c.hear ? [zh.hear[c.hear] || c.hear, c.hear] : ['', ''];
// What to do, with the names this page gives the keys (MUTE for REPEAT/STOP, PATTERN for RHYTHM, FUNC for MASTER, TAP for TEMPO)
export function todo(c) {
  const n = c.track + 1, until = c.until >= 0 ? Math.floor(c.until / 16) + 1 : 0;
  switch (c.act) {
    case 'play': return [`按 ${b('PLAY')}。`, `Press ${b('PLAY')}.`];
    case 'stop': return [`按 ${b('STOP')}。`, `Press ${b('STOP')}.`];
    case 'mute': { const p = b('PAD ' + pads(c.mask).join(' ')); return [`按住 ${b('MUTE')}，敲 ${p}，松开。`, `Hold ${b('MUTE')}, hit ${p}, let go.`]; }
    case 'fill': return [`按住 ${b('FILL')}，到第 ${until} 小节再松开。`, `Hold ${b('FILL')} until bar ${until}.`];
    case 'throw': return [`按住 ${b('EFFECTS')} 和 ${b('PAD ' + n)}，甩进 ${EFF[c.a]}；这一下过去再松开 pad。`, `Hold ${b('EFFECTS')} and ${b('PAD ' + n)}, into the ${EFF[c.a]}; let go of the pad after the hit.`];
    case 'ride': {
      const f = b('FADER ' + c.fader), what = `${f}（${c.name}）从 ${c.from} 推到 ${c.to}，到第 ${until} 小节`, en = `${f} (${c.name}) from ${c.from} to ${c.to} by bar ${until}`;
      if (c.track < 0) return [`按 ${b('EFFECTS')}，再按${c.eff < 3 ? '两次' : ''}屏幕下的 ${b(EFF[c.eff])}${c.eff < 3 ? '（它自己的声音）' : ''}：${what}。`, `Press ${b('EFFECTS')}, then ${b(EFF[c.eff])} under the display${c.eff < 3 ? ' twice (its own sound)' : ''}: ${en}.`];
      if (c.page < 0) return [`按 ${b('MIXER')}：${what}。`, `Press ${b('MIXER')}: ${en}.`];
      const twice = c.page === 1 || c.page === 5;
      return [`${b('FUNC')} + ${b('PAD ' + n)}，再按${twice ? '两次' : ''}屏幕下的 ${b(PAGE[c.page])}：${what}。`, `${b('FUNC')} + ${b('PAD ' + n)}, then ${b(PAGE[c.page])} under the display${twice ? ' twice' : ''}: ${en}.`];
    }
    case 'tempo': return [`按住 ${b('TAP')}，转 ${b('WHEEL')} 到 ${c.a / 10} BPM。`, `Hold ${b('TAP')} and turn the ${b('WHEEL')} to ${c.a / 10} BPM.`];
    case 'hit': { const p = b('PAD ' + (c.c + 1)), note = c.track === c.c && !c.a ? '' : `（${c.note}）`; return [`敲 ${p}${note}。`, `Hit ${p}${note ? ` (${c.note})` : ''}.`]; }
    case 'keys': {
      if (c.a < 0) return [`按 ${b('KEYS')}：pad 又是各条轨。`, `Press ${b('KEYS')}: the pads play the tracks again.`];
      const o = c.b ? (c.b < 0 ? '▼' : '▲') : '', times = Math.abs(c.b);
      return [`${b('FUNC')} + ${b('PAD ' + n)}，再按住 ${b('KEYS')} 转 ${b('WHEEL')} 到 ${c.scale}${o ? `，按 ${times} 次 ${b(o)}` : ''}：pad 弹第 ${n} 轨。`,
        `${b('FUNC')} + ${b('PAD ' + n)}, then hold ${b('KEYS')} and turn the ${b('WHEEL')} to ${c.scale}${o ? `; ${b(o)} ${times === 1 ? 'once' : 'twice'}` : ''}: the pads play track ${n}.`];
    }
    case 'keep': return [`按住 ${b('PATTERN')}，按 ${b('F4')}：存一个检查点。`, `Hold ${b('PATTERN')}, press ${b('F4')}: a checkpoint.`];
    case 'back': return [`按住 ${b('PATTERN')}，按 ${b('F3')}：立刻回到检查点。`, `Hold ${b('PATTERN')}, press ${b('F3')}: back to the checkpoint at once.`];
    case 'undo': return [`按住 ${b('PATTERN')}，按 ${b('F2')}：撤销。`, `Hold ${b('PATTERN')}, press ${b('F2')}: undo.`];
    case 'clear': return [`${b('FUNC')} + ${b('PAD ' + n)} 选中它，再 ${b('FUNC')} + ${b('STOP')}：第 ${n} 轨清空。`, `${b('FUNC')} + ${b('PAD ' + n)} to select it, then ${b('FUNC')} + ${b('STOP')}: track ${n} is empty.`];
    case 'metro': return [`${b('FUNC')} + ${b('TAP')}：节拍器。`, `${b('FUNC')} + ${b('TAP')}: the metronome.`];
    // while stopped, the pattern and a line change at once (js/perform.js)
    case 'pattern': { const p = c.a; return [`按住 ${b('PATTERN')} 敲 ${b('PAD ' + (p % 8 + 1))}：${c.stopped ? '马上换（现在停着）' : 'pattern 走完以后换'}。`, `Hold ${b('PATTERN')} and hit ${b('PAD ' + (p % 8 + 1))}: it changes ${c.stopped ? 'at once (it is stopped)' : 'at the end of the pattern'}.`]; }
    case 'line': { const p = b('PAD ' + (c.a % 8 + 1)); return [`${b('FUNC')} + ${b('PAD ' + n)} 选中第 ${n} 轨，再按住 ${b('MIXER')} 和 ${b('PATTERN')} 敲 ${p}：${c.stopped ? '马上' : 'pattern 走完以后'}，第 ${n} 轨放 ${c.pattern} 里的那一条${c.stopped ? '（现在停着）' : ''}。`,
      `${b('FUNC')} + ${b('PAD ' + n)} to select track ${n}, then hold ${b('MIXER')} and ${b('PATTERN')} and hit ${p}: ${c.stopped ? 'at once (it is stopped)' : 'at the end of the pattern'}, track ${n} plays its line from ${c.pattern}.`]; }
    default: return ['', ''];
  }
}
const points = c => c.keys ? c.keys.split(' ').filter(k => k) : [];               // the controls a cue uses, by the names of js/panel.js

// When a cue counts as done: from a bar before it (a player gets ready) to a bar after it ends; a hit within half a beat of it
const span = c => c.act === 'hit' ? [c.at * 256 - BEAT / 2, c.at * 256 + BEAT / 2] : [c.at * 256 - BAR, Math.max(c.at, c.until) * 256 + BAR];
const judged = c => c.act !== 'say' && c.act !== 'end';

export class PieceLesson {
  constructor(piece) {
    this.p = piece; this.end = piece.bars * BAR; this.restart();
    let run = false, mutes = 0;
    for (const c of piece.cues) {
      c.stopped = !run; if (c.act === 'play') run = true; else if (c.act === 'stop') run = false;      // whether the music plays when it comes
      if (c.act === 'mute') mutes ^= c.mask; c.mutes = mutes;                                         // the mutes once it is done
    }
  }
  restart() { this.T = 0; this.base = 0; this.was = false; this.ms = 0; this.last = 0; this.round = 0; this.wait = null; this.rest = false; this.got = new Map(); this.news = null; this.touched = {}; this.ver = (this.ver || 0) + 1; this.listened = false; }
  // what the player's hands touched, by the names of js/panel.js, at the score's time (js/coach.js tells it)
  touch(name) { if (name) this.touched[name] = this.T; }
  // the score's time: from the performer while it plays the piece, else from the sequencer while it plays. PLAY starts the pattern from its
  // first step (ui.c), also while playing: near the score's PLAY that is where the score goes on, else where this round of the pattern began.
  // A STOP near the score's (or at its end) is the score's, and its silence goes on at the tempo; any other STOP waits there for PLAY.
  follow(m) {
    const s = m.state, i = s.info, play = i[INFO.PLAYING] > 0, since = i[INFO.SINCE], pos = i[INFO.POS], p = this.p;
    const near = act => p.cues.find(c => c.act === act && Math.abs(c.at * 256 - this.T) <= 2 * BAR), before = this.T, listening = m.perf?.n === p.n;
    if (this.listened && !listening) this.restart();       // after listening, the player starts from the top
    this.listened = listening;
    if (listening) this.T = m.perf.bar * BAR;
    else if (play && since >= 0) {
      if (!this.was || since < this.last) { const c = near('play'); this.base = c ? c.at * 256 : this.was ? this.round : this.wait ?? this.T; this.wait = null; this.rest = false; }
      this.T = this.base + since; this.last = since; if (pos >= 0) this.round = Math.max(0, Math.floor((this.T - pos * 256) / 256) * 256);
    } else if (this.was) {
      this.rest = !!near('stop') || this.T >= this.end - BAR;
      if (!this.rest) this.T = this.wait = this.round;
    } else if (this.rest && this.T > 0 && s.ms > this.ms) this.T += (s.ms - this.ms) * i[INFO.BPM10] * 4 * 256 / 600000;
    this.was = play; this.ms = s.ms;
    if (this.T < before - BEAT) this.touched = {};          // back in time: what was touched later counts for nothing there
  }
  // whether a cue is done now, by what the machine shows or, for gestures it does not show, by what was touched since the cue could begin
  did(c, m, w0) {
    const i = m.state.info, T = this.T, sel = i[INFO.TRACK] === c.track;
    const all = names => names.every(n => this.touched[n] >= w0 || (byName[n] && m.held(byName[n])));
    switch (c.act) {
      case 'play': return i[INFO.PLAYING] > 0;
      case 'stop': return !(i[INFO.PLAYING] > 0);
      case 'mute': return ((i[INFO.MUTE] ^ c.mutes) & 255) === 0;             // all eight as the score has them then: its words say which pads differ
      case 'fill': return m.down.has(0x0A) && T >= c.at * 256 - BEAT;
      case 'throw': return !!(i[INFO.THROWN] >> c.track & 1) || all(['EFFECT', 'PAD' + (c.track + 1)]);
      case 'ride': return T >= c.until * 256 - BAR && Math.abs((m.faders[c.fader - 1] ?? -99) - c.c / 129) <= 6;
      case 'tempo': return i[INFO.BPM10] === c.a;
      case 'pattern': return i[INFO.PATTERN] === c.a || all(['RHYTHM', 'PAD' + (c.a % 8 + 1)]);
      case 'line': return sel && all(['TRACK', 'RHYTHM', 'PAD' + (c.a % 8 + 1)]);
      case 'keys': return all(['F2']);
      case 'clear': return sel && all(['MASTER', 'STOP']);
      case 'hit': return all(['PAD' + (c.c + 1)]);
      default: return all(points(c));                       // keep, back, undo, metro
    }
  }
  // each cue: done, missed, or not yet; going back in time (a STOP) gives the missed ones another chance. What the machine shows (the mutes,
  // the tempo) counts as it is until the cue's time is over; a gesture, once made
  judge(m) {
    const T = this.T;
    this.p.cues.forEach((c, j) => {
      const [w0, w1] = span(c), was = this.got.get(j), open = T >= w0 && T <= w1, state = c.act === 'mute' || c.act === 'tempo';
      if (!judged(c) || (was === 'ok' && !(state && open))) return;
      if (was === 'ok') { if (!this.did(c, m, w0)) { this.got.delete(j); this.ver++; } return; }
      if (open && this.did(c, m, w0)) { this.got.set(j, 'ok'); this.news = { j, ok: true, T }; this.ver++; }
      else if (T > w1 && !was) { this.got.set(j, 'miss'); this.news = { j, ok: false, T }; this.ver++; }
      else if (T <= w1 && was === 'miss') { this.got.delete(j); this.ver++; }
    });
  }
  live(m) {
    const s = m.state, i = s.info, p = this.p, listening = m.perf?.n === p.n;
    if (!listening && s.project && s.project !== 'FACTORY') return { say: [`这首曲子在项目 ${b('FACTORY')} 里。按 ${btn('听一遍')}，R8DRUM 自己打开它、演奏给你听；要自己来，按 ${btn('打开 FACTORY')}。`, `This piece is in the project ${b('FACTORY')}. Press ${btn('Listen')} and R8DRUM opens it and plays it for you; to play it yourself, press ${btn('Open FACTORY')}.`], why: about(p), point: [] };
    if (!listening && i[INFO.PATTERN] !== p.index && !(i[INFO.PLAYING] > 0 || this.T > 0)) {
      const bank = p.index >> 3, pad = p.index % 8 + 1, held = m.down.has(0x07);
      return { say: [`这首曲子是 pattern ${b(p.pattern)}。按住 ${b('PATTERN')}${bank ? `，按 ${b('STEP ' + (bank + 1))}（第 ${String.fromCharCode(65 + bank)} 组）` : ''}，再敲 ${b('PAD ' + pad)}。`, `This piece is pattern ${b(p.pattern)}. Hold ${b('PATTERN')}${bank ? `, press ${b('STEP ' + (bank + 1))} (bank ${String.fromCharCode(65 + bank)})` : ''} and hit ${b('PAD ' + pad)}.`],
        why: about(p), point: held ? (bank ? ['ST' + (bank + 1), 'PAD' + pad] : ['PAD' + pad]) : ['RHYTHM'] };
    }
    this.follow(m); if (!listening) this.judge(m);
    const T = this.T, cues = p.cues, play = i[INFO.PLAYING] > 0, barOf = t => Math.floor(t / BAR) + 1;
    const n = cues.filter(judged).length, ok = [...this.got.values()].filter(v => v === 'ok').length;
    if (T >= this.end && !play) return { say: ['完。再来一遍：按 <b>PLAY</b>。', `The end. Again: press ${b('PLAY')}.`], why: listening ? ['', ''] : [`${n} 个提示里做到了 ${ok} 个。`, `${ok} of ${n} cues done.`], point: ['PLAY'], mood: listening ? '' : ok === n ? 'ok' : '' };
    if (this.wait !== null && !play) {                      // stopped where the score does not stop: it waits
      return { say: [`停了。按 ${b('PLAY')} 接着来：pattern 从第一步开始，指南从第 ${barOf(this.wait)} 小节跟上。`, `Stopped. Press ${b('PLAY')} to go on: the pattern starts from its first step, and the guide goes on from bar ${barOf(this.wait)} with it.`],
        why: [`要整首从头来，再点一次上面的 ${btn(p.title)}。`, `To start the whole piece again, click ${btn(p.title)} above once more.`], point: ['PLAY'] };
    }
    // the cue that is due (a beat ahead, as a player gets ready), with those at the same time; and the one after
    let k = -1; for (let j = 0; j < cues.length; j++) if (cues[j].at * 256 <= T + BEAT) k = j;
    if (!play && T === 0) k = cues.findIndex(c => c.act === 'play');                   // before the first PLAY: everything up to it
    const at = k >= 0 ? cues[k].at : 0, now = cues.filter((c, j) => j <= k && c.at === at && c.act !== 'end'), next = cues.find(c => c.at > at && c.act !== 'say');
    const due = now.filter(c => c.at * 256 >= T - BEAT || c.until * 256 > T);           // once done and a beat past, a cue is what is heard, no longer what to do
    const done = due.length && due.filter(judged).every(c => this.got.get(cues.indexOf(c)) === 'ok');
    // a mute not done yet names the pads that differ from the score then: those of the cue, and any that an earlier miss or the last time left
    const ask = c => c.act === 'mute' && !listening && this.got.get(cues.indexOf(c)) !== 'ok' && (i[INFO.MUTE] ^ c.mutes) & 255 ? todo({ ...c, mask: (i[INFO.MUTE] ^ c.mutes) & 255 }) : todo(c);
    const did = [0, 1].map(l => due.map(c => ask(c)[l]).filter(x => x).join(' ')).map(x => x && done && !listening ? '✓ ' + x : x);
    const after = due.length ? now : now.slice(Math.max(0, now.findLastIndex(c => c.act === 'play')));          // what was said before PLAY is over once it plays
    const heard = [0, 1].map(l => after.map(c => hear(c)[l]).filter(x => x).join(' '));
    // the mutes as the score has them by now; if they are not, say which pads, as the 15 second set does
    let want = 0; for (let j = 0; j <= k; j++) if (cues[j].act === 'mute' && cues[j].at * 256 + BEAT < T) want ^= cues[j].mask;
    const off = (i[INFO.MUTE] ^ want) & 255, late = !listening && play && off && !now.some(c => c.act === 'mute');
    if (late) return { say: [`静音不对：按住 ${b('MUTE')}，敲 ${b('PAD ' + pads(off).join(' '))}。`, `The mutes are off: hold ${b('MUTE')}, hit ${b('PAD ' + pads(off).join(' '))}.`], why: heard, point: m.down.has(0x27) ? pads(off).map(t => 'PAD' + t) : ['REPEAT'], mood: 'miss' };
    // a cue missed in the last bar is said once more, with its bar
    const N = this.news, missed = !listening && N && !N.ok && T - N.T < BAR ? cues[N.j] : null;
    const miss = missed ? [`没赶上第 ${missed.bar} 小节：${todo(missed)[0]}`, `Missed in bar ${missed.bar}: ${todo(missed)[1]}`] : ['', ''];
    const soon = next && next.at * 256 - T < 2 * BAR, bar = next ? Math.floor(next.at / 16) + 1 : 0, beat = next ? Math.floor(next.at % 16 / 4) + 1 : 1;
    const then = next ? [`接下来，第 ${bar} 小节${beat > 1 ? `第 ${beat} 拍` : ''}：${todo(next)[0] || hear(next)[0]}`, `Next, bar ${bar}${beat > 1 ? ` beat ${beat}` : ''}: ${todo(next)[1] || hear(next)[1]}`] : ['', ''];
    const say = did[1] ? did : heard, why = [0, 1].map(l => [miss[l], did[1] ? heard[l] : '', then[l]].filter(x => x).join(' '));     // what to do, else what is heard
    return { say, why, point: soon && !now.some(c => c.until > T / 256) ? points(next) : due.flatMap(points), mood: listening ? '' : done && did[1] ? 'ok' : missed ? 'miss' : '' };
  }
  // where the marks of the bar go: cues as ticks, the music as a line
  marks() { return this.p.cues.map((c, j) => ({ x: c.at / (this.p.bars * 16), act: c.act, j })).filter(k => judged(this.p.cues[k.j])); }
  get done() { return Math.max(0, Math.min(1, this.T / this.end)); }
}
