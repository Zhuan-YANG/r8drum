# R8DRUM player's guide

For the version of 2026-12-06 (M6: samples from the card, sampling, songs; since then each track can play a pattern of its own, and each row of a song is a scene). The complete design is in [SPEC.md](SPEC.md).

**FUNC** is the STATUS key of the MASTER fader; it is held. **STATUS 1–8** are the 8 steps of the page shown, **PAD 1–8** the 8 tracks.

## Performing the 15-second demo

Start DRUM and the demo is there: 128 BPM, eight bars in exactly 15 seconds, then it loops.

**First:** turn the volume down. On headphones, turn BALANCE fully right, so that the cue clicks in bar 8 can be heard.

| Time | Bars | What you do | What you hear |
| --- | --- | --- | --- |
| 0 s | 1–4 | Press PLAY | The full groove, the chords as short stabs |
| 7.5 s | 5–6 | Hold REPEAT/STOP, strike pads 1, 3 and 6, let go | **Break**: kick, closed hat and bass drop out, the chords become long |
| 11.25 s | 7–8 | Hold F1 | A snare roll, denser and higher; in bar 8 three cue clicks in the headphones (beats 2, 3, 4) |
| 15 s | back to 1 | Let go of F1 and at the same time hold REPEAT/STOP and strike pads 1, 3 and 6 | **Drop**: everything comes back, with a crash |

Move a little before the bar line, as a drummer would.

**Practise it in four steps:**

1. Only press PLAY and count the bars. When the chords turn from short to long, bar 5 has begun.
2. Only F1: hold it at any moment. The kick becomes a breakbeat and the snare starts rolling.
3. Only the mutes: while REPEAT/STOP is held, a lit pad is a track that sounds. The three pads can be struck together.
4. All together.

**Once it is easy, add:**

- Play by hand in the break: a muted track's pad still plays. Holding pad 6 is a long bass note, holding pad 8 a long note in the chords' sound; pads 2, 5 and 7 are for improvising.
- Press TRACK for the mixer and bring the chords in slowly with fader 8. A fader takes over once it has passed the level that is set.
- Another set of mutes: only pads 1 and 6 is the skeleton of kick and bass; only pad 8 is the quietest.
- Hold TEMPO and turn the wheel to change the tempo in the break.

**Let the R8 show you:** with USB connected, run `python3 tools/drumdemo.py` on the computer. It performs the table above.

**Getting the demo back:** hold RHYTHM and press F5 twice. It replaces **the pattern selected**; if that was a mistake, hold RHYTHM and press F2 to undo.

## What each track of the demo uses

Strike a pad to select its track, then hold an orange step: SRC under the display shows what it locks, ENTER shows its condition, probability and repeat.

| Track | Length | What it uses |
| --- | --- | --- |
| 1 KICK | 16 | A FILL condition: with F1 held it becomes a breakbeat; soft notes at 30% probability |
| 2 SNARE | 32 | Micro timing a little late; ghost notes at 45%, and answers that only play when the one before did; the last 3 steps of the roll lock LOOP and END and repeat 2, 3 and 4 times |
| 3 CL HAT | 16 | Every step with its own velocity and timing; step 12 reversed; one choke group with the open hat |
| 4 OP HAT | 16 | Step 1 plays once in 8 bars, pitched −10, as a crash; steps 5, 9 and 13 are locked to RIM, **sent only to the headphones**, and play only in bar 8 |
| 5 CLAP | 16 | Steps 2 and 14 reversed, so that they end on the next beat |
| 6 TOM | 64 | The TOM with a loop of about 7 ms becomes a bass; a four-bar melody; some notes slide with PENV |
| 7 RIM | 5 | Polymetre: 5 steps against 16; steps 3 and 4 lock another sample and another pan |
| 8 COWBELL | 64 | The COWBELL with a loop of about 4 ms becomes a synth; 4 notes per step, each a little apart in time; short in bars 1–4, long in bars 5–8; sent to chorus, delay and reverb |

The compressor listens to the kick (`T1` on the CMP page), so the bass and the chords breathe with it. The pattern also has 56% swing and a master length of 128 steps (shown by TOOL).

