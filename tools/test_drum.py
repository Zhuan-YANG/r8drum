#!/usr/bin/env python3
"""R8DRUM (cbuild/drum) in sim674 with the board model (LCD, panel UART, McASP FIFO, timer 1 and its interrupt) and a USB host,
in real time. Checks: the start screen, a pad strike to both outputs and its latency, the two interrupt levels nesting, no underruns,
status keys and their LEDs, a parameter lock from a held step, playing with the LEDs running, a PHONES track absent from the line out,
USB MIDI enumeration, notes in, clock and Start out, and the Forth words that work the panel. The kit is computed on this computer and
put in place of kit_make (which takes a minute in the simulator). Usage: python3 test_drum.py [outdir]"""
import os, sys, struct, subprocess, tempfile, time, re, math
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sim674 as S, r8board, r8usb
W = os.path.join(HERE, '..'); D = os.path.join(W, 'cbuild', 'drum')
OUT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get('TMPDIR', '/tmp')
fails = []
def check(n, c):
    print(('PASS ' if c else 'FAIL ') + n, flush=True)
    if not c: fails.append(n)

tmp = tempfile.mkdtemp()
open(os.path.join(tmp, 'k.c'), 'w').write('''#include <stdio.h>
#include "kit.h"
static s16 m[KIT_WORDS]; static sample_t s[8];
int main(void) { u32 n = kit_make(m, s, 44100); fwrite(&n, 4, 1, stdout); for (int i = 0; i < 8; i++) { u32 v[2] = { (u32)(s[i].data - m), s[i].frames }; fwrite(v, 4, 2, stdout); } fwrite(m, 2, n, stdout); return 0; }
''')
subprocess.run(['cc', '-std=c99', '-O2', '-I' + D, '-o', os.path.join(tmp, 'k'), os.path.join(tmp, 'k.c')] + [os.path.join(D, f) for f in ('kit.c', 'pattern.c', 'params.c')], check=True)
kit = subprocess.run([os.path.join(tmp, 'k')], capture_output=True, check=True).stdout
kn = struct.unpack_from('<I', kit)[0]; kd = [struct.unpack_from('<II', kit, 4 + 8 * i) for i in range(8)]; kw = kit[68:]

sim = S.Sim()
base, img, syms, top = S.load_elf(sim, os.path.join(D, 'out', 'drum.out'))
B = r8board.Board(sim, fs=48000, clock=True)                        # as the stock firmware may leave it: the app has to set 44.1 kHz
B.ext[0x88] = 1                                                     # TEMPO key (GP6[0]) up
U = r8usb.Musb(sim, B, vbus_sensed=False)
sim.mocks[syms['delay_us']] = lambda s: None
def kit_make(s):
    mem, smp, fs = s.R[S.ridx(0, 4)], s.R[S.ridx(1, 4)], s.R[S.ridx(0, 6)]
    s.write(mem, kw)
    for i, (o, n) in enumerate(kd): s.write(smp + 16 * i, struct.pack('<IIII', mem + 2 * o, n, fs, 1))
    s.R[S.ridx(0, 4)] = kn
sim.mocks[syms['kit_make']] = kit_make
res = {}; U.start(r8usb.mac_enumeration(res))
B.panel_pos = [0, 0, 0, 0, 0, 0, 0, 9, 100]; B.uart_fifo = 16
def shot(name): B.png(os.path.join(OUT, 'drum_%s.png' % name))                                # what the LCD itself shows
u32 = lambda n: sim.rd32(syms[n])
def top(): return bytes(sim.read(syms['ui_top'], 48)).split(b'\0')[0].decode('latin1')      # the display's top line as text
def s24(v): v = (v >> 8) & 0xFFFFFF; return (v - (1 << 24) if v & 0x800000 else v) / 8388607
def now_s(): return sim.cycle / B.cpu_hz
def wait_s(sec):
    end = sim.cycle + sec * B.cpu_hz
    while sim.cycle < end: yield
def send(data): B.send(now_s() + 0.0002, data)
def leds():
    """the last LED message: payload b0..b7"""
    for i in range(len(B.tx) - 12, -1, -1):
        if B.tx[i] == 0x88 and B.tx[i + 1:i + 3] == [1, 8] and B.tx[i + 11] == 0xF7: return B.tx[i + 3:i + 11]
def step_led(k): b = leds(); return (b[2 * (k & 3)] >> (k >> 2) & 1) | (b[2 * (k & 3) + 1] >> (k >> 2) & 1) << 1 if b else -1
def peaks(a, b): return max([abs(s24(v)) for _, v in B.samples[a:b]] or [0]), max([abs(s24(v)) for v in B.xbuf4[a:b]] or [0])   # phones, line
def forth(text, wait=b' ok', t=0.2):
    n0 = len(U.in_data); U.out_q += text.encode() + b'\r'; end = sim.cycle + t * B.cpu_hz
    while wait not in U.in_data[n0:] and sim.cycle < end: yield
    return U.in_data[n0:].decode('latin1')
