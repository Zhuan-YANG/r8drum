#!/usr/bin/env python3
"""The launcher firmware as a patch that a web page can apply to the visitor's own R8SYS.BIN (stock 1.17).

utilmenu.py makes the launcher from the stock file. This writes down how its result differs from the stock file, in a form that carries
none of Zoom's bytes: our own bytes as they are, and "copy n bytes from offset f of your file" for the parts that utilmenu.py takes over from
the stock firmware (menu records). The checksum at 0x34 is computed by whoever applies it. The patch also names the SHA-256 of the input it
fits and of the result, so the page can refuse any other input and check its own output against what utilmenu.py makes.
Usage: python3 -I tools/mkwebpatch.py STOCK_R8SYS.BIN cbuild/launcher/out/launch.out OUT.json"""
import base64, hashlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import r8fw, utilmenu
from faderbar import STOCK_SHA

W = 16                                                      # a run of the stock file this long is taken as Zoom's, and copied, never carried

def runs(a, b, gap=4):                                      # where two files of the same size differ, as [start, end) with small gaps closed
    out = []
    for i in (i for i in range(len(a)) if a[i] != b[i]):
        if out and i - out[-1][1] <= gap: out[-1][1] = i + 1
        else: out.append([i, i + 1])
    return out

def make(stock, launcher_out):
    result = utilmenu.patch(stock, launcher_out)[0]
    where = {}                                              # every window of the stock file, to find what is copied from it
    for i in range(len(stock) - W + 1): where.setdefault(stock[i:i + W], []).append(i)
    ops = []
    for a, b in runs(stock, result):
        i, lit = a, bytearray()
        def flush(at):
            if lit: ops.append([at - len(lit), base64.b64encode(bytes(lit)).decode()]); lit.clear()
        while i < b:
            if 0x34 <= i < 0x38: flush(i); i += 1; continue           # the checksum is computed, not carried
            best = (0, 0)
            for f in where.get(result[i:i + W], [])[:64]:
                n = W
                while i + n < b and f + n < len(stock) and stock[f + n] == result[i + n]: n += 1
                best = max(best, (n, -f))
            if best[0] >= W: flush(i); ops.append([i, -best[1], best[0]]); i += best[0]
            else: lit.append(result[i]); i += 1
        flush(i)
    return result, ops

def apply(stock, ops):                                      # what the page does, for the check here
    d = bytearray(stock)
    for op in ops:
        if len(op) == 2: x = base64.b64decode(op[1]); d[op[0]:op[0] + len(x)] = x
        else: d[op[0]:op[0] + op[2]] = stock[op[1]:op[1] + op[2]]
    d[0x34:0x38] = r8fw.checksum(d).to_bytes(4, 'little'); return bytes(d)

if __name__ == '__main__':
    src, lout, dst = sys.argv[1:4]
    stock = open(src, 'rb').read(); sha = hashlib.sha256(stock).hexdigest()
    assert sha.startswith(STOCK_SHA), 'not stock v1.17'
    result, ops = make(stock, lout)
    assert apply(stock, ops) == result, 'the patch does not give what utilmenu.py makes'
    carried = b''.join(base64.b64decode(o[1]) for o in ops if len(o) == 2)
    windows = {stock[i:i + W] for i in range(len(stock) - W + 1)}
    zoom = [i for i in range(len(carried) - W + 1) if carried[i:i + W] in windows and len(set(carried[i:i + W])) > 1]
    assert not zoom, f'{len(zoom)} windows of the stock file would be carried, the first at {zoom[0]} of {len(carried)}'
    out = {'about': 'R8 launcher firmware (RUN APP, RUN UTIL, REVERSE) as a patch for Zoom R8 firmware 1.17; made by tools/mkwebpatch.py',
           'stock': {'size': len(stock), 'sha256': sha}, 'result': {'size': len(result), 'sha256': hashlib.sha256(result).hexdigest()}, 'sum': 0x34, 'ops': ops}
    os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
    with open(dst, 'w') as f: json.dump(out, f, separators=(',', ':'))
    copied = sum(o[2] for o in ops if len(o) == 3)
    print(f'{len(ops)} pieces: {len(carried)} bytes of our own, {copied} copied from the visitor\'s file; result sha256 {out["result"]["sha256"]}')