## Reading the display

- **The black bar at the top:** the pattern's name, the track and page, and what the wheel is choosing now. While any control moves, it shows that control's full name and value; messages appear here too.
- **The middle:** under the pictures, 8 bars, from left to right the 8 faders, with a three-letter name under each. A line across a bar is where the fader really is; once the fader reaches the value it takes over and the line goes. A dashed box is a fader with nothing to do.
- **A name in inverse:** the step held locks it. **A name underlined:** the wheel is refining it.
- **The four words below:** the four keys under the display.
- **At the bottom:** the 64 steps of the selected track. A tall one has a note, one with a little more on top has locks or a condition; the thick line below is the 8 steps the STATUS keys stand for now.
- Hold a step and press ◀▶: a ruler shows how early or late the note is; ▲▼ shows its velocity.
- A note sign after the track number: the pads are the KEYS keyboard.
- `<A3` after the track number (as in `T6<A3`): this track plays its line from A3, and the faders and steps change that one.
- While RHYTHM is held, the display lists which pattern each of the 8 tracks plays; the two lines below say what a pad does now.

## Everything that works now

### Playing and performing

| What | How |
| --- | --- |
| Play (always from step 1) | PLAY |
| Stop; a second press silences everything at once | STOP |
| Play a track and select it | PAD 1–8, with velocity |
| Select a track without a sound | FUNC + PAD |
| Mute / unmute | Hold REPEAT/STOP + PAD |
| Solo (hear only this track) | Hold FUNC and REPEAT/STOP + PAD; another pad moves the solo there; the only track sounding again brings back the mutes from before the solo. During a solo, REPEAT/STOP + PAD alone adds tracks |
| FILL | Hold F1 |
| Tempo | Tap TEMPO three times or more; or hold TEMPO and turn the wheel (with FUNC held too, 0.1 BPM per click). When the pattern has a tempo of its own, that is what changes (SETUP page) |
| Live recording | REC, then PLAY, then strike pads; your timing and velocity are kept. Faders moved meanwhile lock their parameter on the notes they pass |
| Play a song | FUNC + RHYTHM for the SONG page, then PLAY |
| Samples from the card, sampling | ON/OFF 1 |
| Input monitor | ON/OFF 2 |

### Steps

| What | How |
| --- | --- |
| Add or remove a step | STATUS 1–8, a short press. Held for more than half a second, the display says STEP EDIT: the step is being edited and stays when it is let go |
| Turn the page | F3, F4; FUNC + F4 goes past the current end |
| Set the last step (1–64, per track) | Hold FUNC first, then press a STATUS key |
| Micro timing | Hold the step, ◀ earlier, ▶ later: a short press moves 4 ticks; hold an arrow and turn the wheel for 1/256 step per click, in that direction only |
| Velocity | Hold the step, ▲ more, ▼ less, the same way |
| Copy, paste, clear a step | Hold the step + REC to copy, PLAY to paste, STOP to clear. The same on every level: REC takes it, PLAY puts it back, STOP clears it |
| Copy, paste, clear a track | FUNC + REC, PLAY, STOP |
| Copy, paste, clear a whole pattern | RHYTHM + REC, PLAY, STOP (clearing removes the steps and keeps the sounds) |

### Filter, drive, LFO: try these three first

- **Darker, then open it up:** on the FLT page, fader 1 down makes it darker; fader 2 adds resonance, a "wah".
- **A wah on every hit:** fader 1 low, fader 3 (envelope amount) up; fader 6 (DEC) sets how fast it closes again.
- **Rough and strong:** fader 1 of the FX page is drive, a little thickens kick and snare; faders 2 and 3 give lo-fi grit.

**An LFO moves a parameter by itself.** Press FX twice for the LFO page:

1. The wheel chooses what it moves, for example `CUTOF` (cutoff), `PITCH`, `PAN`.
2. Fader 2 is the depth; the middle is none. Push it to the end to hear it clearly, then bring it back.
3. Fader 1 is the speed. Press ▶ to the last item and turn it to `ON`: the speed becomes a note length (`1/4`, `1BAR`) that follows the tempo.

