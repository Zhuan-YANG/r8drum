#!/usr/bin/env python3
"""The page in Chrome without a window, worked with mouse and keyboard. Build first. Pictures go to web/out/pictures. Usage: page.py [word ..]   only the parts whose name contains a word"""
import base64, hashlib, io, os, subprocess, sys, tempfile, threading, zipfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, '..')]
from chrome import Chrome; import serve
PICS = os.path.join(HERE, '..', 'out', 'pictures'); os.makedirs(PICS, exist_ok=True)
fails = []
def check(n, c, more=''):
    print(('PASS ' if c else 'FAIL ') + n + (f'  ({more})' if more != '' else ''), flush=True)
    if not c: fails.append(n)
PLAYING, BPM, PATTERN, TRACK, VOICES, PROJECT, GHOSTS, MUTE, STEP, POS, REC, FM, THROWN, SINCE = range(14)

class Page:
    def __init__(self, c, url): self.c = c; self.url = url
    def open(self, more='', power=True, keep=True):              # keep: as the published page, which keeps the visitor's work (js/store.js)
        self.c.open(self.url + '/?test&lang=en' + ('&keep' if keep else '') + more); self.c.until('!!window.r8 && r8.scene.dist > 0'); self.c.sleep(0.2)
        if power: self.click('POWER'); self.c.until('r8.m.on && r8.m.state.ms > 300'); self.c.js('r8.m.skip()'); self.c.until('!r8.m.state.boot')       # t_play goes the R8's way
    def info(self, i): return self.c.js(f'r8.m.state.info[{i}]')
    def at(self, name, dy=0):                        # where a control is in the window
        return self.c.js(f'''(() => {{ const c = r8.P.byName.{name}, b = r8.scene.el.getBoundingClientRect(), y = c.kind === 'fader' ? r8.P.faderY(r8.m.faders[c.fader]) : c.y,
            p = r8.scene.screen((c.x - 800) / 100, .15, (y + {dy} - 560) / 100); return [p[0] + b.left, p[1] + b.top]; }})()''')
    def click(self, name, button='left', dy=0): self.c.click(*self.at(name, dy), button)
    def drag(self, name, to):                        # a fader to a value
        x, y = self.at(name); self.c.mouse('move', x, y); self.c.mouse('down', x, y)
        for k in range(1, 9): v = self.c.js(f'(() => {{ const c = r8.P.byName.{name}, f = r8.drag0 ??= r8.m.faders[c.fader]; const y = r8.P.faderY(f + ({to} - f) * {k} / 8), b = r8.scene.el.getBoundingClientRect(), p = r8.scene.screen((c.x - 800) / 100, .15, (y - 560) / 100); return [p[0] + b.left, p[1] + b.top]; }})()'); self.c.mouse('move', *v); self.c.sleep(0.02)
        self.c.mouse('up', *v); self.c.js('delete r8.drag0')
    def shot(self, name): self.c.sleep(0.15); self.c.shot(os.path.join(PICS, name + '.png'))

def t_play(c, p):
    p.open(power=False); p.shot('off'); check('nothing runs before the power switch', not c.js('r8.m.on'))
    p.click('POWER'); stage = lambda: c.js('JSON.stringify(r8.m.state.boot)'); say = lambda: c.js('document.querySelector(".coach .say").textContent')
    c.until('r8.m.state.boot && r8.m.state.boot[0] === 1'); p.click('PAD1'); c.sleep(0.3); p.shot('boot-top')
    check('the R8 starts its own firmware first, silent; the coach says TOOL', c.js('r8.m.state.screen.some(v => v)') and c.js('Math.max(...r8.m.state.level)') == 0 and 'TOOL' in say(), say())
    p.click('TOOL'); p.click('DOWN'); p.click('DOWN'); c.key('ArrowDown', True); c.key('ArrowDown', False); c.sleep(0.1); p.shot('boot-tool')
    check('TOOL, then down to SD CARD with the panel and the keyboard', stage() == '[2,3]', stage())
    p.click('ENTER'); [p.click('DOWN') for _ in range(4)]; p.click('UP'); c.sleep(0.1); check('SD CARD, then RUN APP: the list stops at its end', stage() == '[3,3]', stage())
    p.click('ENTER'); c.sleep(0.5); p.shot('boot-apps'); check('the chooser lists DRUM.BIN; the coach says ENTER', stage() == '[4,0]' and 'ENTER' in say(), say())
    p.click('ENTER'); c.until('!r8.m.state.boot'); c.until('r8.m.state.project !== ""')
    check('ENTER starts R8DRUM, and the first start makes a project', p.info(PROJECT) in (1, 2), c.js('r8.m.state.project'))
    p.click('PLAY'); c.sleep(0.6); check('PLAY plays, with sound', p.info(PLAYING) == 1 and c.js('Math.max(...r8.m.state.level)') > 0.02)
    p.click('REPEAT', 'right'); [p.click(n) for n in ('PAD1', 'PAD3', 'PAD6')]; p.shot('muted'); p.click('REPEAT', 'right'); c.sleep(0.1)
    check('the right button locks MUTE down, three pads mute, the right button lets go', p.info(MUTE) == 0x25 and c.js('r8.m.down.size') == 0, hex(p.info(MUTE)))
    c.key('Period', True); [(c.key(k, True), c.sleep(0.04), c.key(k, False)) for k in ('KeyZ', 'KeyC', 'KeyN')]; c.key('Period', False); c.sleep(0.1); check('the same on the computer keyboard', p.info(MUTE) == 0)
    c.key('Space', True); c.key('Space', False); c.sleep(0.1); check('the space bar stops', p.info(PLAYING) == 0)
def t_lock(c, p):
    p.open(); p.click('SOFT1'); p.click('PAD2'); c.sleep(0.1); had = c.js('r8.P.led.status(r8.m.state.lights, 6)')
    if not had: p.click('ST7')
    p.click('ST7', 'right'); p.drag('FADER1', 30); p.shot('lock'); p.click('ST7', 'right'); c.sleep(0.1)
    check('hold a step, move a fader: its light is orange', c.js('r8.P.led.status(r8.m.state.lights, 6)') == 3 and c.js('r8.m.faders[0]') in (29, 30, 31), c.js('r8.m.faders[0]'))
    x, y = p.at('WHEEL'); n = c.js('r8.m.turned || 0'); import math
    c.mouse('move', x + 60, y); c.mouse('down', x + 60, y); [c.mouse('move', x + 60 * math.cos(a / 10), y + 60 * math.sin(a / 10)) for a in range(0, 32)]; c.mouse('up', x - 60, y); check('half a turn of the wheel: about 12 clicks', 9 <= c.js('r8.m.turned') - n <= 14, c.js('r8.m.turned') - n)
    c.sleep(3.5); c.js('r8.m.power(false)'); c.until('!r8.m.on && !r8.m.starting'); p.open(); p.click('SOFT1'); p.click('PAD2'); c.sleep(0.15); check('it is still there when the page is opened again', c.js('r8.P.led.status(r8.m.state.lights, 6)') == 3)
