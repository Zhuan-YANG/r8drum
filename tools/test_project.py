#!/usr/bin/env python3
"""R8DRUM's projects (cbuild/drum/project.c, card.c and fat.c's fat_reserve and fat_write_some) in the real DRUM binary, against the
simulator's card: the first project makes its folders and its file on a volume full of holes; patterns and a checkpoint are saved and read
back; nothing outside the file's own blocks changes while saving; power goes while a pattern is written; macOS fsck_msdos finds the card
clean after every stage, power cuts included. The logic itself is tested more widely on the computer (cbuild/drum/test_project.c)."""
import os, sys, struct, random, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sim674 as S, r8board, r8sd, fat32img
W = os.path.join(HERE, '..'); fails = []; rng = random.Random(4)
def check(n, c):
    print(('PASS ' if c else 'FAIL ') + n, flush=True)
    if not c: fails.append(n)
PS = 62408; P, CK, BL, WK = 0xC0400000, 0xC0800000, 0xC0C00000, 0xC0C10000; ST, NAME, STR, CLK = 0xC0D00000, 0xC0D00100, 0xC0D00200, 0xC0D01000
def fresh_card():
    F = fat32img.Fat32(spc=8); F.add('HOLES.BIN', bytes(rng.getrandbits(8) for _ in range(400 * 1024)), fragment=True); F.mkdir('ZOOM_R8'); F.add('ZOOM_R8/KEEP.TXT', b'not ours' * 900); return (F, *F.image())
F, image, nblk = fresh_card(); before = dict(image)
def power_on(img):
    global sim, C, syms
    sim = S.Sim(); _, _, syms, _ = S.load_elf(sim, os.path.join(W, 'cbuild', 'drum', 'out', 'drum.out')); r8board.Board(sim, clock=False); C = r8sd.SdModel(sim, blocks=nblk + 1024, hc=True, image=img)
    sim.mocks[syms['delay_us']] = lambda s: None; sim.call(syms['pattern_clear'], (BL,)); sim.call(syms['kit_tracks'], (BL,)); b = sim.read(BL, PS)
    for i in range(64): sim.write(P + PS * i, b); sim.write(CK + PS * i, b)
    sim.call(syms['pj_init'], (P, 64, CK, BL, WK)); sim.write(ST, bytes(64)); sim.mocks[CLK] = clock; clock.t = 0
    return b
def clock(s): clock.t += 1; s.R[S.ridx(0, 4)] = clock.t
def call(f, *a): return sim.call(syms[f], a) & 0xFFFFFFFF
def cstr(t, at=STR): sim.write(at, t.encode() + b'\0'); return at
def rndpat(i, n=40):
    for _ in range(n): a = P + PS * i + 248 + rng.randrange(15000) * 4; sim.write(a, struct.pack('<I', rng.getrandbits(32)))
    return sim.read(P + PS * i, PS)
def fsck(what):
    with tempfile.TemporaryDirectory() as td:
        p = os.path.join(td, 'part.img')
        with open(p, 'wb') as f:
            for b in range(F.part, nblk): f.write(C.image.get(b, bytes(512)))
        r = subprocess.run(['fsck_msdos', '-n', p], capture_output=True, text=True); o = (r.stdout + r.stderr).strip()
        good = r.returncode == 0 and 'NOT CLEAN' not in o.upper() and 'lost' not in o.lower()
        if not good: print('   ' + o.replace('\n', '\n   ')[-600:])
        check('fsck_msdos: the card is clean ' + what, good)
