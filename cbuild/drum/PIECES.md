# The factory pieces

Made by `factory/factory.c build` from `factory/pieces/`: change those, not this file.

Each piece is a pattern (later four) of the project FACTORY and a score: what to press when, and what is heard. Times are bar:beat; press a little before the bar line, as on a drum. A piece's song (FUNC + RHYTHM, PLAY) plays its arrangement without the moves. To get a pattern back as it came, hold RHYTHM and press F3; RHYTHM + F2 undoes that.

## 1. Techno

Patterns A1-A4, 130.0 BPM, 96 bars, about 2:57.

Warehouse techno at 130: a deep kick, the rumble behind it, hats that never play the same bar twice, and two short loops of five and seven steps that turn against the bar. The compressor listens to track 8, a kick nobody hears, so the rumble and the stab keep breathing when you mute the real kick in the break. Four patterns: A1 the groove, A2 the stab in chords over four bars, A3 the break with a rising noise, A4 the peak with an acid line. The stab moves to A2 on its own before the rest follows, and the metal comes back under the peak. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick | The deep kick that carries the piece, with a little drive so that it has a front even on small speakers. |
| 2 | Rumble | The same kick again, tuned down, through a low-pass and deep into the reverb: the dark rumble that breathes between the beats. |
| 3 | Hats | Short closed hats a little to the right. Soft and loud hits differ a lot, so chance and accents keep them moving. |
| 4 | Open hat | The open hat on the offbeats. It shares choke group 1 with the closed hat, so every closed hat cuts it short. |
| 5 | Metal (5 steps) | A metallic FM ping: partials that are no harmonics, thinned by a high-pass and sent into the delay. |
| 6 | Clap | The clap on two and four, with some reverb around it. |
| 7 | Stab (7 steps) | A short chord through a resonant low-pass that clicks at its start. A slow LFO on the cutoff makes each round of seven steps sound a little different. |
| 8 | Ghost kick (heard by the compressor only) | A kick nobody hears (level 0). The compressor listens to this track, so the rumble and the stab keep pumping when you mute the real kick. |

| Pattern | |
| --- | --- |
| A1 | The groove: kick, rumble, hats by chance, loops of five and seven steps, the clap. FILL takes the kick out while it is held. |
| A2 | The second groove: the stab leaves its loop of seven and moves between C minor and F minor over four bars, the metal turns in threes, the swing is a little longer. New: track 5: Metal (3 steps); track 7: Stab (64 steps): C minor, F minor, G minor |
| A3 | The break: no kick and no clap, the hats thin out, the stab rings out in long chords, and in the second round a noise rises for four bars. FILL brings the kick back, muffled, opening up beat by beat. New: track 1: Kick, filtered (only with FILL); track 5: Riser (noise, second round); track 7: Stab, long |
| A4 | The peak: an acid line in place of the metal, one bar that you open by hand; the stab of A2, brighter; a roll in the hats every fourth bar. New: track 5: Acid (16 steps) |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| A1 1 Kick | SRC1: BD DEEP · FX: DRIVE 15 |
| A1 2 Rumble | SRC1: BD DEEP, TUNE -5 · FLT: LP24, CUTOF 180, RESO 15 · AMP: DEC 300m, SUS 0, LEVEL 108 · FX: REVRB 80 |
| A1 3 Hats | SRC1: HH CLOSED · AMP: DEC 70m, SUS 0, LEVEL 104, PAN 12R, VEL 60 |
| A1 4 Open hat | SRC1: HH OPEN · AMP: DEC 200m, SUS 0, LEVEL 105, PAN 12R · FX: REVRB 20 |
| A1 5 Metal (5 steps) | FUNC + SRC: FM (it loads CLANG) · SRC1: preset OPEN HAT, ALGO 4, RAT C 1, DETUN 20, FDBK 10, LEV A 70, LEV B 45 · SRC2: A.DEC 90m, A.END 0, B.DEC 40m, B.END 0, PDEC 22m · FLT: CUTOF 900 · AMP: DEC 160m, PAN 30L · FX: DELAY 55 |
| A1 6 Clap | SRC1: CLAP · AMP: LEVEL 109 · FX: REVRB 40 |
| A1 7 Stab (7 steps) | FUNC + SRC: FM (it loads PLUCK) · FLT: LP24, CUTOF 500, RESO 35, ENV +3, F.DEC 180m · AMP: DEC 220m, REL 200m, LEVEL 96, PAN 15L · FX: DELAY 60, REVRB 40 · LFO: DEST CUTOF, WAVE TRI, SYNC ON, SPEED 8BAR, DEPTH +40 |
| A1 8 Ghost kick (heard by the compressor only) | SRC1: BD DEEP · AMP: LEVEL 0 |
| A1 effects | DLY: LO 300, HI 4.5k · REV: DEC 4.0s, SIZE 85, LO 30, HI 25 · CMP: KEY T8, THR -14, ATK 8.0m, REL 150m |
| A2 7 Stab (64 steps): C minor, F minor, G minor | From A1: FLT: CUTOF 1.1k |
| A3 1 Kick, filtered (only with FILL) | From A1: FLT: LP24, RESO 20 |
| A3 5 Riser (noise, second round) | From A1: FUNC + SRC: SAMPLE · SRC1: NOISE, MODE LOOP · SRC2: XFADE 60 · FLT: BP, CUTOF 300, RESO 45 · AMP: ATK 1.5s, DEC 20s, REL 300m, LEVEL 84, PAN C · FX: DELAY 0, REVRB 35 · LFO: DEST CUTOF, WAVE SAW, TRIG ONE, SYNC ON, SPEED 4BAR, DEPTH +85 |
| A3 7 Stab, long | From A1: FLT: CUTOF 800 · AMP: DEC 1.8s, REL 900m, LEVEL 104 · FX: DELAY 35, REVRB 75 |
| A4 5 Acid (16 steps) | From A2: SRC1: preset BASS HARD, ALGO 2, RAT A 0.5, RAT B 1, DETUN 0, LEV A 50, LEV B 35 · SRC2: A.END 40, B.END 60 · FLT: CUTOF 400, RESO 65, ENV +5, F.DEC 140m · AMP: ATK 1.0m, DEC 200m, SUS 60, REL 20m, LEVEL 84, PAN C, VEL 80 · FX: DRIVE 40, DELAY 20 |
| A4 7 Stab (64 steps): C minor, F minor, G minor | From A2: FLT: CUTOF 1.5k |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 2, 4, 5, 6 and 7, let go. | Before PLAY: only the kick and the hats will sound. |
| 1 | Press PLAY. | Kick and hats. The hats change from bar to bar: some steps play by chance, some every second or fourth bar. |
| 9 | Hold REPEAT/STOP, hit pad 2, let go. | The rumble: the same kick, lower, filtered and sent deep into the reverb, between the beats. |
| 13 | Hold REPEAT/STOP, hit pad 5, let go. | A metallic FM loop of five steps against the bar of sixteen. |
| 17 | Hold REPEAT/STOP, hit pads 4 and 6, let go. | Open hats on the offbeats and the clap: the groove is complete. |
| 25 | Hold REPEAT/STOP, hit pad 7, let go. | The stab, a loop of seven steps through the dotted delay. Its filter moves slowly by itself (an LFO over eight bars). |
| 25:2 | FUNC + pad 7, then FLT (a key under the display): fader 1 (CUTOF) from 300 to 1.2k by bar 32. | You open the stab's filter over eight bars. |
| 32:4 | FUNC + pad 7 selects track 7; hold TRACK and RHYTHM, hit pad 2: track 7 plays its line from A2, from the end of the pattern. | Only the stab changes: from bar 33 it plays its line from A2, four bars of chords on the offbeats, C minor, F minor, G minor, over the drums of A1. The pads show A2 for track 7. |
| 36:4 | Hold EFFECT and pad 6, with the delay (DLY) as the current effect; let go of the pad after it. | One clap thrown into the delay: the echo stays, the next clap is dry. |
| 40:4 | Hold RHYTHM, hit pad 2: A2 comes at the end of the pattern. | Now the whole of A2, from bar 41: the metal turns in threes, the swing gets a little longer. The stab goes on as it was, because it was A2's already. |
| 44:4 | Hold EFFECT and pad 6, with the delay (DLY) as the current effect; let go of the pad after it. | Another throw. |
| 49 | EFFECT, then DLY (a key under the display) twice for its sound: fader 1 (FB) from 45 to 80 by bar 53. | More delay feedback: the stab's echoes pile up. |
| 52:3 | Hold F1 (FILL) until bar 53. | Hold FILL for two beats: the kick drops out, the rumble and the stab keep breathing, and it lands again on the bar. |
| 53 | EFFECT, then DLY (a key under the display) twice for its sound: fader 1 (FB) from 80 to 45 by bar 56. | And back. |
| 56:4 | Hold RHYTHM, hit pad 3: A3 comes at the end of the pattern. | The break, from bar 57: the kick stops, the hats thin out, the stab rings out in long chords. The rumble still pumps, because the compressor listens to the ghost kick on track 8. In the second round a noise rises. |
| 62:4 | Hold RHYTHM, hit pad 4: A4 comes at the end of the pattern. | Ask for A4 now: it waits for the end of the break's round, at bar 65, so that your hand is free for FILL. |
| 63 | Hold F1 (FILL) until bar 65. | Hold FILL for two bars: the kick comes back, muffled at first, its low-pass opening beat by beat under the rising noise; the last beat stays empty. |
| 65 |  | The peak: everything back, and an acid line where the metal was. |
| 65:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 400 to 1.5k by bar 73. | Open the acid's filter over eight bars: the loud notes bite more. |
| 73 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 1.5k to 500 by bar 76. | And close it again. |
| 76:4 | FUNC + pad 5 selects track 5; hold TRACK and RHYTHM, hit pad 1: track 5 plays its line from A1, from the end of the pattern. | Track 5 takes its line from A1 again: the metal loop of five comes back in place of the acid, under the peak. |
| 80:4 | Hold RHYTHM, hit pad 1: A1 comes at the end of the pattern. | Back to A1 from bar 81: the stab in its loop of seven again, as open as you left it. |
| 85 | Hold REPEAT/STOP, hit pads 5 and 7, let go. | The loops leave. |
| 89 | Hold REPEAT/STOP, hit pads 2, 4 and 6, let go. | Kick and hats, as at the start. |
| 93 | Hold REPEAT/STOP, hit pad 1, let go. | Only the hats. |
| 96:4 | Press STOP. |  |