out = {}
def flow():
    while not u32('au_running') or u32('au_blocks') < 12: yield
    out['t_start'] = now_s()
    while 'KICK' not in top(): yield
    yield from wait_s(0.01); out['screen'] = top(); shot('start')
    while not res.get('done') and not U.errors and now_s() < 1: yield
    yield from wait_s(0.004)
    out['faders'] = [list(sim.read(syms['fader'], 9))]; send([0xE0] + [0] * 11 + [50, 60, 1, 120]); yield from wait_s(0.004); out['faders'].append(list(sim.read(syms['fader'], 9)))
    yield from forth('DM-CLEAR'); yield from wait_s(0.004)
    # a pad
    n = len(B.samples); send([0xF0, 0, 1, 100]); t0 = now_s() + 0.0002; yield from wait_s(0.012)
    for i in range(n, len(B.samples)):
        if abs(s24(B.samples[i][1])) > 0.001: out['lat_ms'] = (B.samples[i][0] / B.cpu_hz - t0) * 1000; break
    out['pad'] = peaks(n, len(B.samples)); send([0xF0, 0, 1, 0])
    # steps and LEDs: step 1, step 6; then a lock on step 1 (TUNE, fader 1)
    send([0x8F, 3]); yield from wait_s(0.004); send([0x8F, 4]); yield from wait_s(0.004); send([0x9A, 3]); yield from wait_s(0.004); send([0x9A, 4]); yield from wait_s(0.035)
    out['led1'] = (step_led(0), step_led(1), step_led(5))
    send([0x8F, 3]); yield from wait_s(0.004); send([0xC3, 100]); yield from wait_s(0.045); out['lock_screen'] = top(); shot('lock'); send([0x8F, 4]); yield from wait_s(0.035)
    out['led2'] = step_led(0)
    # play at 300 BPM (a step is 50 ms)
    yield from forth('3000 BPM!'); U.midi_in.clear(); n = len(B.samples); send([0xA1, 3, 0xA1, 4]); yield from wait_s(0.03)
    out['play_led'] = leds(); yield from wait_s(0.05); out['led_run'] = (step_led(0), step_led(1)); yield from wait_s(0.03)
    out['play'] = peaks(n, len(B.samples)); out['midi_play'] = [p for _, p in U.midi_in]; out['clk'] = [c for c, p in U.midi_in if p[1] == 0xF8]
    send([0xA0, 3, 0xA0, 4]); yield from wait_s(0.006); send([0xA0, 3, 0xA0, 4]); yield from wait_s(0.006); out['midi_stop'] = [p for _, p in U.midi_in]
    # track 2 to PHONES, a note over USB MIDI on channel 2; then track 1 on channel 10
    yield from forth('8191 38 2 PARAM!'); n = len(B.samples); U.midi_out.append(bytes([9, 0x91, 60, 110])); yield from wait_s(0.015); out['midi2'] = peaks(n, len(B.samples))
    yield from forth('DM-STOP'); yield from wait_s(0.01); n = len(B.samples); U.midi_out.append(bytes([9, 0x99, 36, 110])); yield from wait_s(0.012); out['midi10'] = peaks(n, len(B.samples))
    # the panel from Forth, and 16 voices at once
    yield from forth('36 1 KEY!'); yield from wait_s(0.045); out['flt_screen'] = top(); shot('filter')
    yield from forth('1 1 KEY!'); n = u32('au_notes'); yield from forth('100 5 PAD!'); yield from wait_s(0.045); out['throw'] = (top(), u32('au_notes') - n); shot('throw'); yield from forth('0 5 PAD!'); yield from forth('1 0 KEY!')
    yield from forth(': V 9 1 DO 16383 31 I PARAM! LOOP ; V'); yield from forth(': H 9 1 DO 100 I PAD! 90 I PAD! LOOP ; H'); h0, l0, a0, t0 = u32('au_hi_sum'), u32('au_lo_sum'), u32('au_ints'), sim.cycle; yield from wait_s(0.02)
    out['load'] = ((u32('au_hi_sum') - h0) / (sim.cycle - t0), (u32('au_lo_sum') - l0) / (sim.cycle - t0)); out['rate'] = (u32('au_ints') - a0) / ((sim.cycle - t0) / B.cpu_hz)
    # the worst case: four notes on every step of every track at 300 BPM, so that 32 notes start in one block
    yield from forth(': D 9 1 DO 17 1 DO 0 100 0 I J NOTE! 3 100 0 I J NOTE! 7 100 0 I J NOTE! 12 100 0 I J NOTE! LOOP LOOP ; D', t=0.6)
    nest[0] = 0; tr0 = u32('au_notes'); sim.write(syms['au_lo_max'], bytes(4)); sim.write(syms['au_hi_max'], bytes(4))
    yield from forth('DM-PLAY'); a0, t0 = u32('au_ints'), sim.cycle; yield from wait_s(0.125)
    out['notes'] = u32('au_notes') - tr0; out['nest'] = nest[0]; out['rate2'] = (u32('au_ints') - a0) / ((sim.cycle - t0) / B.cpu_hz)
    out['nums'] = {k: u32(k) for k in ('au_underruns', 'au_late', 'au_hi_max', 'au_lo_max', 'ctl_lost', 'au_fixes')}
    out['stat'] = yield from forth('DM-STAT')
    B.ext[0xB0] = 0                                                  # the power switch
    end = sim.cycle + 0.4 * B.cpu_hz
    while B.pin(0x88, 16) and sim.cycle < end: yield
    out['off'] = not B.pin(0x88, 16)
    raise Stop
