#!/usr/bin/env python3
"""drumbench.py: play R8DRUM over USB from this computer, record it with an audio interface, and check what comes back.

    python3 tools/drumbench.py selftest                          the analysis alone, on made-up signals (no R8, no interface)
    python3 tools/drumbench.py setup "<device>" 1,2 3,4          remember the interface, the inputs wired to the R8's line out
                                                                 (left, right) and to its headphone out
    python3 tools/drumbench.py levels                            record a steady pattern and show the four levels
    python3 tools/drumbench.py run [stereo timing isolation midi clock load strip]  the tests, all by default

The R8 must be running R8DRUM, connected by USB. Build the two helpers first:
    for t in multirec midiio; do swiftc -O -o tools/out/$t tools/$t.swift; done
The tests use pattern H8 and empty it; the pattern, the tempo and the MASTER fader they found are put back at the end.
Only the cables, the gains and the headphone volume are set by a person. Nothing here changes the interface's settings, and no test
plays sound out of the interface. macOS asks once for permission to use the microphone for the terminal this runs in.
The setup is kept in data/drumbench.json (git ignores data/). Standard library only."""
import array, json, math, os, random, re, struct, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import fs
CFG = os.path.join(HERE, '..', 'data', 'drumbench.json')
db = lambda x: 20 * math.log10(x) if x > 1e-9 else -180.0
fails = []
def check(name, ok):
    print(('PASS ' if ok else 'FAIL ') + name, flush=True)
    if not ok: fails.append(name)

# ---- analysis
def load(path):
    d = open(path, 'rb').read(); i = 12; ch = rate = 0
    while i + 8 <= len(d):
        k, n = d[i:i + 4], struct.unpack_from('<I', d, i + 4)[0]
        if k == b'fmt ': fmt, ch, rate = struct.unpack_from('<HHI', d, i + 8)
        if k == b'data':
            a = array.array('f'); a.frombytes(d[i + 8:i + 8 + n - n % 4]); return rate, [a[c::ch] for c in range(ch)]
        i += 8 + n + (n & 1)
    raise ValueError('no data in ' + path)
def peak(x): return max(max(x), -min(x)) if len(x) else 0.0
def rms(x):
    m = sum(x) / max(1, len(x)); return math.sqrt(sum((v - m) * (v - m) for v in x) / max(1, len(x)))
def onsets(x, rate, rel=0.2, hold=0.03):
    """Times (s) at which |x| rises through rel * peak after at least `hold` s below it, placed between two samples."""
    th = rel * peak(x); out = []; quiet = int(hold * rate); last = -quiet - 1; prev = 0.0
    for i, v in enumerate(x):
        a = v if v >= 0 else -v
        if a >= th:
            if i - last > quiet: out.append((i - 1 + (th - prev) / (a - prev) if a > prev else i) / rate)
            last = i
        prev = a
    return out
def fit(got, want):
    """got against want with a free start time: (worst deviation, mean offset), both in s; None if the numbers of onsets differ"""
    if len(got) != len(want) or not got: return None
    off = sum(g - w for g, w in zip(got, want)) / len(got)
    return max(abs(g - w - off) for g, w in zip(got, want)), off

