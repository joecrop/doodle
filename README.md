# Doodle

Sixteen instruments for the M-VAVE FM-1, each a little moving picture you play, with a mixer, tracks, chords and a loop recorder.

Doodle is built on [h1 by Jake Handy](https://github.com/jakehandy/h1) and
[Robert Kossessa's fork of it](https://github.com/Robert-K/h1), and has nearly everything in both, plus the changes below.
It was called h1 (joecrop fork) until 0.13. Found a bug in Doodle? [Report it here](https://github.com/joecrop/doodle/issues), not to them.

[Install](#install) it from this repo's [latest release](https://github.com/joecrop/doodle/releases/latest).

## What Doodle adds

<p>
<img src="docs/img/mixer.png" width="200" alt="The mixer: a fader for each layer, LIVE at the right, and the four knobs of the layer held"> <img src="docs/img/tracks.png" width="200" alt="TRACKS: a row for each layer along the loop, a take solid and its repeats in outline"> <img src="docs/img/moves.png" width="200" alt="MOVES: a layer's four knobs and its volume along the loop, and the knobs that set its sound"> <img src="docs/img/masterfx.png" width="200" alt="MASTER FX: REVERB, SIZE, DAMP and FILTER"> <img src="docs/img/chords.png" width="200" alt="CHORDS: a chord as four strands of a river running down to a beach"> <img src="docs/img/mochi.png" width="200" alt="MOCHI: a cat playing a keyboard">
</p>

- **A mixer:** hold PLAY, and every recorded layer has its own volume, pan, reverb and echo. Hold a layer's white key and turn the four knobs; tap it to mute, tap it twice to solo. LIVE is what you're playing, and turning it down leaves your recordings alone
- **TRACKS:** see where each recording sits in the loop, move it, nudge it, or have it repeat. A take stays where you played it, and a step pattern plays along with the loop. See [Tracks](#tracks)
- **Recorded knobs:** turn a sound knob while you record and it plays back with the layer; fade a layer's volume the same way. The MOVES screen shows every line of a layer, clears them, and has the knobs that change the layer's sound after it is recorded. See [Moves](#moves)
- **MASTER FX:** press FX twice for a reverb over the whole mix, the size and damping of its room, and a filter over everything. See [MASTER FX](#master-fx)
- **Chords:** hold ARP and each white key plays a whole chord, with 20 sets of chords to choose from, the black keys to alter them, and seventeen progressions that play by themselves, voiced as a hand would. See [Chords](#chords)
- **B-SIDE, a new instrument:** one key is a whole chord, with drums and a bass that follow it, on two record players, in thirteen styles, the chords on any instrument. They play on, with a progression if you like, while you solo on another instrument. See [B-side](#b-side)
- **MOCHI, a new instrument:** electric pianos, a Rhodes and a Wurlitzer through their amps and pedals, played by a cat

### Changes from Robert-K's fork

- **ORBIT and HAUNT are gone**, to make room for MOCHI and the chords, and with MOCHI and B-SIDE there are sixteen instruments. Loops, slots and settings saved by an earlier version don't load
- **A short take over a longer loop plays once, where you played it.** It used to repeat over the whole loop; TRACKS can still have it do that
- **Steps and the loop play together** with LAYERS on. Changing between LOOP and STEP no longer stops the music
- **Solo is a double tap.** Holding a layer's key only selects it for the knobs
- **A recording keeps the sound it was played with.** An instrument's volume, echo and reverb no longer move the layers already recorded on it: the mixer does
- **FX pressed again opens MASTER FX** instead of going home. A third press, or HOME, goes home

## What Robert-K's fork adds to h1

- **Velocity from the keys:** notes play louder the harder you press, no hardware mod
- **Effects per instrument:** each instrument keeps its own echo and reverb, so changing instrument no longer changes the effects on the loop
- **MIDI clock:** follow a DAW or drum machine's tempo, or send yours to them
- **Save slots:** store the loop and every setting in one of eight slots, and switch between them (SAVE or SEL + a white key)
- **Loops of any length:** no need to set the bar count first; the loop ends on the bar where you press REC again
- **Tempo-synced LFO:** or one that restarts with each note
- **Tap tempo:** hold EDIT and tap the first key
- **Undo:** hold REC to remove the last layer you recorded
- **Pinned layer view:** hold PLAY a bit longer and the layer view (now the mixer) stays open after you let go
- **Battery gauge:** hold HOME and the white keys show the charge
- **Lighter on the CPU:** stacked layers cost up to half as much, so busy loops crackle less

### Changes from h1 in Robert-K's fork

- **Resets:** hold ENV to reset the algorithm, two seconds for the instrument, four for everything. SAVE is for the slots now; a tap still saves the settings.
- **Velocity:** the keys play at touch velocity from the start. Set KEY VEL on the PLAY page to 127 for the old fixed velocity.
- **PLAY page:** FX (EACH or ALL) is gone, since every instrument has its own effects. CLOCK takes its place.
- **USB recording:** always at full level. MASTER only sets the speaker and headphones.
- **Octaves:** three each way, and notes you hold move with the octave.

Custom firmware for the M-VAVE FM-1. Sixteen instruments with dynamic visuals. Eight algorithms 
and four live knobs, plus a loop recorder, a step sequencer, an arpeggiator and a metronome. 
Works on both the original flash chip and the newer UC25HQ80. Uses fm1-base.

**USB audio and MIDI.** Over one USB cable the FM-1 is an audio input and a MIDI device, so you can
record Doodle straight into a computer or a phone. MIDI in works over USB and the TRS jack: notes play
at their velocity, and CC 20 to 23 turn the four knobs. MIDI out is USB only, on channel 1: the
FM-1's TRS jack is an input. See [USB audio and MIDI](#usb-audio-and-midi).

[![Download the latest release](https://img.shields.io/github/v/release/joecrop/doodle?label=download&style=for-the-badge&color=c8ff4a)](https://github.com/joecrop/doodle/releases/latest)

[Install](#install) below takes about two minutes from a terminal.

<p>
<img src="docs/img/mochi.webp" width="104" alt="MOCHI"> <img src="docs/img/cozy.webp" width="104" alt="COZY"> <img src="docs/img/koi.webp" width="104" alt="KOI"> <img src="docs/img/tide.webp" width="104" alt="TIDE">
<img src="docs/img/pip.webp" width="104" alt="PIP"> <img src="docs/img/bonk.webp" width="104" alt="BONK"> <img src="docs/img/urchin.webp" width="104" alt="URCHIN"> <img src="docs/img/twang.webp" width="104" alt="TWANG"> <img src="docs/img/lava.webp" width="104" alt="LAVA">
<img src="docs/img/knot.webp" width="104" alt="KNOT"> <img src="docs/img/ink.webp" width="104" alt="INK"> <img src="docs/img/bard.webp" width="104" alt="BARD"> <img src="docs/img/turbo.webp" width="104" alt="TURBO"> <img src="docs/img/tilt.webp" width="104" alt="TILT">
<img src="docs/img/plunk.webp" width="104" alt="PLUNK"> <img src="docs/img/band.webp" width="104" alt="B-SIDE">
</p>

**There is a guide on the device:** press HOME twice. Jake Handy's [guide to h1](https://jakehandy.com/h1) covers the original instruments'
knobs and algorithms, the settings pages, loop and step recording, and FAQs.

| | Sound | Knobs |
|---|---|---|
| **MOCHI** | electric pianos, a Rhodes and a Wurlitzer through their amps and pedals; ENV's SUSTAIN is the pedal. A cat plays every note on its own key | BARK, BELL, MOTION, DRIVE |
| **COZY** | lo-fi keys | DUST, WOW, MUFFLE, SWAY |
| **KOI** | struck metal and wood: handpan, kalimba, marimba | MALLET, RIPPLE, LINGER, SINK |
| **TIDE** | analog pad | GLOW, HALO, DRIFT, SURGE |
| **PIP** | chiptune | SHAPE, WOBBLE, ZAP, CRUNCH |
| **BONK** | drum kit, a drum on every note of the octave | TUNE, DECAY, PUNCH, DIRT |
| **URCHIN** | FM | RATIO, DEPTH, FUZZ, TAIL |
| **TWANG** | plucked strings, from recordings of real ones: harp, guitars, sitar, banjo, koto, bass, and a bowed cello | DAMP, PICK, TONE, BUZZ |
| **LAVA** | wavefolder bass | FOLD, HEAT, LEAN, SUB |
| **KNOT** | additive bells | BLOOM, RING, TWIST, WARP |
| **INK** | gliding lead | SLIDE, SHAKE, PRESS, DRY |
| **BARD** | medieval, from recordings of real instruments: lute, harp, psaltery, gurdy, rebec, shawm, bagpipe, organ, over a drone | DRONE, COURSE, BITE, AGE |
| **TURBO** | eighties synths, a little tape-warped | CHORUS, TAPE, GLARE, DRIVE |
| **TILT** | electronic drum kits, 8-bit first, on a pinball table that is a drum kit: the kick is the flippers, the snare and toms are the bumpers, the crash fires the plunger | TUNE, DECAY, BOUNCE, BITS |
| **PLUNK** | drum kits of recorded hits: gong, bells, darbuka, congas, timpani, anvil; a steel tongue drum in the grass of a garden in the rain, by a stone lantern | TUNE, DECAY, WIND, STORM |
| **B-SIDE** | a backing band from one key: a chord on the instrument you choose, and drums and a bass that follow it, on two record players. Its algorithms are its thirteen styles. See [B-side](#b-side) | DRUMS, BASS, KEYS, BUSY |

<p>
<img src="docs/img/page.png" width="200" alt="A settings page: four columns, one per knob"> <img src="docs/img/step.png" width="200" alt="A step pattern, the notches along the bottom"> <img src="docs/img/hud.png" width="200" alt="TIDE with the knob strip pinned">
</p>

## Try it in the browser

Download [`dist/doodle.rfm1`](dist/doodle.rfm1), open [Jake Handy's simulator](https://jakehandy.com/public/h1/simulator.html) and
drop the file on it. It opens on h1 and runs the same C code that goes on the device. The simulator lives in its own repo,
[fm1-browser-simulator](https://github.com/jakehandy/fm1-browser-simulator).

## Install

> **This is young firmware.** Upstream h1's releases have been installed and played on one FM-1, a unit bought in
> November 2026: v0.1.0 from the stock firmware, each later one over the one before. A tester put
> v0.2.1 on a unit with the older flash chip, over stock V16
> ([#25](https://github.com/jakehandy/h1/issues/25)). Going back to stock through the Hub's
> **Back to official V15** and installing Doodle from another custom firmware have not been tried yet:
> [docs/RELEASE-CHECKLIST.md](docs/RELEASE-CHECKLIST.md) says what has.

### Before you install

- **Back up first.** Every firmware keeps your work in the FM-1's flash in its own way. Presets,
  projects and samples saved by the firmware you are leaving may be gone or unreadable afterwards,
  and going back doesn't always bring them back. Save them with that firmware's own backup. The
  Firmware Hub's notes on this are [here](https://thefirmwarehub.com/kb/#data).
- Charge the FM-1, and use a USB cable that carries data.
- Doodle is community firmware with no warranty. You install it at your own risk. It has nothing to
  do with M-VAVE.

### Install

It works from the stock firmware (V15 or newer), from upstream h1 or Robert-K's fork, and from other custom
firmwares. If the FM-1 runs something older than V15, update it to V15 with M-VAVE's updater first. You need
Python 3.

1. From the [latest release](https://github.com/joecrop/doodle/releases/latest), download
   `doodle-X.Y.Z.fwsc`, `fm1_install.py` and `fm1ports.py` into one folder.
2. Connect the FM-1 over USB and close any app that uses its MIDI (a DAW, a browser tab with an
   FM-1 editor).
3. In a terminal, in that folder:

   ```
   pip3 install mido python-rtmidi
   python3 fm1_install.py doodle-X.Y.Z.fwsc
   ```

   It asks before it writes. It takes about a minute: keep the cable in until the FM-1 restarts
   into Doodle and the installer says `done`.

If the FM-1 is still in another firmware's update mode, finish that update with that firmware's
installer first. `python3 fm1_install.py --info` tells you what the FM-1 runs: Doodle answers
`FM-1_483…`, Robert-K's `FM-1_482…`, upstream h1 `FM-1_481…`.

Upstream h1 is on [The Firmware Hub](https://thefirmwarehub.com/firmware/h1/), installed in Chrome
or Edge with no terminal. That one doesn't have Doodle's changes.

## Leave Doodle again

Doodle's package carries an update loader, so the same installers can replace it.

- **Another custom firmware:** press **Install** on its card at
  [The Firmware Hub](https://thefirmwarehub.com), or use that firmware's own installer.
- **Back to stock:** press **Back to official V15** in the Hub's
  [Official firmware](https://thefirmwarehub.com/#official) box.

Doodle only saves its own settings. Leaving it doesn't restore what an earlier firmware had saved.
That is what the backup is for.

## If something goes wrong

- **An install stopped halfway:** plug the FM-1 back in and press Install again. The loader picks
  up where it stopped.
- **Doodle doesn't start:** after two failed starts it comes up in SAFE MODE. There is no sound, but
  USB works, so the Hub can install Doodle again, another firmware, or V15.
- **Nothing reaches it:** hold **REC** while you switch it on. That is the chip's own update mode,
  and the Hub's [rescue page](https://thefirmwarehub.com/tools/rescue/) takes it from there. The
  chip's bootloader is in ROM and can't be overwritten.

## Compatibility

- **M-VAVE FM-1 only.** Not the SMK-37.
- **Both flash chips.** Doodle saves and updates on the original Puya P25Q80 (JEDEC ID `0x856014`)
  and on the UC25HQ80 (`0xB36014`) fitted to units sold since autumn 2026.
- USB audio out (the mix and four stems) and USB MIDI in and out, or USB host for a keyboard. MIDI in over the TRS jack too. No MIDI out over TRS, and
  no Bluetooth. See [USB audio and MIDI](#usb-audio-and-midi).
- A screen reader ([fm1-reader](https://github.com/charlesvestal/fm1-reader)) hears the
  instrument, the algorithm, the page and each control's value as it changes. It can't describe
  the pictures.
- Package identity `FM-1_483`. A release X.Y.Z answers `FM-1_483XXYYZZ`.

## USB audio and MIDI

Plug the FM-1 into a computer or a phone with a USB cable that carries data. It shows up as one
device with two parts.

**Audio.** An audio input, like a USB microphone, with ten channels at 44.1 kHz. Pick the FM-1 as the
input in a DAW, a recording app or the system's sound settings, and record. Nothing plays back through
it: the FM-1 isn't a sound card for the computer.

| Channels | What's on them |
|---|---|
| 1-2 | The whole mix, at full level whatever MASTER is set to |
| 3-4 | Stem 1: the instrument of the first layer in the layer view |
| 5-6 | Stem 2: the instrument of the next layer on another instrument |
| 7-8 | Stem 3: the next one again |
| 9-10 | Stem 4: everything else |

Each stem is an instrument at its own volume and TONE, dry: ECHO, SPACE and the
metronome are only on 1-2, because they run over the whole mix. With fewer than three instruments
on the loop's layers, the instrument in hand takes the next free stem, so without LAYERS what you
play is on 3-4. Two layers on the same instrument share its stem. A layer keeps its stem while muted, so a take
in a DAW keeps its tracks; a layer with no notes left takes none. A recording app that wants stereo
takes channels 1 and 2. To split a ten-channel file into five stereo ones, run
`python3 tools/h1_stems.py REC.wav --split OUTDIR`.

**MIDI in,** over USB or the TRS jack, on any channel (or the one CHAN on the MIDI page picks):

- Notes play the instrument in hand at their velocity, about 20 dB from the softest to the hardest,
  and darker the softer they are. The FM-1's own keys play as hard as they are pressed (KEY VEL on
  the PLAY page, TOUCH), or at the one velocity KEY VEL is set to.
- CC 20 to 23 turn the four knobs. CC 123 stops every note.
- Off until you turn them on, on the MIDI page: pitch bend (BEND, 2 or 12 semitones), the mod wheel
  (WHEEL, deeper live modulation) and a sustain pedal (PEDAL, CC 64).
- The loop and the step sequencer record the velocity and play it back.

**MIDI out,** over USB only, on channel 1 (or CHAN's):

- The notes of the keys, the arpeggiator and the sequencer, so a DAW can record what you play as
  MIDI, or Doodle can play another synth.
- CC 20 to 23 as the four knobs turn.
- A note that came in over MIDI isn't sent back out, so a DAW that echoes its input doesn't loop.

**MIDI clock,** with CLOCK on the PLAY page (OFF until you set it):

- **IN**: the loop, the step sequencer, the arpeggiator, the metronome and ECHO's TIME follow a clock
  that comes in over USB or the TRS jack. A start plays the loop or the pattern from the top and a stop
  stops it. A continue plays it from where the song position sent over USB puts it (a DAW started in the
  middle of its song: the loop as far into itself as the song is), or with none, from where it stopped.
  Without a clock coming in for a third of a second, Doodle keeps its own tempo again. Over the TRS jack the
  song position isn't read yet: a continue there goes on from where it stopped.
- **OUT**: Doodle sends its tempo over USB as a clock, all the time, with a start as the loop or the pattern
  starts (a first take starts it too) and a stop as it stops. The notes go out on time between the
  pulses, as they are heard.

**The loop as a MIDI file.** Send Doodle the SysEx message `F0 7D 68 31 4C F7` over USB-MIDI and it sends
the loop back as SysEx (the screen says `SENDING LOOP`, then `LOOP SENT`). Save what comes back to a
`.syx` file and run `python3 tools/h1_loop_mid.py loop.syx loop.mid`: one track a layer, at the loop's
tempo and meter. If the loop changes while it goes out, the screen says `LOOP CHANGED` and nothing is
kept; ask again.

**A USB keyboard, with no computer.** Hold **OCT −** and **OCT +** together for a second and the USB
port turns host: plug in a USB-MIDI keyboard or controller and play Doodle from it. The screen shows its
name when it connects. The FM-1 gives the port no power, so the keyboard needs its own, or goes through
a powered hub or a powered OTG adapter. While it's a host there's no computer: no USB audio and no MIDI
to a DAW. Hold both again to go back. It's never kept, so the FM-1 always starts as a USB device.

## Hotkeys

**The guide is on the FM-1 too:** tap HOME twice. It explains what is in front of you: the instrument's four knobs, a settings
page, the chords or the mixer, and then the buttons worth knowing. SELECT turns its screens. While it's open, a tap of a button
shows what that button is for instead of doing it, and holding one does what it always does. HOME closes it, and so does a key, which plays.

| Control | What it does |
|---|---|
| PRESETS | Instrument: MOCHI first, B-SIDE last |
| ALGORITHM | One of the instrument's eight algorithms. Each keeps its own four knob settings |
| KNOB 1–4 | Home screen: the instrument's four live modulations. Settings page: its four columns |
| SELECT | Home screen: tempo. Settings page: next page. Writing steps (REC on, stopped), on the home screen or the SEQ page: moves the cursor to any step, empty ones too |
| FX SEL ENV LFO GLO ARP SEQ | Open that settings page. Press it again, or HOME, to go back (FX pressed again is [MASTER FX](#master-fx), and once more goes back). SELECT goes on past SEQ to the MIDI, SETUP, PLAY and MASTER FX pages. SEL, ENV and ARP open theirs as they come up, since they have more to do held |
| REC / PLAY | Loop: REC arms a take, again closes it, again overdubs. PLAY stops and starts it (with LAYERS, on an armed take it starts the take there and then, over the loop if there is one), and the loop is kept through a power-off. Step: REC turns step-write on and off, PLAY runs the pattern. With LAYERS on, PLAY starts and stops the loop and the pattern together |
| EDIT | Pins the knob strip on the home screen. On a settings page: back home with the strip up. Writing steps, on the home screen or the SEQ page: leaves the step blank and moves on (with LAYERS on, for the instrument in hand only) |
| OCT − / + | Octave, three each way. Keys held go with it, without playing again. Press both for the middle octave |
| MASTER | Volume of the speaker and headphones (USB records at full level). A ring in the middle of the screen shows it while it turns, marked GLOBAL |
| hold EDIT, turn MASTER or SELECT | Volume of the instrument in hand, as you play it: what is already recorded keeps its own (the mixer, hold PLAY). The same ring, marked INSTRUMENT. MASTER sets it to where the knob stands, SELECT moves it a step a click. Holding EDIT alone shows where it stands |
| hold EDIT, tap the first key | Tap tempo. While EDIT is held the tempo is shown under the ring (`120 BPM`), flashing on the beat, and the first key (F3) pulses with it; tap that key and TEMPO follows from the second tap (the last four taps' average; a pause of two seconds starts again). Stopped, the beat starts at your tap. With CLOCK IN the outside clock has the tempo: it says `CLOCK IN` and the taps change nothing |
| hold SEQ | Swap LOOP and STEP |
| hold ARP | CHORDS on and off (`CHORDS ON`): a white key plays a chord. The ARP button stays lit while it's on. On B-SIDE, whose keys are always chords, it opens their screen and goes back to the records. See [Chords](#chords) |
| hold GLO | Metronome: CLICK REC, CLICK ON, CLICK OFF |
| hold LFO | LFO FREE, SYNC, KEY and round, for the instrument in hand. SYNC: RATE is a note length, 8 bars to 1/32 (dotted and triplets too), at the tempo (MIDI clock's, with CLOCK IN), and the LFO starts from the top as the sequencer does. KEY: RATE in Hz as FREE, and a note played with none held starts the LFO from the top (legato notes leave it going). Switching takes RATE to the nearest speed |
| SEQ + REC | LAYERS on and off (on by default): with it on, each take keeps its own instrument, algorithm and settings |
| hold REC | Clear the loop or the pattern. With LAYERS on: clear the newest layer of the instrument in hand (`LAYER 3 CLEARED`), and each hold after the one before it, till none is left. Keep holding to three seconds and the screen asks `TAP REC: CLEAR ALL`: tap REC within three seconds to clear everything, or any other button to keep it |
| hold PLAY | With LAYERS on: the mixer. A fader for each layer, and LIVE for what you play. KNOB 1 is LIVE's volume, KNOB 2 its place left to right, KNOB 3 its REVERB and KNOB 4 its ECHO (the FX page's SPACE and ECHO). The white keys are the layers: hold one and turn KNOB 1 for its volume, KNOB 2 for its place, KNOB 3 for its reverb and KNOB 4 for its echo, tap one to mute it, tap it twice to solo it, hold one and press REC to clear it. SELECT turns to [TRACKS](#tracks), then [MOVES](#moves), where the knobs are a recorded layer's own sound, and back. A quick tap of PLAY still stops and starts |
| hold PLAY longer | With LAYERS on: past about half a second the view's corners are marked, and the view stays when PLAY is let go, so PLAY needn't be held for any of the above. A tap of PLAY still stops and starts; hold PLAY again (it closes as the hold passes the same mark) or press any other button to close it |
| hold PLAY, press OCT+ / OCT- / EDIT | SONG: OCT+ makes a part of the layers heard now (up to 16), OCT- takes the last part off, EDIT turns the song on and off. On, the parts play in order, round and round, each as long as its longest layer |
| HOME, HOME | The guide (above). The first tap says `HOME AGAIN: GUIDE`; the second has to come while it does |
| hold HOME | Silence everything, and show the battery on the white keys while you hold it: they light from the left, four keys a bar (a quarter lit is the last bar). On USB power a light sweeps across them, trailing off, again and again. The keys go back as soon as you let go. The same shows when the FM-1 starts: two seconds, or one sweep on USB power. On the last bar the screen says `BATTERY LOW`, again every five minutes until it's charged |
| hold OCT − and OCT + | USB host for a keyboard, or back to the computer (a tap of both is the middle octave) |
| SAVE | Save the settings now, even while a tail still rings (`SAVED`). They also save by themselves once nothing sounds |
| SAVE + a white key | Store the loop and every setting in that slot (`SAVED 3`). The first eight white keys are the eight slots. A slot that holds something is stored over. Only while the sequencer is stopped (`STOP TO SAVE`): storing stalls the sound for a moment |
| SEL + a white key | Load that slot: its loop and settings replace what is there (`LOADED 3`). Playing, it plays on. An empty slot starts from scratch: the loop empty and every setting as new (`INIT 3`). There is no undo, so store first what you want to keep |
| SAVE + REC + a white key | Clear that slot (`CLEARED 3`), stopped only (`STOP TO CLEAR`) |
| hold SAVE or SEL | The slots, on the screen and on the white keys: lit where a slot holds something, glowing where it is empty. Each slot's card has a dot for each of its layers (a muted one dim). The slot last loaded or stored pulses, its number and its key |
| hold ENV | Reset the algorithm in hand: its four knobs go back to how they came |
| hold ENV for two seconds | Reset this instrument: every algorithm's knobs, and its FX, ENV, LFO and ARP pages |
| hold ENV for four seconds | Reset every instrument, CHORDS, and the KEYS, GLOBAL and MASTER FX pages. The sequencer and what it holds are left alone. To start over with everything, the loop too, load an empty slot |

A button with a hold does its tap when you let go, so holding SEQ or GLO never opens the page, and
holding EDIT never pins the strip.

MASTER is one knob for two volumes, and it can only say where it stands. After you have turned it
with EDIT held it is no longer where the volume of everything was left, so that volume stays put
until you turn MASTER, without EDIT, back through it. Until then the ring shows the volume that is
held, and a small dot outside the ring shows where the knob is.

**Long notes in steps.** While writing (REC on, stopped), keep the key or chord down and tap EDIT: each tap makes it a step longer
(`2 STEPS`), and the cursor goes past all of it when you let go. A quarter among eighths, with GRID at 1/8, is one tap. EDIT with no key
down is still a rest. Played in while the pattern runs, a note is as long as you held it, to the nearest step. A long one is a line along the bottom of the
screen, and it rings on under the notes after it. Past 8 steps the lengths are 10, 12, 16, 24, 32, 48 and 64, and none is longer than the pattern.

**GRID and SNAP** on the SEQ page (KNOB 4) are 1/4 too: in STEP four steps to a bar of 4/4, in LOOP what you play goes to the nearest beat.
A bar of 7/8 has no whole number of quarters, so there it is 1/8.

On the SEQ page or while writing steps (or always, with LEDS on the SETUP page set to SEQ), the sixteen white keys light as the pattern, left to right: lit where
there are notes, with the playing step flipped. Up to sixteen steps each key is a step, up to
thirty-two each key is two. A step holds up to eight notes. With LEDS set to SCALE, the keys in the
KEYS page's scale are lit instead (the roots, on CHROM), a played one goes dark, and the steps stay off the keys.

**The PLAY page** (SELECT on past SETUP) is for playing out. Each setting starts as before, but KEY VEL,
which starts on TOUCH.

| Knob | Setting | What it does |
|---|---|---|
| 1 | CLOCK | MIDI clock: OFF, IN (Doodle follows a clock that comes in) or OUT (Doodle sends one). See [USB audio and MIDI](#usb-audio-and-midi) |
| 2 | MAX VOL | A cap on MASTER, 100% down to 20%: MASTER all the way up gives what it gave at that place, so the FM-1 can be handed to someone without it getting loud |
| 3 | KEY VEL | The velocity the FM-1's own keys play at: TOUCH (where it starts), as hard as each key is pressed, read from the keys themselves with no change to the FM-1; or 127 for every note, as it was before, or down to 32, to sit with an external keyboard's softer notes |
| 4 | TRANSP | The panel's keys up or down to 12 semitones. Scale and root stay on the keys you play, so a shape you know plays in another key |

The four knobs belong to the algorithm. Turn ALGORITHM and they stand where you last left them on
that algorithm, not where they were on the one before. The settings pages (all but MASTER FX and the FX
page's TIME, which are everyone's) and the instrument's volume belong to the instrument: the volume is saved with it, and resetting the instrument puts it
back to full.

<a id="master-fx"></a>**MASTER FX** (press FX twice) is over the whole mix: every layer and what you play. It's saved with
everything else, a slot keeps its own, and as it comes it does nothing.

| Knob | Setting | What it does |
|---|---|---|
| 1 | REVERB | Sends the whole mix to the reverb, on top of each instrument's own SPACE |
| 2 | SIZE | The room, for everything in the reverb: from under half a second to about seven. AUTO, below 1 and where it starts, is as before: the room grows with the largest SPACE (or REVERB) playing |
| 3 | DAMP | How dark the room is: down for a bright tail, up for a soft one that loses its top as it dies away. 50 is as before |
| 4 | FILTER | One knob over everything, echoes and reverb too: down takes the top off, up takes the bottom out, 0 is off |

**LAYERS** gives the sequencer more than one instrument, and it's on unless you turn it off with
SEQ + REC. Record a loop, change the instrument (or just its knobs), press REC and play over it:
that take is a new layer. Changing the instrument over a loop says `REC: NEW LAYER`, each take
says `LAYER 2`, `LAYER 3` and so on, and a dot for each layer sits by the loop's progress line. A
take started over a stopped loop joins it, and nothing is erased until you hold REC. REC then PLAY
starts the take at once, the loop playing under it. Steps work
the same way: each run of step-write is a layer, and the pattern plays along with the loop. Each
instrument has its own sequence: the SEQ page, the keys' lights, SELECT and EDIT show and change the one of the instrument in
hand, and the others play on untouched.

Each layer keeps its own instrument, algorithm, four knobs, ENV and LFO, as they stood when its
take ended. Record a bass on COZY, turn COZY into a pad and record over it: the bass stays a bass.
Up to sixteen layers. Each layer has its own volume, place left to right, reverb and echo, and starts at the ones it was played at;
after that the instrument's volume and its FX page's ECHO and SPACE no longer move it (hold PLAY for the mixer). A layer recorded
before layers had a reverb and echo of their own follows its instrument's until you turn them. TONE is over all of the instrument's
sound, its layers too, and ECHO and SPACE are how much goes to the one echo and the
one reverb that everything shares. Their repeats and their room are those of the largest ECHO and
SPACE playing (unless MASTER FX sets the room), and TIME is the same for everyone. So a drum layer keeps its echo when you change to a
dry lead, and turning the lead's ECHO up doesn't touch the drums', even on the same instrument. The voices are shared by all the layers, and a step holds eight
notes in all. With the ARP on, the loop records the notes the arpeggiator played.
A loop is FREE or 1 to 128 bars (BARS on the SEQ page, FREE to start with) and holds 1,024 notes across all its layers; a note
that doesn't fit says `LOOP FULL` on the screen instead of going missing. With LAYERS on and a loop
recorded, BARS is the next take's length. Longer than the loop: the loop repeats itself out to it
first, so a 2-bar drum take sits under the 8-bar chords you record next. Shorter: the take closes
itself once it is that long, counted from the bar of its first note, and plays once a loop, there. To have
it repeat, see [Tracks](#tracks). The picture is
the instrument in hand. With LAYERS off, everything recorded plays on the instrument in hand.
The SEQ page's top line scrolls through the sequencer hotkeys and shows which way LAYERS is set.

**BARS FREE** (below 1, and where BARS starts) leaves a new loop's length to you. REC arms, your first note starts the take,
and REC again ends it: the loop is the nearest whole number of bars, one at least. Press it a little
late, on the next bar's first beat, and what you played after the line becomes the loop's start;
press it a little early and the take records on up to the line. It ends with the last bar you played in, however late
REC comes: empty bars at the end are left out. For a rest at the end, set BARS to the length you want. PLAY ends it the same way and stops.
While it goes the line along the bottom fills once a bar and the bars so far are counted by the REC dot.
With the metronome on (hold GLO: CLICK REC or ON) it counts while REC is armed, and the take starts on its bar. A take nobody
ends stops at 128 bars.

A FREE take over a loop that's there runs from the bar your first note is in (a note just before a bar
line is that bar's pickup) to REC, in whole bars, and what you play stays where you play it: 2 bars from bar 5
of an 8-bar loop are bars 5 and 6, once a loop. Longer than the loop,
it doesn't come round onto itself: the loop repeats what was under it as the take goes on, so 8 or 12 bars
of melody go over a 4-bar groove. REC a little early records on up to the end of the bar. While it records, a
strip along the bottom shows the loop's bars and which ones the take fills, and at the end the screen says where it
went (`BARS 5-6 ONCE`). On the step sequencer FREE is the longest pattern there's room for. With SONG
on, a take over the loop is the loop's length.

The loop is saved as soon as a take is closed, while it goes on playing, and comes back after a
restart (power off a few seconds after closing a take; a long loop with many voices playing takes longer). A loop
left playing has room for dozens of takes this way (three, once it passes about 600 notes); stopping it
with PLAY clears the space again. The
instrument in hand and its knobs save once nothing is sounding. The step pattern and every instrument's settings save by themselves.

**Slots** keep more than one piece of work. A slot holds the loop with its steps, layers and SONG parts, and
every setting: each instrument's knobs and its FX, ENV, LFO and ARP pages, and the KEYS, GLOBAL, SEQ, PLAY, MIDI and
SETUP pages. SAVE + a white key stores all of it in that slot, SEL + the key loads it back, and SAVE + REC + the key
clears the slot. A slot is a copy: what you change after loading one stays out of it until you store it again, and
the slots are kept through a power-off. Loading sets the PLAY, MIDI and SETUP pages too, so MIDI's channel, CLOCK
and MAX VOL come with the slot. Loading an empty slot starts from scratch.

### How many notes

Eight to twelve notes sound at once, over everything: what you play, the layers, B-SIDE. It depends on the sounds, because the
lighter ones leave room for more.

| Sound | At once, on its own |
|---|---|
| MOCHI, PIP | 12 |
| TIDE, URCHIN, LAVA, KNOT, INK, TURBO, PLUNK, BONK | 10 |
| COZY, KOI, TWANG, BARD, TILT, and one of BONK's kits | 8 |

Mixed sounds land in between. Past that, a new note takes over one that is fading, or else the oldest. If the FM-1 is short of time
there are fewer, until it has caught up.

### Tracks

Hold PLAY for the layer view and turn SELECT right: the mixer becomes TRACKS, then [MOVES](#moves), and left goes back. Each layer is a row along
the loop, with its bars numbered at the top: what you played is solid, its repeats are outlined, a step pattern shows
its steps, and a muted layer is dim. The first free row is where REC puts the next take. Hold a layer's
white key (the first is layer 1; the ninth and up show rows 9 to 16) and turn:

| Knob | Setting | |
|---|---|---|
| 1 | START | The bar it starts on |
| 2 | NUDGE | Earlier or later by sixteenths, up to eight each way |
| 3 | PLAYS | ONCE a loop, EVERY so many bars, or REPEAT, over and over. It offers what the take's length leaves room for |

Only what you played is moved; the repeats are made again from it, and ONCE takes them off. Tapping a key to
mute, twice to solo, and REC with it held to clear work as in the mixer. While a take is recording nothing can be moved.

**Step patterns** have a length each. BARS on the SEQ page is that of the instrument in hand, and the others keep theirs: one bar of
drums goes on repeating under four bars of bass. In TRACKS its steps are bright and the repeats dim, and the knobs are:

| Knob | Setting | |
|---|---|---|
| 1 | START | The bar it comes in on |
| 2 | LENGTH | How many bars it is: the same as BARS. Made shorter, the steps past the end are silent, and there again when it's longer |
| 3 | PLAYS | REPEAT, EVERY so many bars, or ONCE in the longest pattern, or in the loop if that is longer |

A pattern holds 64 steps: up to 8 bars of 1/4 or 1/8, 4 of 1/16 or 2 of 1/32. The size of a step is the same for all of them. With LAYERS off there is
one pattern, and BARS is its length.

**A new track:** with LAYERS on, every take is one. For chords over a step pattern: write the pattern, hold SEQ for LOOP
(the pattern plays on), pick the instrument, press REC and play. REC again ends the take. The first take over a pattern makes a loop of the
pattern's length, or longer if you play on, and PLAY then starts and stops both. BARS is separate for each:
the pattern's length in STEP, the next take's in LOOP.

**SONG** makes parts of the layers and plays them one after another. In the layer view (PLAY held),
mute the layers a part should leave out and press OCT+: that is a part. Make up to sixteen, then press
EDIT to turn the song on. The parts play one after another, and the last goes back to the first. Each
layer keeps the length of its take, and a part is as long as the longest layer it plays, the shorter ones
repeating under it: a part with only a 2-bar drum layer plays 2 bars, even when the next brings in a 16-bar
melody. A loop saved before this keeps every part the loop's length. While you record over the song, the
loop runs its whole length. OCT- takes the last part off. The view's title says `SONG 2/4` while it plays. With
the song on, the part says what is heard (a solo still wins); a layer recorded after the parts were
made plays in all of them. The parts are saved with the loop, and CLEAR ALL clears them. In STEP the
same, a part a time round the pattern.

#### Moves

With LAYERS on, a knob turned while a take records is recorded too.

- **Sound knobs:** press REC and turn any of the four, with notes or without. They go with the notes of that take, or, if you
  play none, onto the newest layer of the instrument in hand. An instrument with nothing recorded yet needs a note as well.
- **A layer's volume:** press REC with the loop playing, hold PLAY, hold the layer's white key and turn KNOB 1. No layer is
  added, and you can go from one layer to the next in the same take. With no take on, KNOB 1 turns the whole fade up or down.
- Turn a knob again in another take and only the part you turn it over is new.

The home screen has a moving dot for each recorded knob of the instrument's newest layer. In TRACKS a sound knob is a line in
its layer's bar (the first one, if several move), and volume makes the bar thinner. Hold the layer's key there and KNOB 4, MOVES, turns
its movements off and on; off, each knob stays where it started.

SELECT once more to the right is the **MOVES** screen: one layer's four knobs and its volume, a row each along the loop. Tap a
white key for its layer (a tap doesn't mute there). A line is what was recorded, its dot where the knob stands now, and a dashed line is a knob
that doesn't move.

- **Its sound:** KNOBS 1 to 4 are that layer's own four sound knobs, so you can change how a take sounds after you've played it. What you
  play live and the other layers stay as they are. A knob that moves goes up or down whole and keeps its shape, as far as its highest or lowest
  point has room.
- **Clearing:** hold the layer's key. KNOB 1 picks a line, or ALL after the last, KNOB 4 turns its MOVES off and on, and EDIT clears the
  line picked: it asks, and EDIT again is yes (so SONG's EDIT is for the mixer and TRACKS). With no key held, EDIT is for the knob you last
  turned. The notes stay, and a cleared volume goes back to the level its fade began at.

While a take records nothing can be changed or cleared here.

A sound knob moves and repeats with its layer, unless it was
turned for longer than the layer is; then it is the whole loop's, as volume always is. What a knob does takes room in the loop, as notes do.

In the simulator: <kbd>A</kbd>–<kbd>'</kbd> are the white keys from F and <kbd>W</kbd> <kbd>E</kbd> <kbd>R</kbd> <kbd>Y</kbd> <kbd>U</kbd> <kbd>O</kbd> <kbd>P</kbd> <kbd>[</kbd>
the black keys. <kbd>Z</kbd> <kbd>X</kbd> change the octave, <kbd>←</kbd> <kbd>→</kbd> change the
instrument, and <kbd>↑</kbd> <kbd>↓</kbd> change the algorithm. <kbd>1</kbd>–<kbd>4</kbd> turn a knob
up, or down with <kbd>Shift</kbd>.

## Chords

Hold **ARP** for half a second and each white key plays a whole chord. The screen turns into a river: the four
notes are four strands, as far apart as they really are, that run down to a beach and break there, higher up the
sand the harder you played. The colour is the kind of chord: gold is major, blue minor, orange a dominant seventh,
magenta diminished, green suspended. Hold ARP again to go back to notes.

The C key is always home, whatever ROOT (KEYS page) is, so one fingering plays in every key. Each chord is
the same notes every time you press its key, with its root where the key is. The keys light for what goes well next: the
brightest is the first choice, and the names are on the right of the screen.

| Control | With CHORDS on |
|---|---|
| White keys | A chord each. The same seven come round again across the keyboard, lower to the left and higher to the right |
| D# | The next chord in the set's order. Hold it and it goes on by one every bar, on the loop's bar lines if one is playing |
| C# | Back: undoes F#, G# and A#, or else goes to the chord before |
| F# | Minor to major, or major to minor |
| G# | A seventh |
| A# | Suspended |
| KNOB 1, COLOR | What each chord is made of: POWER, TRIADS, SUS 2, SUS 4, ADD 9, SIXTHS, SEVENTHS, SHELLS, NINTHS, ELEVENTHS, FOURTHS, FIFTHS, SLASH. SLASH is the chord a fifth up over the key's own bass: in C the F key is C/F, the C key G/C, the G key Dm/G. The bass stays lowest in every SPREAD, and F#, G# and A# change the chord over it |
| KNOB 2, SPREAD | How the four notes are laid out, the same way on every key: CLOSE, 1ST INV, 2ND INV, DROP 2, DROP 3, OPEN (where it starts), WIDE, LOW ROOT. A chord you hold takes the new shape as you turn |
| KNOB 3, PROG | The order they go in. On FREE you play them; on any other one key starts a progression that plays itself (below) |
| KNOB 4, SET | Which seven chords the white keys play |
| ARP page, KNOB 4, STRUM | All at once, up to a slow roll. One setting for every instrument. It is there while the arpeggiator's MODE is OFF; with it on, the knob is GATE again |
| HOME | The river, or the instrument's own picture, where the four knobs are the instrument's again. The chords stay on |

Every black key is a tap over the white key you hold: the chord changes and goes on sounding until you let go of the
white key. Tap F#, G# or A# again to undo it, or C# to undo them all; C# goes back a chord once there is nothing to undo.
You can also hold F#, G# or A# while you press a white key. With HOLD on, tap them over the chord it keeps.

<img src="docs/img/prog.png" width="200" alt="A progression playing itself on B-SIDE: its four chords in a row at the bottom, a box round the one that sounds">

**Progressions.** Turn PROG off FREE and tap a white key: the progression starts from that chord and goes on by one every
bar, with no key held. The row at the bottom shows four bars of it, with a box round the chord that sounds. Tap another key to
jump there, D# and C# to step on and back, and F#, G# or A# to change the chord that sounds. PLAY stops it, and PLAY again
starts it from its first chord. HUSH and PROG on FREE stop it for good.

B-SIDE has a PROG of its own, and all the other instruments share another. Both start on FREE. So a progression picked on B-SIDE goes on
under your solo, and chords on another instrument are yours to play until you turn PROG there too.

- **OWN** is the set's own usual order
- The others go with any set: I-V-VI-IV is C G Am F on MAJOR and C Gm Am F on MIXOLYDIAN

| PROG | On MAJOR, in C | Heard in |
|---|---|---|
| I-V-VI-IV | C G Am F | pop anthems |
| II-V-I | Dm G C C | jazz |
| 50S | C Am F G | doo-wop |
| CANON | C G Am Em F C F G | Pachelbel, ballads |
| 12 BAR | C C C C F F C C G F C G | blues, rock and roll. Try it on BLUES |
| ROYAL ROAD | F G Em Am | J-pop |
| VI-IV-I-V | Am F C G | darker pop, dance |
| IV-I-V-VI | F C G Am | pop that never quite lands |
| I-IV-VI-V | C F Am G | pop, indie |
| I-VI-II-V | C Am Dm G | swing, the jazz turnaround |
| VI-IV-V-I | Am F G C | dance, J-pop |
| I-III-IV-V | C Em F G | soul, ballads |
| I-IV-V-IV | C F G F | garage rock, Latin rock |
| VI-V-IV-V | Am G F G | rock in a minor key |
| IV-III-VI-I | F Em Am C | neo-soul, lo-fi |
| 8 BAR | C G F F C G C G | the shorter blues. Try it on BLUES |
| AUTUMN | Dm G C F Bm-5 Em Am Am | jazz ballads, round the circle of fifths |

Its chords are voiced the way a hand moves: notes two chords share stay where they are and the others go to the nearest,
instead of the whole shape sliding up and down the keys. SPREAD still says how open the shape is. On B-SIDE the bass has the root,
so the chord turns over freely; elsewhere the root stays at the bottom. On FREE a key gives the same shape over its own root as ever.

Record one and the loop has it: when the take closes, the progression stops and the loop plays its chords.

**The sets.** Each is seven chords and the order they're often played in, which the brightest key and D# follow, unless PROG
has another. Play something else and the order goes on from wherever that is in it.

- **Modes:** MAJOR (KEYS' SCALE on MINOR or DORIAN changes this one; it has no order, so D# takes what goes best),
  DORIAN, MIXOLYDIAN, PHRYGIAN, LYDIAN
- **Darker:** BORROWED, ANDALUSIAN, III SURPRISE, DIM DESCENT, CHOPIN
- **Jazz:** CIRCLE, SECONDARY, TRITONE, ALTERED, COLTRANE, GOSPEL
- **Moving:** MEDIANTS, OMNIBUS, CHROMATIC BASS, BLUES

Where a set follows a scale, a sixth, ninth or eleventh that isn't in the scale is left out and that chord is a
plainer one. The four knobs and STRUM are saved with everything else, and in the slots; Doodle always starts with CHORDS off.

ARP, HOLD, the loop, LAYERS and MIDI out get the chord's notes as if you had played them. A take keeps a chord
together: it snaps as one, with its strum as you played it. A chord is four voices, and there are eight to twelve (see [how many notes](#how-many-notes)). The drum kits (BONK, TILT, PLUNK) keep their own keys, and notes that come in
over MIDI are played as they are.

### B-side

<img src="docs/img/band.png" width="200" alt="B-SIDE: two record players, the chord between their faders">

**B-SIDE** is the instrument after MOCHI: your backing band. A key plays a chord, and the first one starts two record
players: the drums on the left, the bass on the right. The bass goes to each new chord as you play it, and the band
plays on when you let go. One turn of a record is a bar, and each mark sounds as it comes to the needle.

Turn PRESETS to another instrument and the band keeps going, so you can play over it. For the chords to go on too, hold ARP,
turn PROG to a [progression](#chords) and tap a key: the band and its chords play themselves, a chord a bar, while you solo
on anything. The octave keys are then the solo's.

| Control | What it does |
|---|---|
| ALGORITHM | The style: LO-FI, SOUL, BOSSA, DISCO, REGGAE, FUNK, ROCK, JAZZ, POP, HOUSE, TRAP, REGGAETON, COUNTRY. The tempo stays where you set it, and so do the knobs |
| KNOB 1, DRUMS and KNOB 2, BASS | How loud each is: the two faders. At 0 it is off, and its record stops |
| KNOB 3, KEYS | The instrument that plays the chords: MOCHI, COZY, KOI, TIDE, PIP, URCHIN, TWANG, LAVA, KNOT, INK, BARD, TURBO. Each click is the next one, and it goes round |
| KNOB 4, BUSY | How much the drums and the bass play, from the bare beat up |
| OCT − and OCT + | The chords' octave |
| PLAY | Stops the band and its progression, from any instrument, and pressed again brings them back, from the first chord, with the loop if there is one. To be done with it, stop it while B-SIDE is in hand, or press HUSH (hold HOME): then PLAY on another instrument leaves it out |
| Hold ARP, or HOME | The chords' river, where the knobs are COLOR, SPREAD, PROG and SET. Again: the records. The ARP page's KNOB 4 is STRUM |

The chords sound the way you left the instrument on KEYS: its algorithm, its knobs, its volume. ENV, LFO and FX in
B-SIDE are that instrument's too, so turning them there changes it everywhere.

The white keys are the chords of [CHORDS](#chords), and the black keys do what they do there. On FREE, SPREAD keeps the root at the bottom.

A loop records the chords, and the drums and bass come along with them each time round. If the band is not playing yet,
the take's first bar starts with your first chord. Its layer keeps the style, the KEYS and the other knobs it was played
with, and its volume and mute in the mixer are the whole band's; its pan and its sends do nothing, as the chords go out
through the instrument on KEYS. A step pattern works the same way, and so do chords played over MIDI. The drums and bass
themselves aren't recorded or sent out over MIDI.

The drums are BONK, and the bass is TWANG, URCHIN or LAVA by the style, with the settings those instruments have now.
A chord is four voices and the drums and bass take up to four, out of eight to twelve, and they leave a chord that rings on
alone. When you play over them they make room: a melody leaves the chord whole, and you have three or four notes at once
over them. When there is no room for all of it, the chord gives up its fifth and then more, and the drums and bass keep to fewer voices, but never fewer than one each.

**On a Mac,** `tools/play_mac.sh` builds Doodle as a window and starts it, with sound, to play from the keyboard.

## For developers

```
core/    the whole firmware: portable C99, no libc, no malloc
app/     the device: fm1-base's app, a thin pass-through to core/
base/    fm1-base (a git submodule, with felucca-bsp inside it)
port/    other builds of the same core: host (pictures, WAVs), rfm1 (the browser simulator)
tests/   the device app in fm1-base's host simulator, LAYERS, the knobs and two cores on the core alone, and the crash hunt
```

- `./build.sh` builds `app/build/doodle.fwsc`, a development build with identity `FM-1_48300`. It
  needs JieLi's toolchain and the AC79 SDK (see `base/README.md`). `./build.sh --release X.Y.Z`
  builds the release package.
- `sh tests/run_tests.sh` builds the device app for the host and runs `tests/basic.txt`, then
  runs `tests/layers.c`, `tests/knobs.c`, `tests/cores.c` and `tests/lines.c` on the core alone. It needs only a C
  compiler and Pillow.
- The chip's second core renders half the voices. `FM1B_CPU2=0 ./build.sh` builds the firmware
  without it: see "Two cores" in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
- `sh tests/run_fuzz.sh` is the crash hunt: the core under the compiler's address and
  undefined-behaviour checkers, fed any saved state and any panel input.
- `tools/build_host.sh` builds the core alone as `build/h1host`, a script runner that writes
  pictures and WAVs.
- CI (`.github/workflows/ci.yml`) runs the tests and the crash hunt and builds the firmware on every pull request.
- A tag `vX.Y.Z` runs `.github/workflows/release.yml`: the shared
  [fm1-build](https://github.com/zvenson/fm1-build) builder builds the package, runs the tests,
  signs build provenance and publishes the release. Go through
  [docs/RELEASE-CHECKLIST.md](docs/RELEASE-CHECKLIST.md) before tagging.
- `fmhub.json` is Doodle's card on The Firmware Hub; its picture, `docs/img/hub-card.webp`, comes from
  `python3 tools/hub_card.py` (rerun it when one of its screens changes). `firmware.json` is written by the build from
  `app/fm1.toml`.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the code is laid out and
[docs/RESEARCH.md](docs/RESEARCH.md) for the hardware and what was learned from other firmwares.
`python3 tools/guide_media.py` renders the pictures in `docs/img` from the current build. Add
`--site <path to jakehandynew>` to also copy them, and the simulator from a clone of
fm1-browser-simulator, to the guide site.

## Licence

Doodle is [MIT](LICENSE), like [h1](https://github.com/jakehandy/h1) by Jake Handy and [Robert Kossessa's fork](https://github.com/Robert-K/h1), which it is built on. The recordings BARD, TWANG and PLUNK are built on are public domain (CC0); [docs/SAMPLES.md](docs/SAMPLES.md) credits each one. MOCHI's electric pianos are fitted to jRhodes3d by Jeffrey Learman (CC BY 4.0) and an EP200 by Greg Sullivan (CC BY 3.0); neither is in Doodle.

The firmware package also contains [fm1-base](https://github.com/charlesvestal/fm1-base) by
Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp), which come from
[Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita, Hügelton Instruments. Both are
MPL-2.0, unchanged, and their source is the `base` submodule at the commit a release was built
from. Their notices are in `base/LICENSING.md` and `base/bsp/NOTICE`.

M-VAVE and FM-1 are trademarks of their owners. Doodle is not affiliated with M-VAVE.
