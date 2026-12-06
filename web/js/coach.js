// Lessons that watch what the player does: each step says one thing, points at the controls for it, and goes on by itself when it is done.
import { t, pick, onLang } from './strings.js';
import { led, byId } from './panel.js';
import { INFO, pieces } from './machine.js';
import { PieceLesson, title as pieceTitle } from './pieces.js';
import { SoundLesson, name as partName } from './sound.js';

const on = (s, k) => led.status(s.lights, k) !== 0, orange = (s, k) => led.status(s.lights, k) === 3;
const K = { MUTE: 0x27, PATTERN: 0x07, EFFECT: 0x01, F1: 0x0A, STEP: k => k < 4 ? 0x0F + k : 0x15 + k };
const DROP = [0, 2, 5], DROPMASK = 0x25;

// The performance of cbuild/drum/GUIDE.md: what to do depends on where the music is
function demo(m) {
  const s = m.state, i = s.info, bar = i[INFO.POS] / 16, mute = i[INFO.MUTE] & DROPMASK, play = i[INFO.PLAYING] > 0;
  if (i[INFO.PATTERN] > 0) return { say: ['这个教程用第一个 pattern。按住 <b>PATTERN</b> 敲 <b>PAD 1</b> 回到 A1。', 'This one uses the first pattern. Hold <b>PATTERN</b> and hit <b>PAD 1</b> to go back to A1.'], point: m.down.has(K.PATTERN) ? ['PAD1'] : ['RHYTHM'] };
  if (!play) return { say: ['按 <b>PLAY</b>。8 小节，正好 15 秒。', 'Press <b>PLAY</b>. Eight bars, exactly 15 seconds.'], point: ['PLAY'], why: ['先听一遍也可以，什么都不用按。', 'Just listening the first time is fine too.'] };
  const pads = want => DROP.filter(p => !!(mute >> p & 1) !== want).map(p => 'PAD' + (p + 1)), mutes = want => m.down.has(K.MUTE) ? ['REPEAT', ...pads(want)] : ['REPEAT'];
  if (bar >= 3.4 && bar < 6.5 && mute !== DROPMASK) return { say: ['按住 <b>MUTE</b>，敲 <b>PAD 1</b> <b>3</b> <b>6</b>，松开。', 'Hold <b>MUTE</b>, hit <b>PAD 1</b> <b>3</b> <b>6</b>, let go.'], point: mutes(true), why: ['Break：kick、闭镲和贝斯消失，和弦变长。', 'The break: kick, hat and bass are gone, the chords get long.'] };
  if (bar >= 5.6 && bar < 7.85) return m.down.has(K.F1) ? { say: ['继续按住 <b>FILL</b>。', 'Keep holding <b>FILL</b>.'], point: ['F1'], why: ['军鼓滚奏越来越密。耳机里第 8 小节有三声提示。', 'The snare roll gets denser. In the headphones, three cues in bar 8.'] } : { say: ['按住 <b>FILL</b> 不放。', 'Hold <b>FILL</b>.'], point: ['F1'], why: ['第 7、8 小节：军鼓开始滚。', 'Bars 7 and 8: the snare starts to roll.'] };
  if ((bar >= 7.85 || bar < 3.4) && (mute || m.down.has(K.F1))) return { say: ['松开 <b>FILL</b>，按住 <b>MUTE</b> 再敲 <b>PAD 1</b> <b>3</b> <b>6</b>。', 'Let go of <b>FILL</b>, hold <b>MUTE</b> and hit <b>PAD 1</b> <b>3</b> <b>6</b> again.'], point: mutes(false), why: ['Drop：全部回来。', 'The drop: everything comes back.'] };
  return bar < 3.4 ? { say: ['听第 1 到 4 小节。第 4 小节末要动手。', 'Listen to bars 1 to 4. Your turn comes at the end of bar 4.'], point: [], why: ['动作比小节线早一点点，像打鼓一样。', 'Be a little earlier than the bar line, as on a drum.'] } : { say: ['漂亮。等第 7 小节。', 'Nice. Wait for bar 7.'], point: [] };
}
// From the R8's own firmware to R8DRUM, the way the player starts it on a real one (c/stock.c): stage, what is selected
function boot([st, sel]) {
  const sketch = ['固件的画面是照 R8 说明书画的示意，只做了去 RUN APP 的这条路。', 'The firmware’s screens are a sketch after the R8’s manual; only the way to RUN APP works.'], way = sel > 3 ? 'UP' : 'DOWN';
  if (st === 0) return { say: ['R8 先启动 Zoom 自己的固件，和真机一样。', 'The R8 starts Zoom’s own firmware first, as a real one does.'], why: ['R8DRUM 是卡上的一个 app，要从固件的菜单里打开。', 'R8DRUM is an app on the card, opened from the firmware’s menu.'], point: [] };
  if (st === 1) return { say: ['这是固件的首页，项目叫 PRJ000。按 <b>TOOL</b>。', 'The firmware’s top screen, with the project PRJ000. Press <b>TOOL</b>.'], why: sketch, point: ['TOOL'] };
  if (st === 2) return sel === 3 ? { say: ['按 <b>ENTER</b>。', 'Press <b>ENTER</b>.'], point: ['ENTER'] } : { say: ['用 <b>▼</b> 或转轮选 <b>SD CARD</b>。', 'Choose <b>SD CARD</b> with <b>▼</b> or the wheel.'], point: [way] };
  if (st === 3) return sel === 3 ? { say: ['按 <b>ENTER</b>：启动器列出卡上的 app。', 'Press <b>ENTER</b>: the launcher lists the apps on the card.'], point: ['ENTER'] }
    : { say: ['选 <b>RUN APP</b>。', 'Choose <b>RUN APP</b>.'], why: ['RUN APP 和 RUN UTIL 是启动器固件加的，原版没有。', 'RUN APP and RUN UTIL come with the launcher firmware; Zoom’s has neither.'], point: [way] };
  if (st === 4) return { say: ['<b>DRUM.BIN</b> 已经选中，按 <b>ENTER</b>。', '<b>DRUM.BIN</b> is selected: press <b>ENTER</b>.'], why: ['在这里按 EXIT 会重启回固件。', 'EXIT here restarts into the firmware.'], point: ['ENTER'] };
  return { say: ['……', '…'], point: [] };
}
export const lessons = [
  { name: ['15 秒演奏', '15 second set'], live: demo, bars: true },
  { name: ['做一个 beat', 'Make a beat'], steps: [
    { say: ['按住 <b>PATTERN</b> 敲 <b>PAD 2</b>，换到空的 pattern A2。', 'Hold <b>PATTERN</b> and hit <b>PAD 2</b>: the empty pattern A2.'], why: ['播放中会等当前 pattern 走完。', 'While playing it waits for the end of the pattern.'], point: m => m.down.has(K.PATTERN) ? ['PAD2'] : ['RHYTHM'], done: m => m.state.info[INFO.PATTERN] > 0 },
    { say: ['敲 <b>PAD 1</b>：选中 kick。', 'Hit <b>PAD 1</b>: the kick is selected.'], point: () => ['PAD1'], done: (m, e) => e.pads.has(0) && m.state.info[INFO.TRACK] === 0 },
    { say: ['按 <b>STEP 1</b> 和 <b>STEP 4</b>。灯亮就是有声音。', 'Press <b>STEP 1</b> and <b>STEP 4</b>. A light is a note.'], point: m => [0, 3].filter(k => !on(m.state, k)).map(k => 'ST' + (k + 1)), done: m => on(m.state, 0) && on(m.state, 3) },
    { say: ['按 <b>PLAY</b>。', 'Press <b>PLAY</b>.'], point: () => ['PLAY'], done: m => m.state.info[INFO.PLAYING] > 0 },
    { say: ['敲 <b>PAD 2</b> 选军鼓，再按 <b>STEP 5</b>。', 'Hit <b>PAD 2</b> for the snare, then press <b>STEP 5</b>.'], point: m => m.state.info[INFO.TRACK] === 1 ? ['ST5'] : ['PAD2'], done: m => m.state.info[INFO.TRACK] === 1 && on(m.state, 4) },
    { say: ['敲 <b>PAD 3</b> 选闭镲，按 <b>STEP 1 3 5 7</b>。', 'Hit <b>PAD 3</b> for the hat, press <b>STEPS 1 3 5 7</b>.'], point: m => m.state.info[INFO.TRACK] === 2 ? [0, 2, 4, 6].filter(k => !on(m.state, k)).map(k => 'ST' + (k + 1)) : ['PAD3'], done: m => m.state.info[INFO.TRACK] === 2 && [0, 2, 4, 6].every(k => on(m.state, k)) },
    { say: ['后半小节在下一页：按 <b>页 ▶</b>（F4），自己填。', 'The second half of the bar is on the next page: press <b>PAGE ▶</b> (F4) and fill it yourself.'], point: () => ['F4'], done: (m, e) => e.keys.has(0x0D) },
    { say: ['这就是一个 beat。会自动存在这个浏览器里。', 'That is a beat. It is saved in this browser by itself.'], end: true, point: () => [] },
  ] },
  { name: ['只改一步', 'Change one step'], steps: [
    { say: ['按 <b>SRC</b>：推子现在是这条轨的声音。', 'Press <b>SRC</b>: the faders are now this track’s sound.'], point: () => ['SOFT1'], done: (m, e) => e.keys.has(0x23) },
    { say: ['<b>按住</b>一个亮着的 STEP 不放。', '<b>Hold</b> a lit STEP and don’t let go.'], why: ['用鼠标时，右键点一下就能锁住它。', 'With a mouse, the right button locks it down.'], point: m => { const k = [0, 1, 2, 3, 4, 5, 6, 7].filter(k => on(m.state, k)); return k.length ? ['ST' + (k[0] + 1)] : ['ST1']; }, done: m => [0, 1, 2, 3, 4, 5, 6, 7].some(k => m.down.has(K.STEP(k))) },
    { say: ['按着它，推 <b>推子 1</b>：只有这一步的音高变了。', 'While you hold it, move <b>FADER 1</b>: only this step changes its pitch.'], point: () => ['FADER1'], done: m => [0, 1, 2, 3, 4, 5, 6, 7].some(k => m.down.has(K.STEP(k)) && orange(m.state, k)) },
    { say: ['松开。橙色的灯表示这一步锁了参数。', 'Let go. An orange light: this step has a lock.'], point: () => [], done: m => ![0, 1, 2, 3, 4, 5, 6, 7].some(k => m.down.has(K.STEP(k))) },
    { say: ['每个推子都能这样锁。FLT 页的 <b>推子 1</b> 是滤波器，试试。', 'Every fader can be locked like this. On the FLT page <b>FADER 1</b> is the filter: try it.'], end: true, point: () => ['SOFT2'] },
  ] },
  { name: ['甩一下效果', 'Throw an echo'], steps: [
    { say: ['按 <b>PLAY</b>，放 A1 里的节奏。', 'Press <b>PLAY</b> for the beat in A1.'], why: ['这一课用第一个 pattern A1。不在 A1 的话，按住 PATTERN 敲 PAD 1。', 'This one uses the first pattern, A1. If another one plays, hold PATTERN and hit PAD 1.'], point: m => m.state.info[INFO.PATTERN] > 0 ? m.down.has(K.PATTERN) ? ['PAD1'] : ['RHYTHM'] : ['PLAY'], done: m => m.state.info[INFO.PLAYING] > 0 && m.state.info[INFO.PATTERN] === 0 },
    { say: ['按一下 <b>EFFECT</b>。屏幕下的四个键变成 CHO、DLY、REV、CMP，先出来的是 delay。', 'Press <b>EFFECT</b>. The keys under the display become CHO, DLY, REV and CMP; the delay comes first.'], point: () => ['EFFECT'], done: (m, e) => e.keys.has(K.EFFECT) && !m.down.has(K.EFFECT) },
    { say: ['8 个推子现在是 8 条轨送进 delay 的量。把 <b>推子 7</b>（RIM）拉到底，再慢慢推上去：回声在拍子之间跳。', 'The eight faders are now how much of each track goes into the delay. Pull <b>FADER 7</b> (the rim) all the way down, then slowly up: echoes between the beats.'], why: ['横穿竖条的线是推子实际的位置，碰到当前值以后才接管。', 'The line across a bar is where the fader really is; it takes over once it meets the value.'], point: () => ['FADER7'], done: (m, e) => e.faders.has(6) },
    { say: ['现在甩一下：按住 <b>EFFECT</b>，在军鼓响之前敲住 <b>PAD 2</b>，响过再松开。', 'Now throw one: hold <b>EFFECT</b>, hold <b>PAD 2</b> down just before the snare, and let go after it.'], why: ['按住的时候，军鼓全量进 delay，pad 自己不出声。屏幕顶上写着 THROW>DELAY。鼠标：右键点 EFFECT 锁住它。键盘：按住 A，再按 X。', 'While the pad is down, the snare goes into the delay at full level and the pad makes no sound of its own. The top of the display says THROW>DELAY. Mouse: right-click EFFECT to lock it down. Keyboard: hold A, then X.'], point: m => m.down.has(K.EFFECT) ? ['PAD2'] : ['EFFECT'], done: (m, e) => e.thrown.size > 0 && !m.down.has(K.EFFECT) },
    { say: ['回声留下了，后面的军鼓还是干的。按 <b>REV</b> 换成混响再甩一次；再按一下 <b>EFFECT</b> 回到原来的地方。', 'The echo stays, and the snares after it are dry. Press <b>REV</b> and throw into the reverb; press <b>EFFECT</b> again to go back where you were.'], end: true, point: () => ['SOFT3'] },
  ] },
  { name: ['橡皮手', 'Rubber hands'], hands: true, steps: [
    { say: ['用<b>左摇杆</b>把左手移到 <b>STEP 1</b>。没有手柄就用 <b>W A S D</b>。', 'Move the left hand to <b>STEP 1</b> with the <b>left stick</b>, or with <b>W A S D</b>.'], why: ['白框是下一根手指要按的地方。', 'The white outline is where the next finger will land.'], point: () => ['ST1'], done: (m, e, [L]) => L.on?.name === 'ST1' },
    { say: ['扣 <b>LT</b>，或者按 <b>E</b>：手指按下去，钉在那里。', 'Pull <b>LT</b>, or press <b>E</b>: the finger goes down and stays there.'], why: ['扣得越快，敲 pad 就越重。', 'The faster you pull, the harder a pad is hit.'], point: () => ['ST1'], done: (m, e, [L]) => L.stack.some(f => f.pin.c?.name === 'ST1') },
    { say: ['右手移到 <b>推子 1</b>，用 <b>RT</b> 或 <b>U</b> 按住，再上下推摇杆。', 'Move the right hand to <b>FADER 1</b>, hold it with <b>RT</b> or <b>U</b>, then push the stick up and down.'], why: ['左手还按着 STEP 1，所以只改这一步。', 'The left hand still holds STEP 1, so only this step changes.'], point: () => ['FADER1'], done: (m, e, [L, R]) => [L, R].some(h => h.stack.some(f => f.pin.c?.name === 'FADER1' && Math.abs(f.pin.v - f.pin.v0) > 12)) },
    { say: ['<b>LB</b> / <b>RB</b>，或者 <b>Q</b> / <b>O</b>，抬起最后按下的手指。', '<b>LB</b> / <b>RB</b>, or <b>Q</b> / <b>O</b>, lift the finger that went down last.'], point: () => [], done: (m, e, [L, R]) => !L.stack.length && !R.stack.length },
    { say: ['现在拧麻花：按下两根手指，然后用摇杆<b>绕着它们画圈</b>。', 'Now make a pretzel: put two fingers down, then move the stick <b>round and round them</b>.'], why: ['每只手有五根手指。', 'There are five fingers on each hand.'], point: () => [], done: (m, e, h) => h.some(h => Math.abs(h.twist) > 3.6) },
    { say: ['<b>按住</b> LB 或 RB（<b>Q</b> / <b>O</b>），全部放开。', '<b>Hold</b> LB or RB (<b>Q</b> / <b>O</b>) and let go of everything.'], point: () => [], done: (m, e, [L, R]) => !L.stack.length && !R.stack.length },
    { say: ['甩甩手：按下<b>摇杆</b>（L3 / R3），或者按 <b>R</b> / <b>Y</b>。', 'Shake a hand: press a <b>stick</b> in (L3 / R3), or press <b>R</b> / <b>Y</b>.'], why: ['放音乐时按住不放，手会跟着拍子甩。猫咬住手指时，甩手它就松口。', 'Hold it while the music plays and the hand shakes on every beat. A cat that has a finger lets go when the hand shakes.'], end: true, point: () => [] },
  ] },
];