IDB = '''new Promise(ok => { const r = indexedDB.open("r8drum", 1); r.onupgradeneeded = () => r.result.createObjectStore("pieces");
  r.onsuccess = () => { const t = r.result.transaction("pieces", "readwrite"), s = t.objectStore("pieces"), n = s.count(); %s; t.oncomplete = () => { r.result.close(); ok(n.result); }; }; })'''
def t_fresh(c, p):
    # from this computer the page keeps nothing (js/store.js): every visit is a first one, as for a new visitor
    p.open(power=False); c.js(IDB % 's.put({ name: "OLD", blocks: 1, i: 0, data: new Uint8Array(8) }, "OLD/0")'); c.js('localStorage.setItem("nails", "#123456")')
    had = (c.js(IDB % ''), c.js('localStorage.getItem("desk")'))
    try:
        p.open(power=False, keep=False); c.js('r8.files.show()'); c.sleep(0.4); names = c.js('r8.files.list.map(l => l[0]).join()')
        check('a visit from this computer reads nothing kept before', 'OLD' not in names and c.js('document.querySelector("#nails [aria-pressed=true]")?.value') == '#e0245e', names)
        p.open(keep=False); p.click('PAD2'); c.sleep(0.15); led = lambda: c.js('r8.P.led.status(r8.m.state.lights, 6)'); was = led(); p.click('ST7'); c.sleep(0.15); now = led()
        c.js('document.querySelector("#sets [value=xmas]").click()'); c.sleep(1); c.js('r8.m.power(false)'); c.until('!r8.m.on && !r8.m.starting')
        p.click('POWER'); c.until('r8.m.on && r8.m.state.ms > 300'); c.js('r8.m.skip()'); c.until('!r8.m.state.boot'); p.click('PAD2'); c.sleep(0.15)
        check('switched off and on, the visit is still there', now != was and led() == now, (was, now, led()))
        p.open(keep=False); p.click('PAD2'); c.sleep(0.15)
        check('opened again, it is as new, and the browser holds nothing more than before', led() == was and not c.js('r8.decor.dressed("xmas")') and (c.js(IDB % ''), c.js('localStorage.getItem("desk")')) == had, had)
    finally: c.js(IDB % 's.delete("OLD/0")'); c.js('localStorage.removeItem("nails")')
def t_lang(c, p):
    # English unless the visitor asks for Chinese, whatever the browser's own language
    c.cmd('Emulation.setLocaleOverride', locale='zh-CN')
    try:
        c.open(p.url + '/?test'); c.until('!!window.r8'); zh = c.js('navigator.language')
        check('a browser in Chinese gets the page in English, with a button for Chinese', zh.startswith('zh') and c.js('document.documentElement.lang') == 'en' and c.js('document.querySelector("#lang").textContent') == '中文', zh)
        c.js('document.querySelector("#lang").click()'); check('one click and it is in Chinese', c.js('document.documentElement.lang') == 'zh-CN' and c.js('document.querySelector("#lang").textContent') == 'English')
    finally: c.cmd('Emulation.setLocaleOverride', locale='')
def t_lesson(c, p):
    p.open(); c.js('document.querySelectorAll(".lessons button")[1].click()'); n = lambda: c.js('r8.coach.i')
    p.click('RHYTHM', 'right'); p.click('PAD2'); p.click('RHYTHM', 'right'); c.sleep(0.1); a = n() == 1; p.click('PAD1'); c.sleep(0.1); p.click('ST1'); p.click('ST4'); c.sleep(0.1); p.click('PLAY'); c.sleep(0.1); a &= n() == 4; p.shot('lesson')
    p.click('PAD2'); p.click('ST5'); c.sleep(0.1); p.click('PAD3'); [p.click('ST' + k) for k in '1357']; c.sleep(0.2); p.click('F4'); c.sleep(0.2); check('the lesson follows what is done, to its end', a and n() == 7, n())
    p.open(); c.js('document.querySelectorAll(".lessons button")[3].click()'); p.click('PLAY'); p.click('EFFECT'); c.sleep(0.2); a = n() == 2; p.drag('FADER7', 0); c.sleep(0.1); a &= n() == 3
    p.click('EFFECT', 'right'); c.sleep(0.1); p.c.mouse('move', *p.at('PAD2')); p.c.mouse('down', *p.at('PAD2')); c.sleep(0.15); thrown = p.info(THROWN); p.shot('lesson-throw'); p.c.mouse('up', *p.at('PAD2')); c.sleep(0.1); after = p.info(THROWN)
    p.click('EFFECT', 'right'); c.sleep(0.15); check(f'EFFECT held and a pad down throws its track into the effect, only while the pad is down ({thrown}, then {after})', thrown == 2 and after == 0)
    check('the lesson on throwing follows to its end', a and n() == 4, n())