Modes: `FREE` runs on, `TRIG` restarts with every note, `HOLD` takes one value per note and keeps it (with the `S&H` wave, every hit is random), `ONE` runs once per note.

### FM: synthesis without samples

Hold **FUNC + SRC** to switch the track between sample and FM. Each keeps its sound, so switching back and forth loses nothing until you change the pattern.

- **First choose a preset with the wheel:** KICK, KICK HARD, SNARE, HAT, OPEN HAT, TOM, CLANG, COWBELL, BELL, BASS, BASS HARD, E PIANO, PLUCK, PAD.
- **To change the sound, start with these three:** fader 6 (LA), higher is brighter and more metallic; fader 2 (RA) changes the material, whole numbers are clean, fractions sound like bells or metal; fader 5 (FB) adds roughness, at the top it is noise.
- **The SRC 2 page** is the brightness over time: the shorter fader 2, the sharper the attack.
- The pitch comes from KEYS or the STEP page.

### Effects: chorus, delay, reverb, compressor

Press **EFFECT**; again to go back to where you were. The 4 keys under the display become **CHO, DLY, REV, CMP**, and each effect has two screens:

1. **SENDS comes first:** the 8 faders are the 8 tracks, each sending to this effect. An effect is heard only when something is sent into it.
2. **The same key again is SOUND:** the effect's own sound. CMP has no sends, only SOUND.

**Try it with the demo:** press PLAY, then

1. **Delay:** press EFFECT, pull fader 7 (RIM) right down, then push it up slowly: echoes bounce between the beats. Press DLY again and push fader 1 (FB) for more echoes; press ▶ or ◀ once to give the wheel back to the time and turn it to `1/4`, which feels quite different.
2. **Reverb:** press REV and push fader 5 (CLAP). Press REV again and push fader 1 (DEC) up: the tail lasts several beats. Fader 5 (LO) up keeps the low end clear.
3. **Chorus:** press CHO and push fader 8 (COWBELL): the long chords grow wider.
4. **Compressor:** press CMP. Fader 1 (THR) at the top is OFF; the lower, the more it compresses. The bar on the display is how many dB it takes off now. Turn the wheel to `T1`: each kick pushes the bass and the chords down a little and they spring back, the breathing of a sidechain. Fader 4 (REL) sets how fast they come back.

| | Wheel | Faders |
| --- | --- | --- |
| CHO | – | 1 speed, 2 depth, 3 feedback, 4 width, 5 low cut, 7 to reverb, 8 level |
| DLY | Time; ▶ type (STEREO, PINGPONG) | 1 feedback, 2 width, 5 low cut, 6 high cut, 7 to reverb, 8 level |
| REV | – | 1 decay, 2 size, 3 predelay, 4 modulation, 5 low cut, 6 high cut, 8 level |
| CMP | What it listens to: MAIN, T1–T8 | 1 threshold, 2 ratio, 3 attack, 4 release, 5 low cut (of what it listens to only), 7 makeup, 8 dry/wet |

**A throw:** the left hand **holds EFFECT**, the right **holds a pad** just before the hit and lets go after it. While the pad is held, its track goes fully into the effect shown and the pad itself makes no sound. The echo stays, the notes after it are dry. The top of the display says which effect it goes into, for example `THROW>DELAY`.

**An echo on one step every time:** hold that step and push fader 4 (CHO), 5 (DLY) or 6 (REV) to lock it on that step only.

**Copying an effect:** hold EFFECT + REC to copy and PLAY to paste, also into another pattern; EFFECT + STOP restores its defaults. RHYTHM + F2 undoes.

Effect settings are stored in each pattern. The line out and the headphones both hear the effects; a track sent only to the headphones (PHONE) has no effects and never leaks into the line out.

### Metronome

**FUNC + a tap on TEMPO** turns it on and off; its level is METRONOME on the SETUP page. With the R8's METRONOME switch on PHONES ONLY, only the headphones hear it; the further BALANCE turns towards CLICK, the louder it is there.

### Using pan