## 2. House

Patterns A5-A8, 123.0 BPM, 96 bars, about 3:07.

Deep house at 123 in C minor, with a long swing: organ chords that leave the beat free, a bass that answers them, closed and open hats that cut each other off, and a shaker; congas join it later and answer the bass. You build it up in the mixer, play the bass yourself on the pads for a while, and take it apart again. Four patterns: A5 the groove, A6 a second part in A flat and G, A7 a breakdown of four held chords, A8 the peak with the whole round of chords. Kick and bass come back into the breakdown one at a time, from other patterns. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick | A punchy kick whose tail is cut short, so that the bass has room between the kicks. |
| 2 | Clap | The clap on two and four, in a little room. |
| 3 | Closed hat | Tight closed hats a little to the left, in choke group 1 with the open hat. |
| 4 | Open hat | The open hat on the offbeats, the heart of house. The closed hat chokes it. |
| 5 | Shaker | A shaker on the right that never hits twice the same. |
| 6 | Bass | A round FM bass, plucked by a small filter envelope, between the kicks. |
| 7 | Organ | An organ from FM algorithm 8: all four operators are heard, at one, two and three times the pitch. With chorus, it plays the piece's chords. |
| 8 | Voice | A sung "ah" through a band-pass, gated so that each note lasts as long as its step says, thrown into the delay. |

| Pattern | |
| --- | --- |
| A5 | The groove: C minor 9 and F minor 9, the bass between the kicks, the voice into the delay. |
| A6 | The second part: A flat major 9 and G 7 with a flat 9, which leads back to C; the bass climbs with the chords and drops an octave between them. New: track 5: Shaker and congas; track 6: Bass (A flat, G); track 7: Organ (A flat major 9, G 7 flat 9) |
| A7 | The breakdown, four bars: no kick, no clap, no hats, no bass; the organ holds the four chords, C minor 9, F minor 9, A flat major 9, G 7, and the voice sings over them. FILL rolls the clap in the last bar. New: track 7: Organ, held (four bars); track 8: Voice, a phrase |
| A8 | The peak, four bars: the whole round of chords in the organ's rhythm, the bass through all four, and the voice once a bar. New: track 6: Bass (four bars); track 7: Organ (four bars); track 8: Voice (four bars) |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| A5 1 Kick | SRC1: BD PUNCH · AMP: DEC 450m, SUS 0, LEVEL 112 |
| A5 2 Clap | SRC1: CLAP, V>ST +10 · AMP: LEVEL 101 · FX: REVRB 30 |
| A5 3 Closed hat | SRC1: HH CLOSED · AMP: DEC 45m, SUS 0, LEVEL 108, PAN 8L, VEL 70 |
| A5 4 Open hat | SRC1: HH OPEN · AMP: DEC 190m, SUS 0, LEVEL 104, PAN 8L · FX: REVRB 8 |
| A5 5 Shaker | SRC1: SHAKER · SRC2: V>TUN +3, JITTR 10 · AMP: LEVEL 96, PAN 22R, VEL 85 |
| A5 6 Bass | FUNC + SRC: FM (it loads TOM) · SRC1: preset BASS · FLT: CUTOF 700, RESO 25, ENV +2, F.DEC 140m · AMP: LEVEL 96 |
| A5 7 Organ | FUNC + SRC: FM (it loads PLUCK) · SRC1: ALGO 8, FDBK 0, LEV A 45, LEV B 22 · SRC2: A.DEC 600m, A.END 60, B.DEC 250m, B.END 20, PDEC 22m · FLT: CUTOF 2.8k · AMP: ATK 2.0m, SUS 50, REL 160m, LEVEL 84, PAN 12R · FX: CHORS 70, DELAY 15, REVRB 25 |
| A5 8 Voice | SRC1: VOX AH, MODE GATE · FLT: BP, CUTOF 1.4k, RESO 20 · AMP: ATK 8.0m, REL 140m, LEVEL 104, PAN 15L · FX: DELAY 55, REVRB 35 |
| A5 effects | CHO: SPD 0.40, DEP 60 · DLY: TIME 1/4., FB 38, LO 250, HI 5.0k · REV: DEC 2.2s, SIZE 65, PRE 20m · CMP: THR -20, RAT 2.0, ATK 10.0m, REL 120m, UP +2 |
| A7 7 Organ, held (four bars) | From A5: FLT: CUTOF 1.6k |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 2, 3, 4, 6, 7 and 8, let go. | Before PLAY: kick and shaker only. |
| 1 | Press PLAY. | The kick, and the shaker swung, with its accent on the offbeats. |
| 9 | Hold REPEAT/STOP, hit pads 3 and 4, let go. | The hats. An open hat on every offbeat; the next closed hat cuts it off, so it never washes. |
| 13 | Hold REPEAT/STOP, hit pad 2, let go. | The clap. Soft claps start later in their sample, so they flam instead of cracking. |
| 17 | Hold REPEAT/STOP, hit pad 6, let go. | The bass, between the kicks. |
| 20:4 | TRACK (the mixer): fader 7 from 20 to 84 by bar 25. | Organ chords: in the mixer (TRACK) you bring them up over four bars, from far away. |
| 21 | Hold REPEAT/STOP, hit pad 7, let go. |  |
| 26:4 | FUNC + pad 5 selects track 5; hold TRACK and RHYTHM, hit pad 6: track 5 plays its line from A6, from the end of the pattern. | Only the shaker goes to A6, where some of its steps are congas, high and low, by sample locks: from bar 27 they answer the bass from the other side. |
| 29 | Hold REPEAT/STOP, hit pad 8, let go. | A voice, through a band-pass filter, into the delay. |
| 32:4 | Hold RHYTHM, hit pad 6: A6 comes at the end of the pattern. | The second part, from bar 33: A flat major 9, then G 7 with a flat 9, which pulls back to C. The bass climbs with the chords. |
| 39:4 | Hold RHYTHM, hit pad 5: A5 comes at the end of the pattern. | Ask for A5 again: it comes at bar 41. |
| 40:3 | FUNC + pad 6, then F2: KEYS, the pads play track 6. Hold F2 and turn the wheel to MINOR; DOWN once. | Get ready: the pads become the bass, in C minor, an octave down. |
| 41 | Hold REPEAT/STOP, hit pad 6, let go. | Now you are the bass: its pattern is muted, the pads play it. |
| 41:1:3 | Pads 1 (C -12) at 41:1:3, 1 (C -12) at 41:2:3, 1 (C -12) at 41:3:3, 3 (Eb -9) at 41:4:3. | C on every offbeat of this bar ... |
| 42:1:3 | Pads 4 (F -7) at 42:1:3, 4 (F -7) at 42:2:3, 4 (F -7) at 42:3:3, 6 (Ab -4) at 42:4:3. | ... F in the next, where the chord is F minor. |
| 43:1:3 | Pads 1 (C -12) at 43:1:3, 1 (C -12) at 43:2:3, 8 (C) at 43:3:3, 1 (C -12) at 43:3:4, 3 (Eb -9) at 43:4:3. |  |
| 44:1:3 | Pads 4 (F -7) at 44:1:3, 4 (F -7) at 44:2:3, 5 (G -5) at 44:3:3, 6 (Ab -4) at 44:4:3. |  |
| 45 | F2: the pads play the tracks again. |  |
| 45:2 | Hold REPEAT/STOP, hit pad 6, let go. | The bass pattern takes over again. |
| 47:4 | Hold RHYTHM, hit pad 7: A7 comes at the end of the pattern. | The breakdown, from bar 49: kick, clap, hats and bass have nothing to play in A7. The organ holds four chords and the voice sings a phrase over them. |
| 49 | FUNC + pad 7, then FLT (a key under the display): fader 1 (CUTOF) from 1.6k to 3.5k by bar 55. | Open the held organ slowly. |
| 56:4 | FUNC + pad 1 selects track 1; hold TRACK and RHYTHM, hit pad 5: track 1 plays its line from A5, from the end of the pattern. | Only the kick goes back to A5: from bar 57 it plays under the breakdown. |
| 60:4 | FUNC + pad 6 selects track 6; hold TRACK and RHYTHM, hit pad 8: track 6 plays its line from A8, from the end of the pattern. | And the bass of A8 comes in under the chords, four bars before the peak. |
| 64:4 | Hold RHYTHM, hit pad 8: A8 comes at the end of the pattern. | The peak, from bar 65: the organ plays the whole round of four chords in its rhythm, the bass follows, the voice once a bar. |
| 65 | EFFECT, then CHO (a key under the display) twice for its sound: fader 2 (DEP) from 60 to 100 by bar 69. | The chorus deeper: the organ swims. |
| 73 | EFFECT, then CHO (a key under the display) twice for its sound: fader 2 (DEP) from 100 to 60 by bar 76. | And back. |
| 76:4 | Hold EFFECT and pad 8, with the delay (DLY) as the current effect; let go of the pad after it. | The voice thrown into the delay. |
| 80:4 | Hold RHYTHM, hit pad 5: A5 comes at the end of the pattern. | Back to A5 for the end, from bar 81. |
| 81 | Hold REPEAT/STOP, hit pads 7 and 8, let go. | Organ and voice leave. |
| 85 | Hold REPEAT/STOP, hit pads 3 and 4, let go. | Hats leave. |
| 89 | Hold REPEAT/STOP, hit pad 6, let go. | Bass leaves. |
| 93 | Hold REPEAT/STOP, hit pads 2 and 5, let go. | Only the kick. |
| 96:4 | Press STOP. |  |