def t_pieces(c, p):
    p.open(); c.until('document.querySelectorAll(".lessons button").length > 5'); n = c.js('document.querySelectorAll(".lessons button").length')
    c.js('[...document.querySelectorAll(".lessons button")].find(b => b.textContent === "Demo 1").click()'); c.sleep(0.2); c.js('document.querySelector(".modes [value=play]").click()'); c.sleep(0.2)
    first = c.js('document.querySelector(".coach .say").textContent'); p.shot('piece')
    check(f'the factory pieces are lessons too ({n} buttons), and one that is not in its project says where it is', n == 13 and 'FACTORY' in first, first)
    c.js('document.querySelector(".coach .listen").click()'); c.until('r8.m.perf && r8.m.perf.bar > 1.3', 20); c.until('r8.m.state.project === "FACTORY"', 5)
    say = c.js('document.querySelector(".coach .say").textContent'); left = c.js('parseFloat(document.querySelector(".score .now").style.left)'); p.shot('piece-listen')
    check(f'Listen opens FACTORY and plays the piece by itself: A1 plays with pads 2 4 5 6 7 muted, the lesson goes along ({left:.1f}%: {say[:60]})',
          p.info(PLAYING) == 1 and p.info(PATTERN) == 0 and p.info(MUTE) == 0x7A and left > 0.5 and c.js('document.querySelector(".coach .listen").textContent') == 'Stop', hex(p.info(MUTE)))
    c.js('document.querySelector(".coach .listen").click()'); c.until('!r8.m.perf', 5); c.sleep(0.2)
    check('Stop ends it, and the music with it', p.info(PLAYING) == 0 and c.js('r8.m.down.size') == 0)
    p.click('PLAY'); c.until('r8.m.state.info[13] > 256 * 20', 5); say = c.js('document.querySelector(".coach .say").textContent')
    check(f'played by hand, the lesson follows the music and says what comes next ({say[:70]})', 'Next' in c.js('document.querySelector(".coach .say .why")?.textContent || ""'))
    p.click('STOP'); c.sleep(0.3); say = c.js('document.querySelector(".coach .say").textContent')
    check(f'a STOP that the score does not have: the guide waits for PLAY where the round of the pattern began ({say[:60]})', 'Stopped' in say and c.js('r8.coach.lesson.piece.wait') == 0)
    p.open(); c.until('r8.m.state.project', 5)
    check('the next time, the page starts in the player\'s own project, not in FACTORY', c.js('r8.m.state.project') == 'INIT', c.js('r8.m.state.project'))
    c.js('[...document.querySelectorAll(".lessons button")].find(b => b.textContent === "Demo 1").click()'); c.sleep(0.2); c.js('document.querySelector(".coach .factory").click()'); c.until('r8.m.state.project === "FACTORY"', 5)
    c.js('document.querySelectorAll(".lessons button")[0].click()'); c.until('r8.m.state.project === "INIT"', 5)
    check('Open FACTORY opens it; the 15 second set goes back to INIT and its demo', c.js('r8.m.state.project') == 'INIT' and p.info(MUTE) == 0 and p.info(PATTERN) == 0)

# Playing a piece by hand: each cue is marked done or missed, and the guide's time goes with PLAY and STOP. Fast, at 300 BPM
BARS = '(r8.coach.lesson.piece.T / 4096)'
def t_score(c, p):
    p.open(); c.until('document.querySelectorAll(".lessons button").length > 5')
    c.js('[...document.querySelectorAll(".lessons button")].find(b => b.textContent === "Demo 1").click()'); c.sleep(0.2); c.js('document.querySelector(".modes [value=play]").click()'); c.sleep(0.2)
    c.js('document.querySelector(".coach .factory").click()'); c.until('r8.m.state.project === "FACTORY"', 5); c.sleep(0.4)
    got = lambda j: c.js(f'r8.coach.lesson.piece.got.get({j}) || ""'); say = lambda: c.js('[document.querySelector(".coach .say .box").className, document.querySelector(".coach .say").textContent]')
    mute = lambda *pads: (c.js('r8.m.key(0x27, true)'), [c.js(f'(r8.m.pad({x - 1}, 80), r8.m.pad({x - 1}, 0))') for x in pads], c.js('r8.m.key(0x27, false)'), c.sleep(0.2))
    c.js('r8.m.key(0x27, true)'); c.js('(r8.m.pad(0, 80), r8.m.pad(0, 0))'); c.js('r8.m.key(0x27, false)'); c.sleep(0.3)        # pad 1 muted, as if left so the last time
    was = p.info(MUTE); s = say(); pads = [t + 1 for t in range(8) if (was ^ 0x7A) >> t & 1]
    check(f'the first mutes name the pads that differ from the score\'s beginning ({s[1][:40]})', f'PAD {" ".join(map(str, pads))},' in s[1], (hex(was), s[1]))
    mute(*pads)
    p.click('PLAY'); c.sleep(0.3); c.js('r8.m.key(0x28, true)'); c.js('r8.m.wheel(170)'); c.js('r8.m.key(0x28, false)'); c.until('r8.m.state.info[1] === 3000', 3)
    check(f'the first mutes and PLAY are marked done (mutes were {was:#x})', got(0) == 'ok' and got(1) == 'ok' and p.info(MUTE) == 0x7A, (got(0), got(1), hex(p.info(MUTE))))
    c.until(f'{BARS} > 7.6', 15); mute(2); c.sleep(0.2); s = say(); p.shot('piece-done')
    check(f'the mute of bar 9 done in time: green, with a tick ({s[1][:40]})', got(2) == 'ok' and 'ok' in s[0] and s[1].startswith('✓'), s)
    c.until(f'{BARS} > 13.1', 15); s = say(); p.shot('piece-missed')
    check(f'the one of bar 13 not done: red, and it says so ({s[1][:60]})', got(3) == 'miss' and 'miss' in s[0] and 'Missed in bar 13' in s[1], s)
    check('the score shows both', c.js('!!document.querySelector(".score .cue.ok[data-j=\'2\']") && !!document.querySelector(".score .cue.miss[data-j=\'3\']")'))
    stop = c.js(BARS); p.click('STOP'); c.sleep(0.3); w = c.js('r8.coach.lesson.piece.wait') / 4096; s = say()
    check(f'STOP at bar {stop + 1:.1f}: the guide waits at the start of the round, bar {w + 1:.0f}, and the miss there may still be made good', 'Stopped' in s[1] and w % 4 == 0 and stop - 4 < w <= stop and got(3) == '', s)
    p.click('PLAY'); c.sleep(0.6); t = c.js(BARS)
    check(f'PLAY: the pattern from its first step, the guide from bar {w + 1:.0f} with it ({t + 1:.2f})', p.info(PLAYING) == 1 and w < t < w + 1)
    p.click('STOP')

# The sound lesson: the moves it asks for are made with the page's own controls (r8.m, as the mouse and the hands make them)
DO = '''(() => { const S = r8.coach.lesson.sound, v = S.move, m = r8.m; if (!S.started || !v || v.do === 'done') return '';
  const k = (id, h) => { if (h !== undefined) m.key(h, true); m.key(id, true); m.key(id, false); if (h !== undefined) m.key(h, false); };
  if (v.do === 'key') k(v.id, v.hold); else if (v.do === 'pad') { m.key(v.hold, true); m.pad(v.pad, 65); m.pad(v.pad, 0); m.key(v.hold, false); }
  else if (v.do === 'fader') { if (v.nudge) m.fader(v.f, v.to + (v.to < 127 ? 1 : -1)); else if (v.via >= 0) m.fader(v.f, v.via); setTimeout(() => m.fader(v.f, v.to), 40); } else m.wheel(v.d);
  S.move = null; return v.do; })()'''
