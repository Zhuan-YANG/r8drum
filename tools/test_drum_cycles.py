#!/usr/bin/env python3
"""Cycle cost of the drum engine (cbuild/drum/bench.c) on the C674x in sim674. Build first: cbuild/drum/build_bench.sh.
sim674 has no caches, so this is the instruction cost; samples and delay lines in DDR add cache misses on the R8."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sim674 as S
sim = S.Sim()
base, img, syms, top = S.load_elf(sim, os.path.join(HERE, '..', 'cbuild', 'drum', 'out', 'bench.out'))
class Stop(Exception): pass
n = [0]
def tr(s, pc, pk):
    n[0] += 1
    if n[0] & 255 == 0 and sim.rd32(syms['bench_done']) == 1: raise Stop
sim.trace = tr
sim.write(syms['bench_done'], bytes(4)); sim.write(syms['bench'], bytes(96))
for r in range(64): sim.R[r] = 0
try: sim.run(syms['r8_boot'], 0xcafe0000, max_cycles=400_000_000)
except Stop: pass
if sim.rd32(syms['bench_done']) != 1: print('FAIL the benchmark did not finish'); sys.exit(1)
names = ['nothing playing', '16 notes start in one block', '16 mono sample voices', '16 stereo sample voices',
         '32 sequenced notes in one block', 'one FM voice (algorithm 1)', 'one FM voice (algorithm 8)', 'reverb',
         '16 stereo, LP12: start', '16 stereo, LP12', '16 stereo, whole strip: start', '16 stereo, whole strip', '16 FM, LP12: start', '16 FM, LP12', '16 FM, whole strip: start', '16 FM, whole strip',
         '32 sequenced FM notes, whole strip', '16 FM, whole strip, all effects', '32 FM notes, whole strip, all effects']
budget = 32 * 360e6 / 44100
c = [sim.rd32(syms['bench'] + 4 * i) for i in range(19)]
for nm, v in zip(names, c): print(f'{nm:34s} {v:8d} cycles/block {v / 32:8.1f} per frame {100 * v / budget:6.1f} % of the CPU')
fails = 0
def check(nm, ok):
    global fails; print(('PASS ' if ok else 'FAIL ') + nm); fails += not ok
check('16 stereo voices stay below 40 % of the CPU', c[3] < 0.40 * budget)
check('32 notes in one block stay below 75 %', c[4] < 0.75 * budget)
check('16 voices with the whole strip stay below 65 % (the effects still have to fit)', c[11] < 0.65 * budget and c[15] < 0.65 * budget)
check('32 FM notes with the whole strip in one block stay below 100 %', c[16] < budget)
check('16 voices with everything and all effects stay below 75 %', c[17] < 0.75 * budget)
check('the reverb stays below 10 %', c[7] < 0.10 * budget)
print('FAILURES:', fails or 'none'); sys.exit(1 if fails else 0)
