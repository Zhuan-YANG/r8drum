#!/usr/bin/env python3
"""drumbench.py: play R8DRUM over USB from this computer, record it with an audio interface, and check what comes back.

    python3 tools/drumbench.py selftest                          the analysis alone, on made-up signals (no R8, no interface)
    python3 tools/drumbench.py setup "<device>" 1,2 3,4          remember the interface, the inputs wired to the R8's line out
                                                                 (left, right) and to its headphone out
    python3 tools/drumbench.py levels                            record a steady pattern and show the four levels
    python3 tools/drumbench.py run [timing isolation midi load]  the tests, all by default

The R8 must be running R8DRUM, connected by USB. Build the two helpers first:
    for t in multirec midiio; do swiftc -O -o tools/out/$t tools/$t.swift; done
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
def t_midi(r):
    fresh(r); n = 24; e = Ear(5); t = os.path.join(HERE, 'out', 'midiio')
    subprocess.run([t, 'send', 'R8DRUM', '150'] + ['963C64'] * n, check=True); rate, x = e.done(); on = onsets(x[0], rate)
    f = fit(on, [0.15 * i for i in range(n)]); print('  %d notes sent, %d heard; jitter %s' % (n, len(on), '+-%.2f ms' % (f[0] * 1000) if f else '-'))
    check('USB MIDI: every note sounds, within 2 ms of even', bool(f) and f[0] < 0.002)
def t_load(r):
    fresh(r); r(': V 9 1 DO 16383 31 I PARAM! LOOP ; V'); r(': D 9 1 DO 17 1 DO 0 60 0 I J NOTE! 3 60 0 I J NOTE! 7 60 0 I J NOTE! 12 60 0 I J NOTE! LOOP LOOP ; D'); r('40 9 FADER!')
    r('3000 BPM!'); a = r.stat(); r('DM-PLAY'); time.sleep(10); b = r.stat(); r('DM-STOP'); print('  %d notes in 10 s, CPU %d %%, longest block %d us of 726' % (b['notes'] - a['notes'], b['cpu%'], b['lo-max-us']))
    check('32 notes on every step at 300 BPM for 10 s: no underrun, nothing late or lost', all(a[k] == b[k] for k in ('underruns', 'late', 'lost', 'dropped')) and b['lo-max-us'] < 726)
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
    elif a[:1] == ['levels']: t_levels(R8())
    elif a[:1] == ['run']:
        r = R8()
        for t in a[1:] or ['timing', 'isolation', 'midi', 'load']: print(t); globals()['t_' + t](r)
    else: sys.exit(__doc__)
    if a[0] in ('selftest', 'run'): print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