Pan sets whether a sound comes from the left or the right speaker. **PAN/EQ** shows the 8 tracks' positions: a fader in the middle is centre, lower is left, higher is right.

- **Keep in the centre:** kick, snare, bass. They matter most and need the most power.
- **A little apart (20–30):** closed hat a little right, rim or percussion a little left, so they don't crowd each other.
- **Far out (40–50):** small, scattered sounds, in pairs, one far left, one far right.
- **Jumping from side to side:** hold a step and push fader 6 on the AMP page to change that step only. Alternate sides every other step and it bounces.

It is clearest on headphones. Move one track at a time, all the way out first to hear it, then bring it back.

### The STEP page: conditions, probability, repeats

Press **ENTER** to open it, again to go back. Then hold a step:

| Control | What it sets |
| --- | --- |
| Wheel | **Condition**: `FILL`, `!FILL` (plays only, or only not, while F1 is held), `1ST` (only the first time round), `PRE` (only if the condition step before played), `NEI` (looks at the track to the left), `1:2` to `8:8` (which time out of up to 8). `!` is the opposite |
| Fader 1 | **Probability** 1–100% |
| Fader 2 | Note length in steps; AUTO lets it end by itself |
| Fader 3 | **Step repeat**, 1–8 strikes; then turn the wheel to spread them over ½, 1, 2 or 4 steps |
| Fader 4 | The repeats' velocity: positive grows, negative fades |
| Faders 5, 6 | This note's velocity and pitch |
| Pads 1–4 | Which note of the step |
| F5 | Condition, probability and repeat back to their defaults |

`4/2` means 4 strikes in 2 steps. Repeats follow the tempo, and the track's next note ends them.

### FILL: a second version of the pattern under F1

FILL is not a pattern of its own but a switch that steps listen to. While F1 is held, steps with the condition `FILL` play and steps with `!FILL` are silent; once it is let go, the other way round. Steps without a condition play either way.

- **Making one:** on the STEP page (ENTER), hold a step and turn the wheel to `FILL` or `!FILL`. Usually the track's normal hits get `!FILL` and the fill's hits get `FILL`, side by side on the same track. Probability, repeats, locks and notes work on FILL steps as on any other, so a fill can be a roll (repeats with a rising ramp), a rise in pitch (pitch locks) or never the same twice (probability).
- **Timing:** each step is decided half a step before it sounds. Press F1 a little before the first step of the fill, and let go a little before the first step after it, as a drummer moves before the bar line. Repeats that have begun play to their end.
- **One switch for everything:** all tracks at once, in every pattern and in songs, also a track playing its line from another pattern. It lasts exactly as long as F1 is held; nothing is armed or latched.
- **In the demo:** the kick has `!FILL` on beats 2, 3 and 4 and `FILL` on three steps between them, so F1 turns four on the floor into a breakbeat; the snare's 32 steps carry a roll of `FILL` steps that grow louder and higher.
- **Not yet:** a fill that comes by itself every so many bars (designed, together with RANDOM).

### KEYS: the pads as a keyboard

| What | How |
| --- | --- |
| On, off | F2 |
| Scale (chromatic, minor, major, pentatonic, blues and others) | Hold F2 and turn the wheel |
| Move the keyboard | ▲▼ an octave, ◀▶ one key |
| **Add notes to a step, make chords** | Hold the step and strike pads; the same pad again takes the note away. Up to 4 notes; the track becomes POLY by itself |
| Change track | FUNC + PAD |

A lit pad is the track's own pitch.

### Patterns (64: A1–H8)

| What | How |
| --- | --- |
| Choose a pattern (all tracks change) | Hold RHYTHM: STATUS chooses the bank (A–H), PAD 1–8 the pattern |
| **Change only the selected track** | Hold TRACK + RHYTHM and strike a PAD (see the next section) |
| Previous, next | Hold RHYTHM + REW, FF |
| Change while playing | The same; it waits until the pattern playing ends, and the display shows `A1>A2`. Choosing the one playing again cancels it; tracks playing another pattern come back with it |