def t_sound(c, p):
    p.open(); c.until('document.querySelectorAll(".lessons button").length > 5')
    c.js('[...document.querySelectorAll(".lessons button")].find(b => b.textContent === "Demo 1").click()'); c.sleep(0.3)
    first = c.js('document.querySelector(".coach .say").textContent'); parts = c.js('document.querySelectorAll(".parts button").length')
    check(f'a piece opens on how its sounds are made, part by part ({parts}), and says where that happens ({first[:50]})', c.js('document.querySelector(".modes [value=sound]").getAttribute("aria-pressed")') == 'true' and parts > 8 and 'FACTORY' in first)
    c.js('document.querySelector(".coach .factory").click()'); c.until('r8.m.state.project === "FACTORY"', 5); c.sleep(0.3)
    if p.info(PATTERN) != 0: p.click('RHYTHM', 'right'); p.click('PAD1'); p.click('RHYTHM', 'right'); c.sleep(0.2)
    intro = c.js('document.querySelector(".coach .say").textContent'); p.shot('sound-intro')
    check(f'the first part says what the sound is for, and Start is there ({intro[:60]})', 'Kick' in intro and not c.js('document.querySelector(".coach .start").hidden'))
    c.js('document.querySelector(".coach .start").click()'); c.sleep(0.3); said = c.js('document.querySelector(".coach .say").textContent'); p.shot('sound-step')
    check(f'Start: the track is back where the part starts, and the lesson says the first move ({said[:60]})', len(said) > 10 and c.js('r8.m.state.look && r8.m.state.look.trk') == 0)
    moves = []; held = None; i = lambda: c.js('r8.coach.lesson.sound.i'); tall = set(); green = False
    for _ in range(400):
        if c.js('!!document.querySelector(".parts button.done")'): break
        tall.add(c.js('document.querySelector("#stage").clientHeight')); green = green or c.js('document.querySelector(".coach .say .box").classList.contains("ok")')
        if held is None and 'leave it there' in c.js('document.querySelector(".coach .say").textContent'): k = i(); c.sleep(0.5); mid = i(); c.sleep(0.8); held = (k, mid, i())
        d = c.js(DO); moves.append(d) if d else None; c.sleep(0.12)
    check('a value has to stay a second before the step is done, not only be passed', held and held[0] == held[1] and held[2] > held[0], held)
    check(f'while the words change, the view of the R8 keeps its size ({sorted(tall)}), and a value that is right shows green', len(tall) == 1 and green)
    end = c.js('document.querySelector(".coach .say").textContent'); p.shot('sound-done')
    check(f'done with the page\'s controls ({len(moves)} moves: {",".join(sorted(set(moves)))}), the part is marked done and Next is there ({end[:40]})',
          c.js('!!document.querySelector(".parts button.done")') and not c.js('document.querySelector(".coach .next").hidden') and c.js('r8.coach.busy') is False, end)
    c.js('document.querySelector(".coach .next").click()'); c.sleep(0.3)
    check('Next goes on to the next track', 'Rumble' in c.js('document.querySelector(".coach .say").textContent'), c.js('document.querySelector(".coach .say").textContent')[:60])

GO = '''(i, n) => new Promise(ok => { const h = r8.hands.hands[i], c = r8.P.byName[n], pad = window.fake, go = () => { const X = r8.P.wx(c.x), Z = c.kind === 'fader' ? r8.P.wz(r8.P.faderY(r8.m.faders[c.fader])) : r8.P.wz(c.y),
    dx = X - h.cur[0], dz = Z - h.cur[1], d = Math.hypot(dx, dz), k = d < .12 ? 0 : Math.min(1, .3 + d * .5) / d; pad.axes[2 * i] = dx * k; pad.axes[2 * i + 1] = dz * k; if (k) requestAnimationFrame(go); else setTimeout(ok, 150); }; go(); })'''