## 3. Lofi hip hop

Patterns B1-B4, 82.0 BPM, 63 bars, about 3:04.

Lofi hip hop at 82: dusty drums through fewer bits and a lower rate, a snare like crumpled paper that comes late, E-piano chords strummed one note after the other, saturated and wobbling like an old tape, and the crackle of a record that never ends. The chords go round D minor 9, G 13, C major 9, A 7. You play the melody yourself on the pads, on a vibraphone made from FM, in the major pentatonic scale, where no note is wrong. Four patterns: B1 the loop, B2 a second round of chords in F major and B3 a half-time interlude, both on tape strings, B4 the loop with a tune the R8 plays itself. At the end the vibraphone takes its empty line from B1 again: the tune stops and the melody is yours. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick | A dusty kick, crushed to fewer bits and a lower rate, then darkened: it sounds sampled from an old record. |
| 2 | Snare | A dusty snare, crushed the same way, cut shorter at its end, with a little room. |
| 3 | Hats | Soft hats, crushed like the drums. |
| 4 | Rim | A rim click on the left, crushed like the drums. |
| 5 | Bass | A soft, round bass under the chords. |
| 6 | E piano | The E-piano that plays the four chords, as if from an old, worn record. |
| 7 | Melody (yours) | A vibraphone for you to play on the pads in KEYS mode. |
| 8 | Record | The noise of a record, looped under everything: the crackle without the rumble. |

| Pattern | |
| --- | --- |
| B1 | The loop: D minor 9, G 13, C major 9, A 7; the vibraphone is left for you. |
| B2 | The second part: G minor 9, C 9, F major 9, A 7, a round in F major that comes back to D minor, on tape strings like an old Mellotron. The kick skips differently. New: track 5: Bass (G, C, F, A); track 6: Tape strings (G minor 9, C 9, F major 9, A 7) |
| B3 | The interlude, in half time: the snare only on beat three, the hats in eighths, and the tape strings rock between B flat major 9 and A 7, over a bass that holds. New: track 5: Bass, held (B flat, A); track 6: Tape strings (B flat major 9, A 7) |
| B4 | The last round, with a tune: the vibraphone plays a melody of its own over D minor 9, G 13, C major 9, A 7, and the snare has more ghosts. New: track 7: Vibraphone tune |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| B1 1 Kick | SRC1: BD DUST · FLT: CUTOF 1.8k · AMP: LEVEL 108 · FX: BITS 30, SRR 20 |
| B1 2 Snare | SRC1: SD DUST, END 70 · FLT: CUTOF 6.0k · AMP: LEVEL 106 · FX: BITS 30, SRR 20, REVRB 12 |
| B1 3 Hats | SRC1: HH DUST · FLT: CUTOF 5.5k · AMP: DEC 90m, SUS 0, LEVEL 115, PAN 10R, VEL 60 · FX: BITS 30, SRR 20 |
| B1 4 Rim | SRC1: RIM · AMP: LEVEL 110, PAN 25L · FX: BITS 30, SRR 20, REVRB 20 |
| B1 5 Bass | FUNC + SRC: FM (it loads CLANG) · SRC1: preset BASS, LEV A 14, LEV B 0 · FLT: CUTOF 400 · AMP: ATK 14m, REL 120m, LEVEL 106 |
| B1 6 E piano | FUNC + SRC: FM (it loads TOM) · SRC1: preset E PIANO · FLT: CUTOF 1.9k, RESO 10 · AMP: DEC 4.0s, SUS 35, REL 300m, LEVEL 94, PAN 8L · FX: DRIVE 25, BITS 20, SRR 30, CHORS 40, REVRB 35 · LFO: DEST PITCH, WAVE TRI, SPEED 0.4, DEPTH +1 |
| B1 7 Melody (yours) | FUNC + SRC: FM (it loads PLUCK) · SRC1: preset E PIANO, RAT A 4, RAT B 4, DETUN 6, LEV A 30, LEV B 20 · SRC2: A.DEC 70m, A.END 4, B.DEC 400m, B.END 0, PDEC 22m · FLT: CUTOF 3.2k · AMP: ATK 1.0m, REL 500m, LEVEL 104, PAN 10R · FX: BITS 15, DELAY 30, REVRB 40 · LFO: DEST LEVEL, TRIG TRIG, SPEED 4.8, DEPTH -20, FADE 400m |
| B1 8 Record | SRC1: VINYL, MODE LOOP, LOOP 30 · SRC2: XFADE 60 · FLT: HP, CUTOF 400 · AMP: LEVEL 112 |
| B1 effects | CHO: SPD 0.30, DEP 40 · DLY: TIME 1/4, MODE STEREO, FB 30, HI 3.0k · REV: DEC 1.6s, SIZE 50, HI 40 · CMP: THR -18, RAT 3.0, ATK 20m, REL 200m |
| B2 6 Tape strings (G minor 9, C 9, F major 9, A 7) | From B1: FUNC + SRC: SAMPLE · SRC1: SAW C3, MODE LOOP, TUNE +12, LOOP 20 · SRC2: XFADE 70 · FLT: CUTOF 1.5k · AMP: VCE POLY, ATK 70m, DEC 20s, REL 400m, LEVEL 76 · FX: DRIVE 15, BITS 25, SRR 35 |
| B3 5 Bass, held (B flat, A) | From B1: AMP: LEVEL 97 |
| B3 6 Tape strings (B flat major 9, A 7) | From B1: FUNC + SRC: SAMPLE · SRC1: SAW C3, MODE LOOP, TUNE +12, LOOP 20 · SRC2: XFADE 70 · FLT: CUTOF 1.5k · AMP: VCE POLY, ATK 70m, DEC 20s, REL 400m, LEVEL 76 · FX: DRIVE 15, BITS 25, SRR 35 |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 3, 4, 5 and 7, let go. | Before PLAY: only the record and the chords. |
| 1 | Press PLAY. | Crackle, and the E-piano: each chord strummed upwards, the pitch wobbling slowly. |
| 5 | Hold REPEAT/STOP, hit pads 3 and 4, let go. | Hats and rim, swung, dusty: 30 bits are gone and the rate is lower. |
| 9 | Hold REPEAT/STOP, hit pads 1, 2 and 5, let go. | Kick, the late snare, the bass. |
| 16:3 | FUNC + pad 7, then F2: KEYS, the pads play track 7. Hold F2 and turn the wheel to MAJ PENTA; UP once. | Get ready: the pads become the melody, C major pentatonic, an octave up. Hold a pad as long as the note should last. |
| 17 | Pads 5 (A +21) at 17, 4 (G +19) at 17:2:3, 3 (E +16) at 17:3, 2 (D +14) at 17:4. | Your melody, on the vibraphone. Its tremolo comes in by itself while a note rings. |
| 18 | Pads 3 (E +16) at 18, 2 (D +14) at 18:2:3, 1 (C +12) at 18:3. |  |
| 19 | Pads 2 (D +14) at 19, 3 (E +16) at 19:2, 4 (G +19) at 19:3, 5 (A +21) at 19:4:3. |  |
| 20 | Pads 6 (C +24) at 20, 5 (A +21) at 20:2:3, 4 (G +19) at 20:3. |  |
| 21 | Pads 5 (A +21) at 21, 4 (G +19) at 21:2:3, 3 (E +16) at 21:3, 2 (D +14) at 21:4. |  |
| 22 | Pads 3 (E +16) at 22, 5 (A +21) at 22:2:3, 6 (C +24) at 22:3. |  |
| 23 | Pads 7 (D +26) at 23, 6 (C +24) at 23:2, 5 (A +21) at 23:3, 4 (G +19) at 23:4:3. |  |
| 24 | Pads 5 (A +21) at 24. |  |
| 25 | F2: the pads play the tracks again. | The pads are tracks again. |
| 28 | Hold EFFECT and pad 6, with the reverb (REV) as the current effect; let go of the pad after it. | The A 7 chord thrown into the reverb ... |
| 29 | Hold REPEAT/STOP, hit pads 1, 2, 3 and 4, let go. | ... and the drums out for two bars. |
| 31 | Hold REPEAT/STOP, hit pads 1, 2, 3 and 4, let go. | Back in. |
| 32 | Hold RHYTHM, hit pad 2: B2 comes at the end of the pattern. | Ask for B2: it comes at bar 33. G minor 9, C 9, F major 9, A 7: a round in F major that turns back to D minor. The chords move from the E-piano to tape strings, like an old Mellotron: a saw, slow to start, narrow, wobbling. |
| 39 | Hold RHYTHM, hit pad 3: B3 comes at the end of the pattern. | And B3, at bar 41: the interlude in half time. The snare only on beat three; the strings rock between B flat major 9 and A 7. |
| 41:2 | FUNC + pad 6, then FLT (a key under the display): fader 1 (CUTOF) from 1.5k to 600 by bar 45. | Close the strings' filter: they go far away, as on a worn tape. |
| 45:2 | FUNC + pad 6, then FLT (a key under the display): fader 1 (CUTOF) from 600 to 1.5k by bar 48. | And open it again. |
| 48:4 | Hold RHYTHM, hit pad 4: B4 comes at the end of the pattern. | The last round, from bar 49: the loop of the beginning, the E-piano again, and the vibraphone plays a tune of its own. |
| 56:4 | FUNC + pad 7 selects track 7; hold TRACK and RHYTHM, hit pad 1: track 7 plays its line from B1, from the end of the pattern. | Track 7 takes its line from B1 again, where it is empty: the tune stops, the vibraphone is yours again. |
| 57 | Hold REPEAT/STOP, hit pads 1, 2 and 5, let go. | Kick, snare and bass leave. |
| 61 | Hold REPEAT/STOP, hit pads 3, 4 and 6, let go. | Only the record. |
| 63:4 | Press STOP. |  |