# ---- the instrument
class R8:
    def __init__(self):
        self.port = fs.ready(None, 5) or sys.exit('R8DRUM does not answer over USB')
        if 'DM-STAT' not in self('WORDS'): sys.exit('the app on the R8 is not R8DRUM')
    def __call__(self, line, wait=3.0):
        fd = fs.open_port(self.port)
        try: fs.read_reply(fd, 0.05); os.write(fd, line.encode() + b'\r'); return fs.read_reply(fd, wait)
        finally: os.close(fd)
    def header(self):
        """the top line of the display, e.g. 'A1  128.0 STOP    2% '"""
        src = open(os.path.join(HERE, '..', 'cbuild', 'forth', 'font.h')).read().split('FONT6', 1)[1]
        g = [bytes(int(v, 0) for v in m.group(1).split(',')) for m in re.finditer(r'\{([^{}]*)\}', src)]
        inv = {bytes(v ^ 0xFF for v in b): chr(32 + i) for i, b in enumerate(g) if len(b) == 6}
        row = bytes.fromhex(re.findall(r'[0-9A-F]{256}', self('LCD-DUMP').upper())[0]); return ''.join(inv.get(row[c:c + 6], '?') for c in range(0, 126, 6))
    def pattern(self, n):
        subprocess.run([os.path.join(HERE, 'out', 'midiio'), 'send', 'R8DRUM', '10', 'CF%02X' % n], check=True); time.sleep(0.3); h = self.header()
        if h[:3] != 'ABCDEFGH'[n // 8] + str(n % 8 + 1) + ' ': sys.exit('the R8 did not change to that pattern: ' + h)
    def __enter__(self):
        h = self.header(); self.was = ('ABCDEFGH'.index(h[0]) * 8 + int(h[1]) - 1, h[3:9].split()[0])
        if 'STOP' not in h: sys.exit('the R8 is playing: stop it first (%s)' % h)
        m = re.search(r'FADERS\D*((?:\d+\s+){8}(\d+))', self('FADERS')); self.master = int(m.group(2)) if m else 100
        self.pattern(63); return self
    def __exit__(self, *e):
        self('DM-STOP'); self('DM-STOP'); self('DM-CLEAR'); self('%d 9 FADER!' % self.master); self('%d BPM!' % round(float(self.was[1]) * 10)); self.pattern(self.was[0]); print('back on', self.header())
    def stat(self): return {k: int(v) for k, v in re.findall(r'([a-z%-]+) (-?\d+)', self('DM-STAT'))}
class Ear:
    """a recording running while the R8 plays"""
    def __init__(self, secs):
        if not os.path.exists(CFG): sys.exit('run setup first')
        c = json.load(open(CFG)); self.f = os.path.join(tempfile.mkdtemp(), 'rec.wav')
        self.p = subprocess.Popen([os.path.join(HERE, 'out', 'multirec'), c['device'], ','.join(map(str, c['line'] + c['phones'])), self.f, str(secs)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        time.sleep(0.5)
    def done(self):
        msg = self.p.communicate()[0].decode()
        if self.p.returncode: sys.exit('recording failed: ' + msg)
        return load(self.f)                          # rate, [line L, line R, phones L, phones R]
def fresh(r): r('DM-STOP'); r('DM-STOP'); r('DM-CLEAR'); r('1200 BPM!'); r('100 9 FADER!')
def t_levels(r):
    fresh(r); r('0 100 0 1 1 NOTE!'); r('0 100 0 9 1 NOTE!'); e = Ear(3); r('DM-PLAY'); rate, x = e.done(); r('DM-STOP')
    for n, c in zip(('line L', 'line R', 'phones L', 'phones R'), x): print('  %-9s peak %6.1f dBFS  rms %6.1f dBFS' % (n, db(peak(c)), db(rms(c))))
    return x
def t_timing(r):
    """the rim shot (short) on steps with offsets, against the time they should have"""
    steps = [(1, 0), (3, 40), (5, -100), (8, 127), (11, -127), (13, 0), (15, 77)]
    fresh(r)
    for s, m in steps: r('0 100 %d %d 7 NOTE!' % (m, s))
    e = Ear(5.2); r('DM-PLAY'); rate, x = e.done(); r('DM-STOP')
    on = onsets(x[0], rate); sec = 0.125; want = [sec * (16 * b + s - 1 + m / 256) for b in range(3) for s, m in steps]
    if len(on) > len(want): on = on[:len(want)]
    f = fit(on, want[:len(on)]) if len(on) >= 14 else None
    print('  %d onsets; worst deviation %s' % (len(on), '%.3f ms' % (f[0] * 1000) if f else '-'))
    check('micro timing: every onset within 0.3 ms of its place', bool(f) and f[0] < 0.0003)
def t_isolation(r):
    fresh(r); r('8191 38 1 PARAM!'); r('0 100 0 1 1 NOTE!'); r('0 100 0 9 1 NOTE!'); r('127 BALANCE!'); e = Ear(3); r('DM-PLAY'); rate, x = e.done(); r('DM-STOP')
    a, b = max(peak(x[0]), peak(x[1])), max(peak(x[2]), peak(x[3])); print('  PHONES track: line %.1f dBFS, phones %.1f dBFS' % (db(a), db(b)))
    check('a PHONES track is at least 50 dB lower on the line out', db(b) - db(a) > 50)
def t_stereo(r):
    """a track panned hard left, then hard right, on both outputs"""
    ok = 1
    for pan, side in ((0, 0), (16383, 1)):
        fresh(r); r('0 100 0 1 2 NOTE!'); r('%d 29 2 PARAM!' % pan); e = Ear(1.6); r('DM-PLAY'); rate, x = e.done(); r('DM-STOP'); v = [db(peak(c)) for c in x]
        print('  panned %-5s  line L %.1f R %.1f, phones L %.1f R %.1f dBFS' % (('left', 'right')[side], *v)); ok &= v[side] - v[1 - side] > 50 and v[2 + side] - v[3 - side] > 50
    check('left is left and right is right on both outputs, 50 dB apart', ok)
def t_midi(r):
    fresh(r); n = 24; q = r.stat(); e = Ear(6); t = os.path.join(HERE, 'out', 'midiio')
    subprocess.run([t, 'send', 'R8DRUM', '150'] + ['963C64'] * n, check=True); rate, x = e.done(); on = onsets(x[0], rate); w = r.stat()
    f = fit(on, [0.15 * i for i in range(n)]); print('  %d notes sent, %d started on the R8, %d heard; jitter %s' % (n, w['notes'] - q['notes'], len(on), '+-%.2f ms' % (f[0] * 1000) if f else '-'))
    if not f: print('  onsets (s): ' + ' '.join('%.3f' % v for v in on))
    check('USB MIDI: every note sounds, within 2 ms of even', bool(f) and f[0] < 0.002)
def t_clock(r):
    """MIDI clock: what the R8 sends while it plays, then how it follows a clock from here"""
    t = os.path.join(HERE, 'out', 'midiio'); fresh(r); r('1280 BPM!'); r('DM-PLAY'); time.sleep(0.5)
    o = subprocess.run([t, 'mon', 'R8DRUM', '6'], capture_output=True, text=True).stdout; r('DM-STOP')
    k = [float(l.split()[0]) for l in o.splitlines() if l.split()[1:2] == ['F8']][12:]; f = fit(k, [i * 60000 / 128 / 24 for i in range(len(k))])
    print('  clock out at 128 BPM: %d ticks, worst %s' % (len(k), '%.2f ms from even' % f[0] if f else '-')); check('clock out: the right tempo, ticks within 1.5 ms of even', bool(f) and len(k) > 200 and f[0] < 1.5)
    for bpm in (93, 140, 71):
        fresh(r); r('1 CLOCK-IN')
        for st in range(1, 17): r('0 100 0 %d 7 NOTE!' % st)
        e = Ear(11); subprocess.run([t, 'clock', 'R8DRUM', str(bpm), '8'], check=True); rate, x = e.done(); r('0 CLOCK-IN'); on = onsets(x[0], rate)[1:]
        f = fit(on, [i * 15 / bpm for i in range(len(on))]); print('  following %d BPM: %d steps after the first, worst %s' % (bpm, len(on), '%.2f ms from even' % (f[0] * 1000) if f else '-'))
        check('clock in at %d BPM: steps within 3 ms of even, from the second on' % bpm, bool(f) and len(on) >= int(8 * bpm / 15) - 3 and f[0] < 0.003)
def t_load(r):
    fresh(r); r(': V 9 1 DO 16383 31 I PARAM! LOOP ; V'); r(': D 9 1 DO 17 1 DO 0 60 0 I J NOTE! 3 60 0 I J NOTE! 7 60 0 I J NOTE! 12 60 0 I J NOTE! LOOP LOOP ; D'); r(': L 9 1 DO 129 28 I PARAM! LOOP ; L'); r('40 9 FADER!')
    r('3000 BPM!'); a = r.stat(); r('DM-PLAY'); time.sleep(10); b = r.stat(); r('DM-STOP'); print('  %d notes in 10 s, CPU %d %%, longest block %d us of 726' % (b['notes'] - a['notes'], b['cpu%'], b['lo-max-us']))
    check('32 notes on every step at 300 BPM for 10 s: no underrun, nothing late or lost', all(a[k] == b[k] for k in ('underruns', 'late', 'lost', 'dropped')) and b['lo-max-us'] < 726)
    fresh(r)
def t_strip(r):
    """the heaviest sound there is: eight FM tracks, four notes on every step, a moving LP24, drive, bits, rate reduction and an LFO; at -60 dB"""
    fresh(r)
    for t in range(1, 9): r('29 1 KEY! 90 %d PAD! 35 1 KEY! 35 0 KEY! 29 0 KEY!' % t)                  # FUNC + pad selects, FUNC + SRC makes it FM
    r(': V 9 1 DO 16383 31 I PARAM! 129 28 I PARAM! LOOP ; V'); r(': W 9 1 DO 4000 16 I PARAM! 8000 17 I PARAM! 8000 18 I PARAM! 12000 19 I PARAM! 14000 21 I PARAM! LOOP ; W')
    r(': X 9 1 DO 6000 32 I PARAM! 6000 33 I PARAM! 6000 34 I PARAM! 1000 42 I PARAM! 12000 41 I PARAM! 14000 25 I PARAM! 8000 26 I PARAM! LOOP ; X')
    r(': D 9 1 DO 17 1 DO 0 60 0 I J NOTE! 3 60 0 I J NOTE! 7 60 0 I J NOTE! 12 60 0 I J NOTE! LOOP LOOP ; D', 8); r('3000 BPM!'); a = r.stat(); r('DM-PLAY'); time.sleep(2); r('DM-STAT'); time.sleep(8); b = r.stat(); r('DM-STOP')
    print('  %d notes in 10 s, CPU %d %%, %d voices, longest block %d us of 726' % (b['notes'] - a['notes'], b['cpu%'], b['voices'], b['lo-max-us']))
    check('16 FM voices with everything, 32 notes on every step at 300 BPM: no underrun, nothing late or lost', all(a[k] == b[k] for k in ('underruns', 'late', 'lost', 'dropped')))
    fresh(r)

def selftest():
    rate = 48000; random.seed(1); want = [0.1 + 0.125 * i + random.uniform(-0.04, 0.04) for i in range(16)]; x = [random.gauss(0, 0.0003) for _ in range(int(2.4 * rate))]
    for t in want:                                    # decaying 1.7 kHz bursts at times between samples
        for i in range(int(t * rate) + 1, int(t * rate) + 2400): u = i / rate - t; x[i] += 0.5 * math.sin(2 * math.pi * 1720 * u) * math.exp(-u * 150)
    f = fit(onsets(x, rate), want); print('  onsets: worst error %s' % ('%.4f ms' % (f[0] * 1000) if f else 'wrong number'))
    check('onset times are found to 0.02 ms in noise', bool(f) and f[0] < 2e-5)
    check('a missing or an extra hit is noticed', fit(onsets(x, rate)[1:], want) is None)
    late = [w + (0.001 if i == 5 else 0) for i, w in enumerate(want)]; check('one hit 1 ms late is noticed', fit(late, want)[0] > 9e-4)
    s = [0.25 * math.sin(2 * math.pi * 100 * i / rate) + 0.1 for i in range(rate)]; check('levels: peak with, rms without the DC offset', abs(peak(s) - 0.35) < 1e-3 and abs(rms(s) - 0.17678) < 1e-3)
    p = os.path.join(tempfile.mkdtemp(), 't.wav'); d = struct.pack('<6f', .1, .2, .3, .4, .5, .6)
    open(p, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, 48000, 384000, 8, 32) + b'data' + struct.pack('<I', len(d)) + d)
    r, c = load(p); check('recordings are split into their channels', r == 48000 and [round(v, 3) for v in c[0]] == [.1, .3, .5] and [round(v, 3) for v in c[1]] == [.2, .4, .6])

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['selftest']: selftest()
    elif a[:1] == ['setup'] and len(a) == 4:
        os.makedirs(os.path.dirname(CFG), exist_ok=True); c = dict(device=a[1], line=[int(v) for v in a[2].split(',')], phones=[int(v) for v in a[3].split(',')])
        if len(c['line']) != 2 or len(c['phones']) != 2: sys.exit('two inputs each')
        json.dump(c, open(CFG, 'w')); print('saved', c)
    elif a[:1] == ['levels']:
        with R8() as r: t_levels(r)
    elif a[:1] == ['run']:
        with R8() as r:
            for t in a[1:] or ['stereo', 'timing', 'isolation', 'midi', 'clock', 'load', 'strip']: print(t); globals()['t_' + t](r)
    else: sys.exit(__doc__)
    if a[0] in ('selftest', 'run'): print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
