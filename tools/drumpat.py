#!/usr/bin/env python3
"""Patterns of the running R8DRUM over its Forth prompt (it keeps them only in memory until projects exist).
    drumpat.py stat                        load and errors
    drumpat.py sums                        which of the 64 patterns have been changed
    drumpat.py saveall <folder>            save those, one file each (A1.bin ..)
    drumpat.py put <slot> <file>           write a saved pattern back, e.g. put A3 data/patterns/x/A1.bin
Stop the R8 first. The files are pattern_t as cbuild/drum/pattern.h has it."""
import os, re, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fs
N = 62408 // 4; PAT = 0xC0400000; WARM = 0xC0FFFFE0
port = fs.ready(None, 8) or sys.exit('no Forth prompt')
fd = fs.open_port(port); fs.read_reply(fd, 0.3)
def cmd(s, w=10):
    os.write(fd, s.encode() + b'\r'); r = fs.read_reply(fd, w)
    return r.decode('latin1') if isinstance(r, bytes) else r
def bpm():
    m = re.search(r'tempo (\d+)', cmd('DM-STAT'))
    if m: return int(m.group(1))                                     # older builds only show it on the display
    W = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'cbuild', 'forth', 'font.h')
    f = [bytes(int(x, 0) for x in m.group(1).split(',')) for m in re.finditer(r'\{([^{}]*)\}', open(W).read().split('FONT6', 1)[1])]
    inv = {bytes(x ^ 0xFF for x in g): chr(32 + i) for i, g in enumerate(f) if len(g) == 6}
    row = bytes.fromhex(re.findall(r'[0-9A-F]{256}', cmd('LCD-DUMP').upper())[0])
    t = ''.join(inv.get(row[c:c + 6], '?') for c in range(0, 126, 6)); print('header:', t)
    return int(round(float(re.search(r'(\d+\.\d)', t).group(1)) * 10))
if sys.argv[1] == 'stat': print(cmd('DM-STAT'))
if sys.argv[1] == 'save':
    print(cmd(': HXS 0 DO DUP I 4 * + @ U. LOOP DROP ;').strip())
    w = []
    for i in range(0, N, 200):
        n = min(200, N - i); r = cmd('%d %d HXS' % (PAT + 4 * i, n))
        v = [int(x) for x in re.findall(r'\b\d+\b', r.split('HXS', 1)[1])]
        if len(v) != n: sys.exit('read %d of %d words at %d: %r' % (len(v), n, i, r[:200]))
        w += v
    open(sys.argv[2], 'wb').write(struct.pack('<%dI' % N, *[x & 0xFFFFFFFF for x in w])); print('saved', len(w), 'words, sum %08x' % (sum(w) & 0xFFFFFFFF), 'bpm*10', bpm())
if sys.argv[1] == 'warm':
    b = bpm()
    print(cmd(': SUMW 0 SWAP 0 DO OVER I 4 * + @ + LOOP NIP ;').strip())
    print(cmd('%d %d ! %d %d SUMW %d ! %d %d ! %d %d !' % (4 * N, WARM + 4, PAT, N, WARM + 8, b, WARM + 12, 0x444D5752, WARM)).strip())
    print(cmd(' '.join('%d @ U.' % (WARM + 4 * i) for i in range(4))).strip())
def words(addr, n):
    w = []
    for i in range(0, n, 200):
        k = min(200, n - i); r = cmd('%d %d HXS' % (addr + 4 * i, k)); v = [int(x) for x in re.findall(r'\b\d+\b', r.split('HXS', 1)[1])]
        if len(v) != k: sys.exit('short read')
        w += v
    return struct.pack('<%dI' % n, *[x & 0xFFFFFFFF for x in w])
if sys.argv[1] in ('saveall', 'sums'):          # every pattern that differs from an untouched one
    cmd(': HXS 0 DO DUP I 4 * + @ U. LOOP DROP ;'); cmd(': SUMW 0 SWAP 0 DO OVER I 4 * + @ + LOOP NIP ;')
    r = cmd(': SUMS 64 0 DO I %d * %d + %d SUMW U. LOOP ; SUMS' % (4 * N, PAT, N), 20)
    v = [int(x) for x in re.findall(r'\b\d+\b', r.split('; SUMS', 1)[1])]
    if len(v) != 64: sys.exit('sums: %r' % r[-300:])
    base = max(set(v), key=v.count); used = [i for i in range(64) if v[i] != base]; nm = lambda i: '%s%d' % ('ABCDEFGH'[i // 8], i % 8 + 1)
    print('changed patterns:', ' '.join(nm(i) for i in used)); print(bpm())
    if sys.argv[1] == 'saveall':
        os.makedirs(sys.argv[2], exist_ok=True)
        for i in used: open(os.path.join(sys.argv[2], nm(i) + '.bin'), 'wb').write(words(PAT + 4 * N * i, N))
        open(os.path.join(sys.argv[2], 'sums.txt'), 'w').write(' '.join('%08x' % x for x in v)); print('saved to', sys.argv[2])
if sys.argv[1] == 'put':                         # put <slot, e.g. H2> <pattern.bin>: writes the words that differ, then compares everything
    slot = 'ABCDEFGH'.index(sys.argv[2][0]) * 8 + int(sys.argv[2][1]) - 1; base = PAT + 4 * N * slot
    cmd(': HXS 0 DO DUP I 4 * + @ U. LOOP DROP ;')
    new = open(sys.argv[3], 'rb').read(); now = words(base, N); a, b = struct.unpack('<%dI' % N, new), struct.unpack('<%dI' % N, now)
    d = [i for i in range(N) if a[i] != b[i]]; print(len(d), 'words differ')
    for k in range(0, len(d), 8):
        r = cmd(' '.join('%d %d !' % (a[i], base + 4 * i) for i in d[k:k + 8]))
        if 'ok' not in r: sys.exit('refused: %r' % r)
    print('identical' if words(base, N) == new else 'MISMATCH')
