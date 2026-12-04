#!/usr/bin/env python3
"""The page in Chrome without a window, worked with mouse and keyboard. Build first. Pictures go to web/out/pictures. Usage: page.py [word ..]   only the parts whose name contains a word"""
import os, sys, threading
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, '..')]
from chrome import Chrome; import serve
PICS = os.path.join(HERE, '..', 'out', 'pictures'); os.makedirs(PICS, exist_ok=True)
fails = []
def check(n, c, more=''):
    print(('PASS ' if c else 'FAIL ') + n + (f'  ({more})' if more != '' else ''), flush=True)
    if not c: fails.append(n)
PLAYING, BPM, PATTERN, TRACK, VOICES, PROJECT, GHOSTS, MUTE, STEP, POS, REC = range(11)

class Page:
    def __init__(self, c, url): self.c = c; self.url = url
    def open(self, more='', power=True):
        self.c.open(self.url + '/?test&lang=en' + more); self.c.until('!!window.r8 && r8.scene.dist > 0'); self.c.sleep(0.2)
        if power: self.click('POWER'); self.c.until('r8.m.on && r8.m.state.ms > 300')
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
    p.click('POWER'); c.until('r8.m.on && r8.m.state.ms > 300'); check('the first start makes a project', p.info(PROJECT) in (1, 2), c.js('r8.m.state.project'))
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
def t_lesson(c, p):
    p.open(); c.js('document.querySelectorAll(".lessons button")[1].click()'); n = lambda: c.js('r8.coach.i')
    p.click('RHYTHM', 'right'); p.click('PAD2'); p.click('RHYTHM', 'right'); c.sleep(0.1); a = n() == 1; p.click('PAD1'); c.sleep(0.1); p.click('ST1'); p.click('ST4'); c.sleep(0.1); p.click('PLAY'); c.sleep(0.1); a &= n() == 4; p.shot('lesson')
    p.click('PAD2'); p.click('ST5'); c.sleep(0.1); p.click('PAD3'); [p.click('ST' + k) for k in '1357']; c.sleep(0.2); p.click('F4'); c.sleep(0.2); check('the lesson follows what is done, to its end', a and n() == 7, n())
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