def t_hands(c, p):
    # a gamepad that is not there: the page asks the browser for it like for any other
    p.open(); c.js('localStorage.removeItem("hands")'); check('no hands without a gamepad', not c.js('r8.view.o.visible'))
    c.js('window.fake = { connected: true, index: 0, id: "test", mapping: "standard", axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ value: 0, pressed: false })) }; navigator.getGamepads = () => [window.fake]; dispatchEvent(new Event("gamepadconnected"))'); c.sleep(0.5)
    check('its first button brings the hands in', c.js('r8.view.o.visible && r8.view.look === "rubber"'))
    def go(i, n): c.js(f'({GO})({i}, "{n}")')
    def button(b, down, fast=True): c.js(f'fake.buttons[{b}] = {{ value: {1 if down else 0}, pressed: {str(bool(down)).lower()} }}'); c.sleep(0.04)
    def pull(i): button(6 + i, 1); button(6 + i, 0)
    def lift(i, all=False): button(4 + i, 1); c.sleep(0.5 if all else 0); button(4 + i, 0)
    c.js('document.querySelector("#nails [value=\'#5fd3b0\']").click()'); check('the nails take another colour, and keep it', c.js('localStorage.getItem("nails")') == '#5fd3b0' and c.js('document.querySelector("#nails [aria-pressed=true]").value') == '#5fd3b0')
    go(1, 'PLAY'); p.shot('hands'); pull(1); c.sleep(0.2); check('RT on PLAY plays', p.info(PLAYING) == 1 and c.js('r8.m.down.size') == 1); lift(1); check('RB lets go', c.js('r8.m.down.size') == 0)
    go(1, 'SOFT1'); pull(1); lift(1); go(1, 'PAD2'); pull(1); lift(1); go(0, 'ST7'); pull(0); go(1, 'FADER1'); pull(1); c.js('fake.axes[3] = .6'); c.sleep(0.5); c.js('fake.axes[3] = 0'); p.shot('hands-lock'); v = c.js('r8.m.faders[0]'); lift(1); lift(0); c.sleep(0.1)
    check(f'one hand holds STEP 7, the other pushes FADER 1 to {v}: orange', c.js('r8.P.led.status(r8.m.state.lights, 6)') == 3 and v < 90)
    go(1, 'REPEAT'); pull(1); [(go(0, n), pull(0), lift(0)) for n in ('PAD1', 'PAD3', 'PAD6')]; c.sleep(0.1); p.shot('hands-mute'); check('one hand on MUTE, three pads with the other', p.info(MUTE) == 0x25, hex(p.info(MUTE))); lift(1)
    for n in ('ST3', 'ST5'): go(0, n); pull(0)
    c.js('''new Promise(ok => { const h = r8.hands.hands[0], X = r8.P.wx(447), Z = r8.P.wz(540), go = () => { const a = Math.atan2(-(h.cur[1] - Z), h.cur[0] - X) + .5, x = X + 1.5 * Math.cos(a) - h.cur[0], z = Z - 1.5 * Math.sin(a) - h.cur[1], d = Math.hypot(x, z); fake.axes[0] = x / d * .85; fake.axes[1] = z / d * .85; if (h.wind < 7.5) requestAnimationFrame(go); else { fake.axes[0] = fake.axes[1] = 0; ok(); } }; go(); })''')
    go(1, 'F2'); pull(1); go(1, 'FADER7'); pull(1); p.shot('hands-twisted'); check('two held keys and a stick that goes round: twisted', c.js('r8.hands.hands[0].twist') > 4 and c.js('r8.m.down.size') == 3, round(c.js('r8.hands.hands[0].twist'), 1))
    ms = c.js('(() => { const t = performance.now(); for (let i = 0; i < 100; i++) { r8.hands.advance(1 / 60); r8.view.update(); } return (performance.now() - t) / 100; })()'); check(f'the hands take {ms:.2f} ms a frame', ms < 3)
    lift(0, True); lift(1, True); check('LB and RB held: everything up', c.js('r8.m.down.size + r8.m.pads.size') == 0)
    c.js('fake.connected = false'); c.js('document.querySelector("#look").value = "biker"; document.querySelector("#look").onchange()'); c.key('KeyD', True); c.sleep(0.5); c.key('KeyD', False); x = c.js('r8.hands.hands[0].cur[0]'); c.key('KeyA', True); c.sleep(0.4); c.key('KeyA', False); check('the computer keys move a hand too', c.js('r8.hands.hands[0].cur[0]') < x - 0.5)
    check('nails cannot be painted in a glove', c.js('[...document.querySelectorAll("#nails button")].every(b => b.disabled) && !document.querySelector("#gloved").hidden'))
    c.key('KeyE', True); c.key('KeyE', False); n = c.js('r8.hands.hands[0].stack.length'); p.shot('hands-biker'); c.key('KeyQ', True); c.key('KeyQ', False); check('E down, Q up, and EFFECT stays what it was', n == 1 and c.js('r8.hands.hands[0].stack.length') == 0)
    c.js('document.querySelectorAll(".lessons button")[4].click()'); c.sleep(0.2); p.shot('hands-lesson'); c.js('document.querySelector("#look").value = ""; document.querySelector("#look").onchange()'); check('and away with them', not c.js('r8.view.o.visible'))
def t_sounds(c, p):
    p.open(power=False); c.js('location.hash = "#sounds"'); c.until('r8.sounds.pics.size === 22'); r = lambda s: c.js(f'(() => {{ const b = document.querySelector(`{s}`).getBoundingClientRect(); return [b.x + b.width / 2, b.y + b.height / 2]; }})()')
    x, y = r('.tile[data-k="109"]'); c.mouse('move', x, y); c.mouse('down', x, y); c.sleep(0.8); lev = c.js('r8.sounds.level'); p.shot('sounds'); c.mouse('up', x, y); c.sleep(0.7); check(f'a sound plays for as long as it is held ({lev:.2f}, then {c.js("r8.sounds.level"):.3f})', lev > 0.05 and c.js('r8.sounds.level') < lev / 3 and c.js('r8.sounds.down.size') == 0)
    [c.key(k, True) for k in ('KeyA', 'KeyD', 'KeyG')]; c.sleep(0.2); n = c.js('document.querySelectorAll(".keys [data-on]").length'); [c.key(k, False) for k in ('KeyA', 'KeyD', 'KeyG')]; check('a chord on the computer keyboard', n == 3 and c.js('r8.sounds.down.size') == 0); check('which does not reach the panel', c.js('r8.m.down.size') == 0)
    c.click(*r('.put button[value="4"]')); c.until('r8.m.on && r8.m.state.ms > 400'); c.sleep(0.3); check('the sound goes onto a track, and the machine is switched on for it', 'Track 5 plays BASS' in c.js('document.querySelector(".put .note").textContent'))
def t_files(c, p):
    p.open(); c.js('r8.files.show()'); c.sleep(0.4); n = c.js('r8.files.list.length'); own = c.js('r8.files.open'); check(f'the project in use is in the list ({own})', n >= 1 and c.js(f'r8.files.list.some(l => l[0] === "{own}")')); p.shot('files')
    d = c.js(f'r8.files.bytes("{own}").then(b => {{ window.file = b; return [b.length, String.fromCharCode(...b.slice(0, 4))]; }})'); check(f'it comes out as a file for the card: {d}', d == [16531968, 'R8DP'])
    c.js('r8.files.bring([new File([file], "MYSET.R8D"), new File([new Uint8Array(9000)], "no.R8D")])'); c.until('r8.files.list.some(l => l[0] === "MYSET")'); c.sleep(0.2); check('one can be brought in under its name, another file not', c.js('r8.files.list.length') == n + 1 and 'not a project' in c.js('r8.files.note'))
    c.js('r8.files.load("MYSET")'); c.until('r8.files.open === "MYSET"'); check('and opened', c.js('r8.m.state.project') == 'MYSET' or (c.sleep(0.5) or c.js('r8.m.state.project') == 'MYSET')); c.js(f'r8.files.load("{own}")'); c.until(f'r8.files.open === "{own}"'); c.js('r8.files.drop("MYSET")'); c.until('!r8.files.list.some(l => l[0] === "MYSET")'); c.js('document.querySelector("#files").close()')
    c.js('r8.m.power(false)'); c.until('!r8.m.on && !r8.m.starting'); c.js('r8.files.show()'); c.sleep(0.4); check('the list is there with the machine off too, without what was deleted', c.js('r8.files.list.length') == n, c.js('JSON.stringify(r8.files.list)'))
