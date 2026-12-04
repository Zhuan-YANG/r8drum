#!/usr/bin/env python3
"""R8DRUM switched off and on again, in sim674 with the board and a simulated card: the app starts on a card without a project, the panel keys
PROJECT and SAVE make one, a status key adds a step, and the power switch turns the R8 off right away. Started again with that card, the app has to
open the project by itself, with the step in it. Then fsck_msdos. The kit is put in place of kit_make, as in test_drum.py (about 15 minutes)."""
import os, re, subprocess, sys, tempfile, struct
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sim674 as S, r8board, r8sd, fat32img
W = os.path.join(HERE, '..'); fails = []
def check(n, c):
    print(('PASS ' if c else 'FAIL ') + n, flush=True)
    if not c: fails.append(n)
F = fat32img.Fat32(spc=8); F.mkdir('ZOOM_R8'); F.add('ZOOM_R8/KEEP.TXT', b'x' * 3000); image, nblk = F.image()
FONT = [bytes(int(x, 0) for x in m.group(1).split(',')) for m in re.finditer(r'\{([^{}]*)\}', open(os.path.join(W, 'cbuild', 'forth', 'font.h')).read().split('FONT6', 1)[1])]
INV = {}
for i, g in enumerate(FONT):
    if len(g) == 6: INV[g] = chr(32 + i); INV.setdefault(bytes(x ^ 0xFF for x in g), chr(32 + i))
class Stop(Exception): pass
def power_on(img, flow):
    sim = S.Sim(); _, _, syms, _ = S.load_elf(sim, os.path.join(W, 'cbuild', 'drum', 'out', 'drum.out')); B = r8board.Board(sim, fs=48000, clock=True); C = r8sd.SdModel(sim, blocks=nblk + 1024, hc=True, image=img); B.ext[0x88] = 1
    sim.mocks[syms['delay_us']] = lambda s: None; sim.mocks[syms['kit_make']] = lambda s: s.R.__setitem__(S.ridx(0, 4), 0); B.panel_pos = [0] * 8 + [100]
    class M: pass
    m = M(); m.sim, m.B, m.C, m.syms = sim, B, C, syms; m.u32 = lambda n: sim.rd32(syms[n])
    m.rows = lambda: [''.join(INV.get(bytes(B.lcd[r * 128 + c: r * 128 + c + 6]), '#') for c in range(0, 126, 6)) for r in range(7)]
    m.now = lambda: sim.cycle / B.cpu_hz
    def wait(sec):
        end = sim.cycle + sec * B.cpu_hz
        while sim.cycle < end: yield
    def key(k): B.send(m.now() + 0.0002, [0x80 + k, 3]); yield from wait(0.006); B.send(m.now() + 0.0002, [0x80 + k, 4]); yield from wait(0.006)
    m.wait, m.key = wait, key; g = flow(m); n = [0]
    def tr(s, pc, pk):
        n[0] += 1
        if n[0] & 1023 == 0: next(g)
    sim.trace = tr
    for r in range(64): sim.R[r] = 0
    try: sim.run(syms['r8_boot'], 0xcafe0000, max_cycles=10 ** 11)
    except (Stop, StopIteration): pass
    return m
PAT = 0xC0400000; STEP = lambda t, s: PAT + 128 + 8 + t * (104 + 120 * 64) + 104 + 120 * s          # pattern_t: 8 + 128 bytes, track_t: 8 + 96, then steps of 120
def first(m):
    while not m.u32('au_running'): yield
    yield from m.wait(0.05); m.r0 = m.rows(); m.started = m.now(); w0 = m.C.blocks_written
    yield from m.wait(0.1); m.quiet = m.C.blocks_written == w0
    yield from m.key(0x04); yield from m.wait(0.06); m.r1 = m.rows()                                  # PROJECT
    yield from m.key(0x24); yield from m.wait(0.3); m.r2 = m.rows()                                   # the second key under the display: SAVE
    yield from m.key(0x04); yield from m.key(0x10)                                                  # back; status 2: a step that the demo does not have
    yield from m.wait(0.02); m.pat = m.sim.read(PAT, 62408); m.B.ext[0xB0] = 0                       # the power switch, long before the next saving by itself
    end = m.sim.cycle + 3 * m.B.cpu_hz
    while m.B.pin(0x88, 16) and m.sim.cycle < end: yield
    m.off = not m.B.pin(0x88, 16); raise Stop
m = power_on(image, first)
for k in ('r0', 'r1', 'r2'): print('  ' + k + '  ' + '|'.join(x.rstrip() for x in getattr(m, k)))
print('   audio began after %.2f s; %d blocks written' % (m.started, m.C.blocks_written))
check('started on a card without a project: the star says that nothing is safe, and nothing is written', m.r0[0].startswith('A1* 128.0') and m.quiet)
check('PROJECT, SAVE: the first project', 'NO PROJECT' in m.r1[1] and 'P01' in m.r2[1] and 'OPEN' in m.r2[1]); check('the power switch turns the R8 off', m.off); check('no card protocol errors', not m.C.errors)
def second(m):
    while not m.u32('au_running'): yield
    m.started = m.now(); yield from m.wait(0.08); m.r0 = m.rows(); m.pat = m.sim.read(PAT, 62408); raise Stop
n = power_on(m.C.image, second); print('  r0  ' + '|'.join(x.rstrip() for x in n.r0)); print('   audio began after %.2f s' % n.started)
check('on again: the project opens by itself, with the last step from just before the power went', n.pat == m.pat and m.pat.count(0) < len(m.pat)); check('and the display says that it is on the card', n.r0[0].startswith('A1') and n.r0[0][2] in ' *' and 'P01' in n.r0[5] + n.r0[4]); check('no card protocol errors', not n.C.errors)
with tempfile.TemporaryDirectory() as td:
    p = os.path.join(td, 'part.img')
    with open(p, 'wb') as f:
        for b in range(F.part, nblk): f.write(n.C.image.get(b, bytes(512)))
    r = subprocess.run(['fsck_msdos', '-n', p], capture_output=True, text=True); o = (r.stdout + r.stderr).strip(); check('fsck_msdos: the card is clean', r.returncode == 0 and 'NOT CLEAN' not in o.upper() and 'lost' not in o.lower())
print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