## 4. Trap

Patterns B5-B8, 140.0 BPM, 72 bars, about 2:03.

Trap at 140, felt at half the speed: the snare on beat three, an 808 bass that slides between its notes and is cut off by the kick, and hi-hats that stutter in rolls of two, three, six and eight, faster and slower, higher and lower. Over it a bell melody in C minor and a low choir. You play the 808 yourself for four bars, and FILL turns the hats and the claps into a roll. Four patterns: B5 the beat, B6 a second part in F minor and G with hats in triplets, B7 the break, B8 the peak. Under the peak the hats borrow B6's triplet flow for four bars. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick | A punchy kick in choke group 2 with the 808: when it hits, the 808's tail stops, so the two never blur. |
| 2 | 808 | An 808 from the FM KICK preset: a long tail, a drop of pitch at its start, and drive so that small speakers can carry it. The kick chokes it. |
| 3 | Clap | A loud clap, a semitone down, with reverb. |
| 4 | Hats | A hat with a body, so that the rolls cut through: short, almost in the middle, in choke group 1 with the open hat. |
| 5 | Open hat | The open hat. The closed hat cuts it short (choke group 1). |
| 6 | Bell | An FM bell that plays the tune, into the delay and the reverb. |
| 7 | Choir | A sung "oo" held as chords: gated, slow to come and to go, behind a low-pass, with reverb and chorus. |
| 8 | Roll (only with FILL) | A rim that plays only while you hold FILL: the roll into the next part. |

| Pattern | |
| --- | --- |
| B5 | The beat: C minor and A flat, the bell, the 808 sliding, hats in rolls. |
| B6 | The second part: F minor and G major, the darker turn of C minor; the 808 follows, the bell answers, the kick skips elsewhere and the hats flow in triplets. New: track 2: 808 (F, G); track 4: Hats in triplets; track 6: Bell (F minor, G); track 7: Choir (F minor, G major) |
| B7 | The break: no kick, no hats; the bell slower and further away, the choir alone, and at the end the 808 falls an octave into the drop. FILL brings the clap and the rim roll. New: track 6: Bell, slower |
| B8 | The peak: the bell doubled an octave up, more rolls in the hats, an extra kick and more slides in the 808. New: track 2: 808 (more slides); track 6: Bell, doubled |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| B5 1 Kick | SRC1: BD PUNCH · AMP: DEC 300m, SUS 0, LEVEL 114 · FX: CHOKE 2 |
| B5 2 808 | FUNC + SRC: FM (it loads SNARE) · SRC1: preset KICK · SRC2: A.DEC 40m, PENV +12, PDEC 35m · FLT: LP24, CUTOF 1.8k · AMP: DEC 1.4s, REL 80m, LEVEL 112 · FX: CHOKE 2, DRIVE 40 |
| B5 3 Clap | SRC1: CLAP, TUNE -1 · AMP: LEVEL 118 · FX: REVRB 40 |
| B5 4 Hats | SRC1: HH TIGHT · AMP: DEC 70m, SUS 0, LEVEL 106, PAN 3R, VEL 45 |
| B5 5 Open hat | SRC1: HH OPEN · AMP: DEC 300m, SUS 0, LEVEL 104, PAN 6R · FX: CHOKE 1 |
| B5 6 Bell | FUNC + SRC: FM (it loads TOM) · SRC1: preset BELL · AMP: DEC 900m, LEVEL 84, PAN 15L · FX: DELAY 40, REVRB 30 |
| B5 7 Choir | SRC1: VOX OO, MODE GATE, FADE 5 · FLT: CUTOF 2.4k · AMP: VCE POLY, ATK 350m, REL 600m, LEVEL 84, PAN 10R · FX: CHORS 30, REVRB 60 |
| B5 8 Roll (only with FILL) | SRC1: RIM · AMP: LEVEL 100, PAN 20L · FX: REVRB 20 |
| B5 effects | CHO: SPD 0.25 · DLY: TIME 1/4T, FB 40, HI 4.0k · REV: DEC 2.6s, SIZE 75 · CMP: THR -16, RAT 3.0, ATK 5.0m, REL 150m |
| B7 6 Bell, slower | From B5: FX: DELAY 55, REVRB 60 |
| B7 7 Choir | From B5: AMP: LEVEL 94 |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 3, 4, 5 and 8, let go. | Before PLAY: only the bell and the choir. |
| 1 | Press PLAY. | The bell melody and a low choir: C minor, A flat. |
| 9 | Hold REPEAT/STOP, hit pad 4, let go. | The hats, stuttering: every roll is one step with a repeat. |
| 13 | Hold REPEAT/STOP, hit pad 3, let go. | The clap, on beat three: the beat feels half as fast as the tempo. |
| 17 | Hold REPEAT/STOP, hit pads 1, 2 and 5, let go. | Kick and 808. The 808 slides into some of its notes, and the kick cuts its tail. |
| 23:2 | Hold RHYTHM, hit pad 6: B6 comes at the end of the pattern. | Ask for B6 now; it comes at bar 25, after the FILL. |
| 23:4 | Hold F1 (FILL) until bar 25. | FILL: the claps double, a rim roll comes in. |
| 25 |  | B6: F minor and G major. The 808 follows, the bell answers, the kick skips elsewhere, and the hats flow in triplets. |
| 27:4 | Hold F1 (FILL) until bar 29. | Again. |
| 31:4 | Hold RHYTHM, hit pad 5: B5 comes at the end of the pattern. | Back to B5 at bar 33. |
| 32:3 | FUNC + pad 2, then F2: KEYS, the pads play track 2. Hold F2 and turn the wheel to MINOR. | Get ready: the pads become the 808, C minor. Pad 1 is C. |
| 32:4 | Hold REPEAT/STOP, hit pad 2, let go. | Mute the 808 pattern: from the next bar the 808 is yours for four bars. |
| 33 | Pads 1 (C) at 33, 1 (C) at 33:2:3, 1 (C) at 33:3:3, 3 (Eb +3) at 33:4:3. |  |
| 34 | Pads 6 (Ab +8) at 34, 6 (Ab +8) at 34:2:3, 7 (Bb +10) at 34:3:3. |  |
| 35 | Pads 1 (C) at 35, 1 (C) at 35:2:3, 1 (C) at 35:3:3, 3 (Eb +3) at 35:4, 4 (F +5) at 35:4:3. |  |
| 36 | Pads 6 (Ab +8) at 36, 5 (G +7) at 36:2, 4 (F +5) at 36:3, 3 (Eb +3) at 36:4. |  |
| 37 | F2: the pads play the tracks again. |  |
| 37:2 | Hold REPEAT/STOP, hit pad 2, let go. | The 808 pattern back. |
| 40:2 | Hold RHYTHM, hit pad 7: B7 comes at the end of the pattern. | The break, from bar 41: no kick, no hats, the bell slower and further away, the choir alone. |
| 43:2 | Hold RHYTHM, hit pad 8: B8 comes at the end of the pattern. | Ask for the peak now: it comes at bar 45 ... |
| 43:4 | Hold F1 (FILL) until bar 45. | ... and FILL rolls into it, while the 808 falls an octave. |
| 45 |  | B8, the peak: the bell doubled an octave up, more rolls, an extra kick, more slides. |
| 52:4 | FUNC + pad 4 selects track 4; hold TRACK and RHYTHM, hit pad 6: track 4 plays its line from B6, from the end of the pattern. | Only the hats change: from bar 53 they play their line from B6, the triplet flow, under the peak. |
| 56:4 | FUNC + pad 4 selects track 4; hold TRACK and RHYTHM, hit pad 8: track 4 plays its line from B8, from the end of the pattern. | And back to the peak's own hats at bar 57. |
| 59:2 | Hold RHYTHM, hit pad 5: B5 comes at the end of the pattern. | Ask for B5: it comes at bar 61, after the FILL. |
| 59:4 | Hold F1 (FILL) until bar 61. | FILL. |
| 65 | Hold REPEAT/STOP, hit pads 6 and 7, let go. | Bell and choir leave. |
| 69 | Hold REPEAT/STOP, hit pads 3, 4 and 5, let go. | Only kick and 808. |
| 72:4 | Press STOP. |  |

## 5. Dubstep

Patterns C1-C4, 140.0 BPM, 71 bars, about 2:01.