class Stop(Exception): pass
F = flow(); n_tr = [0]; nest = [0]; LO = (syms['dm_lo_isr'], syms['dm_hi_isr'])
def tr(s, pc, pk):
    if pc == LO[1] and not s.ier >> 14 & 1: nest[0] += 1              # the high level entered while the low level runs (it masks itself)
    n_tr[0] += 1
    if n_tr[0] & 15 == 0:
        U.tick()
        if n_tr[0] & 63 == 0: next(F)
sim.trace = tr
for r in range(64): sim.R[r] = 0
t = time.time()
try: sim.run(syms['r8_boot'], 0xcafe0000, max_cycles=10 ** 12)
except Stop: pass
except StopIteration: print('FAIL the test script ended early')
print(f'  run: {sim.cycle:,} cycles ({now_s():.3f} simulated s) in {time.time() - t:.0f} s; {sim.ints_taken} interrupts')
g = out.get
for k in ('screen', 'lock_screen', 'flt_screen'): print('  %s: %s' % (k, g(k)))
print('  pad to sound %.2f ms; peaks (phones, line): pad %s play %s' % (g('lat_ms', -1), g('pad'), g('play')))
print('  load: high level %.1f %%, low level %.1f %% of the CPU; %d timer interrupts/s; %s' % (100 * g('load', (0, 0))[0], 100 * g('load', (0, 0))[1], g('rate', 0), g('nums')))
print('  worst case: %d notes in 0.125 s, the high level interrupted the low one %d times, longest block %.0f us of 726, %s' % (g('notes', 0), g('nest', 0), g('nums', {}).get('au_lo_max', 0) / 360, (g('stat') or '').strip().replace('\r\n', ' |')))
check('start screen: pattern, tempo, the mixer', g('screen') == 'A1*|T1 KICK|128.0')
check('the faders are where they are after the start, and an answer with bytes missing changes nothing', g('faders') == [B.panel_pos] * 2)
check('the audio clock is set to 44.1 kHz', B.fs == 44100)
check('a pad strike sounds on both outputs within 3 ms', 0 < g('lat_ms', 99) < 3 and g('pad')[0] > 0.1 and g('pad')[1] > 0.1)
check('status keys: steps 1 and 6 green, step 2 dark', g('led1') == (2, 0, 2))
check('held step 1 + fader 1: locked TUNE on the screen, step 1 orange', g('lock_screen') and g('lock_screen').startswith('TUNE') and '+14' in g('lock_screen') and g('led2') == 3)
check('PLAY: the first step and the PLAY LED light, then the second step', g('play_led') and g('play_led')[2] & 4 and g('led_run') == (3, 1) and g('play')[0] > 0.1)
check('USB: enumerates with five interfaces, no protocol errors', not U.errors and res.get('cfg', {}).get('data', b'')[4:5] == b'\x05' and len(res['cfg']['data']) == 198)
mp = g('midi_play', [])
check('MIDI out: Start, then 24 clocks per beat (8.3 ms apart at 300 BPM)', [p[1] for p in mp if p[1] in (0xFA, 0xF8)][:2] == [0xFA, 0xF8] or (0xFA in [p[1] for p in mp] and mp[[p[1] for p in mp].index(0xFA) + 1][1] == 0xF8))
c = g('clk', []); gaps = [(b - a) / B.cpu_hz * 1000 for a, b in zip(c, c[1:])][1:]
print('  clock gaps (ms):', ' '.join('%.2f' % x for x in gaps))
check('clock ticks are even to 1.5 ms', len(gaps) > 8 and all(abs(x - 8.333) < 1.5 for x in gaps))
check('MIDI out: Stop', any(p[1] == 0xFC for p in g('midi_stop', [])))
check('MIDI in, channel 2, track routed to PHONES: heard there, and nothing on the line out', g('midi2') and g('midi2')[0] > 0.1 and g('midi2')[1] < 1e-4)
check('MIDI in, channel 10, note 36: the kick on both', g('midi10') and min(g('midi10')) > 0.1)
check('KEY! from Forth changes the page', g('flt_screen') and 'FILTER' in g('flt_screen'))
check('EFFECT held + a pad: thrown into the delay, and no note', g('throw') and 'DELAY' in g('throw')[0] and 'THROW' in g('throw')[0] and g('throw')[1] == 0)
check('32 notes at once: the high level interrupts the low one, timer interrupts keep their 8000 a second', g('nest', 0) >= 6 and abs(g('rate2', 0) - 8000) < 100 and g('notes', 0) >= 96)
nm = g('nums', {})
check('no underruns, the ring never ran empty, nothing lost', nm.get('au_underruns') == 0 and nm.get('au_late') == 0 and nm.get('ctl_lost') == 0 and B.late == 0)
check('the power switch turns the R8 off', g('off'))
print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
