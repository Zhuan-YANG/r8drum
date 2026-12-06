# Factory pieces

The factory content of R8DRUM (decisions D34–D38 in [DESIGN.md](../DESIGN.md)): sixteen pieces of four patterns, and each piece has a **score**. The score says what to press and when, so that the patterns become a piece of music. One project, `FACTORY`, holds them all: piece *n* uses patterns 4(*n*−1)+1 to 4*n* (piece 1 is A1–A4, piece 2 is A5–A8, and so on). Pieces 1–8 also have songs 1–8, which play their arrangement without the live moves.

```sh
./build.sh          # the tool, out/factory
./build.sh all      # and out/card (copy its R8DRUM folder onto the card), out/factory.json for the web,
                    # ../PIECES.md (the guide), the check, and a render of every piece in out/render/
out/factory render out 3     # only piece 3; "demo" renders the built-in demo, the measure of loudness
out/factory mix 3            # each track of piece 3 alone: loudness, bass, top, peak (out/mix/)
out/factory check            # what the first eight pieces show of the instrument, and whether two hands can play the scores
out/factory names            # every parameter as the files write it, with its default and range
./test.sh                    # what ../test.sh runs: the project reads back, the scores, every piece rendered twice the same,
                             # within 2 LU of the demo, the limiter at rest, no voice stolen
```

A render also writes `out/render/NN.md`: loudness, bass and top for every eight bars, so that the shape of a piece can be read.

The samples are made by `sounds.c` (D36), nothing is recorded: drums from sines, noise and square waves, the breaks and a chord played by R8DRUM's own engine. They go to `R8DRUM/SAMPLES/FACTORY/` and take slots 9 onwards. Every pattern's checkpoint is the pattern itself (D37), so on the R8, RHYTHM + F3 brings a factory pattern back while it plays.

## Writing a piece

One file per piece in `pieces/`, read in the order of their names. `#` begins a comment. Values are written as the display shows them: `CUTOF=1.2k`, `DEC=300m` (ms), `PAN=20L`, `TUNE=-5`, `TYPE=LP24`, `LEVEL=90` (0–127), most others 0–100. `@64` is a fader position (0–127), `raw:8192` a stored value. LFO SPEED with SYNC may be given in steps per cycle: `SPEED=64st`. Parameter names are the display's, without spaces (`RATC` for RAT C); where a name means two parameters, put its group before it: `LFO.FADE`, `SRC.FADE`. A sample as a lock, and a choice with spaces in its name, are written with `_` for the spaces: `SMPL=BRK_170B`, `DEST=LEV_A`.

```
piece 1 Techno                     # its number (1-16) and its style; players see "Demo 1", and the about text names the style
about One paragraph for the guide: what it is and what it shows.

pattern A1 | The groove.           # one of the piece's own four; after | what it is, for the guide
tempo 130                          # the pattern's own tempo (D35)
swing 54
master 64                          # or INF

track 1 Kick | The deep kick.     # a name for the guide; after | what the sound is for (the sound lesson needs it)
sample BD DEEP                     # a factory sample (sounds.c); "kit KICK" for a built-in one; "fm PAD" for an FM preset
len 16
set LEVEL=110 DRIVE=20             # the track's parameters; a comment here is the lesson's reason for these values
grid x...x...x...x...              # from step 1: . rest, x 100, X 127, o 70, g 40, 1-9 = 14-126; "grid 17: ..." from step 17
step 5 13 cond=1:2 prob=80 TUNE=-2 # anything that is not a step setting is a lock
step 9 n=0:90 n=3:85:+8 n=7:85:+16 # notes: pitch:velocity[:micro[:length in quarter steps]]
step 1-16/4 rep=3 span=1/2 ramp=50
step 9 cond=-                      # no condition (in a copied pattern)

fx DLY.TIME=1/8. DLY.FB=45 REV.DEC=3.5s CMP.THR=-24 CMP.KEY=T8

pattern A2 from A1 | The stab moves.   # starts as a copy of A1
track 7 Stab (64)                  # in patterns 2-4 a name marks a new part, for the guide
clearsteps

song loop                          # pieces 1-8: their song
row A1 4 2,4,5,6,7                 # pattern, times, muted tracks
row A2 4 5 src=7:A3,8:A3           # a scene (D39): tracks 7 and 8 play their lines from A3

score                              # bar[:beat[:step]] action ... | what is heard
1 mute 2,4,5,6,7 | Only the kick and the hats.
1 play
9 mute 2 | The rumble comes in.
25 ride 7 CUTOF 300 1.2k 41 | The stab opens.
41 fill 43 | ...
81 end
```

Actions: `play`, `stop`, `pattern A2` (it starts at the end of the one playing, or at once when stopped, and every track with it), `line 7 A3` (track 7 plays its line from A3, from the same boundary; the main pattern's name makes it follow again), `mute 1,3` (toggles, as REPEAT/STOP + pads does), `fill UNTIL`, `throw TRACK chorus|delay|reverb UNTIL`, `ride TRACK NAME FROM TO UNTIL` or `ride fx DLY.FB FROM TO UNTIL`, `tempo BPM`, `hit TRACK [PITCH [VELOCITY [STEPS]]]`, `keep` / `back` / `undo` (RHYTHM + F4 / F3 / F2), `song`, `clear TRACK`, `metro`, `say | text`, and `end` once, at the bar after the last one. The words of each gesture are made by the tool, so the guide, the web and the renders always agree with the panel.

## The two lessons of a piece

Every piece teaches two things (D40), and both are made from its file, so a new piece brings its lessons with it.

**Playing it** is the score: `cues` in `out/factory.json` and the table in `../PIECES.md`.

**Making its sounds** is `sound` in `out/factory.json` and the recipe table in `../PIECES.md`. For every track whose sound a pattern changes, the tool walks the panel from where the track starts to its sound. In the first pattern, a track starts as in an empty pattern (`pattern_clear` and `kit_tracks`, the `blank` of `factory.c`). In a pattern copied from another, a track starts as it is there. The walk goes:

- FUNC + SRC, if the engine changes. From SAMPLE the panel loads a preset for that track, as `switch_engine` in `ui.c` does.
- For FM, the preset on the wheel: the one the file names after a change of engine, else whichever leaves the fewest values to set.
- Then page by page (SRC 1, SRC 2, FLT, AMP, FX, LFO), the wheel's lists before the faders, every value the display shows differently.

A fader step gives the position to put it at, and the wheel's clicks after it (16 stored steps each), so that the display shows exactly what the pattern has. The steps are replayed on a copy of the track. The check fails if one cannot be done, or if the steps do not end at the sound. Steps carry the `#` comment of the line that set the value as their reason, so put values with different reasons on different lines. Locks follow as a list to read, and so do the pattern's effects.

What the check asks of the words:

- A track that starts empty, or gets a new engine, preset or sample, needs `| what it is for` on its track line.
- A part that a later pattern only changes may give its reasons in comments instead.
- The web side checks that every name, idea and reason has its Chinese.