Dubstep at 140, half time: the snare on beat three with a long, late reverb, a sub bass alone at the bottom, and a wobble bass whose FM gets brighter and darker with an LFO that starts again with every note, at a speed locked step by step, through drive and fewer bits. In the break, a click only you hear in the headphones keeps the time; a stop and a PLAY make the silence before the drop. Four patterns: C1 the first drop, C3 the break, C4 the build, C2 the second drop. One melody holds them together: the lead sings it in the intro (a line from C3) and in the break, and in the second drop the wobble plays it too, two octaves down. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick | A deep kick with a long tail and a little drive. |
| 2 | Sub (line out only) | A sine an octave down, one voice, held: the sub under the wobble. Nothing else in the piece goes so low, and it goes to the line out only. |
| 3 | Snare | A fat snare on beat three (half time) with a long reverb. |
| 4 | Hats | Short hats on the right that keep the double time over the half-time beat. |
| 5 | Wobble | The wobble: a growling FM bass. Its LFO moves the modulator's level, so the sound itself gets brighter and darker, and the drive and fewer bits after it make it nasty. |
| 6 | Pad | A soft pad behind everything, darkened and in the reverb. |
| 7 | Crash | A crash for the drop. |
| 8 | Click (headphones only) | A woodblock that only you hear, in the headphones: it keeps the time through the silence before the drop. |

| Pattern | |
| --- | --- |
| C1 | The first drop: F minor and D flat, the wobble with its LFO speed locked step by step, the sub alone at the bottom. |
| C2 | The second drop: the wobble plays the lead's melody two octaves down, in triplets and swoops, and the lead sings it above; the sub holds F and D flat, the kick and the hats move. New: track 2: Sub (F, D flat); track 5: Wobble, the melody's riff; track 7: Lead (the melody, over the drop) |
| C3 | The break: no kick and no wobble; the sub holds F and D flat, a lead sings over the pad, the snare is far away in the reverb. FILL still rolls the snare. New: track 7: Lead (over the pad) |
| C4 | The build, two bars: the kick on every beat, the snare rolling faster and higher without FILL, and the wobble on one note whose LFO speeds up. New: track 5: Wobble, speeding up |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| C1 1 Kick | SRC1: BD DEEP · AMP: DEC 500m, SUS 0, LEVEL 106 · FX: DRIVE 10 |
| C1 2 Sub (line out only) | FUNC + SRC: FM (it loads SNARE) · SRC1: preset KICK, RAT C 0.5, LEV A 0 · SRC2: A.DEC 112m, B.DEC 112m, PENV 0, PDEC 22m · AMP: ATK 3.0m, DEC 2.8s, SUS 100, REL 40m, LEVEL 74 · FX: ROUTE MAIN, DRIVE 0 |
| C1 3 Snare | SRC1: SD FAT · AMP: DEC 600m, SUS 0, LEVEL 104 · FX: REVRB 45 |
| C1 4 Hats | SRC1: HH CLOSED · AMP: DEC 70m, SUS 0, LEVEL 100, PAN 10R, VEL 60 |
| C1 5 Wobble | FUNC + SRC: FM (it loads CLANG) · SRC1: preset BASS, ALGO 3, RAT A 0.5, DETUN 22, FDBK 70, LEV A 45, LEV B 60 · SRC2: A.DEC 112m, A.END 100, B.DEC 112m, B.END 90, PDEC 22m · FLT: CUTOF 5.5k, RESO 15 · AMP: ATK 2.0m, DEC 2.8s, SUS 100, REL 30m, LEVEL 75 · FX: DRIVE 50, BITS 8, CHORS 60, DELAY 8, REVRB 18 · LFO: DEST LEV A, WAVE TRI, TRIG TRIG, SYNC ON, SPEED 1/4, DEPTH +62 |
| C1 6 Pad | FUNC + SRC: FM (it loads TOM) · SRC1: preset PAD · FLT: CUTOF 1.4k · AMP: LEVEL 58 · FX: CHORS 40, REVRB 50 |
| C1 7 Crash | SRC1: CRASH · AMP: LEVEL 92, PAN 15L · FX: REVRB 30 |
| C1 8 Click (headphones only) | SRC1: WOOD · AMP: LEVEL 110 · FX: ROUTE PHONE |
| C1 effects | CHO: SPD 0.20 · DLY: FB 40 · REV: DEC 3.8s, SIZE 85, PRE 70m, LO 150, HI 45 · CMP: KEY T1, THR -14, ATK 3.0m, REL 120m |
| C2 2 Sub (F, D flat) | From C1: AMP: LEVEL 70 |
| C2 5 Wobble, the melody's riff | From C1: FLT: CUTOF 3.5k · AMP: LEVEL 70 |
| C2 7 Lead (the melody, over the drop) | From C1: FUNC + SRC: FM (it loads PLUCK) · SRC1: preset BELL, ALGO 7, RAT A 3, RAT B 1, DETUN 10, FDBK 20, LEV A 30, LEV B 20 · SRC2: A.DEC 300m, A.END 10, B.DEC 1.2s, B.END 40 · FLT: CUTOF 3.5k · AMP: ATK 4.0m, DEC 1.4s, SUS 20, REL 500m, PAN 8R · FX: CHORS 30, DELAY 50, REVRB 45 · LFO: DEST PITCH, TRIG TRIG, SPEED 5.0, DEPTH +1, FADE 300m |
| C3 6 Pad | From C1: AMP: LEVEL 68 |
| C3 7 Lead (over the pad) | From C1: FUNC + SRC: FM (it loads PLUCK) · SRC1: preset BELL, ALGO 7, RAT A 3, RAT B 1, DETUN 10, FDBK 20, LEV A 30, LEV B 20 · SRC2: A.DEC 300m, A.END 10, B.DEC 1.2s, B.END 40 · FLT: CUTOF 3.5k · AMP: ATK 4.0m, DEC 1.4s, SUS 20, REL 500m, LEVEL 86, PAN 8R · FX: CHORS 30, DELAY 50, REVRB 45 · LFO: DEST PITCH, TRIG TRIG, SPEED 5.0, DEPTH +1, FADE 300m |
| C4 5 Wobble, speeding up | From C1: AMP: LEVEL 72 |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | FUNC + pad 7 selects track 7; hold TRACK and RHYTHM, hit pad 3: track 7 plays its line from C3, at once (it is stopped). | Before PLAY: track 7 takes its line from C3, the lead. It is there at once, because nothing plays yet. |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 3, 4, 5, 7 and 8, let go. | Mute all but the pad. The click on track 8 is muted too. |
| 1 | Press PLAY. | F minor, D flat: a dark pad. |
| 5 | Hold REPEAT/STOP, hit pads 4 and 7, let go. | Hats, sparse, and the lead: the melody of the piece, over the pad. |
| 9 | Hold REPEAT/STOP, hit pad 3, let go. | The snare on beat three: half time. Its reverb starts 70 ms late, so the hit stays dry and the room comes after. |
| 13 | Hold REPEAT/STOP, hit pad 1, let go. | The kick. |
| 15:2 | FUNC + pad 7 selects track 7; hold TRACK and RHYTHM, hit pad 1: track 7 plays its line from C1, from the end of the pattern. | Track 7 goes back to C1, where it is a crash: a track that changes its line starts counting its rounds again, so the crash plays on the drop. |
| 15:4 | Hold F1 (FILL) until bar 17. | FILL: the snare rolls, faster and higher, to the drop. |
| 17 | Hold REPEAT/STOP, hit pads 2 and 5, let go. | The drop, with the crash. The sub alone below 60 Hz; the wobble above it, wide through the chorus. Each note starts the LFO again, and each step has its own LFO speed: it opens and closes the FM, so the sound itself gets brighter and darker. |
| 25 | FUNC + pad 5, then FLT (a key under the display): fader 2 (RESO) from 15 to 55 by bar 32. | More resonance: the wobble growls. |
| 32:4 | Hold RHYTHM, hit pad 3: C3 comes at the end of the pattern. | The break, from bar 33: no kick, no wobble. The sub holds, the snare is far away, and the lead sings its melody again over the pad. |
| 33 | Hold REPEAT/STOP, hit pad 8, let go. | The click on track 8: on every beat, in your headphones only (track 8 goes to PHONES, the audience does not hear it). |
| 40:4 | Hold RHYTHM, hit pad 4: C4 comes at the end of the pattern. | The build, from bar 41: the kick on every beat, the snare rolls by itself, and the wobble's LFO gets faster and faster. |
| 44:4 | Press STOP. | STOP on the last beat: silence. |
| 44:4:2 | Hold RHYTHM, hit pad 2: C2 is there at once (it is stopped). | While it is stopped, choose the second drop: it is there at once ... |
| 45 | Press PLAY. | ... and PLAY on the one: the wobble plays the lead's melody two octaves down, in triplets and swoops, and the lead sings it above. |
| 45:2 | Hold REPEAT/STOP, hit pad 8, let go. | The click off. |
| 49 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 3.5k to 10k by bar 52. | Open the wobble's filter: brighter, nastier. |
| 52:4 | FUNC + pad 5 selects track 5; hold TRACK and RHYTHM, hit pad 1: track 5 plays its line from C1, from the end of the pattern. | Only the wobble goes back to C1: from bar 53 the first riff plays under the melody, over the drums and sub of the second drop. |
| 56:4 | FUNC + pad 5 selects track 5; hold TRACK and RHYTHM, hit pad 2: track 5 plays its line from C2, from the end of the pattern. | And the melody's riff again, at bar 57, as open as you left it. |
| 61 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 10k to 3.5k by bar 64. | Close it. |
| 64:4 | Hold RHYTHM, hit pad 3: C3 comes at the end of the pattern. | The lead and the pad, from bar 65, to the end. |
| 69 | Hold REPEAT/STOP, hit pads 3, 4 and 7, let go. | Only the pad and the sub. |
| 71:4 | Press STOP. |  |