def t_desk(c, p):
    p.open(power=False); c.js('localStorage.removeItem("desk")'); p.open(); check('the desk is laid', c.js('Object.values(r8.decor.things).map(t => t.name).sort().join()') == 'cat,coffee,plant,tree,tuxedo')
    spot = lambda n: c.js(f'(() => {{ const t = r8.decor.things.{n}.o.position, b = r8.scene.el.getBoundingClientRect(), p = r8.scene.screen(t.x, -1, t.z); return [p[0] + b.left, p[1] + b.top]; }})()'); x, y = spot('coffee'); a = c.js('r8.decor.things.coffee.o.position.x')
    c.mouse('move', x, y); c.mouse('down', x, y); c.mouse('move', x - 120, y - 30); c.mouse('move', x - 700, y - 60); c.mouse('up', x - 700, y - 60); b = c.js('r8.decor.things.coffee.o.position.toArray()'); edge = c.js('r8.P.wx(r8.P.BODY.x + r8.P.BODY.w)'); check(f'a thing can be pushed, but not onto the R8 ({a:.1f} to {b[0]:.1f})', b[0] != a and (b[0] > edge or b[0] < -edge or b[2] < -6 or b[2] > 5))
    c.js('document.querySelector("#table [value=walnut]").click(); document.querySelector("#things [value=card]").click()'); p.click('PLAY'); c.sleep(0.6); low = c.js('r8.decor.low'); wave = c.js('(async () => { let a = 9, b = -9; for (let i = 0; i < 40; i++) { await new Promise(requestAnimationFrame); const r = r8.decor.beat; a = Math.min(a, r); b = Math.max(b, r); } return b - a; })()'); p.shot('desk')
    check(f'the things hear the music (level {low:.2f}, {wave:.1f} beats)', low > 0.05 and wave > 0.5); p.open(power=False); c.sleep(0.2); check('and the desk is the same the next time', c.js('r8.decor.store.surface') == 'walnut' and c.js('!!r8.decor.things.card') and abs(c.js('r8.decor.things.coffee.o.position.x') - b[0]) < 0.02)
    on = lambda: c.js('Object.values(r8.decor.things).filter(t => t.o.visible).map(t => t.name).sort().join()'); c.js('document.querySelector("#sets [value=xmas]").click()'); c.sleep(0.5); p.shot('desk-xmas'); xmas = on(); c.js('document.querySelector("#sets [value=spring]").click()'); c.sleep(0.5); p.shot('desk-spring')
    near = c.js('(() => { const a = Object.values(r8.decor.things).filter(t => t.o.visible && !t.fixed); let m = 9; for (const p of a) for (const q of a) if (p !== q) m = Math.min(m, p.o.position.distanceTo(q.o.position) - p.r - q.r); return m; })()'); check(f'one click lays the desk for Christmas or New Year, nothing inside anything else ({near:.1f})', xmas == 'coffee,gifts,lights,plant,snow,tree,tuxedo' and on() == 'cat,coffee,lights,plant,tuxedo' and near > -0.35 and c.js('document.querySelector("#sets [aria-pressed=true]").value') == 'spring')
    c.js('localStorage.setItem("desk", JSON.stringify({ surface: "birch", on: { coffee: 0, cat: 0 }, at: {} }))'); p.open(power=False); check('a desk kept from before gets the new things', on() == 'plant,tree,tuxedo'); c.js('localStorage.removeItem("desk")')
def t_midi(c, p):
    p.open(); c.js('location.hash = "#midi"'); c.sleep(0.3); q = lambda s: c.js(f'document.querySelectorAll("#midi {s}").length'); entries = lambda: c.js('r8.m.state.map.filter((v, i) => i % 8 === 0 && v).length')
    mid = lambda s, k=0: c.js(f'(() => {{ const b = document.querySelectorAll("#midi {s}")[{k}].getBoundingClientRect(); return [b.x + b.width / 2, b.y + b.height / 2]; }})()')
    def pad(k): x, y = mid('.vp button', k); c.mouse('move', x, y); c.mouse('down', x, y); c.sleep(0.06); c.mouse('up', x, y); c.sleep(0.12)
    c.js('document.querySelector("#midi .example").click()'); c.sleep(0.4); n = entries(); check(f'the example makes eight entries, and the instrument has them ({n})', n == 8 and q('.entries tbody tr') == 8)
    c.js('(() => { const k = document.querySelectorAll("#midi .vk input")[2]; k.value = 127; k.oninput(); })()'); c.sleep(0.25); w = c.js('document.querySelectorAll("#midi .meter i")[2].style.width'); check(f'a knob of the page goes through the entry ({w})', c.js('!!document.querySelector("#midi tr.used")') and w == '100%')
    c.js('document.querySelector("#midi .group").click(); document.querySelector("#midi .new").click()'); c.sleep(0.3); i = c.js('r8.midi.learn')
    c.js(f'(() => {{ const s = document.querySelector(`#midi tr[data-i="{i}"] [name=to]`); s.value = 4; s.dispatchEvent(new Event("change", {{ bubbles: true }})); }})()'); c.sleep(0.2)
    c.js(f'(() => {{ const s = document.querySelector(`#midi tr[data-i="{i}"] [name=trk]`); s.value = 0; s.dispatchEvent(new Event("change", {{ bubbles: true }})); }})()'); c.sleep(0.2)
    for k in range(8): pad(k)
    got = c.js('Array.from({ length: 64 }, (_, i) => [...r8.m.state.map.slice(8 * i, 8 * i + 8)]).filter(e => e[3] === 4).map(e => [e[0], e[1], e[2], e[4]])'); p.shot('midi')
    check(f'eight pads learnt in a row, each muting the next track', got == [[2, 9, 36 + k, k] for k in range(8)] and c.js('r8.midi.learn') == -1, got)
    was = p.info(7); pad(2); c.sleep(0.2); check('a pad of the page now turns the mute of track 3 round', (was ^ p.info(7)) == 4)
    n = entries(); c.js('document.querySelector("#midi [value=drop]").click()'); c.sleep(0.3); a = entries(); c.js('document.querySelector("#midi .undo").click()'); c.sleep(0.3); check(f'delete, and undo ({n}, {a}, {entries()})', a == n - 1 and entries() == n)
    c.js('r8.m.power(false)'); c.until('!r8.m.on'); check('switched off, the page says so', q('.off:not([hidden])') == 1); c.js('location.hash = "#play"'); p.open(); check(f'the project keeps them ({entries()})', entries() == n)
    c.js('r8.m.state.map.fill(0); r8.m.send({ t: "map", map: r8.m.state.map })'); c.sleep(0.2)