export class Coach {
  constructor(el, machine, scene) {
    this.el = el; this.m = machine; this.s = scene; this.n = 0; this.i = 0; this.seen();
    // what the player touches (not the cat): for the steps of a lesson, and for a piece's cues, by the names of js/panel.js
    const touch = n => { const l = lessons[this.n]; if (l?.piece && l.mode === 'play') l.piece.touch(n); };
    machine.addEventListener('key', e => { if (e.detail.down && !e.detail.by) { this.e.keys.add(e.detail.id); touch(byId[e.detail.id]?.name); } }); machine.addEventListener('pad', e => { if (e.detail.vel && !e.detail.by) { this.e.pads.add(e.detail.pad); touch('PAD' + (e.detail.pad + 1)); if (machine.down.has(K.EFFECT)) this.e.thrown.add(e.detail.pad); } });          // what the cat does is not the player's
    machine.addEventListener('fader', e => { this.e.faders.add(e.detail.f); touch('FADER' + (e.detail.f + 1)); }); machine.addEventListener('wheel', () => touch('WHEEL'));
    // the text's place only grows within a lesson, so that the 3D view above it keeps its size while the words change (it is fitted to its
    // height); another lesson, part or way of it starts from what it says first, and so does a window of another size
    this.tall = 0; addEventListener('resize', () => { this.tall = 0; this.was = null; if (this.say) this.say.style.minHeight = ''; this.tick(); });
    machine.addEventListener('state', () => this.tick()); machine.addEventListener('power', () => this.tick()); onLang(() => this.build());
    // the factory pieces, after the lessons: each with how its sounds are made (D40) and how it is played
    pieces().then(d => { for (const p of d.pieces) lessons.push({ name: pieceTitle(p), piece: new PieceLesson(p), sound: new SoundLesson(p), mode: p.sound?.length ? 'sound' : 'play' }); this.build(); });
  }
  get lesson() { return lessons[this.n]; }
  get busy() { const l = lessons[this.n]; return l.piece ? (l.mode === 'sound' ? l.sound.started && !l.sound.finished.has(l.sound.k) : this.m.state.info[INFO.PLAYING] > 0) : !!l.steps && !l.steps[this.i].end; }           // in the middle of a lesson, or of a piece
  seen() { this.e = { keys: new Set(), pads: new Set(), faders: new Set(), thrown: new Set() }; }
  look(L) { const k = JSON.stringify(L); if (k !== this.looked && this.m.on) { this.looked = k; this.m.send({ t: 'look', look: L }); } }      // what a sound lesson needs to see (js/worklet.js)
  build() {
    this.el.innerHTML = `<div class="lessons">${lessons.map((l, i) => (l.piece && !lessons[i - 1].piece ? `<span class="sep">${t('曲目', 'Pieces')}</span>` : '') + `<button type="button" value="${i}">${pick(l.name)}</button>`).join('')}</div><p class="say" aria-live="polite"><span class="box"></span></p><div class="track"></div><button type="button" class="go">${t('开机', 'Switch it on')}</button>`;
    this.say = this.el.querySelector('.say'); this.box = this.say.firstChild; this.track = this.el.querySelector('.track'); this.go = this.el.querySelector('.go'); this.was = null; this.marked = -1; this.tall = 0;
    this.go.onclick = () => this.m.on ? this.m.skip() : this.m.power(true).catch(() => {});
    // a lesson: what was listened to stops; lessons 1-5 are in the player's own project, the pieces in FACTORY
    for (const b of this.el.querySelectorAll('.lessons button')) b.onclick = () => { if (this.m.perf) this.m.send({ t: 'listen' }); this.look(null); this.n = +b.value; if (!lessons[this.n].piece && this.m.state.project === 'FACTORY') this.m.send({ t: 'mine' }); this.i = 0; this.seen(); lessons[this.n].piece?.restart(); if (lessons[this.n].hands) this.wear?.(); this.build(); };
    this.el.querySelectorAll('.lessons button').forEach(b => b.setAttribute('aria-pressed', +b.value === this.n));
    const l = lessons[this.n];
    if (l.piece) {                                          // a piece: how its sounds are made, or how it is played. Listen plays it, the other button opens its project
      const P = l.piece, S = l.sound, snd = l.mode === 'sound';
      const modes = `<div class="modes">${[['sound', '捏音色', 'Its sounds'], ['play', '演奏', 'Playing it']].map(([v, z, e]) => `<button type="button" value="${v}" aria-pressed="${l.mode === v}"${v === 'sound' && !S.parts.length ? ' disabled' : ''}>${t(z, e)}</button>`).join('')}</div>`;
      const what = snd ? `<div class="parts">${S.parts.map((q, k) => (!k || S.parts[k - 1].pattern !== q.pattern ? `<span class="pat">${q.pattern}</span>` : '') +
          `<button type="button" value="${k}" aria-pressed="${k === S.k}" class="${S.finished.has(k) ? 'done' : ''}" title="${pick(partName(q.name))}">${q.kind === 'fx' ? t('效果', 'Effects') : `${q.trk + 1} ${pick(partName(q.name))}`}</button>`).join('')}</div>
          <div class="steps">${S.part ? S.part.steps.map(() => '<i></i>').join('') : ''}</div>`
        : `<div class="score">${P.marks().map(k => `<i class="cue ${k.act}" data-j="${k.j}" style="left:${(100 * k.x).toFixed(2)}%"></i>`).join('')}<i class="now"></i></div>`;
      this.track.innerHTML = `${modes}${what}<div class="row">${snd ? `<button type="button" class="go start">${t('开始', 'Start')}</button><button type="button" class="go next">${t('下一条', 'Next')}</button>` : ''}<button type="button" class="go listen"></button><button type="button" class="open factory">${t('打开 FACTORY', 'Open FACTORY')}</button><span class="len">${P.p.pattern} · ${P.p.bpm} BPM · ${P.p.bars} ${t('小节', 'bars')}</span></div>`;
      this.listen = this.track.querySelector('.listen'); this.open = this.track.querySelector('.factory'); this.start = this.track.querySelector('.start'); this.next = this.track.querySelector('.next');
      this.listen.onclick = () => { if (this.m.perf?.n === P.p.n) this.m.send({ t: 'listen' }); else { P.restart(); this.m.send({ t: 'listen', piece: P.p }); } };
      this.open.onclick = () => this.m.send({ t: 'open', name: 'FACTORY' });
      for (const b of this.track.querySelectorAll('.modes button')) b.onclick = () => { l.mode = b.value; this.look(null); this.build(); };
      for (const b of this.track.querySelectorAll('.parts button')) b.onclick = () => { S.choose(+b.value); this.build(); };
      if (this.start) this.start.onclick = () => { S.start(this.m); this.tick(); };
      if (this.next) this.next.onclick = () => { S.choose(S.k + 1); this.build(); };
      this.tick(); return;
    }
    this.track.innerHTML = l.bars ? `<div class="bars">${[1, 2, 3, 4, 5, 6, 7, 8].map(b => `<span class="${b > 4 ? 'act' : ''}">${b}${b === 5 ? ' ' + t('静音 1 3 6', 'mute 1 3 6') : b === 7 ? ' FILL' : ''}</span>`).join('')}<i hidden></i></div>` : `<div class="steps">${l.steps.map(() => '<i></i>').join('')}</div>`;
    this.tick();
  }
  tick() {
    const m = this.m, l = lessons[this.n]; let now;
    const b = m.on && m.state.boot; this.go.hidden = m.on && !b; this.track.hidden = !m.on || !!b;
    const go = b ? t('跳过，直接打开 R8DRUM', 'Skip: open R8DRUM now') : t('开机', 'Switch it on'); if (this.go.textContent !== go) this.go.textContent = go;
    if (b) now = boot(b);
    else if (!m.on) now = { say: [m.starting ? '……' : '这是真的 R8DRUM 程序，跑在浏览器里。翻开 <b>POWER</b>，或者按下面的按钮。', m.starting ? '…' : 'This is the real R8DRUM program, running in your browser. Flip <b>POWER</b>, or use the button.'], point: ['POWER'] };
    else if (l.piece && l.mode === 'sound') {
      const S = l.sound; now = S.live(m); this.look(S.look());
      if (now.end && !S.finished.has(S.k)) { S.finished.add(S.k); this.track.querySelector('.parts [aria-pressed=true]')?.classList.add('done'); }
      this.track.querySelectorAll('.steps i').forEach((e, k) => e.className = k < S.i || now.end ? 'done' : k === S.i && S.started ? 'now' : '');
      this.start.hidden = !now.start; this.next.hidden = !(now.end || !S.part?.steps.length) || S.k >= S.parts.length - 1;
      const on = m.perf?.n === l.piece.p.n, txt = on ? t('停', 'Stop') : t('听一遍', 'Listen'); if (this.listen.textContent !== txt) this.listen.textContent = txt;
      this.open.hidden = m.state.project === 'FACTORY';
    }
    else if (l.piece) {
      const P = l.piece; now = P.live(m); this.track.querySelector('.now').style.left = (100 * P.done).toFixed(2) + '%';
      if (this.marked !== P.ver) { this.marked = P.ver; for (const e of this.track.querySelectorAll('.score .cue')) { const g = P.got.get(+e.dataset.j); e.classList.toggle('ok', g === 'ok'); e.classList.toggle('miss', g === 'miss'); } }
      const on = m.perf?.n === l.piece.p.n, txt = on ? t('停', 'Stop') : t('听一遍', 'Listen'); if (this.listen.textContent !== txt) this.listen.textContent = txt;
      this.open.hidden = m.state.project === 'FACTORY';
    }
    else if (l.live) { now = l.live(m); const i = this.track.querySelector('i'), p = m.state.info[INFO.POS]; i.hidden = p < 0; i.style.left = p / 1.28 + '%'; }
    else {
      let s = l.steps[this.i]; if (!s.end && s.done(m, this.e, this.hands?.hands)) { this.i++; this.seen(); s = l.steps[this.i]; }
      now = { ...s, point: s.point(m) }; this.track.querySelectorAll('i').forEach((e, k) => e.className = k < this.i || s.end ? 'done' : k === this.i ? 'now' : '');
    }
    if (!m.on) this.looked = undefined;                      // a new instrument looks at nothing yet
    this.s.point(this.quiet ? [] : now.point);
    const h = pick(now.say) + (now.why ? `<span class="why">${pick(now.why)}</span>` : ''); if (h !== this.was) { this.was = h; this.box.innerHTML = h; const y = this.say.offsetHeight; if (y > this.tall) { this.tall = y; this.say.style.minHeight = y + 'px'; } }
    const mood = 'box' + (now.mood ? ' ' + now.mood : ''); if (this.box.className !== mood) this.box.className = mood;      // done: green; missed or wrong: red
  }
}