## 6. Drum & bass

Patterns C5-C8, 174.0 BPM, 99 bars, about 2:16.

Drum and bass at 174 in E minor: a two-bar break of our own, cut into four pieces that are started again on time, with the second bar taken from another break and a snare played backwards into the next one. Under it a Reese bass that rolls through E minor, two detuned voices that beat against each other, and a pad whose filter opens once with every chord. The break is tuned up 40 cents so that a break played at 170 fits 174, and its room is made narrower, so that the sides belong to the pad and the echoes. A gentle low-pass takes off the air above its hats and the ride's: they stay crisp without hissing. Four patterns: C5 the roller, C6 a second part in A minor and B 7 with a new edit of the break, C7 half time, C8 the last drop. The breaks change on their own: C6's edit under C5's bass, C5's under the last drop. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Break | A break built by R8DRUM from its own hits, tuned up 40 cents so that a break made at 170 fits 174, and spread wide. |
| 2 | Kick | A punchy, short kick under the break, so that its downbeats hit harder. |
| 3 | Snare | A tight snare a semitone up, doubling the break's backbeat. |
| 4 | Ride | A ride on the left, the shimmer over the break. |
| 5 | Reese | The Reese bass: two detuned voices that beat against each other, through a low-pass that an LFO moves slowly over two bars. |
| 6 | Pad | A dark pad whose filter opens once per chord. |
| 7 | Pluck | A short synth pluck for the melody, into the delay. |
| 8 | Sub | A sine an octave down under the Reese: the Reese is all motion, the sub all weight. |

| Pattern | |
| --- | --- |
| C5 | The roller: the break cut in four, the Reese through E minor, the pad opening with every chord. |
| C6 | The second part: A minor 9 for two bars, then B 7, which pulls back to E. The Reese climbs through both, the pluck answers, and the break is cut in a new order, with a piece of the other break and a stutter. New: track 1: Break, a new edit; track 5: Reese (A minor, B 7); track 6: Pad (A minor 9, B 7); track 7: Pluck (four bars); track 8: Sub (A minor, B 7) |
| C7 | Half time: the break at half speed, an octave lower, the kick on one, the snare on three, and the Reese holding E and C under the pad. New: track 1: Break at half speed; track 5: Reese, held; track 8: Sub, held |
| C8 | The last drop: the break with more cuts and a backwards snare in every bar, the Reese's filter moving twice as fast, the pluck an octave up. New: track 1: Break, the last edit; track 7: Pluck, an octave up |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| C5 1 Break | SRC1: BRK 170A, TUNE +0.40 · SRC2: WIDTH 55 · FLT: CUTOF 12k · AMP: LEVEL 114 |
| C5 2 Kick | SRC1: BD PUNCH · AMP: DEC 250m, SUS 0, LEVEL 104 |
| C5 3 Snare | SRC1: SD TIGHT, TUNE +1 · AMP: LEVEL 104 · FX: REVRB 25 |
| C5 4 Ride | SRC1: RIDE · FLT: CUTOF 6.5k · AMP: DEC 600m, SUS 0, LEVEL 100, PAN 25L, VEL 60 |
| C5 5 Reese | FUNC + SRC: FM (it loads CLANG) · SRC1: preset BASS HARD, ALGO 7, RAT A 0.5, DETUN 35, LEV A 55, LEV B 80 · SRC2: A.DEC 112m, A.END 90, B.DEC 112m, B.END 100, PDEC 22m · FLT: CUTOF 500, RESO 25 · AMP: ATK 5.0m, DEC 2.8s, SUS 100, LEVEL 90 · FX: DRIVE 30, CHORS 35 · LFO: DEST CUTOF, SYNC ON, SPEED 2BAR, DEPTH +25 |
| C5 6 Pad | FUNC + SRC: FM (it loads TOM) · SRC1: preset PAD · FLT: CUTOF 600 · AMP: LEVEL 74, PAN 10R · FX: DELAY 15, REVRB 45 · LFO: DEST CUTOF, WAVE SAW, TRIG ONE, SYNC ON, SPEED 2BAR, DEPTH +45 |
| C5 7 Pluck | FUNC + SRC: FM (it loads PLUCK) · SRC1: RAT A 1, RAT B 2, DETUN 4, FDBK 0, LEV A 45, LEV B 18 · SRC2: A.DEC 220m, A.END 15, B.DEC 60m, PDEC 22m · FLT: LP24, CUTOF 1.2k, RESO 25, ENV +4, F.DEC 160m · AMP: ATK 1.0m, DEC 420m, LEVEL 104, PAN 15L · FX: DELAY 45, REVRB 20 |
| C5 8 Sub | FUNC + SRC: FM (it loads BELL) · SRC1: preset KICK, RAT C 0.5, LEV A 0 · SRC2: A.DEC 112m, B.DEC 112m, PENV 0, PDEC 22m · AMP: ATK 3.0m, DEC 2.8s, SUS 100, REL 40m, LEVEL 80 · FX: DRIVE 0 |
| C5 effects | CHO: SPD 0.35, DEP 55 · DLY: WID 100, HI 5.0k · REV: DEC 2.8s, SIZE 80 · CMP: THR -16, RAT 3.0, ATK 5.0m, REL 100m |
| C7 1 Break at half speed | From C5: FLT: HP, CUTOF 150 |
| C8 5 Reese | From C5: LFO: SPEED 1BAR, DEPTH +35 |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 3, 4, 5, 7 and 8, let go. | Before PLAY: only the pad. |
| 1 | Press PLAY. | E minor 9, C major 9. With every chord an LFO that runs once opens the filter, over two bars. |
| 9 | Hold REPEAT/STOP, hit pads 4 and 7, let go. | Ride, and a pluck melody through the ping-pong delay. |
| 17 | Hold REPEAT/STOP, hit pad 1, let go. | The break: two bars of drums cut into four pieces, each started again on time. The third piece is from the other break. |
| 25 | Hold REPEAT/STOP, hit pads 2 and 3, let go. | A kick and a snare under the break: harder. |
| 31:4 | Hold EFFECT and pad 7, with the delay (DLY) as the current effect; let go of the pad after it. | Throw the pluck into the delay. |
| 33 | Hold REPEAT/STOP, hit pads 5 and 8, let go. | The Reese and the sub. Two detuned voices beat against each other; the chorus widens them. |
| 40:4 | FUNC + pad 1 selects track 1; hold TRACK and RHYTHM, hit pad 6: track 1 plays its line from C6, from the end of the pattern. | Only the break changes: from bar 41 it plays the edit of C6, a new order with a stutter, under the same bass. |
| 41:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 500 to 1.6k by bar 47. | Open the Reese. |
| 48:4 | Hold RHYTHM, hit pad 6: C6 comes at the end of the pattern. | The second part, from bar 49: A minor 9, then B 7, which pulls back to E. The Reese climbs, the pluck answers. |
| 49:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 500 to 1.3k by bar 55. | Open this Reese too. |
| 56:4 | Hold EFFECT and pad 7, with the delay (DLY) as the current effect; let go of the pad after it. | A throw. |
| 57:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 1.3k to 500 by bar 63. | And close it. |
| 64:4 | Hold RHYTHM, hit pad 7: C7 comes at the end of the pattern. | Half time, from bar 65: the break at half speed and an octave lower, the snare on three, the Reese holding E and C. |
| 72:4 | Hold RHYTHM, hit pad 8: C8 comes at the end of the pattern. | The last drop, from bar 73: more cuts, a backwards snare in every bar, the Reese's filter moving twice as fast, the pluck an octave up. |
| 77 | EFFECT, then DLY (a key under the display) twice for its sound: fader 1 (FB) from 45 to 80 by bar 81. | The echoes pile up. |
| 80:4 | FUNC + pad 1 selects track 1; hold TRACK and RHYTHM, hit pad 5: track 1 plays its line from C5, from the end of the pattern. | The first break comes back under the last drop. |
| 81 | EFFECT, then DLY (a key under the display) twice for its sound: fader 1 (FB) from 80 to 45 by bar 85. | And the echoes settle. |
| 88:4 | Hold RHYTHM, hit pad 5: C5 comes at the end of the pattern. | Back to the roller for the end, from bar 89. |
| 89 | Hold REPEAT/STOP, hit pads 5 and 8, let go. | Reese and sub out. |
| 93 | Hold REPEAT/STOP, hit pads 1, 2 and 3, let go. | The drums out. |
| 97 | Hold REPEAT/STOP, hit pads 4 and 7, let go. | The pad alone. |
| 99:4 | Press STOP. |  |

## 7. IDM

Patterns D1-D4, 100.0 BPM, 87 bars, about 3:28.

