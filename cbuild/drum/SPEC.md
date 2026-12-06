# R8DRUM specification

A drum machine for the Zoom R8: eight tracks, each a sample player or an FM voice, with parameter locks, per-note micro timing, polymetre, send effects, a sidechain compressor and separate line-out and headphone mixes.

R8DRUM is an app (`R8APPS/DRUM.BIN`) started by the launcher firmware. It is built on the Forth core (`cbuild/forth`), so `RELOAD`, USB storage and the Forth prompt keep working. It never writes the flash.

**Status of this document.** This is the design for version 1. Milestones 0 to 6 are built; section 10 says where each one stands. Values marked *(M1)* or *(M2)* are to be settled by a hardware test or a measurement in that milestone. Hardware facts follow the repository's labels: **hardware**, **firmware** or **inferred**.

## 1. Terms

| Term | Meaning |
| --- | --- |
| Step | One sixteenth note |
| Trig | A step that holds at least one note |
| Lock | A parameter value stored on a step, replacing the track's value for that step's notes |
| Track | One of eight parts. A pad, a fader and a status key belong to each track position |
| Page | Eight consecutive steps, shown on the status keys; or eight parameters, shown on the faders ("parameter page") |
| Project | 64 patterns, 8 songs, the sample list and the global settings |

## 2. Sound

### 2.1 Voices

- Eight tracks. Each uses the **SAMPLE** or the **FM** engine.
- All tracks share **16 voices** (**hardware**, 2026-12-04: 32 notes on every step at 300 BPM take at most 438 µs of a 726 µs block; to be checked again with the filter and effects of M4 and M5, the fallback is 12). When none is free, the oldest voice in its release phase is taken, else the oldest voice. A stolen voice fades out over about 1 ms.
- A track is **MONO** (a new note replaces the previous one) or **POLY** (up to four notes at once).
- Tracks with the same choke group (1–4) cut each other off.

### 2.2 Parameters

Every track has 48 parameters in six groups of eight. All of them can be locked, and any of them can be the LFO's destination, except the LFO group itself and those marked † (they select something, so modulation makes no sense). The numbers are the order in which MIDI CC 16–63 and the files have them. Section 7 says which control works which.

**SRC 1 and SRC 2 (0–15)**

| | SAMPLE, SRC 1 | SAMPLE, SRC 2 | FM, SRC 1 | FM, SRC 2 |
| --- | --- | --- | --- | --- |
| 1 | Sample † (slot 1–128) | Fade in | Algorithm † (1–8) | A attack |
| 2 | Tune (±24 semitones) | Loop point | Ratio C | A decay |
| 3 | Fine (±100 cents) | Loop crossfade | Ratio A | A end level |
| 4 | Start | Velocity to start | Ratio B | B attack |
| 5 | End | Velocity to tune | Detune | B decay |
| 6 | Play mode † (one-shot, gate, loop, and each reversed) | Start jitter | Feedback | B end level |
| 7 | Pitch envelope amount | Stereo width | Level A | Pitch envelope amount |
| 8 | Pitch envelope decay | (reserved) | Level B | Pitch envelope decay |

**The shared groups (16–47)**

| | FLT | AMP | FX | LFO |
| --- | --- | --- | --- | --- |
| 1 | Type † (LP12, LP24, BP, HP, notch, off) | Attack | Drive | Speed |
| 2 | Cutoff | Decay | Bit depth | Depth (bipolar) |
| 3 | Resonance | Sustain | Sample-rate reduction | Destination |
| 4 | Envelope amount (bipolar) | Release | Chorus send | Wave |
| 5 | Attack | Level | Delay send | Trigger mode |
| 6 | Decay | Pan | Reverb send | Start phase |
| 7 | Sustain | Velocity amount | Route † (MAIN, PHONES, BOTH) | Tempo sync |
| 8 | Release | Voice mode † (MONO, POLY) | Choke group † | Fade in |

### 2.3 Engines

**SAMPLE.** 16-bit mono or stereo, any rate from 8 to 96 kHz, 4-point interpolation. Samples play from RAM. The loop crossfade needs something before the loop's start, so it has no effect with the loop point at 0.

**FM.** Four sine operators in eight algorithms: the carrier C, the modulator A, and the pair B1 and B2, which share a ratio, a level and an envelope and can be detuned against each other. B2 has the feedback; high feedback is noise. A and B each have an attack/decay/end-level envelope that scales their level. Note 0 is middle C at ratio 1. Phases start at zero with every note, so a kick sounds the same on every hit. An FM note without a length ends after one step, unless its sustain is 0: then it dies away by itself. Fourteen presets set the source, filter and amplifier pages. The two sounds of a track (SAMPLE and FM) are kept apart while the pattern stays the same one.

| Algorithm | What modulates what | Heard |
| --- | --- | --- |
| 1 | B2 → B1 → A → C | C |
| 2 | B2 → B1; A and B1 → C | C |
| 3 | B1 and B2 → A → C | C |
| 4 | B2 → A and B1; A and B1 → C | C |
| 5 | B2 → B1 → A | C and A |
| 6 | B2 → A; A and B1 → C | C |
| 7 | A → C; B2 → B1 | C and B1 |
| 8 | nothing | all four |

Where an operator is heard, its level is a loudness, else the depth of its modulation.

Each voice then passes through drive (up to 30 dB into a soft clip), bit reduction (16 to 1.5 bits), rate reduction (frames held 1 to 64 long), filter, amplifier and pan. The filter is a state-variable filter that stays stable while it moves: −3 dB at the cutoff, full resonance peaks 18 dB above the passband, which falls by 9 dB meanwhile.

