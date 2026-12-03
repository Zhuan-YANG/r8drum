#!/usr/bin/env python3
"""Plays R8DRUM's demo pattern on a connected R8 and performs it like cbuild/drum/GUIDE.md says: bars 1-4 as they are, a break in
bars 5-8 (kick, closed hat and bass muted), FILL held in bars 7-8, everything back on bar 9. Only presses keys, through the Forth prompt.

    python3 tools/drumdemo.py [rounds]        one round is eight bars, 15 s; it stops four bars after the last one
    python3 tools/drumdemo.py load            replaces the pattern on the R8 with the demo (what was there is lost)"""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fs
BAR = 4 * 60 / 128; REPEAT, F1 = 39, 10
port = fs.ready(None, 10) or sys.exit('no answer over USB: is DRUM running on the R8?')
fd = fs.open_port(port); fs.read_reply(fd, 0.3)
def cmd(s):
    os.write(fd, s.encode() + b'\r'); return fs.read_reply(fd, 2, 0.02)
if sys.argv[1:] == ['load']:
    print(cmd('DM-STOP DM-STOP DM-DEMO').strip()); sys.exit()
rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1
mutes = '%d 1 KEY! 100 1 PAD! 100 3 PAD! 100 6 PAD! %d 0 KEY!' % (REPEAT, REPEAT)
ev = [(0, 'DM-PLAY', 'bar 1: groove')]
for r in range(rounds):
    b = 8 * r
    ev += [(b + 4, mutes, 'bar 5: break (REPEAT/STOP + pads 1, 3, 6)'), (b + 6, '%d 1 KEY!' % F1, 'bar 7: F1 down, the snare rolls'),
           (b + 8, '%d 0 KEY! ' % F1 + mutes, 'bar 1: F1 up, REPEAT/STOP + pads 1, 3, 6: drop')]
ev.append((8 * rounds + 4, 'DM-STOP', 'stop'))
t0 = time.time() + 0.05
try:
    for bar, c, what in ev:
        time.sleep(max(0, t0 + bar * BAR - (0.04 if bar else 0) - time.time()))     # a moment early: notes are decided half a step ahead
        cmd(c); print('%6.2f s  %s' % (time.time() - t0, what), flush=True)
except KeyboardInterrupt:
    cmd('%d 0 KEY! %d 0 KEY! DM-STOP DM-STOP' % (F1, REPEAT))