Cold IDM at 100 in D minor: loops of 13, 11, 7, 5, 9 and 3 steps over two lines of 64, and a master length of INF, so that they never line up again. Steps decide by chance whether they play, and others follow those decisions, on their own track or on the track before. Flams of four notes, glitches that fall away in half a step, samples played backwards, a notch filter that lands somewhere else with every note. Everything is kept cold and far apart: a struck pipe instead of a melody, clicks of noise, a bass that is almost a sine and holds each note for two bars, the E-piano dark and far away in a large, dull room. You keep a checkpoint, break the pattern on purpose, and bring it back. Four patterns: D1 and D2 are two states of the same machine, D3 almost nothing but the street, D4 the drums at their densest with only the bass under them. D1 turns into D2 one track at a time: the bass, the keys, the hats, the kick, the snare. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Kick (13) | A driven kick with a knock of pitch, on a loop of 13 steps. |
| 2 | Snare (11) | A crunchy snare on a loop of 11, in a long room. |
| 3 | Hats (7) | Thin, short hats on a loop of seven, each starting a little elsewhere in the sample. |
| 4 | Glitch (5) | A glitch through a notch filter that jumps to a random place on every note. |
| 5 | Pipe (9) | A struck metal pipe that rings in the room, on a loop of nine. |
| 6 | Bass (64) | A low, almost pure bass that holds one note for two bars: cold, not cute. |
| 7 | Keys (64) | A minor-seventh chord of the E-piano, far away in the reverb; some chords play backwards. |
| 8 | Clicks (3) | Tiny clicks of filtered noise on the left, on a loop of three. |

| Pattern | |
| --- | --- |
| D1 | The first state: loops of 13, 11, 7, 5, 9 and 3 steps over two lines of 64; D minor 7 and B flat minor 7. |
| D2 | The second state: the short loops get new lengths, 10, 9, 6, 7, 11 and 4, and the harmony moves: the bass to B flat and F, the keys A minor 7 over B flat, a B flat major 7 with a sharp eleventh, and C minor 7 over F. New: track 1: Kick (10); track 2: Snare (9); track 3: Hats (6); track 4: Glitch (7); track 5: Pipe (11); track 6: Bass (64): B flat, then F; track 7: Keys (64): over B flat, over F; track 8: Clicks (4) |
| D3 | Almost nothing: the kick and the snare stop, a few hats by chance, the bass holds B flat and F, the keys only swell in backwards, far away, and under them the street hums. New: track 6: Bass, held; track 7: Keys, backwards; track 8: The street (noise) |
| D4 | The drums at their densest: D1's loops with ratchets and flams on every drum and the glitch on every step it has, the clicks on every step; nothing above them, only the bass under them. |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| D1 1 Kick (13) | SRC1: BD BREAK, PENV +5, PDEC 25m · AMP: LEVEL 105 · FX: DRIVE 40 |
| D1 2 Snare (11) | SRC1: SD TIGHT, TUNE -1 · FLT: CUTOF 8.0k · AMP: LEVEL 105, PAN 6L · FX: DRIVE 35, REVRB 40 |
| D1 3 Hats (7) | SRC1: HH CLOSED · SRC2: JITTR 35 · FLT: HP, CUTOF 3.0k · AMP: DEC 45m, SUS 0, LEVEL 116, PAN 18R, VEL 50 |
| D1 4 Glitch (5) | SRC1: GLITCH · FLT: NOTCH, CUTOF 1.5k, RESO 60 · AMP: LEVEL 104, PAN 20L · FX: DELAY 25 · LFO: DEST CUTOF, WAVE RND, TRIG HOLD, DEPTH +60 |
| D1 5 Pipe (9) | FUNC + SRC: FM (it loads CLANG) · SRC1: ALGO 4, RAT A 1.41, RAT B 2.76, DETUN 12, FDBK 15, LEV B 35 · SRC2: A.DEC 300m, A.END 10, B.DEC 80m, PDEC 22m · FLT: HP, CUTOF 500 · AMP: DEC 450m, REL 200m, LEVEL 100, PAN 25R · FX: DELAY 35, REVRB 55 |
| D1 6 Bass (64) | FUNC + SRC: FM (it loads TOM) · SRC1: RAT B 1, LEV A 16, LEV B 0 · SRC2: A.DEC 400m, A.END 20, B.DEC 112m, PENV 0, PDEC 22m · FLT: LP24, CUTOF 350 · AMP: ATK 8.0m, DEC 1000m, SUS 100, REL 250m, LEVEL 84 · FX: DRIVE 12 |
| D1 7 Keys (64) | SRC1: EP CHORD · FLT: CUTOF 1.1k · AMP: VCE POLY, LEVEL 118 · FX: BITS 15, DELAY 12, REVRB 70 |
| D1 8 Clicks (3) | SRC1: NOISE · FLT: BP, CUTOF 5.0k, RESO 20 · AMP: DEC 18m, SUS 0, LEVEL 127, PAN 30L |
| D1 effects | DLY: TIME 1/16., FB 50, LO 400, HI 4.0k, REV 30 · REV: DEC 5.0s, SIZE 90, PRE 30m, MOD 10, LO 300, HI 35 · CMP: THR -16, RAT 3.0, ATK 5.0m, REL 150m |
| D3 6 Bass, held | From D2: FLT: CUTOF 280 · AMP: LEVEL 80 |
| D3 7 Keys, backwards | From D2: FLT: CUTOF 900 · FX: REVRB 85 |
| D3 8 The street (noise) | From D2: SRC1: MODE LOOP · SRC2: XFADE 60 · FLT: LP24, CUTOF 350, RESO 10 · AMP: ATK 2.0s, DEC 20s, SUS 100, REL 1.5s, LEVEL 112, PAN C · FX: REVRB 30 · LFO: DEST CUTOF, SYNC ON, SPEED 4BAR, DEPTH +30 |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | FUNC + TEMPO: the metronome. | Before PLAY: the metronome, in your headphones only (METRONOME switch at PHONES ONLY). With INF nothing comes back to step 1; the click tells you where the bar is. |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 6, 7 and 8, let go. | Mute all but the hats (7 steps), the glitch (5) and the pipe (9). |
| 1 | Press PLAY. | Three loops that turn against each other. The pipe sounds when the glitch's chance step before it played, and a tritone lower when it did not. |
| 5 | Hold REPEAT/STOP, hit pad 1, let go. | The kick, 13 steps. Its last hit comes only when the one before it came. |
| 9 | Hold REPEAT/STOP, hit pad 2, let go. | The snare, 11 steps: if one ghost plays, the next is the one after it, else the one before. And a glitch that falls away. |
| 9:2 | FUNC + TEMPO: the metronome. | The metronome off. |
| 13 | Hold REPEAT/STOP, hit pads 6 and 7, let go. | Bass and keys: D minor 7, B flat minor 7, each swelling in backwards and ringing out forwards, dark and far away. The bass is almost a sine and holds each root for two bars. |
| 21 | Hold REPEAT/STOP, hit pad 8, let go. | Clicks of noise, three steps. |
| 24:4 | Hold RHYTHM, press F4: a checkpoint of the pattern as it is. | This is good: keep a checkpoint of the pattern, sound and all. |
| 25 | FUNC + pad 3 to select it, then FUNC + PLAY: track 3 is empty. | Now break it. Clear the hats ... |
| 27 | FUNC + pad 2 to select it, then FUNC + PLAY: track 2 is empty. | ... and the snare ... |
| 27:2 | FUNC + pad 1, then FX (a key under the display): fader 3 (SRR) from 0 to 80 by bar 31. | ... and crush the kick's sample rate. |
| 32:4 | Hold RHYTHM, press F3: back to the checkpoint, at once. | Back to the checkpoint, at once: the hats, the snare and the clean kick. |
| 36:4 | Hold RHYTHM, press F2: undo. | Undo: the broken one again. |
| 38:4 | Hold RHYTHM, press F2: undo. | Undo again, which is redo: back to the checkpoint. |
| 40:4 | FUNC + pad 6 selects track 6; hold TRACK and RHYTHM, hit pad 2: track 6 plays its line from D2, from the end of the pattern. | Now let the pattern turn into D2, one track at a time. First the bass: from bar 41 it holds B flat, then F, under the same keys: D minor 7 over B flat becomes a B flat major 9, B flat minor 7 over F darker still. |
| 44:4 | FUNC + pad 7 selects track 7; hold TRACK and RHYTHM, hit pad 2: track 7 plays its line from D2, from the end of the pattern. | The keys follow: A minor 7 over B flat, a major seventh with a sharp eleventh, cold and bright at once; C minor 7 over F, suspended. |
| 48:4 | FUNC + pad 3 selects track 3; hold TRACK and RHYTHM, hit pad 2: track 3 plays its line from D2, from the end of the pattern. | The hats: a loop of six with a flam of three. |
| 52:2 | FUNC + pad 1 selects track 1; hold TRACK and RHYTHM, hit pad 2: track 1 plays its line from D2, from the end of the pattern. | The kick, in ten ... |
| 52:4 | FUNC + pad 2 selects track 2; hold TRACK and RHYTHM, hit pad 2: track 2 plays its line from D2, from the end of the pattern. | ... and the snare, in nine, from bar 53. |
| 56:4 | Hold RHYTHM, hit pad 2: D2 comes at the end of the pattern. | And the whole of D2, from bar 57: the glitch in seven, the pipe in eleven, the clicks in four. |
| 61 | Hold REPEAT/STOP, hit pads 5 and 8, let go. | The pipe and the clicks leave: more room. |
| 64:4 | Hold RHYTHM, hit pad 3: D3 comes at the end of the pattern. | Almost nothing, from bar 65: the drums fall away, the keys only swell in backwards. |
| 65:2 | FUNC + pad 7, then FLT (a key under the display): fader 1 (CUTOF) from 900 to 2.0k by bar 68. | Open them as they come. |
| 66 | Hold REPEAT/STOP, hit pad 8, let go. | And under them the street: a noise that hums like distant traffic, rising and falling over four bars. |
| 68:4 | Hold RHYTHM, hit pad 4: D4 comes at the end of the pattern. | The drums at their densest, from bar 69: D1's loops with ratchets and flams on every drum, the clicks on every step, and nothing above them but the bass. |
| 76:4 | Hold RHYTHM, hit pad 1: D1 comes at the end of the pattern. | Home, from bar 77: D1 as it was kept, with the keys again. |
| 77 | Hold REPEAT/STOP, hit pad 5, let go. | The pipe comes back. |
| 81 | Hold REPEAT/STOP, hit pads 1, 2 and 6, let go. | Kick, snare and bass leave. |
| 85 | Hold REPEAT/STOP, hit pads 3, 4, 5 and 8, let go. | Only the keys. |
| 87:4 | Press STOP. |  |