**LFO.** One per track. It moves the stored value of any one parameter (full depth: half the range up and down), or the pitch directly (±24 semitones). FREE runs on, TRIG starts again with every note, ONE runs once, HOLD takes its value at the note and keeps it. With SYNC the speed is a note length, from 16 bars to 1/32, and FREE keeps in step with the song. Its settings can be locked; the step that started last counts.

## 3. Sequencer

### 3.1 Data

Each step of each track stores:

- up to **four notes**: pitch, velocity, length, and **micro offset** (−127 to +127, in 1/256 of a step, so about half a step either way);
- a condition and a probability;
- a **repeat**: the step's notes sound 1–8 times, evenly spread over ½, 1, 2 or 4 steps, with the velocity rising to the step's, level or falling from it. It follows the tempo, and every strike starts the sound and its envelopes again. The next step that plays on the track ends it;
- one optional lock for each of the 48 parameters. There is no limit on the number of locks.

A pattern holds eight tracks of 64 steps, the eight sounds, the effect settings, swing, the lengths and, if it has one, its own tempo. A track may play its own line from another pattern (section 3.7).

### 3.2 Timing

- One step lasts `fs × 60 / (4 × BPM)` frames. Positions are kept as fixed-point fractions of a frame, so the tempo does not drift. Notes start on an exact frame, not on a render block boundary.
- A note's time is `step start + swing delay + micro offset × step / 256`.
- A track evaluates each step half a step before its nominal time. Conditions are decided at that moment and the notes are queued at their final times. Early notes (negative offsets) therefore work everywhere, including the first step of a pattern that follows another.
- On the first step after PLAY there is no earlier time, so a negative offset there plays at zero.
- Swing (50–80%) delays every second step: at `s` percent by `(s − 50) / 50` of a step.
- Tempo: 30.0–300.0 BPM from the internal clock, or USB MIDI clock (section 5).
- **A pattern's own tempo.** A pattern may have a tempo of its own (SETUP, fader 3; OFF in every pattern made before it existed). It sets the tempo when the pattern starts: at PLAY, and when it follows another pattern or a song's row, from its first step on (at most one 32-frame block late). A pattern without one plays at whatever tempo is set. TEMPO, tapped or with the wheel, changes the tempo, and while the shown pattern has one of its own, that too. A pattern chosen while stopped brings its tempo at once. While the clock comes from USB MIDI the patterns' tempos are ignored. After a jump the top line shows the new tempo for a moment.

### 3.3 Polymetre

- Each track has its own length, 1–64 steps, and repeats independently.
- The pattern has a **master length**: 1–1024 steps, or INF. At its end every track returns to step 1. With INF, tracks never realign.
- A queued pattern change happens at the end of the master length. With INF it happens at the next multiple of 16 steps.

### 3.4 Conditions and probability

A step plays when its condition is true **and** its probability (1–100%) succeeds.

| Condition | True when |
| --- | --- |
| `A:B` (B = 2–8, A ≤ B) | this is pass A of every B passes of this track's own length |
| `1ST` | this is the track's first pass since PLAY or the pattern change |
| `FILL` | FILL is held |
| `PRE` | the previous conditional step on this track played |
| `NEI` | the most recent conditional step on the track before this one played (track 1 looks at track 8) |

Each except `A:B` has an inverse (`!1ST`, `!FILL`, `!PRE`, `!NEI`). A step with only a probability counts as conditional for `PRE` and `NEI`. Steps that use `PRE` or `NEI` themselves don't count, so several of them in a row follow the same step.

**FILL** is one switch for the whole sequencer: the state of F1 (or of a MIDI map entry for that key), with no latch and no automatic timing yet (the planned automatic fill sets it for the last of every so many bars). Like every condition it is read when a step is evaluated, half a step early (3.2), so a fill begins and ends with the steps evaluated while it is held; repeats already queued play out. A fill is therefore part of the pattern: the same track holds `!FILL` steps for its normal hits and `FILL` steps for the fill, with their own notes, locks, probability and repeats.

### 3.5 Recording

- **Step entry** works at any time, playing or stopped.
- **Live recording** (REC while playing) writes pad hits to the nearest step and the remainder to the micro offset. Quantize strength is 0–100%: 0 keeps the timing as played, 100 snaps to the step. The same strength can be applied to a track later.
- Fader moves while recording write locks on the trigs that pass (and for 0.3 s after the last movement), not on the track. They are heard from the next pass on.

### 3.6 Songs

Eight songs of up to 64 rows. A row is a **scene**: a pattern, a repeat count (1–32), a mute mask, and for each track the pattern it plays its line from (section 3.7). They are kept in the project's state.