FAKE = """window.fake = o => ({ async *entries() { for (const k in o) yield [k, o[k]]; }, async getDirectoryHandle(n) { o[n] ??= {}; return fake(o[n]); },
  async getFileHandle(n) { return { async createWritable() { const b = []; return { async write(d) { b.push(d); }, async close() { o[n] = new Uint8Array(await new Blob(b).arrayBuffer()); } }; }, async getFile() { return new Blob([o[n]]); } }; } })"""
def t_install(c, p):
    root = os.path.join(HERE, '..', '..'); fw = os.environ.get('R8SYS') or os.path.join(root, 'fw', 'R8SYS.BIN'); lo = os.path.join(root, 'cbuild', 'launcher', 'out', 'launch.out')
    if not (os.path.exists(fw) and os.path.exists(lo) and os.path.exists(os.path.join(HERE, '..', 'out', 'files', 'launcher.json'))): print('SKIP no stock R8SYS.BIN (fw/ or R8SYS), launcher build or out/files: the patch is not tried'); return
    stock = open(fw, 'rb').read()
    with tempfile.TemporaryDirectory() as d: subprocess.run([sys.executable, '-I', os.path.join(root, 'tools', 'utilmenu.py'), fw, lo, os.path.join(d, 'R8SYS.BIN')], check=True, capture_output=True); want = hashlib.sha256(open(os.path.join(d, 'R8SYS.BIN'), 'rb').read()).hexdigest()
    p.open(power=False); c.js('location.hash = "#install"'); c.until('r8.install.ready'); c.js(FAKE)
    give = lambda b: c.js(f'r8.install.take(new File([Uint8Array.from(atob("{base64.b64encode(b).decode()}"), c => c.charCodeAt(0))], "R8SYS.BIN"))')
    bad = bytearray(stock); bad[5000] ^= 1; give(bytes(bad)); check('a file with one byte changed is refused', c.js('!r8.install.made && document.querySelector("#install .get").hidden'))
    give(stock); got = c.js('r8.install.made && crypto.subtle.digest("SHA-256", r8.install.made).then(b => [...new Uint8Array(b)].map(x => x.toString(16).padStart(2, "0")).join(""))'); p.shot('install')
    check(f'the stock file becomes exactly what utilmenu.py makes ({want[:12]})', got == want)
    # the demo pieces go along, as the factory build puts them on a card: FACTORY and its samples
    card = os.path.join(root, 'cbuild', 'drum', 'factory', 'out', 'card'); disk = {os.path.relpath(os.path.join(a, f), card): hashlib.sha256(open(os.path.join(a, f), 'rb').read()).hexdigest() for a, _, fs in os.walk(card) for f in fs}
    files = c.js('r8.install.files().then(f => Promise.all(f.map(async ([n, d]) => [n, [...new Uint8Array(await crypto.subtle.digest("SHA-256", d))].map(x => x.toString(16).padStart(2, "0")).join("")])))')
    names = [n for n, _ in files]; factory = dict(files[3:])
    check(f'the files: the three, then FACTORY and its {len(factory) - 1} samples, byte for byte as the factory build puts them on a card', names[:3] == ['R8SYS.BIN', 'APP.BIN', 'R8APPS/DRUM.BIN'] and factory == disk and files[0][1] == want, sorted(set(disk) ^ set(factory))[:4])
    shown = c.js('document.querySelector("#install .sum code")?.textContent'); built = hashlib.sha256(open(os.path.join(root, 'cbuild', 'drum', 'out', 'DRUM.BIN'), 'rb').read()).hexdigest()
    check(f'the page shows the SHA-256 of the DRUM.BIN it offers, the one built ({(shown or "")[:12]})', shown == files[2][1] == built, [shown, files[2][1], built])
    z = zipfile.ZipFile(io.BytesIO(base64.b64decode(c.js('r8.install.bundle().then(b => { let s = ""; for (let i = 0; i < b.length; i += 32768) s += String.fromCharCode(...b.subarray(i, i + 32768)); return btoa(s); })'))))
    check(f'the zip holds them all, whole ({len(z.namelist())} files)', z.namelist() == names and z.testzip() is None and hashlib.sha256(z.read('R8SYS.BIN')).hexdigest() == want)
    r = c.js('(async () => { window.card = { ZOOM_R8: {} }; const r = await r8.install.write(fake(card), await r8.install.files()); return [r.ok, Object.keys(card).sort().join(), Object.keys(card.R8APPS).join(), card["R8SYS.BIN"].length, Object.keys(card.R8DRUM).sort().join(), card.R8DRUM.PROJECTS["FACTORY.R8D"].length, r.lines.length]; })()')
    check('the R8\'s card gets the three files and R8DRUM with FACTORY, the samples said in one line', r[:6] == [True, 'APP.BIN,R8APPS,R8DRUM,R8SYS.BIN,ZOOM_R8', 'DRUM.BIN', len(stock), 'PROJECTS,SAMPLES', 16531968] and r[6] == 6, r)
    r = c.js('(async () => { const card = { ZOOM_R8: {}, R8APPS: { "DRUM.BIN": new Uint8Array(4) } }; const r = await r8.install.write(fake(card), await r8.install.pieces()); return [r.ok, Object.keys(card).sort().join(), Object.keys(card.R8DRUM.SAMPLES.FACTORY).sort().join(), r.lines.at(-1)[1]]; })()')
    check(f'a card set up before gets only the demo pieces ({r[3][:50]})', r[:3] == [True, 'R8APPS,R8DRUM,ZOOM_R8', 'BREAKS,DRUMS,TEXTURE,TONES'] and 'PROJECT' in r[3], r)
    check('and the page offers that', c.js('!!document.querySelector("#install .pieces")'))
def t_credit(c, p):
    # every page credits Andrew Turley's work; the link to R8DRUM's own repository shows once index.html has its address
    p.open(power=False); head = c.js('document.querySelector("header .credit").textContent'); p.shot('header')
    check(f'the header says whose work it is built on ({head})', head.startswith('Built on Andrew Turley’s work') and c.js('document.querySelector("header .credit a").href') == 'https://github.com/aturley/zoom-r8-hardware-and-firmware')
    check('no link to a repository that has no address yet', c.js('document.querySelector("#source").hidden'))
    c.js('location.hash = "#install"'); c.sleep(0.3); check('the Install page thanks him too', 'aturley/zoom-r8-hardware-and-firmware' in c.js('document.querySelector("#install").innerHTML'))
    c.js('document.querySelector("#lang").click()'); c.sleep(0.2); zh = c.js('document.querySelector("header .credit").textContent'); p.shot('header-zh')
    check(f'and in Chinese ({zh})', zh.startswith('基于 Andrew Turley 的工作'))
    c.js('document.querySelector("#lang").click()')