## 8. Braindance

Patterns D5-D8, 165.0 BPM, 88 bars, about 2:08.

Braindance at 165 in A minor: a break cut into new orders, snares that drill eight times in half a step, rising, and an acid bass whose filter you open by hand, over a sweet, detuned pad and a simple tune. Its tempo is part of the piece: in the first part you take it down to 120 with the wheel and back up; later D7 slows to 120 by itself, with a tempo of its own. Four patterns: D5 the drill, D6 a second part in D minor and G, D7 a slower part with its own tempo of 120, D8 the peak. The tempo jumps with the patterns, and under the peak the break borrows D6's order. 

| Track | | What it is for |
| --- | --- | --- |
| 1 | Break | A break made by R8DRUM, tuned down 52 cents so that a break made at 170 sits at 165, spread very wide. |
| 2 | Kick | A driven kick under the break. |
| 3 | Drill snare | A tight snare for the drills: eight hits in half a step, each a little higher. |
| 4 | Hats | Short hats on the right. |
| 5 | Acid | The acid bass: a resonant low-pass that screams, a filter envelope, heavy drive, one voice. You open its filter by hand. |
| 6 | Pad | A sweet, detuned pad that holds the chords. |
| 7 | Tune | A music box on a worn tape that plays the simple tune. |
| 8 | Voice (for the pads) | A short sung "oo" for you to play on the pads. |

| Pattern | |
| --- | --- |
| D5 | The drill: the break cut up, snares drilling, the acid over F major 7 and E minor 7. |
| D6 | The second part: D minor with a ninth, then G with a sixth, over two bars; the acid runs through both, the tune answers, and the break is cut in another order. New: track 1: Break, another order; track 5: Acid (D, G); track 6: Pad (D minor 9, G 6); track 7: Tune (D, G) |
| D7 | Slower: this pattern has its own tempo, 120, so everything slows at once when it starts. The acid rests, the drills become rolls you can count, the tune plays in thirds. New: track 7: Tune in thirds |
| D8 | The peak: more cuts in the break, a backwards piece at the end of each bar, the acid with more accents and higher notes, the tune with a bell an octave above it. New: track 5: Acid, higher; track 7: Tune, with a bell above |

| Sound | How it is made (each value as the display shows it) |
| --- | --- |
| D5 1 Break | SRC1: BRK 170B, TUNE -0.52 · SRC2: WIDTH 80 |
| D5 2 Kick | SRC1: BD BREAK · AMP: LEVEL 94 · FX: DRIVE 25 |
| D5 3 Drill snare | SRC1: SD TIGHT · AMP: LEVEL 94, PAN 8L · FX: REVRB 15 |
| D5 4 Hats | SRC1: HH CLOSED · AMP: DEC 40m, SUS 0, LEVEL 100, PAN 15R, VEL 80 |
| D5 5 Acid | FUNC + SRC: FM (it loads CLANG) · SRC1: preset BASS, ALGO 2, RAT A 0.5, DETUN 0, FDBK 75, LEV A 60, LEV B 40 · SRC2: A.DEC 180m, A.END 40, B.DEC 112m, B.END 60, PDEC 22m · FLT: CUTOF 300, RESO 78, ENV +6, F.DEC 170m · AMP: ATK 1.0m, DEC 200m, SUS 60, REL 20m, LEVEL 104, VEL 80 · FX: DRIVE 72, DELAY 10 |
| D5 6 Pad | FUNC + SRC: FM (it loads TOM) · SRC1: preset PAD, RAT B 2, DETUN 30, FDBK 35, LEV B 55 · FLT: CUTOF 6.0k · AMP: REL 350m, LEVEL 48 · FX: CHORS 55, REVRB 50 |
| D5 7 Tune | FUNC + SRC: FM (it loads PLUCK) · SRC1: preset BELL, ALGO 7, RAT B 4, DETUN 12, LEV A 36, LEV B 22 · SRC2: A.DEC 250m, PDEC 22m · FLT: CUTOF 10k · AMP: ATK 1.0m, DEC 1.2s, LEVEL 84, PAN 12L · FX: CHORS 40, DELAY 40, REVRB 40 · LFO: DEST PITCH, WAVE TRI, SPEED 0.6, DEPTH +1 |
| D5 8 Voice (for the pads) | SRC1: VOX OO · AMP: DEC 250m, SUS 0, LEVEL 96, PAN 20R · FX: DELAY 30, REVRB 40 |
| D5 effects | CHO: SPD 0.60 · DLY: TIME 1/8T, FB 40 · REV: DEC 2.2s, SIZE 65 · CMP: KEY T2, THR -15, RAT 3.0, ATK 4.0m, REL 100m |
| D8 7 Tune, with a bell above | From D5: AMP: DEC 750m, REL 250m |

| Bar | Do | Hear |
| --- | --- | --- |
| 1 | Hold REPEAT/STOP, hit pads 1, 2, 3, 4 and 5, let go. | Before PLAY: the pad and the tune. |
| 1 | Press PLAY. | F major 7, E minor 7, slowly; the tune is a music box on a worn tape, its pitch wobbling slowly. |
| 9 | Hold REPEAT/STOP, hit pad 4, let go. | Hats. |
| 13 | Hold REPEAT/STOP, hit pad 1, let go. | The break, cut up: some of its pieces are played twice, one comes from the other break. |
| 17 | Hold REPEAT/STOP, hit pads 2, 3 and 5, let go. | Kick, the drill snare and the acid bass. The snare drills eight times in half a step, rising. |
| 24:4 | Hold F1 (FILL) until bar 25. | FILL: drill rolls, each one higher. |
| 25:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 300 to 2.0k by bar 32. | Open the acid filter by hand. The loud notes open it further: the filter envelope follows the velocity. |
| 32:4 | Hold F1 (FILL) until bar 33. | FILL. |
| 33 | Hold TEMPO and turn the wheel to 120.0 BPM. | Hold TEMPO and turn the wheel down to 120: everything slows, the drills turn into rolls you can count. |
| 35 | Pads 8 at 35. | A voice on the pad ... |
| 37:3 | Pads 8 at 37:3. | ... and another. |
| 39 | FUNC + pad 5, then FLT (a key under the display): fader 2 (RESO) from 70 to 92 by bar 41. | More resonance. |
| 41 | Hold TEMPO and turn the wheel to 165.0 BPM. | And back up to 165. |
| 41:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 2.0k to 500 by bar 47. | Close the acid again, slowly. |
| 47:2 | Hold RHYTHM, hit pad 6: D6 comes at the end of the pattern. | Ask for D6: it comes at bar 49, after the FILL. |
| 48:4 | Hold F1 (FILL) until bar 49. | FILL. |
| 49 |  | D6: D minor with a ninth, G with a sixth. The acid runs through both chords, the tune answers, the break is cut in another order. |
| 49:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 300 to 2.0k by bar 55. | Open this acid by hand too. |
| 55:2 | Hold RHYTHM, hit pad 7: D7 comes at the end of the pattern. | Ask for D7: it comes at bar 57. |
| 56:4 | Hold F1 (FILL) until bar 57. | FILL. |
| 57 |  | D7 has its own tempo, 120: when it starts, everything slows at once, without the wheel. The acid rests, the tune plays in thirds. |
| 59 | Pads 8 at 59. | A voice on the pad ... |
| 61:3 | Pads 8 at 61:3. | ... and another. |
| 63:2 | Hold RHYTHM, hit pad 8: D8 comes at the end of the pattern. | Ask for D8, which has the piece's tempo, 165: it comes at bar 65, and the speed jumps back with it. |
| 64:4 | Hold F1 (FILL) until bar 65. | FILL. |
| 65 |  | D8, the peak: more cuts, a backwards piece at the end of each bar, the acid with more accents and higher notes, a bell over the tune. |
| 65:2 | FUNC + pad 5, then FLT (a key under the display): fader 1 (CUTOF) from 300 to 3.5k by bar 72. | Open the acid all the way: with this much drive and resonance it screams. |
| 72:4 | FUNC + pad 1 selects track 1; hold TRACK and RHYTHM, hit pad 6: track 1 plays its line from D6, from the end of the pattern. | Only the break changes: from bar 73 it plays D6's order under the peak. |
| 76:4 | Hold F1 (FILL) until bar 77. | FILL. |
| 79:2 | Hold RHYTHM, hit pad 5: D5 comes at the end of the pattern. | Ask for D5: it comes at bar 81. |
| 80:4 | Hold F1 (FILL) until bar 81. | The last FILL. |
| 81 | Hold REPEAT/STOP, hit pads 1, 2, 3 and 5, let go. | Break, kick, snare and acid out. |
| 85 | Hold REPEAT/STOP, hit pads 4 and 7, let go. | The pad alone. |
| 88:4 | Press STOP. |  |