While RHYTHM is held, the pads of patterns with content blink briefly, the current one is lit, one waiting blinks fast. While playing, the master length sets when a change happens; at INF, every 16 steps.

### A track plays its line from another pattern

**What it sounds like:** the drums stay those of A1, in bar 9 the bass becomes the bass of A3, eight bars later the lead becomes the lead of A2. No need to copy every combination into a pattern of its own: change A1's drums once, and every combination has the change.

**How:**

1. Select the track to change: strike its pad, or FUNC + PAD for no sound.
2. The right hand holds **TRACK and RHYTHM** (side by side), the left strikes a **PAD**: the track now plays the line of **the same track** in that pattern, with its sound, locks and length.
3. To bring it back, strike the **main pattern's** pad the same way (for A1, PAD 1): it follows the main pattern again.

- Stopped, it changes at once; playing, it waits for the end of the pattern (the moment a pattern change happens), and the pad blinks fast meanwhile.
- For a pattern in another bank: hold RHYTHM alone first, choose the bank with STATUS, then add TRACK. With TRACK + RHYTHM held, STATUS 3, 4, 7 and 8 make phantom keys; the R8 ignores them and says TOO MANY KEYS HELD.
- Effects, swing, tempo and master length stay those of the main pattern; the pattern name at the top is still the main pattern's.
- **What you change is what you hear:** with T6 selected the top says `T6<A3`, and faders, steps, copying and pasting the track, live recording and quantize all act on T6 of A3.
- **Holding RHYTHM** (alone) changes the whole pattern, and all tracks follow.
- TRACK alone still opens the mixer, but now on **release** (within half a second, with nothing else pressed meanwhile), so touching TRACK first doesn't change the page.
- Hold RHYTHM and look at the display: 8 columns for the 8 tracks, each with the pattern it plays and the first letters of its sound; below, a bar for a track that sounds, a thin line for a muted one. Add TRACK and the selected track is shown in inverse, and the pads choose for it alone.

### When it's broken: checkpoint and undo

| What | How |
| --- | --- |
| **Checkpoint**: remember what is heard now (the main pattern, and the lines from other patterns) | Hold RHYTHM + F4 |
| **Back to the checkpoint**, at once, also while playing | Hold RHYTHM + F3 |
| **Undo**; again to redo | Hold RHYTHM + F2 |

Undo takes back: going back to the checkpoint, clearing or pasting a pattern or a track, loading the demo, quantize, and a checkpoint set by mistake. Only the last one.

**It is also a performance move:** before a break press F4, then twist and delete anything for eight bars, and press F3 on the bar line to bring it all back at once.

### Saving: the PROJECT page

Press **PROJECT**. The first time, press **SAVE** under the display yourself: the R8 then creates the first project on the card, `INIT`, your own place to start, beside FACTORY (the factory demos). **From then on everything saves itself:** a second or two after a change it is on the card, also while playing, and once more before a power-off. At power-on the last project opens. Projects made later with COPY and NEW are called `P01`, `P02`…

| Key under the display | What it does |
| --- | --- |
| LOAD or ENTER | Opens the project chosen with the wheel (stop first). ENTER confirms, as in the stock firmware |
| SAVE / COPY | With no project: saves all the patterns in memory as the first project. With a project: makes a copy and goes on in it; the old one stays as it was |
| NEW | A new project with 64 empty patterns (stop first) |

The mark after the pattern name at the top left: `A1*` is not on the card yet, `A1!` is a card error (it tries again by itself), no mark means saved.

A project holds 64 patterns, their checkpoints, tempo, mutes, settings, the file names of the samples it uses and 8 songs. The files are in `R8DRUM/PROJECTS/` on the card, about 16 MB each; to back one up, let the computer see the card with the USB key and copy it.

### Your own samples: the SAMPLE page

Press **ON/OFF 1** to open it (its light comes on); again to go back. The keys under the display are **CARD** (files on the card) and **REC** (recording).

**First put the files on the card:** press the USB key and the card appears on the computer. Copy WAVs into `R8DRUM/SAMPLES/`, in folders if you like. Eject it on the computer, then press the USB key again.