- **The SONG page** (FUNC + RHYTHM, again: back) shows a header line (the song's number; at the end LOOP or STOP) and four rows at a time: number, pattern, times, and a block for each track: filled if it plays the row's pattern, hollow if its line comes from another one, a dash if muted. Under them, the cursor's row says which track comes from where (`T6:A3`). UP and DOWN choose the line, LEFT and RIGHT the field, the wheel its value. Changing a row's pattern with the wheel keeps the tracks that come from elsewhere.
- The keys under the display: **ADD** puts in a row after the cursor with the scene of now (the pattern shown, each track's pattern, the mutes), **SET** writes it into the row at the cursor, **DEL** (twice) takes it out. So a song is made by playing: choose a pattern, give tracks their lines from other patterns, mute what should be quiet, ADD.
- **PLAY** on the page plays the song from the row at the cursor. A row lasts its pattern's master length times its repeats (16 steps when the master length is infinite); tracks with their own lengths are not realigned between rows. A row's mutes apply at its first step, to the block, and so do its tracks' patterns. At the end the song loops or stops. Choosing a pattern while it plays leaves the song; STOP ends it.

### 3.7 A track's own pattern

A track may play its own track of any of the 64 patterns instead of the one of the pattern that plays (the **main** pattern): the drums from A1 and the bass from A3. It brings its steps, sound, locks and length. The main pattern keeps the effects, swing, tempo and master length, and its name stays in the bar.

- **TRACK + RHYTHM + pad**: the selected track takes its line from that pattern of the bank shown (choose the bank first with RHYTHM + status key: with TRACK held, status 3, 4, 7 and 8 are phantoms). The main pattern's own pad makes the track follow it again. At once when stopped; while playing at the next boundary, where a pattern change would happen (the end of the master length; with INF the next 16 steps). The pads show the track's pattern, the one it waits for blinking, and the patterns that have something in that track.
- **RHYTHM + pad** changes the main pattern and takes every track along. Asking for the one that plays while tracks come from elsewhere brings them all back at the next boundary.
- **What is edited is what is heard.** Faders, steps, the wheel, copy and paste of a track, live recording and quantize work on the track's line in the pattern it comes from. The bar shows that pattern after the track's number: `T6<A3 SOURCE`.
- **While RHYTHM is held** the display shows each track's pattern, its sound's name and whether it is muted, and what a pad will do. With TRACK too, the selected track is inverted.
- RHYTHM + F4, F3 and F2 keep, bring back and undo what is heard: the main pattern, and the line of every track that comes from another one (section 6). Copying, pasting and clearing a pattern (RHYTHM + REC, PLAY, STOP) is the main pattern's own tracks.
- STOP forgets a line that waits, as it forgets a pattern that waits. PLAY keeps the tracks' patterns. They are kept in the project's state; a state from before them reads as every track following.
- A track that changes its line starts its passes again (conditions 1ST, A:B).

## 4. Effects and routing

```
 track ─ route ─┬─> MAIN bus ───> compressor ──┬─> MASTER fader ─> soft limit ─> line out
   │            └─> PHONES bus ─> same gain ───┴─> BALANCE ──────> soft limit ─> headphones
   └─ sends ──> chorus, delay, reverb ──> both buses
```

Their settings belong to the pattern, like its sounds, and are saved with it. A pattern from before they existed, or with values that meant something else, gets the defaults.

- **Chorus:** two moving taps a side. Speed 0.05–5 Hz, depth, feedback, width, low cut, send to reverb, level.
- **Delay:** follows the tempo. Time from 1/64 to two bars with dotted and triplet values, stereo or ping-pong; feedback, width, low cut and high cut in the loop, send to reverb, level. At full feedback the sound goes on without growing. A new time is faded to in 12 ms without a change of pitch. A time longer than the memory (5.9 s) is halved until it fits.
- **Reverb:** input diffusion into an eight-line modulated feedback delay network. Decay (0.2–20 s), size, pre-delay (0–200 ms), modulation, low cut, high cut (down is darker), level. Size and pre-delay are faded to when they change.
- **Compressor:** threshold (OFF at the top, then 0 to −40 dB), ratio (1.5:1 to a limiter, 4:1 at the start), attack (0.1–100 ms), release (20 ms – 1 s), make-up (0–18 dB), dry/wet, a low cut for what it listens to, and whether that is MAIN or one track. The knee is always 6 dB. The display shows the gain reduction. A track it listens to counts before its LEVEL, so a silent track can make the others pump.
- **One gain for both outputs.** One detector listens, and its gain is applied to both buses. With every track on BOTH, the two outputs are identical before the MASTER fader.
- **Sends** go after level and pan, by the square of the amount (half way is −12 dB). They can be locked and moved by the LFO. What the effects return goes to both buses. **A track that is only on PHONES sends nothing**, so no part of it is ever in the main mix.
- **Throw.** While EFFECT and a track's pad are held, that track goes into the current effect at full level, whatever its send says. The pad plays nothing then. It ends with the pad.
- An effect that nothing is sent to sleeps after its tail has ended and costs nothing.
- **Soft limit.** The last thing before both outputs: nothing below 0.7 of full scale is touched, nothing passes full scale.
- **Metronome.** FUNC + TEMPO turns it on and off, SETUP has its level. A click on every beat of the pattern, a higher one on the bar, fading in about 30 ms. LOW, MID and HIGH put its peak at 0.25, 0.5 and 0.9 of full scale: about 8 LU under a factory piece, 2 under and 3 over, so that MID is heard over the music. It is always on the PHONES bus, so BALANCE fades it as printed, and on MAIN too unless the METRONOME switch is at PHONES ONLY (GP8[10] is 1 there, **hardware**, 2026-12-03). The compressor does not touch it.
- **BALANCE knob** (panel message `C2`, 0–127, **hardware**). It blends the headphones between the MAIN bus (MASTER end) and the PHONES bus (CLICK end).
- **PHONE JACK**, on SETUP, belongs to the project: `MON` is the monitor described so far. With `OUT2` the headphone jack is a second output: only the tracks on PHONES or BOTH, without effects and compressor, and BALANCE does nothing (turning it says so).

## 5. USB MIDI

The app is a class-compliant USB MIDI device with one input and one output port, next to the serial port and the USB storage. It needs no driver on macOS, Windows, Linux or iOS. There is no DIN MIDI: the R8 has no such jack.

| Message | Received | Sent |
| --- | --- | --- |
| Notes | Channels 1–8 play tracks 1–8; note 60 is the track's own pitch, the velocity is used as it is. Channel 10 plays tracks 1–8 from notes 36–43 | Each track can send its notes on its channel instead of, or as well as, sounding |
| Control change | CC 16–63 on channels 1–8 set the track's 48 parameters, in the order of section 2.2 | Fader moves, when turned on |
| Program change | On channel 16: queue pattern 1–64 | When a pattern starts, when turned on |
| Clock, Start, Stop, Continue, Song Position | Followed when the clock source is USB | When turned on |
| All Notes Off, All Sound Off | Releases, silences the track | – |

**An assignment of the player's own.** The project holds up to 64 entries (`midimap.h`). Each one says: this controller, note or pitch wheel, on this channel or on any, does that. A message with an entry no longer has the meaning in the table above; one control may have several entries.

| It can | With |
| --- | --- |
| Set a track parameter or an effect | A range from lo to hi, also backwards. The track is a fixed one or the one that is selected |
| Play a track, or play a track like a keyboard | The note's velocity; a button of a controller (CC) sounds while it is down |
| Turn a mute on and off, queue a pattern | A press |
| Set the tempo | Between two tempos |
| Be a key, a fader or the wheel of the R8 | A fader with a step held makes a lock, as the real one does. The wheel wants an endless knob that sends 1 and 127 |

The entries are made in the browser (`web/`), by choosing a target and moving the control, and come to the R8 in the project file. The R8 has no page for them: naming 64 entries with five keys and a wheel would take longer than fetching a computer. *(Open: a short "learn" on the R8, if somebody misses it.)*

- Defaults: notes and control changes received; clock sent; clock source internal; everything else off. *(Open: other defaults may suit better.)*
- Notes received while live recording are recorded like pad hits.
- Endpoints: bulk IN `0x82` and bulk OUT `0x01`, 64 bytes. They are the only halves of the controller's four endpoints that the serial port and the storage leave free. The main loop serves them, so an incoming note can wait while a file is being read or written.
- A clock that starts at another tempo than the last one is followed from its second step. Measured on the R8 (2026-12-04, `tools/drumbench.py`): notes received sound within ±0.4 ms of even, clock ticks go out within 0.6 ms, steps following a clock stay within 1.2 ms.
- When nothing has read the output port for 0.1 s, messages are dropped instead of queued, so that a program opening it later gets no old clock ticks.
- **Test port.** The same MIDI input, with the Forth words over the serial port, lets a computer play the instrument while an audio interface records it (end of section 10).

## 6. Samples and files

- Card folders: `R8DRUM/SAMPLES/` (WAV files, in folders as deep as a path of 47 characters allows) and `R8DRUM/PROJECTS/`.
- WAV files: mono or stereo, 8–96 kHz (played at their own rate), 16, 24 or 32-bit integer, 32-bit float, also in the extensible format; converted to 16 bits as they are read. 8-bit files are refused with a reason, as is anything else that is not read.
- **Sample memory** is 48 MB: about 9 minutes of mono at 44.1 kHz. Slots 1–8 hold the built-in kit, slots 9–128 files and recordings. Each new sample goes after the last; a slot that no pattern, checkpoint or clipboard uses is let go when memory or slots run out, and the rest is moved together while the sequencer is stopped.
- **The project names its samples** by their path in `R8DRUM/SAMPLES/`, and loads them when it is opened. A missing file is counted (`INIT: 2 MISSING`); its name stays, so the file can come back.
- **The SAMPLE page** (ON/OFF 1, again: back; its light shows it) has two views on the keys under the display.
  - **CARD** lists a folder: subfolders first, then WAV files, by name, with their sizes. UP, DOWN and the wheel move, RIGHT goes into a folder, LEFT out. The file the cursor is moved to, or the first one of a folder just entered, is loaded onto the selected track after a quarter second's rest and heard once (while playing: in the beat). Opening the page or the CARD view tries nothing. Trying file after file reuses the memory of the last one tried. What is heard stays: leaving the page or the track keeps it, **EXIT** puts the track's sample from before back.
  - **REC** records into a new slot of the selected track. Faders: length (1–64 steps at the tempo when it starts, or FREE until REC again or memory is full) and threshold. Lists: from (IN 1+2 as stereo, IN 1 or IN 2 as mono, MAIN: the line-out signal, for resampling), start (REC KEY: at once; LEVEL: the first frame over the threshold; BAR: the next bar of 16 steps while playing, on the frame its first step sounds), normalise (to −1 dB). REC starts or arms, again ends. The REC light blinks while it waits and is on while it records; the meters show what would be recorded (both inputs, or the main output's left and right for MAIN) and the threshold, and the seconds recorded so far appear under the lists.
  - A recording becomes the track's sample with start and end at the ends; trimming is START and END, which can be locked. It is written to the card at once as `R8DRUM/SAMPLES/REC/RECnnn.WAV`. When the card cannot take it, it stays in memory only and the display says so.
- **Monitoring:** ON/OFF 2 sends both inputs to both outputs, light on.
- **Projects** are saved in place, by themselves. A project is one file, `R8DRUM/PROJECTS/<name>.R8D`, created once at its full size (about 16 MB); after that only its own data blocks are overwritten, never the FAT or a directory. The first one is created when the user asks for it with the PROJECT key, not before. A card's first project is called INIT, the player's own place to start beside FACTORY; the ones after it P01 to P99. The PROJECT page lists FACTORY, INIT, then the others by name.
- **What is in it:** the project's state (name, tempo, pattern, mutes, settings, the samples' names, the songs, each track's pattern and each song row's, and 512 bytes that hold the browser version's MIDI map as it came, so that the R8 and the browser read each other's projects whole; a state saved before any of these existed is read, and what it lacks is empty or follows the pattern; a longer state from a newer version is read as far as this one knows it, and saving drops the rest; songs that point past the patterns are brought back within them when the project opens) and the 64 patterns, each with a header block of its own (magic, format, project number drawn at creation, pattern, generation, size, CRC-32). Every one exists twice, A and B, in two regions of the file that are megabytes apart. Saving writes the data of the older copy, waits for the card, then writes its header. Loading takes the newest copy whose CRC is right. A power cut therefore loses at most the last save of one pattern, and blocks left over from deleted files cannot be taken for a pattern, because the project number does not match.
- **The PROJECT page** lists the projects. The wheel chooses, ENTER loads the chosen one (as on the stock R8), the keys under the display are LOAD, SAVE (with no project open: makes the first one from what is in memory) or COPY (goes on in a new project, the old one stays as it is), and NEW (empty patterns). LOAD and NEW need the sequencer stopped, and a second press when they would lose patterns that are only in memory.
- **Where it stands:** `A1*` in the top line: not on the card, or not yet; `A1!`: the card does not take it, tried again every five seconds; `A1`: safe.
- **When:** the pattern shown is summed a little at a time from the main loop. When the sum has changed and stayed the same for a moment, or for five seconds at most, the pattern is copied and the copy written in pieces of a few milliseconds, also while playing. Changing the pattern or the project, STOP looks at once instead of waiting; the power switch and `RELOAD` save everything before they go on.
- **Checkpoints and undo:** RHYTHM + F4 keeps the pattern as it is now, with the line of each track that plays from another pattern (into that pattern's checkpoint; a pattern without one gets all of it); RHYTHM + F3 goes back to that at once, also while playing, so that it can be used to break something for eight bars and return. Nothing asks first: RHYTHM + F2 takes it back, and again brings it back. The same key undoes clearing and pasting a pattern or a track, loading the demo, quantizing and a checkpoint made by mistake: one step, the last of them. Checkpoints work without a project, from memory; with one they are kept on the card too, in copies of their own.
- **Safety:** before each save the card is mounted again, the file is found by name, mapped, and its first block is compared with the project number, in case another card has been put in. Nothing is written while a computer holds the card. At start the project opened last is loaded (a counter in the states).
- The USB key shows the card to the computer, writable, so that samples can be copied onto it (the other apps show it read-only). Nothing on the card is read or written while the computer holds it: loading, saving, the sample list and recordings wait or say so.

## 7. Panel

| Control | Function |
| --- | --- |
| Status keys 1–8 | The eight steps of the current page. Press: add or remove a trig. Hold: edit that step. Held for half a second the display says STEP EDIT, and a trig held that long stays when it is let go, even if nothing was changed |
| Status LEDs | Green: trig. Orange: trig with locks, a condition, a probability or a repeat. Red: the playing step. Off: empty |
| Pads 1–8 | Play and select a track. The light flashes on every trigger |
| Faders 1–8 | In the mixer (TRACK, and at power-on): the eight track levels. Else the current parameter page of the selected track. Both with pickup |
| MASTER fader | Line-out level |
| **Hold step + fader** | Set a lock. The value is the fader position, without pickup |
| **Hold step + wheel** | Lock the step's sample, or what the wheel chooses on this page. After a fader: refine that lock |
| Hold step + UP/DOWN | Velocity of the selected note, the same way |
| Wheel | Choose the track's sample, or the page's other lists. After a fader: refine its parameter. In the mixer: the selected track's level |
| Cursor keys | Which list the wheel chooses from |
| Hold step + LEFT/RIGHT | Micro offset of the selected note: LEFT earlier, RIGHT later. A tap moves it 4/256 of a step; with the wheel it moves 1/256 per click, faster when turned fast, but only in that key's direction. The display also shows it in ms |
| ENTER | On the PROJECT page: LOAD. Elsewhere the STEP page, and back: the held step's condition (wheel), probability, length, repeat, velocity and note pitch. With a step held, pads 1–4 select one of its notes |
| Keys under the display | SRC (again: SRC 2), FLT, AMP, FX (again: LFO) |
| F3, F4 | Previous, next step page |
| MASTER status key | **FUNC**, held |
| FUNC + step | Make that step the track's last |
| FUNC + pad | Select a track without playing it |
| FUNC + SRC | Change the track between SAMPLE and FM |
| Hold step + REC, PLAY, STOP | Copy, paste, clear that step |
| FUNC + REC, PLAY, STOP | Copy, paste, clear the track |
| RHYTHM + REC, PLAY, STOP | Copy, paste, clear the pattern. Clearing removes the steps and keeps the sounds |
| PLAY, STOP, REC | Play from step 1 (also while playing), stop (again: silence all voices and tails), live recording |
| REPEAT/STOP + pad | Mute or unmute the track. Pad lights show the unmuted tracks while held |
| FUNC + REPEAT/STOP + pad | Solo: only that track plays. On another pad the solo moves there; on the only one left, the mutes from before come back. REPEAT/STOP + pad adds tracks to it. It is the mutes, so it shows and goes into a song row like them |
| F1 (held) | FILL |
| F2 | KEYS mode: the pads play the selected track, chromatically or in a scale. Held with the wheel: the scale. UP/DOWN shift the keyboard by an octave, LEFT/RIGHT by one key. Holding a step and playing pads puts those notes on it, or takes them out again |
| F5 | Remove all locks from the held step; on the STEP page, reset its condition, probability and repeat. On the SETUP page without a step, twice: move the selected track's notes towards their steps by the quantize strength |
| RHYTHM + F5, twice | Load the demo in place of this pattern |
| RHYTHM + pad, + status key | Select a pattern, a bank; every track goes with the pattern. At once when stopped; while playing, at the end of the pattern. Asking for the one that plays takes the request back, and brings back the tracks that play from elsewhere |
| **TRACK + RHYTHM + pad** | The selected track plays its line from that pattern; the playing pattern's pad: it follows again (section 3.7) |
| RHYTHM + REW, FF | The previous, next pattern, like RHYTHM + pad. Alone REW and FF do nothing |
| TRACK | The mixer, and back to the parameter page, when it is released within half a second with nothing else pressed (so that it can be held with RHYTHM). Holding a step in the mixer shows the parameter page, so that locks always work |
| PAN/EQ | The pan view, like the mixer: the faders are the eight positions, the wheel chooses where the selected track goes. Again: back to the parameter page |
| EFFECT | The last effect and view (at power-on the delay's sends), and back to where it was pressed. It acts when it is released within half a second, so that it can be held |
| Keys under the display, in the effects | Chorus, delay, reverb, compressor. The first press shows its **sends**, a fader per track with pickup, the same key again its **sound**. The compressor has only a sound. With a step held: the FX page with that step's sends |
| Hold EFFECT + pad | Throw that track into the current effect (section 4). With the compressor: into the last of the others |
| Hold EFFECT + REC, PLAY, STOP | Copy, paste, set to the defaults the sound of that effect. RHYTHM + F2 undoes it |
| Hold TRACK + REC, PLAY, STOP | **Planned, not built.** Copy, paste, reset the selected track's sound: the engine, sample or FM preset, every page's parameters, level, pan and sends. Reset gives what a new pattern has on that track. Its steps, notes, length and locks stay, except the SRC locks when the engine changes (as with FUNC + SRC). RHYTHM + F2 undoes it. TRACK + PLAY then no longer starts playback |
| FUNC + TEMPO | Metronome on and off |
| PROJECT | The PROJECT page, and back (section 6) |
| RHYTHM + F4, F3, F2 | Keep a checkpoint of what is heard, go back to it, undo (section 6) |
| TOOL | The SETUP page, and back: swing, quantize strength, the pattern's own tempo, master length, pad response, clock in and out, the track's notes to MIDI, metronome level, headphone jack |
| ON/OFF 1 | The SAMPLE page, and back: samples from the card, recording (section 6) |
| ON/OFF 2 | Input monitoring on and off |
| EXIT | On the SAMPLE page: put back the sample the track had before the one being tried |
| FUNC + RHYTHM | The SONG page, and back (section 3.6). PLAY on it plays the song |
| TEMPO | Tap tempo. Held, with the wheel: BPM. Both also change the pattern's own tempo, if it has one (section 3.2) |
| Footswitch | Play/stop |
| USB | Show the card to the computer |

**Faders and wheel.** Faders set quantities; the wheel chooses from lists. Both lock when a step is held.

| Page | Wheel | Faders 1–8 |
| --- | --- | --- |
| SRC, SAMPLE | Sample (loaded slots only), play mode | Tune, start, end, loop point, pitch envelope amount and decay, fade in, velocity to start |
| SRC 2, SAMPLE | The same | Loop crossfade, velocity to tune, start jitter, stereo width, –, –, –, – |
| SRC, FM | Preset (not lockable), algorithm | Ratio C, ratio A, ratio B, detune, feedback, level A, level B, – |
| SRC 2, FM | The same | A attack, decay, end; B attack, decay, end; pitch envelope amount, decay |
| FLT | Type | Cutoff, resonance, envelope amount, –, attack, decay, sustain, release |
| AMP | Voice mode | Attack, decay, sustain, release, level, pan, velocity amount, – |
| FX | Route, choke group | Drive, bit depth, rate reduction, chorus, delay, reverb sends, –, – |
| LFO | Destination, wave, trigger mode, tempo sync | Speed, depth, start phase, fade in, –, –, –, – |
| STEP (ENTER) | Condition; after the repeat fader: the steps it is spread over | Probability, length, repeat, repeat ramp, velocity, note pitch, –, – |
| SAMPLE: REC | From, start, normalise | Length, threshold, –, –, –, –, –, – |
| SETUP (TOOL) | Master length, pad response, clock in, clock out, notes to MIDI, metronome, headphone jack | Swing, quantize strength, pattern tempo (bottom: OFF), –, –, –, –, – |
| EFFECT: chorus | – | Speed, depth, feedback, width, low cut, –, to reverb, level |
| delay | Time, stereo or ping-pong | Feedback, width, –, –, low cut, high cut, to reverb, level |
| reverb | – | Decay, size, pre-delay, modulation, low cut, high cut, –, level |
| compressor | What it listens to | Threshold, ratio, attack, release, low cut of what it hears, –, make-up, dry/wet |

- Tune and fine are one control. The fader sets semitones, the wheel then moves in cents and carries into the semitones. The display shows the sum, as in +12.25.
- After a fader has moved, the wheel refines its parameter (underlined). It goes back to the list with a cursor key, another track's pad, a page key, or by pressing or releasing a step. So the first thing the wheel does on a held step is always the list. A page without a list starts with the wheel on fader 1.
- In the effects the most used control is on fader 1. Faders 5 and 6 are the low and high cut, 7 is what goes on to the reverb, 8 is how much there is.
- A cursor key on a held step gives the wheel to that note's time or velocity until the step is released. Keys are never released at exactly the moment the wheel stops, so clicks that belong to a turn already ended (a step or TEMPO released) are dropped, for at most 0.4 s.
- A note's own pitch is set in KEYS mode or on the STEP page. The TUNE lock tunes the whole step.
- No gesture needs a step, FUNC and a fader at once: two hands cannot hold status 1 and MASTER and still move a control.
- FUNC before a step sets the length; a step before FUNC edits the step.

**Held keys** (**hardware**, 2026-12-03). A held status key does not disturb the faders, the wheel or other keys, and four keys held in one matrix row report correctly. Three held keys on the corners of a matrix rectangle report the fourth as well: status 1 + 2 + 5 gives 6, MASTER status + status 5 + REC gives REW, RHYTHM + status 3 + 4 gives TRACK, so TRACK + RHYTHM + status 3 or 4 (or 7, 8) gives the other one. The phantom often arrives first, and nothing tells it from the real key (appendix A of the writeup). So:

- The app ignores every press that makes three corners of a rectangle, the real one and the phantom, and shows TOO MANY KEYS HELD.
- No function may need three keys that make such corners. That is why copying a held step has no FUNC: with step 8 and FUNC held, REC and PLAY (copy and paste) look the same.
- Pads and TEMPO are outside the matrix and combine with anything.

Pads that strike in the same scan arrive as one message with one shared velocity (**hardware**).

**Pad response.** The pads report about 8–40 for soft, 65 for normal and at most 108 for hard strikes (**hardware**). Used directly (LOW), a normal strike is 10 dB below full level. MID, the default, and HIGH bend the curve up, to 3 dB and less than 1 dB below it. FIXED always gives 127. Live recording stores the velocity after the curve.

### Display

The display is a map of the controls: what stands over a fader belongs to it, and what stands over a key is what the key does.

| Rows | Content |
| --- | --- |
| 0–8 | The bar, inverted: the pattern, `*` while the card does not have it and `!` after a card error (while playing, the one that waits, `A1>A2`); the track and the page (`T6<A3`: the track's line comes from A3); what the wheel chooses now. While a control moves: its full name and value, with an arrow while a fader has not picked the value up. Messages also come here |
| 10–25 | Pictures of what the faders below them do: the sample with start, end and loop, the envelopes, the filter's response, the LFO's wave, the FM operators, the echoes, the reverb's tail, the compressor's curve and gain reduction. And the page's lists, the one the wheel turns inverted, `*` after a locked one |
| 27–39 | A bar for each fader. Values with a centre grow from it. A line across shows where the real fader stands until it has picked the value up. Dotted: this fader has no use here |
| 41–45 | Their names, three letters. Inverted: locked on the held step. Underlined: the wheel refines this one |
| 49–53 | The four keys under the display, the current page inverted |
| 56–63 | The selected track's 64 steps, two pixels each: trigs tall, with a dot if they have locks or conditions; the playing step, the length, and a line under the page the status keys show |

- The mixer, the pan view and the sends have eight tall bars over the faders, with the track numbers under them, the selected one inverted. A muted track is dotted.
- The bar over a fader that is moving is inverted, so the hand and the eye find each other.
- While LEFT or RIGHT is used on a held step, a window shows the note's place on a ruler from half a step early to half a step late. UP and DOWN show its velocity the same way.
- A note sign after the track's number means that the pads are KEYS.
- While RHYTHM is held: eight columns, a track each, with its pattern, its sound's first letters and a bar (a thin line: muted); two lines say what a pad will do. With TRACK held too, the selected track is inverted and the pads choose for it alone.
- When the bar is short of room, the value on the right gives way first, down to four letters, then the title.
- `TOP?` on the Forth prompt prints the bar as text, `LCD-DUMP` the whole display.

## 8. Architecture

### 8.1 Interrupts

| Level | Trigger | Work |
| --- | --- | --- |
| High | Timer 1, 8 kHz | Refill the McASP write FIFO from the output ring, move the read FIFO's frames into an input ring, poll the panel UART, request a render when the ring has room |
| Low | Raised by software | Render one 32-frame block: sequencer, voices, effects, buses; then take a block of input when 32 frames are there, for the meters, monitoring and recording (`rec.c`), which writes after the limiter. The high level can interrupt it |
| Main loop | – | Display, LEDs, keys, files, USB, Forth |

The McASP start-up, channel alignment and underrun recovery are the sampler app's (`cbuild/sampler/looper.c`), unchanged; so is the receiver's set-up, as the stock firmware leaves it. The input waits until a whole block has arrived before it is taken, which gives it a cushion of up to one block once, at the start. An overrun of the read FIFO restarts the receiver (`REC-STAT` counts it). The LED messages go out from the main loop without blocking.

The path from a pad message to the sound is about 2 ms by design (one to two blocks plus the FIFO), without the panel processor's own scan time.

The app sets the audio clock to 44.1 kHz when it starts: the stock firmware leaves it at the rate of its last project, and nothing else tells the app which one that was (**hardware**, 2026-12-04: it was 48 kHz, and everything had played 8.8% fast). While it runs it measures the real rate against the CPU's clock and sets it again if it is off by more than 1%.

### 8.2 Memory

| Region | Use |
| --- | --- |
| L2, 176 KB | Interrupt code, per-sample loops, voice and effect state, sine table |
| `0xC0000000`, 1 MB (`.ddrtext`, `.ddrdata`, `.ddrbss`) | User interface, files, parameter names, Forth |
| `0xC0400000`, 4 MB | Patterns |
| `0xC0800000`, 4 MB | Their checkpoints |
| `0xC0C00000`, 4 MB | Save snapshot, effect delay lines (to `0xC0EC8000`); at `0xC0FF0000` the sample names kept over `RELOAD` |
| `0xC1000000`, 48 MB | Samples |

`RELOAD` keeps the memory. Without a project, or when saving it failed, stopping the app leaves a checksum, the tempo and the pattern's number at `0xC0FFFFE0`, and the next start keeps the 64 patterns if they match, and loads the samples they had from the card again. With everything saved it reads the project from the card.

### 8.3 CPU budget

8163 cycles per frame at 44.1 kHz and 360 MHz. Acceptance: at most 75% in the worst case, with no underruns. Measured in the simulator (`tools/test_drum_cycles.py`), which has no caches, so the R8 will need more *(M2: measure there)*:

| Work | CPU |
| --- | --- |
| 16 stereo sample voices, plain | 20% |
| 16 stereo sample voices: moving LP24, drive, bits, rate reduction, LFO | 60% |
| 16 FM voices, the same | 55% |
| Reverb alone | 3% |
| 16 FM voices with everything, all sends and the compressor | 58% |
| 32 plain notes starting in one 32-frame block | 49% of that block |
| 32 FM notes with all of it starting in one block | 89% of that block |

On the R8 (2026-12-04, all 16 FM voices with everything, 32 notes on every step at 300 BPM): 55% without effects, 70% with all three sends, 73% with the compressor as well, no underruns. The margin to the 75% is small.

### 8.4 Source files

The engine is portable C with no R8 code, so the same files build for the R8 and for a computer, as `cbuild/blippoo/bp.c` does.

| File | Content |
| --- | --- |
| `params.[ch]` | The 48 parameters and those of the effects: names, ranges, curves, values as text |
| `pattern.h`, `seq.[ch]` | Data structures; clock, polymetre, conditions, event queue, songs, each track's pattern |
| `engine.[ch]`, `fm.[ch]`, `strip.[ch]` | Voices and their allocation, envelopes, LFO, samples; FM; filter, drive, bit and rate reduction. Renders 32 frames into the MAIN and PHONES buses |
| `fx.[ch]`, `fx_reverb.[ch]` | Delay, chorus, compressor, limiter; reverb |
| `control.[ch]` | What joins the panel, MIDI and the engine: clock, pads, transport |
| `audio.c`, `vectors.asm` | McASP and the two interrupt levels |
| `ui.[ch]`, `gfx.[ch]` | The panel and the pages; drawing |
| `project.[ch]`, `card.c` | Projects and how they are saved; the card's sample folders |
| `pool.[ch]` | Sample memory and slots, WAV files |
| `rec.[ch]` | Recording and monitoring the inputs, in the audio interrupt |
| `kit.[ch]`, `main.c` | The built-in sounds and the demo; core hooks, Forth words for diagnosis |
| `host.c`, `test_*.c` | Rendering and unit tests on a computer |

Shared files that change, each with its existing tests run again:

- `cbuild/forth/usb.c`: the MIDI interfaces and endpoints, compiled only for apps that ask for them.
- `cbuild/synth/panel.[ch]`: a held state and release events for every key. Today only presses are queued.
- `cbuild/forth/fat.[ch]`: `fat_write_some()`, which overwrites data blocks of a mapped file and nothing else, and `fat_reserve()`, which makes a file without writing its data.

## 9. Not in version 1

DIN MIDI and analog clock, MIDI over anything but USB, per-track speed, more than one step of undo, time-stretching, locks on the effects' own sound (their sends can be locked), and streaming samples from the card. The project format carries a version number so these can be added.

## 10. Milestones

| | Content | Accepted when | Where it stands |
| --- | --- | --- | --- |
| M0 | The repository's own firmware and apps run on this unit | They start and play on the R8 | Done, 2026-12-03 |
| M1 | This document; panel tests | Held keys, pads and switches are measured | Done, 2026-12-03, except pads struck while a status key is held |
| M2 | First playable version: eight sample tracks, steps, pads, LEDs, **USB MIDI**; cycle benchmarks for FM and reverb | It plays in time on the R8 without underruns, notes and clock work over USB MIDI, and the voice count is fixed | Accepted by the player, 2026-12-03 |
| M3 | The complete sequencer | Section 3 works on the R8 | Runs on the R8 since 2026-12-04; not yet judged by the player. A track's own pattern (3.7), added 2026-12-06: tested on the computer and in the simulator; on the R8, stopped and silent, keys sent over USB: TRACK + RHYTHM + pad gives a track another pattern's line and takes it back, the RHYTHM overview, `T2<A1` in the header, TRACK opening the mixer on release and not after a long hold. Not yet tried while playing, nor with a song of scenes |
| M4 | FM and the complete voice strip | Section 2 works on the R8 | Runs on the R8 since 2026-12-04; not yet judged by the player |
| M5 | Effects and routing | Section 4 works, and a PHONES-only track is absent from the line out | Runs on the R8 since 2026-12-04, worst case 73% CPU without underruns; not yet played |
| M6 | Projects, sample browser, recording, songs | Section 6 works, and the card passes `fsck_msdos` after interrupted saves | Tested on the R8, 2026-12-06: browsing and previews, recording MAIN from the next bar and IN 1+2, IN 1, IN 2 at once and on a level, projects with their samples, songs, `fsck_msdos` after saving; interrupted saves in the simulator only; not yet played |
| M7 | Optimisation, battery behaviour, user guide | One hour at full load with no underruns | Not started; the player's guide (GUIDE.md) exists |

### Testing with an audio interface

Once the panel mapping is settled, a computer can run and measure the instrument without anyone at the panel:

- The R8's line out, and its headphone out on a second pair of inputs, go to an audio interface (here an Arturia AudioFuse Studio). One pair of the interface's outputs goes to the R8's inputs for sampling tests.
- A script (`tools/drumbench.py`, with `multirec` and `midiio`) plays the instrument over USB MIDI or Forth, records both outputs and checks them: onset times against the pattern (to about 0.1 ms), levels, distortion and noise, left and right, isolation between the two outputs, reverb decay, compressor curves.
- Cables are connected and gains set by the person. The script never changes the interface's settings or its place as the computer's default device, and it starts at a low level.