def t_cat(c, p):
    # the cat comes by: its paws play pads, it leaves nothing pressed, and to the lessons and to its own idle clock it is nobody
    p.open(power=False); c.js('localStorage.removeItem("desk")'); p.open(); cat = 'r8.decor.things.tuxedo'
    c.js('window.hits = []; r8.m.addEventListener("pad", e => hits.push([e.detail.pad, e.detail.vel, e.detail.by || ""])); { const r = Math.random; let n = 0; Math.random = () => n++ < 3 ? [0.9, 0.6, 0.3][n - 1] : r(); }')
    t0 = c.js('r8.decor.touched'); c.js(f'{cat}.poke()'); c.until(f'{cat}.doing === "knead"'); c.sleep(1); p.shot('cat'); c.until(f'{cat}.doing === "away"', 30)
    h = c.js('hits'); by = {x[2] for x in h}; down = [x for x in h if x[1]]
    check(f'it walks over the R8 and kneads: {len(down)} pads hit, all by the cat, none left down', len(down) >= 4 and by == {'cat'} and c.js('r8.m.pads.size + r8.m.down.size') == 0 and len(h) == 2 * len(down), sorted({x[0] for x in down}))
    check('and the player has still done nothing', c.js('r8.decor.touched') == t0)
    # STOP is the one key a paw presses, and only as a plain stop: never while a key is held, since with a step, FUNC, RHYTHM or EFFECT it pastes,
    # nor while a piece plays itself, which holds its keys where r8.m.down does not see them
    u = c.js('''(async () => { const { under } = await import('/js/tuxedo.js'), P = r8.P, at = (n, y) => [P.wx(P.byName[n].x), P.wz(y ?? P.byName[n].y)], free = { down: new Map() }, held = { down: new Map([[0x0F, 1]]) }, perf = { down: new Map(), perf: { n: 0, cue: 0, bar: 0 } };
        return [under(free, ...at('STOP')), under(held, ...at('STOP')), under(free, ...at('PAD4')), under(free, ...at('FADER2', 747)), under(free, ...at('PLAY')), under(perf, ...at('STOP'))].map(l => l.map(c => c.name).join()); })()''')
    check(f'a paw presses STOP, unless a key is held or a piece plays itself; two or three pads; no fader, no other key ({u})', u[0] == 'STOP' and u[1] == '' and len(u[2].split(',')) in (2, 3) and 'PAD4' in u[2] and u[3] == '' and u[4] in ('', 'STOP') and u[5] == '')
    p.click('PLAY'); c.until(f'r8.m.state.info[{PLAYING}] === 1'); c.js('window.stops = []; r8.m.addEventListener("key", e => { if (e.detail.by && e.detail.down) stops.push([e.detail.id, r8.m.down.size]); }); { let a = 11; Math.random = () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; }')
    n = c.js(f'(() => {{ const t = {cat}, e = {{ time: 0, low: 0, beat: 0, play: true }}; let n = 0; while (!stops.length && n < 15) {{ t.poke(); for (let i = 0; t.busy && i < 3000; i++) t.go(1 / 60, e); n++; }} return n; }})()'); c.sleep(0.4)
    s = c.js('stops'); check(f'and in pass {n} it stepped on STOP, with no other key down, and the music stopped', s and all(x == [0x20, 1] for x in s) and p.info(PLAYING) == 0 and c.js('r8.m.pads.size + r8.m.down.size') == 0, s)
    # with the hands out it bites a finger, and lets go when that hand is shaken
    c.js('document.querySelector("#look").value = "rubber"; document.querySelector("#look").onchange()'); c.sleep(0.3); c.js(f'{cat}.poke()')
    c.until('r8.hands.hands.some(h => h.fingers.some(f => f.bite))', 30); c.sleep(1); p.shot('cat-bite'); i = c.js('r8.hands.hands.findIndex(h => h.fingers.some(f => f.bite))'); k = ['KeyR', 'KeyY'][i]
    c.key(k, True); c.sleep(0.1); c.key(k, False); out = not c.js('r8.hands.hands.some(h => h.fingers.some(f => f.bite))'); c.sleep(0.8); p.shot('cat-shaken')
    check(f'it bites a finger of the {["left", "right"][i]} hand, and one shake ({k[-1]}) gets it out', out and c.js(f'{cat}.doing') == 'go', c.js(f'{cat}.doing'))
    c.until(f'{cat}.doing === "away"', 30); c.js('document.querySelector("#things [value=tuxedo]").click()'); check('it can be kept off the desk', not c.js(f'r8.decor.store.on.tuxedo') and not c.js(f'{cat}.o.visible'))
    c.js('document.querySelector("#things [value=tuxedo]").click()'); check('and let in again, it comes by at once', c.js(f'{cat}.busy')); c.js('document.querySelector("#look").value = ""; document.querySelector("#look").onchange()'); c.js('localStorage.removeItem("desk")')
def t_looks(c, p):
    c.cmd('Emulation.setEmulatedMedia', features=[{'name': 'prefers-color-scheme', 'value': 'light'}]); p.open(); c.js('document.querySelector("#letters").click()'); c.mouse('move', *p.at('FADER4')); p.shot('light'); c.js('document.querySelector("#letters").click()')
    c.size(390, 844, 2); c.sleep(0.4); p.shot('phone'); check('no sideways scrolling on a phone', c.js('document.documentElement.scrollWidth') <= 390, c.js('document.documentElement.scrollWidth')); c.size(1440, 900, 2); c.sleep(0.3)
    c.cmd('Emulation.setEmulatedMedia', features=[])

if __name__ == '__main__':
    s = serve.server(0); threading.Thread(target=s.serve_forever, daemon=True).start()
    with Chrome(1440, 900, 2) as c:
        p = Page(c, f'http://localhost:{s.server_port}')
        for n, f in list(globals().items()):
            if n.startswith('t_') and (not sys.argv[1:] or any(w in n for w in sys.argv[1:])): print('--', n[2:], flush=True); f(c, p)
        check('nothing in the console', not c.log, '\n'.join(c.log)); check('nothing was asked of another server', all(str(s.server_port) in u or u.startswith(('data:', 'blob:', 'about:')) for u in c.urls))
    sys.exit(len(fails))