blank = power_on(image)
check('an empty card has no project', call('pj_last', NAME) != 0 and call('pj_next_name', NAME) == 0 and sim.read(NAME, 5) == b'INIT\0')
want = {i: rndpat(i) for i in (0, 7, 63)}; call('pj_checkpoint', 7); ck7 = want[7]; want[7] = rndpat(7, 10); sim.write(ST + 20, struct.pack('<HBB', 1285, 7, 5))
check('the first project is made, with its folders', call('pj_create', cstr('INIT'), ST, 0) == 0 and call('fat_find', cstr('R8DRUM/PROJECTS/INIT.R8D'), NAME) == 0)
n_ext = sim.rd32(syms['map'] + 8) if 'map' in syms else 0; size = struct.unpack('<I', sim.read(NAME + 4, 4))[0]; print(f'   {size} bytes in {n_ext} runs of clusters')
check('everything is saved', call('pj_flush', 7, ST, CLK) == 0 and call('pj_status') == 1); check('no card protocol errors', not C.errors); fsck('after making a project')
check('files that were there are as they were', all(C.image[b] == before[b] for b in before if b >= F.data_lba + 8 * 40 and b in C.image and before[b] != bytes(512)))
power_on(C.image); r = call('pj_last', NAME); check('after a restart: found, loaded, the same', r == 0 and sim.read(NAME, 5) == b'INIT\0' and call('pj_open', NAME, ST, 0) == 0 and all(sim.read(P + PS * i, PS) == want.get(i, blank) for i in range(64)))
check('its settings too', sim.read(ST + 20, 4) == struct.pack('<HBB', 1285, 7, 5)); check('and the checkpoint', call('pj_back', 7) == 1 and sim.read(P + PS * 7, PS) == ck7); want[7] = ck7; call('pj_flush', 7, ST, CLK)
snap = dict(C.image); meta = range(F.part, F.data_lba); want[0] = rndpat(0, 25); sim.write(ST + 22, bytes([0])); w0 = C.blocks_written; check('saving one pattern', call('pj_flush', 0, ST, CLK) == 0)
ch = [b for b in C.image if C.image[b] != snap.get(b)]; print(f'   {C.blocks_written - w0} blocks written, {len(ch)} changed'); own = set()
e = NAME; call('fat_find', cstr('R8DRUM/PROJECTS/INIT.R8D'), e); ex = syms['ext']; mp = syms['map']; n = sim.rd32(mp + 8)
for k in range(n): at, cl, cnt = struct.unpack('<3I', sim.read(ex + 12 * k, 12)); lba = F.data_lba + (cl - 2) * F.spc; own.update(range(lba, lba + cnt * F.spc))
check('only blocks of the project file changed: no FAT, no directory, no other file', ch and all(b in own for b in ch) and not any(b in meta for b in ch))
# power cuts while a pattern is being written
ok = True; lost = 0
for k in range(14):
    old = sim.read(P, PS); img0 = dict(C.image); new = rndpat(0, 30); stop = C.blocks_written + rng.randrange(0, 128); real = C.commit_block
    class Cut(Exception): pass
    def commit(c=C, real=real, stop=stop):
        if c.blocks_written >= stop: c.image[c.w_lba] = bytes(rng.getrandbits(8) for _ in range(512)); raise Cut
        real()
    C.commit_block = commit; cut = False
    try: call('pj_flush', 0, ST, CLK)
    except Cut: cut = True
    img = C.image; power_on(img); r = call('pj_last', NAME) or call('pj_open', NAME, ST, 0); got = sim.read(P, PS); ok &= r == 0 and (got == new or (cut and got == old)) and all(sim.read(P + PS * i, PS) == want.get(i, blank) for i in (7, 63, 5)); lost += got == old
    if not ok: print('   round', k, 'cut', cut, 'result', r); break
check(f'14 power cuts while saving: the pattern is whole, the old one ({lost} times) or the new one', ok and lost > 2); fsck('after the power cuts')
check('and the project goes on', call('pj_next_name', NAME) == 0 and sim.read(NAME, 4) == b'P01\0' and call('pj_create', NAME, ST, 0) == 0 and call('pj_flush', 0, ST, CLK) == 0); check('no card protocol errors', not C.errors); fsck('with two projects')
F2 = fat32img.Fat32(spc=8); F2.mkdir('R8DRUM'); F2.mkdir('R8DRUM/PROJECTS'); F2.add('R8DRUM/PROJECTS/._FACTORY.R8D', b'\0\x05\x16\x07' + bytes(4092))
F2.mkdir('R8DRUM/SAMPLES'); F2.mkdir('R8DRUM/SAMPLES/DRUMS'); F2.add('R8DRUM/SAMPLES/._DRUMS', bytes(4096)); F2.add('R8DRUM/SAMPLES/BD DEEP.WAV', bytes(64)); F2.add('R8DRUM/SAMPLES/._BD DEEP.WAV', bytes(4096))
power_on(F2.image()[0])
check("the Finder's ._FACTORY.R8D beside the projects is not one", call('pio_list', 0xC0D03000, 99) == 0 and call('pj_next_name', NAME) == 0 and sim.read(NAME, 5) == b'INIT\0')
SE = 88; n = call('sio_list', cstr(''), 0xC0D04000, 8); n = n - (1 << 32) if n >> 31 else n   # sio_ent: name[64], n83[13], size, dir
check("nor do the sample browser's lists show the ._ files beside samples and folders", n == 2 and [sim.read(0xC0D04000 + SE * i, 64).split(b'\0')[0] for i in range(2)] == [b'DRUMS', b'BD DEEP.WAV'])
print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