| Action | What it does |
| --- | --- |
| ▲▼ or the wheel | Up and down; folders first, files by name |
| ▶ / ◀ | Into a folder / back up one level |
| Rest the cursor on a file for about 1/4 s | It is loaded onto the selected track and sounds once; while playing you hear it in the beat. Entering a folder tries its first file the same way. Only opening the page changes no sample |
| Leave the page, or strike a pad to change track | Keeps what you hear |
| EXIT | Not this one: the track gets its sample from before back |

Trying one file after another doesn't fill the memory; what isn't kept is freed. A ▶ before a name is the file being tried on this track (the one EXIT takes back), its size is on the right.

- **Works:** mono or stereo, 8–96 kHz (played at its own rate), 16, 24 or 32-bit integer or 32-bit float. 8-bit does not; the display says why.
- **A project remembers the file names** and loads them from the card when it opens. Missing ones show as `INIT: 2 MISSING`; the names stay, so put the files back where they were and open the project again.
- **Memory:** 48 MB, about 9 minutes of mono. Up to 128 samples per project, the first 8 the built-in drums. When memory or places run out, samples no pattern uses are freed; when stopped, the rest are also packed together.

### Sampling

On the SAMPLE page press **REC** under the display: the top shows the level of what will be recorded (IN 1 and IN 2 when FROM is an input, the line out's left and right for `MAIN`), the vertical line is the threshold. While recording, the seconds so far are on the right.

| Control | What it does |
| --- | --- |
| Wheel, FROM | `IN 1+2` (stereo), `IN 1` or `IN 2` (mono), `MAIN` (the line out's sound, for resampling) |
| Wheel, START (▶ to get there) | `REC KEY`: at once; `LEVEL`: when the sound passes the threshold; `BAR`: while playing, on the first beat of the next bar |
| Wheel, NORM | `ON`: raised to −1 dB when done |
| Fader 1, LEN | The length in steps (1–64, at the tempo when it starts); at the bottom `FREE`, recording until REC is pressed again |
| Fader 2, THR | The threshold for `LEVEL` |
| REC (transport key) | Starts, or waits; again to finish. Pressed while waiting, it cancels |

The REC light blinks while waiting and is lit while recording. When done, the recording is the selected track's sample and is also saved on the card as `R8DRUM/SAMPLES/REC/REC001.WAV`, the number counting up. When the card can't be written (for example while the computer has it), it stays in memory only and the display says `NOT ON THE CARD`.

**Trimming** is the start and end on the SRC page (faders 2 and 3); the recording itself is never cut. Start and end can be locked per step, to cut one recording into several pieces.

**Resampling one bar:** FROM `MAIN`, START `BAR`, LEN 16, press PLAY, then REC. It records from the start of the next bar for one bar.

**ON/OFF 2:** sends IN 1 and IN 2 straight to the line out and the headphones (monitoring), with its light on. Use it to hear the inputs before recording.

### Songs: scenes in a row

Hold **FUNC + RHYTHM** for the SONG page; again to go back.

The top line is `SONG 1` (the wheel chooses 1–8) and `AT END STOP` or `LOOP` (▶ to it, then turn). Each line below is a **scene**: its number, the pattern, the repeats (`X1`–`X32`), then a small block for each of the 8 tracks: filled when it follows the row's pattern, hollow when it plays another pattern, a dash when muted. Under the row with the cursor it says where each track comes from, for example `T6:A3`. ▲▼ choose the row, ◀▶ the column, the wheel changes it. Changing a row's pattern with the wheel keeps the tracks that come from elsewhere.

| Key under the display | What it does |
| --- | --- |
| ADD | Adds a row after the cursor: the **current** scene (the pattern, which pattern each track plays, the mutes) |
| SET | Writes the current scene into the row at the cursor |
| DEL | Pressed twice, deletes the row |

**Making a song:** choose a pattern, give some tracks lines from other patterns, mute what you don't want, press ADD; change lines and mutes again, ADD again… Finally turn the repeats on each row.

**PLAY on this page** plays the song from the row with the cursor, and `>` points at the row playing. PLAY on other pages is as before. A row lasts the pattern's master length times its repeats (16 steps when the master length is INF). A row's mutes and track patterns take effect on its first step. At the end it does `LOOP` or `STOP`. Choosing another pattern while playing leaves the song; STOP ends it.

### The SETUP page

Press **TOOL** to open it, again to go back. Fader 1 is **swing**, fader 3 this pattern's **own tempo** (at the bottom OFF), fader 2 the **quantize** strength: recording is pulled towards the steps by it, 0% keeps your timing as it was, 100% puts it on the steps. To quantize notes already recorded: set the strength with fader 2, then press F5 twice; only the selected track changes. If you don't like it, hold RHYTHM + F2 to undo. The rest is chosen with ◀▶ and changed with the wheel: **master length** (16 steps at a time when turned fast), the pads' velocity response, the MIDI clock source, whether clock is sent, whether this track sends its notes to MIDI, the metronome level, what the headphone jack is for.

**A pattern's own tempo:** when fader 3 is not OFF, the pattern switches to that tempo as soon as it starts playing, or on its first step when changed to while playing, and the top of the display shows the new tempo. A pattern without its own tempo keeps the tempo there is, so patterns made before are unchanged. Tapping TEMPO, or holding it and turning the wheel, then changes this pattern's own tempo. It is ignored while following an external MIDI clock.

**PHONE JACK:** `MON` is the usual monitor. `OUT2` makes the headphone jack a second output: only tracks sent to PHONE or BOTH, without effects or compression; BALANCE does nothing.

### The wheel

Once an arrow key has been pressed while a step is held, the wheel stays on that number until the step is let go. To lock the sample, let go and hold the step again.

### Sounds and parameter locks

**Faders set quantities, the wheel chooses. Hold a step while moving one, and it is locked on that step only.** Hold a step + F5 to clear all its locks.

| Page (key under the display) | Wheel (◀▶ to switch) | Faders |
| --- | --- | --- |
| SRC (sample track) | Sample (only those with sound: the 8 built-in ones and those loaded from the card), play mode | 1 pitch (then the wheel for fine), 2 start, 3 end, 4 loop point, 5 pitch envelope amount, 6 pitch envelope time, 7 fade in, 8 velocity to start |
| SRC 2 (SRC again) | As above | 1 loop crossfade, 2 velocity to pitch, 3 random start, 4 stereo width |
| SRC (FM track) | **Preset**, the algorithm (ALG) | See FM above |
| FLT: filter | Type: LP12, LP24, BP, HP, NOTCH, OFF | 1 cutoff, 2 resonance, 3 envelope amount, 5–8 envelope ADSR |
| AMP | MONO/POLY | 1–4 ADSR, 5 level, 6 pan, 7 velocity sensitivity |
| FX | Output (MAIN, PHONE, BOTH), choke group | 1 drive, 2 bit reduction, 3 sample-rate reduction; sends to 4 chorus, 5 delay, 6 reverb (lockable per step) |
| LFO (FX again) | What it moves, wave, mode, tempo sync | 1 speed, 2 depth, 3 start phase, 4 fade in |
| TRACK: mixer | The selected track's level | The 8 tracks' levels |
| PAN/EQ: pan | Where the selected track goes: M is the line out, P the headphones | The 8 tracks' pan, the middle is centre |

### Outputs and the computer

| What | How it works |
| --- | --- |
| MASTER fader | The line out's level only |
| BALANCE knob | The headphones only: fully left is the same as the line out, fully right the tracks sent to PHONE or BOTH |
| USB MIDI | Class compliant, port name R8DRUM. Channels 1–8 are the 8 tracks (note 60 is the sound's own pitch), notes 36–43 on channel 10 the 8 drums; CC 16–63 are the 48 parameters; clock is sent by default, or followed from the computer (SETUP page); a program change on channel 16 changes the pattern |
| USB key | Lets the computer see the SD card, to copy WAVs onto it. Press again to end it, after ejecting it on the computer. While the computer has the card, the R8 neither reads nor writes it (saving waits) |

### Not yet

- RANDOM and automatic fills: designed, not built yet.
- 8-bit WAVs.
