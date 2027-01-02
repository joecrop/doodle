# Changelog

## 1.1.1

Identity `FM-1_483010101`. It installs over every earlier release: 1.1.0 back to 0.8.0.

**Fixed: a picture moves only to its own instrument.** With a loop or B-SIDE's band playing on one instrument, the picture of another
one answered to those notes too: BONK, PLUNK, TILT, LAVA, INK and BARD took every note for their own, others swayed to the whole mix,
and a picture that had just come up started on the last instrument's notes. Now each has its own notes, its own loudness and its own
knobs, from its first frame. Nothing changes in the sound.

## 1.1.0

Identity `FM-1_483010100`. It installs over every earlier release: 1.0.1 back to 0.8.0.

**MOCHI is the first instrument.** A new FM-1 starts on it, and PRESETS goes MOCHI, COZY, KOI and on as before, with B-SIDE last.
Saved sounds, loops and slots are not touched: they load with the instruments they were made on, and an FM-1 that was left on another
instrument still starts on that one.

## 1.0.1

Identity `FM-1_483010001`. It installs over every earlier release: 1.0.0 back to 0.8.0.

**Fixed in the browser version: how hard a key is played counts.** `dist/doodle.rfm1` played every key at full velocity. Keys are
soft or loud there now, as they are on the FM-1, where nothing changes.

## 1.0.0

Identity `FM-1_483010000`. It installs over every earlier release: 0.13.0 back to 0.8.0.

**This firmware is called Doodle now.** It was h1 (joecrop fork), and it is still built on h1 by Jake Handy and Robert Kossessa's fork of it.
The FM-1 shows up on a computer as `Doodle FM-1`, so a DAW may ask you to pick it again. Loops, slots and settings are kept.

## 0.13.1

Not released on its own: it is part of 1.0.0. Identity `FM-1_483001301`. It installs over 0.13.0, 0.12.0, 0.11.0, 0.10.0, 0.9.1, 0.9.0 and 0.8.0.

**Fixed: bars of a FREE take fell on top of each other.** Over a shorter loop or pattern, a note played a little early that SNAP put on the
next bar's first beat was recorded in the first bar instead. It goes into its own bar now.

**Fixed: a short note played early could ring on round the loop.** SNAP moved its start past its end. It keeps its length now, up to a 1/16.

**A FREE take ends with the last bar you played in**, however late REC comes. Before, REC half a bar late (about a second at 130 BPM) added an
empty bar. For a rest at the end of a loop, set BARS to its length. A last note on the off-beat no longer counts as the next bar's.

## 0.13.0

Identity `FM-1_483001300`. It installs over 0.12.0, 0.11.0, 0.10.0, 0.9.1, 0.9.0 and 0.8.0.

**Long notes in step patterns.** Keep a key down and tap EDIT while writing steps: each tap makes the note a step longer, so quarters and
eighths go in one pattern. Played in as the pattern runs, a note is as long as you held it, to the nearest step. Patterns already saved
sound as they did. If you go back to 0.12.0 or older, long notes are a step each there and may lose their track's settings.

**1/4 on the SEQ page:** for GRID in STEP, and for SNAP in LOOP.

## 0.12.0

Identity `FM-1_483001200`. It installs over 0.11.0, 0.10.0, 0.9.1, 0.9.0 and 0.8.0.

**Change a track's sound after recording it.** On the MOVES screen (hold PLAY, SELECT to the right twice) KNOBS 1 to 4 are now the recorded
layer's own sound knobs. A knob with recorded movement goes up or down whole and keeps its shape. What you play live and the other layers
stay as they are. Picking and clearing movements is still there, with the layer's key held.

**The guide says how to empty a slot:** SAVE + REC + its white key, with the sequencer stopped. The slots' own screen (SAVE held) says it more clearly too.

**Each step pattern has its own length.** With LAYERS on, BARS is now for the instrument in hand only, and a shorter pattern repeats under a
longer one. Before, setting BARS to 8 for a second instrument stretched the first one's bar out to 8 with silence. TRACKS has START, LENGTH and
PLAYS for step patterns: over and over, every so many bars, or once. Patterns already saved sound as they did.

**Less crackle with many layers.** Saving the loop while it plays never holds up the sound now: each piece is written only when it is done
before the next bit of sound is due. If h1 is too busy for that, the save waits until it isn't, or until you stop. The instruments
do the same with less work, KOI, KNOT, INK and BONK most of all. When there is no room for a new note, the one that gives
way is the quietest that rings on, and it fades instead of jumping to the new note. A drum struck again on its track replaces its last hit.

## 0.11.0

Identity `FM-1_483001100`. It installs over 0.10.0, 0.9.1, 0.9.0 and 0.8.0.

**A guide on the screen: tap HOME twice.** It explains the screen you were on: what each knob does, then the buttons worth
knowing, such as holding ARP for chords and holding PLAY for the volume of each track. SELECT turns its screens, a button shows
its own, and HOME or any key closes it. One tap of HOME says how to open it.

**Fixed**: a progression picked on B-SIDE also started by itself when you played chords on any other instrument. B-SIDE now has its
own PROG, and the other instruments share a separate one, which starts on FREE. In a saved state the progression stays B-SIDE's.

## 0.10.0

Identity `FM-1_483001000`. It installs over 0.9.1, 0.9.0 and 0.8.0.

**More notes at once: up to twelve, from eight.** The light sounds leave room for more: MOCHI and PIP have twelve, most others ten,
and the heaviest eight as before. Over B-SIDE there are three or four notes for you, with its chord whole and three or four voices of
drums and bass.

**Fixed**: B-SIDE's first moment could take notes away that never came back while it played, so a solo over it was down to one or two.
They now come back as soon as there is time for them.

**Fixed**: a progression skipped a chord when the picture was slow (under 15 frames a second or so, as with KOI over B-SIDE).

**The drums take less of the FM-1's time**: what has died away in a hit is no longer worked out.

**Fixed**: when the FM-1 was short of time, a couple of heavy notes (KOI) over B-SIDE silenced its drums for bars on end. A drum and the
bass now always have a place, and the chord thins out first.

**Fixed**: a key let go of just as B-SIDE's chord struck the same note could leave that note out of the chord.

## 0.9.1

Identity `FM-1_483000901`. It installs over 0.9.0.

**PLAY brings back what it stopped.** Stop B-SIDE while you play another instrument, and PLAY starts it again: the band, its
progression from the first chord, and the loop if there is one, together. Stop it with B-SIDE in hand, or press HUSH, and
it stays away. A progression on any other instrument comes back the same way.

## 0.9.0

Identity `FM-1_483000900`. It installs over 0.8.0.

**Progressions that play themselves.** On the chords' screen KNOB 3 is now PROG, and KNOB 4, SET, only says which seven chords.
- Off FREE, one tap of a white key starts it, and it goes on by a chord a bar: OWN (the set's own order), or one of seventeen,
  from I-V-VI-IV and II-V-I to CANON, 12 BAR and AUTUMN, with any of the twenty sets. A row at the bottom shows where it is. PLAY stops it.
- Its chords are led as a hand would play them: shared notes stay, the others move a step or two.
- On B-SIDE the band and the chords go on when you turn to another instrument to solo.
- The six songs that were sets are PROGs now. A slot that was on one opens on it.

**Playing over B-SIDE**: two or three notes at once now sound together. The voices are shared out between your playing, the chord
and the band, instead of a new note cutting your last one.

**Hold ARP** opens the chords' screen on every instrument, B-SIDE too, and closes it again.

**STRUM is on the ARP page**, KNOB 4, while CHORDS is on and MODE is OFF. GATE is there as before with the arpeggiator on.

**MOCHI's GRAND is gone**, to make room. What was recorded with it plays on STAGE.

**Fixed**: in a take, a strummed chord could lose a note that the chord before it had too.

## 0.8.0

Identity `FM-1_483000800`. It installs over 0.7.1.

**B-SIDE, the sixteenth instrument:** a key is a whole chord, and drums and a bass follow it, on two record players.
- The algorithms are its thirteen styles: LO-FI, SOUL, BOSSA, DISCO, REGGAE, FUNK, ROCK, JAZZ, POP, HOUSE, TRAP, REGGAETON and
  COUNTRY. They share the knobs: DRUMS, BASS, KEYS and BUSY.
- KEYS is the instrument the chords are played on: any but the three with drums, as you left it. DRUMS or BASS at 0 is off.
- The band plays on when you turn to another instrument. PLAY stops it. HOME brings up the chords' river, and its knobs.
- A loop or a pattern of its chords brings the drums and the bass along, in the style it was played in.

**BONK's cymbals are new**, on every kit: the hats, closed and open, are high and clean, and the crash is a splash that
darkens as it dies away. All are as bright struck softly as hard. B-SIDE plays the hats too.

**Fixed**: a small click when a note took over a voice from an instrument that is turned down.

**Fixed**: over a beat that keeps its own bar, a take whose first note was struck a little early began a bar too soon.

## 0.7.1

Identity `FM-1_483000701`. It installs over 0.7.0.

- **What is hidden in the pictures makes no sound any more.** Five notes held on KOI brought out a frog that croaked over them, which
  sounded like a fault. The frog, and the others on COZY, PIP, TURBO and TILT, still come out, in silence. EGGS on the SETUP page turns them off.

## 0.7.0

Identity `FM-1_483000700`. It installs over 0.6.0.

**MOVES: knobs are recorded** (LAYERS on). Turn a sound knob while a take records and it plays back with the layer. In the
mixer, a layer's key and KNOB 1 record a fade of its volume, with no new layer. TRACKS draws them, and KNOB 4 there turns a layer's off.
- The MOVES screen, SELECT past TRACKS: a layer's four knobs and its volume along the loop. Tap a white key for the layer, pick a
  line with KNOB 1, and EDIT twice clears it.
- Fixed: EDIT with PLAY held (SONG on and off) no longer brings up the instrument's volume ring over the view.

**TRACKS** (hold PLAY, then turn SELECT): where each layer is in the loop, a row each.
- Hold a layer's white key: KNOB 1 START is its first bar, KNOB 2 NUDGE moves it by sixteenths, KNOB 3 PLAYS is ONCE, EVERY so
  many bars or REPEAT.
- SELECT no longer turns a held layer's volume in the mixer: KNOB 1 does.

**A take stays where it was played.** A take shorter than the loop plays once a loop, in the bars it was played in, and
no longer repeats over all of it. PLAYS has it repeat. Loops saved before this play as they did.
- A strip along the bottom shows the bars a take over the loop fills as it records, and then where it went.
- Fixed: a 3-bar take over 8 bars was cut to 2, its third bar put on top of its first.
- Fixed: with BARS set, a take was counted from REC, so REC pressed early lost its end. It counts from the first note's bar.

**Less crackle after a take.** Saving the loop held the sound up, 256 bytes a frame, which with many voices playing
could be heard, with the buttons flickering. With the sound busy it is now saved in small pieces over a few seconds, and a take with nothing in
it is not saved at all.
- Fixed: a take begun before the loop had come round after the one before it, and played on past its end, could leave notes on.

**Each instrument has its own step sequence** with LAYERS on: the SEQ page, the keys' lights and SELECT's preview show only the one of the
instrument in hand, which is the one keys and EDIT change. They used to show every instrument's notes together.

**The step pattern and the loop play together** with LAYERS on, and stay in time. Going between LOOP and STEP stops neither,
PLAY starts and stops both, and each has its own BARS. The first loop take over a pattern is as long as the pattern.

## 0.6.0

Identity `FM-1_483000600`. The first release of the joecrop fork, from github.com/joecrop/doodle, on its own
identity: Robert-K's fork is `FM-1_482` and upstream h1 `FM-1_481`. It installs over either, and over any other
firmware.

**CHORDS** (hold ARP): each white key plays a whole chord, the same notes every time, over a
river that breaks on a beach. The keys light for what goes well next.
- K1 COLOR (thirteen, from bare fifths to stacked fourths and slash chords), K2 SPREAD (eight ways to lay it out, by name), K3 STRUM, K4 SET: 26 sets of seven chords, each with
  the order they are often played in. C# and D# go back and on through it, D# held goes on every bar, on the loop's
  bar lines. F#, G# and A# alter a chord: minor or major, a seventh, suspended.
- A take keeps a chord together: it snaps as one, its strum as it was played. In STEP it goes in one step.
- The four knobs are saved with the settings and in the slots.

**MOCHI**, the fifteenth instrument: electric pianos, and a cat that plays every note on its own key.
- STAGE, SUITCASE, DYNO, PHASE and WAH are a Rhodes, WURLY, VELVET and GRIT a Wurlitzer, worked out as they play and
  not recorded; GRAND is a grand piano. BARK is how hard the hammer throws the tine, BELL its ting, MOTION the
  tremolo, chorus, phaser or wah, DRIVE the amplifier.
- ENV's SUSTAIN is the pedal: how long a note rings once let go, and how much the other strings sing with it.

**The mixer** (hold PLAY, once the layer view): every layer has its own volume, place left to right, reverb and echo.
- Hold a layer's white key and turn KNOB 1 to 4; with no key held they are LIVE's, what is played now. Tap a key to mute,
  tap it twice to solo (it was a hold, which got in the way of the knobs), REC with it held clears.
- A take keeps the four it was played with. The instrument's volume, ECHO and SPACE no longer move its recorded layers.

**MASTER FX** (FX pressed twice, or SELECT past PLAY): REVERB over the whole mix, SIZE and DAMP of the room, and FILTER, one
knob over everything. As it comes it does nothing.

**ORBIT and HAUNT are gone**, to make room for CHORDS and MOCHI. Nothing saved by an earlier version
loads: h1 starts as new after the update, the loop empty, and a slot stored before it loads as an empty one.

**tools/h1_loop_mid.py** names the instruments right: it counted eight algorithms to each, not nine.

**Writing steps on the SEQ page**: SELECT moves to any step and EDIT leaves one blank, as on the home screen.

**ARP** opens its page as it comes up, now that it has a hold.

**tools/play_mac.sh**: h1 in a window on a Mac, with sound, played from the computer's keyboard.

## 0.5.0

Identity `FM-1_482000500`. The first release of the Robert-K fork, from github.com/Robert-K/h1, on its own
identity: upstream h1 is `FM-1_481`. It installs over upstream h1 and over any other firmware.

Saved states and loops from 0.4.0 load as they were; every new setting starts as before, but KEY VEL, which
starts on TOUCH. A new h1 (or an empty slot) starts with BARS on FREE.

**FX, each instrument's own** (#61)
- ECHO and SPACE are how much of an instrument goes to the one echo and the one reverb everything shares, and
  TONE is over the instrument's own sound. A layer keeps its instrument's FX when another is in hand, so a
  drum layer keeps its echo under a dry lead, and turning the lead's ECHO up leaves the drums' alone. The
  repeats and the room are those of the largest ECHO and SPACE playing. TIME is the same for everyone: a state
  or a loop saved before takes the TIME of the instrument that was in hand. TONE is on each instrument's stem.
- PLAY's FX (EACH or ALL) is gone: what ALL was for is how FX works now.

**MIDI clock** (PLAY's CLOCK, where FX was)
- **IN**: the loop, the steps, the arpeggiator, the metronome and ECHO's TIME follow a clock from USB or the
  TRS jack, and its start, continue and stop. With no clock for a third of a second, h1's own tempo again.
- **OUT**: h1's tempo as a clock over USB, with a start and a stop as the sequencer starts and stops, each
  pulse sent within a millisecond of its time. The notes go the same way, at their time between the pulses,
  instead of at the render up to 5.8 ms early.
- A **continue** starts the loop or the steps where the song position (F2, over USB) says, or with none where
  the stop left them; a start, from the top.

**BARS FREE**
- SEQ's BARS goes below 1 to FREE, where it starts: REC arms, the first note starts the take, and REC again ends it at the
  nearest bar line (one bar at least). Pressed late, what was played after the line is the loop's start;
  pressed early, the take records on up to the line. PLAY ends it the same way, stopped. The screen counts its
  bars. A FREE take over a loop runs from the bar of its first note to REC, at the nearest length that fits the
  loop: shorter, it repeats over it (2 bars four times over 8); longer, the loop repeats under it (8 bars over
  a 4-bar loop).

**LFO SYNC** (hold LFO): RATE as a note length, 8 bars down to 1/32 with dotted and triplets, at the tempo or an
outside clock's, from the top as the loop or the pattern starts. Switching takes RATE to the nearest speed, so the
sound goes on as it was. Saved with the instrument and with each layer.

**LFO KEY** (hold LFO again, after SYNC): RATE in Hz as FREE, and each note played with none of the instrument's
held starts the LFO from the top. Legato notes leave it going. A layer's notes start its own LFO. The page's mark
has a bar at the start a note sends it back to.

**Hold REC takes the last layer back**: with LAYERS on, holding REC clears the newest layer of the instrument
in hand, and each hold after the one before it (`LAYER 3 CLEARED`), the other instruments' left. Held on to three
seconds it still asks `TAP REC: CLEAR ALL`. Without LAYERS, the lot, as before. Held on the first take, with no other
layer, the take is let go and everything stops, as on an empty loop.

**PLAY on an armed take** (LAYERS): REC then PLAY starts the take at once, with the loop playing under it if
there is one, instead of disarming.

**The layer view stays**: hold PLAY a little longer and the view's corners are marked: it is pinned, and stays
when PLAY is let go, so a layer's volume is a key and SELECT, with the FM-1 in both hands. A tap of PLAY still
stops and starts; hold it again, or press any other button, and the view closes.

**SONG's parts their own length**: each layer keeps the length of its take, and a part plays as long as the
longest layer it lets be heard, the shorter ones repeating under it: a part of a 2-bar drum layer is 2 bars,
though the loop is 16. Recording over the song, the loop runs its whole length. A loop saved before keeps its
parts the loop's length. With CLOCK IN, a song position lands in the part it falls in.

**The LFO page** draws its LFO right of the title: a cycle of SHAPE, as tall as DEPTH, and a dot riding it where
the LFO is now, at its RATE.

**Tap tempo**: hold EDIT and tap the first key. While EDIT is held the tempo shows under the volume ring
(`120 BPM`), flashing on the beat as an instrument's name does when it comes up, and the first key pulses with
it. TEMPO follows from the second tap: the last four taps' average, a pause of two seconds starting a new count.
The beat now runs from the loop's start, so the pulse (and ARP's light) falls on the loop's beats.

**The beat's lights** pulse together, softly, brightest on the beat: REC while a take is armed (and the screen's
dot), ARP while the arpeggiator is on, and the dot of the layer being recorded.

**The battery**: hold HOME (which still silences everything) and the white keys show the charge, lighting from
the left: four keys a bar, and on USB power a light sweeping across them with a fading tail. Letting go of HOME
ends it. It shows once at start too. On the
last bar, a `BATTERY LOW` toast, again every five minutes.

**Save slots**: eight copies of everything, on the first eight white keys. A slot holds the loop and its song (the
steps, the layers, SONG's parts) and every setting: each instrument's knobs and its FX, ENV, LFO and ARP pages, and
the KEYS, GLOBAL, SEQ, PLAY, MIDI and SETUP pages. SAVE + a key stores, stopped only (`SAVED 3`, `STOP TO SAVE`); SEL +
a key loads in place of everything, playing on if the loop played (`LOADED 3`), and an empty slot starts from
scratch, the loop empty and every setting as new (`INIT 3`); SAVE + REC + a key clears (`CLEARED 3`, stopped only).
What changes after a load stays out of the slot until it is stored again. Holding SAVE or SEL a moment shows the slots in a view like the layer view's (`SAVE`, `LOAD`, `CLEAR`) and on
their keys: used ones lit, empty ones glowing, the rest dark. Let go, the keys are as before at once. Each slot's
card has a dot for each of its layers (muted ones dim). The slot last loaded or stored pulses, its key and its number on
the card. A soloed layer's key in the layer view pulses the same way.
- The resets move from SAVE to **ENV** (hold: the algorithm, two seconds the instrument, four everything).
- A tap of SAVE still saves the settings at once (`SAVED`).
- SEL and ENV open their pages as they come up, as LFO, GLO and SEQ do.

**Room in the flash**: the code that runs from RAM is stored packed and unpacked at start (fm1-base's
boot_pack), giving back about 34 KB of the app's flash, which was nearly full.

**Faster while a loop plays**: the pictures keep up better over a busy loop, and the sound is the same to the bit.
Over a six-instrument loop PLUNK went from 14 to 19 frames a second, COZY from 28 to 34, LAVA from 34 to about 40,
and the other heavy screens up by a tenth to a fifth. An ellipse now works out only the pixels near its edge and
fills its inside in one run (PLUNK's drum and rings most of all), the reverb's two sides are made on the two cores
at once, and each instrument goes into the mix and the FX four samples at a time.

**Velocity from the keys** (#82, #47)
- KEY VEL on the PLAY page has a new first setting, **TOUCH**, and starts on it: the FM-1's own keys play as hard
  as they are pressed, read from the keys with no change to the hardware (fm1-base's lib/touch). The top row's
  seven keys give their velocity too. A state saved with KEY VEL at 127 comes up on TOUCH (0.4.0 saved 127 as
  "not set"); turn KEY VEL to 127 for every note at full again.

## 0.4.0

Identity `FM-1_481000400`. What the GitHub issues and Reddit asked for most, USB audio stems, and the
fixes since 0.3.2 (0.3.3 was never released: it is all here). Saved states and loops from 0.3.x load as
they were; every new setting starts as before.

**Loops**
- A take can be shorter or longer than the loop (#69). With LAYERS on and a loop recorded, BARS on the SEQ page
  is the next take's length. Longer than the loop: the loop repeats itself out to it first, so a 2-bar drum
  take is under the 8-bar chords you record next. Shorter: the take closes itself once it is that long and
  repeats over the whole loop, so a 2-bar drum pattern goes under a 16-bar melody without playing it eight
  times.
- **SONG**: parts made of the layers, played one after another. In the layer view (PLAY held), mute the layers
  a part should leave out and press OCT+: that is a part. Make as many as 16, then press EDIT to turn the song
  on. The loop plays one part a pass, the next as it comes round, and the last goes back to the first. OCT-
  takes the last part off. The view's title says `SONG 2/4` while it plays. With the song on, the part says
  what is heard (a solo still wins); a layer recorded after the parts were made plays in all of them. The
  parts are saved with the loop, and CLEAR ALL clears them. In STEP the same, a part a time round the pattern.

**A new PLAY page** (after SETUP, with SELECT)
- **FX**: EACH (as before) or ALL. ALL gives every instrument the FX of the one in hand, and a change on the FX
  page goes to all of them, so a change of instrument (or a layer on another) no longer changes the echo or the
  space.
- **MAX VOL**: a cap on MASTER, from 100% down to 20%. MASTER all the way up then gives what it gave at that
  place, so the FM-1 can be handed to someone without it getting loud.
- **KEY VEL**: the velocity the FM-1's own keys play at: 127 as before, or down to 32, so they sit with an
  external keyboard's softer notes.
- **TRANSP**: the panel's keys up or down to 12 semitones. Scale and root stay on the keys you play, so a shape
  you know (C minor, say) plays in another key.

**Lights**
- SETUP's LEDS has a third setting, **SCALE**: the keys in the KEYS page's scale are lit (the roots, on
  CHROM), a played one goes dark, and the sequencer's steps stay off the keys.

**Fixes to loops and layers**
- A deleted loop no longer comes back (#71). The loop h1 kept before 0.3.0 was never emptied, and came back
  whenever the loop's own space held none (another firmware had it, say). It is emptied now, once the loop
  is safely in its new place.
- CLEAR ALL clears the layers too (#55, #71): the layer view shows only what is recorded, and a solo left on a
  cleared layer no longer silences the takes after it.
- The steps and the layers are saved with the loop, while it plays (#39, #71). They were saved only once
  nothing sounded, so a pattern written, or a layer recorded, while the loop or the steps played could be gone
  after a power-off, and the layer view could miss layers that still played. A loop saved by 0.3.2 whose
  layers were lost gets them back, at full and heard.
- With SNAP on, the arpeggiator's notes go into the loop on its own RATE (#49). They were snapped to 1/16,
  which broke triplets and 1/32s.

**USB audio stems**
- The USB audio input has ten channels: the mix on 1 and 2 as before, and four stereo stems on 3 to 10. The
  instruments of the loop's layers, in the layer view's order, get a stem each (the instrument in hand the
  next free one), and the fourth carries the rest. Stems are dry: ECHO, SPACE and TONE are on the mix only.
  A DAW sees one track per channel; `tools/h1_stems.py` splits a ten-channel recording into stereo files.

## 0.3.2

Identity `FM-1_481000302`.

**Screen**
- The frame rate is back on FM-1s with the newer flash chip. 0.3.1 sent the picture to the screen at 12 MHz
  on those units, against 60 on the others, and a busy picture took three times as long to send. SCREEN's
  AUTO is now the fast clock on every unit. If a screen shows noise or wrong colours, set SCREEN to SAFE on
  the SETUP page.

## 0.3.1

Identity `FM-1_481000301`. Fixes from the GitHub issues and Discord since 0.3.0, the layer view, MIDI extras
and a loop you can take out as a MIDI file. Saved states and loops from 0.3.0 load as they were; every new
setting starts off, so nothing changes until you turn it on.

**Screen**
- FM-1s from the newer production run have a different screen, and h1 showed it in the wrong colours. h1 now
  sends the screen the same setup the stock firmware does, at start, and runs the newer screen at a slower,
  safe clock. Older units look as before. **SCREEN** on the SETUP page picks the clock: AUTO (the default,
  by unit), FAST, or SAFE if a screen still shows noise. (0.3.2 makes AUTO the fast clock on every unit.)

**Crackles and dropouts**
- No more crackle at the start (#64), and no more dropouts with the key lights flickering (#58). Both came
  from flash erases, which stall the sound while they run. The loop's space is now erased a sector at a time,
  and only while nothing sounds, and the instrument in hand and its knobs save once nothing sounds (or
  after half a minute at most, or at once on SAVE).
- No more loud crackle after three or four looped instruments (#66). That was the sound taking longer than it
  has. When the sound runs out of time for a while, h1 now plays fewer voices at once, lets go of releasing
  notes faster, and gives the voices back once there is room. Nothing changes until the load is high.

**Fixes**
- A note no longer sticks after turning the arpeggiator off with keys held (#56).
- Layers of the same instrument are independent (#55, #52): a layer's note starts on that layer's own
  knobs, so turning TILT's BOUNCE (or any instrument's knobs) after a take no longer changes the drums
  already recorded. LAYERS on or off, the take keeps what it was recorded with.
- A USB-MIDI keyboard on USB host no longer says NOT MIDI when it is one (#54). fm1-base's host now waits for
  slow keyboards and reads every MIDI endpoint.
- USB audio: the FM-1 now gives the computer a serial number of its own (from its chip). Without one, a
  computer (macOS in particular) can go on treating it as whatever firmware was last on that USB port, and
  not see its audio input.
- EDIT on a settings page goes back to the home screen with the knob strip up (#49). The step lights show
  the pattern only on the SEQ page or while writing steps, unless LEDS on the SETUP page says SEQ.
- ORBIT's UFO now needs a key held for twenty seconds, and comes once in ten minutes at most (#62).

**Layer view**
- With LAYERS on, hold PLAY: the sixteen white keys are the sixteen layers, lit where a layer is heard (a soloed one
  blinks). Tap a
  key to mute or unmute that layer. Hold a key to hear only that layer (solo); hold it again for all of
  them. Hold a key and turn SELECT for that layer's volume. Hold a key and press REC to clear that layer.
  Mutes, solo and volumes are saved with the loop.
- With LAYERS on and the sequencer running, PLAY stops it on a quick tap with nothing else touched, so
  holding it for the layer view never stops the loop.

**MIDI**
- A new MIDI page (after SEQ, with SELECT): **CHAN** (ALL, or 1 to 16, in and out), **BEND** (OFF, 2 or 12
  semitones), **WHEEL** (the mod wheel deepens the live modulation) and **PEDAL** (a sustain pedal on
  CC 64). All off by default.
- KEYS' HOLD has a third setting, **ARP**: the keys latch only while the arpeggiator is on.
- MIDI out goes on CHAN's channel (channel 1 when it is ALL).
- The loop can be taken out as a MIDI file: a computer asks for it over USB-MIDI with a SysEx message and h1
  sends the loop back, one layer a track. `tools/h1_loop_mid.py` turns what comes back into a `.mid` file.
  SysEx, because it needs nothing new on the device (no USB storage) and works on any computer that talks
  MIDI.

**Sound**
- URCHIN, COZY's TINE and REED, and TURBO are brighter the harder they are played, as the other FM
  instruments are.
- LAVA's high notes fold less, so they no longer turn harsh and gritty.
- ORBIT's pulse and HAUNT's choir no longer jump at the end of each swell; HAUNT's bells and KNOT no
  longer alias on high notes.

**Setup**
- A new SETUP page (after MIDI): **ANIM** (OFF shows the instrument's name and algorithm instead of its
  picture), **EGGS** (OFF turns off everything hidden in the pictures), **SCREEN** (see above) and
  **LEDS**.
- Holding REC for three seconds to clear everything now asks first: the screen says `TAP REC: CLEAR ALL`,
  and only a tap of REC within three seconds clears it. Any other button keeps everything.

## 0.3.0

Identity `FM-1_481000300`. Two drum machines, and the fixes from the GitHub issues so far.

**Instruments**
- **TILT** (the fifteenth): electronic drum kits, 8-bit first, on a pinball table that is a drum kit. The
  kick is the flippers, the snare and toms the bumpers, the crash fires the plunger. Knobs TUNE, DECAY,
  BOUNCE, BITS.
- **PLUNK** (the sixteenth): drum kits of recorded hits (gong, bells, darbuka, congas, timpani, anvil) on a
  steel tongue drum in a garden in the rain. Knobs TUNE, DECAY, WIND, STORM.
- A few of the pictures hide something for whoever plays them a certain way, some with a sound of their own.

**USB**
- Hold OCT− and OCT+ for a second: the USB port plays host to a USB-MIDI keyboard (#23), which needs its own
  power or a powered hub. The screen and the screen reader name it when it connects. Hold again to go back
  to the computer. Never saved: every start is a USB device.

**Room**
- fm1-base's system fonts (the update, crash and safe-mode screens) are stored trimmed and compressed:
  the same pixels in far less flash, which makes room for new instruments. Text on those screens draws a
  little slower.

**Loop**
- Takes layered on the loop no longer go missing. The loop held 384 events (a press and a release a note),
  across every layer, and quietly dropped whatever came after: three light layers on eight bars filled it
  and the fourth was lost. It now holds 2,048 (1,024 notes), a note never goes in without room for its
  release, and when the loop is full the screen says **LOOP FULL** instead of dropping notes in silence.
- BARS goes up to **128** (1, 2, 4, 8, 16, 32, 64, 128). The bound on a loop is now its notes, not its bars:
  1,024 notes across all layers, so 128 bars holds eight notes a bar.
- A loop that is still playing is kept through a power-off (#39). It used to be saved only once it had been
  stopped with PLAY, because a save erases flash and that stalls the sound; a loop left playing was lost.
  It now goes into flash erased ahead of time (at start, or while nothing sounds), a little at a time while it
  plays, so nothing is heard. A power-off in the middle of a save leaves the loop before it.
  Saves go one after another into the space set aside, so a loop left playing has room for dozens of
  takes before it next stops; a big loop (over about 600 notes) has room for three. Once it stops, the
  space is cleared again.
  The instrument in hand and its knobs are saved once nothing sounds, as before.

**Sound**
- LAVA has a ninth algorithm, **HOOVER** (#24): two PWM saws (a saw plus a copy of it swept along, the old
  Juno trick) a little apart, a swoop up into every note, and a light fold. FOLD sets how far the sweep goes
  and LEAN how far apart the two saws are. Its lamp turns into a whirl that twists harder the further it
  sweeps. Every other instrument keeps eight.
- The saved state is version 9 and a saved loop version 2, so a recorded note can name a ninth algorithm.
  Version 9 has room for sixteen instruments and says how many it was saved with, so instruments added
  later come up as new without another change of format.
  States and loops saved by 0.2.2 load as they were; an older firmware refuses a version 9 state and
  starts fresh.
- EDIT + MASTER no longer turns everything else up (#38). While MASTER was the instrument's volume,
  everything's volume was held at a level worked out on a different curve from the knob's, so the other
  instruments and the loop's layers jumped louder (at half way, by about 12 dB) until the knob came back
  through it. The held volume is now the knob's own, and it is held from the moment EDIT goes down, so a
  nudge too small to count does not move it either.
- BARD's drone no longer cuts out when the playing stops. It went within about a tenth of a second of the
  last note dying away; it now holds for a little over a second (a rest between phrases keeps it going)
  and then dies away over a few seconds, the way a wheel runs down or a bag empties.
- ECHO no longer turns grainy the longer the unit is on (#31). Its read position was worked out in a
  float from a counter that never stops, so after about 13 minutes it lost the fraction of a sample,
  then whole samples, and only a restart brought it back. It now sounds the same after hours as at
  start.

**Name**
- h1 is also called handy-1. Listings read handy-1 (h1): `firmware.json` takes its name from a new
  `title` in `app/fm1.toml`. The id, the package's file names and the USB name stay `h1`.

## 0.2.2

Identity `FM-1_481000202`. From the first round of feedback after the launch.

**Sound**
- No more crackle or fuzz on loud chords. Six keys at once on most instruments came to two to five
  times full scale, and the soft clip at the end bent every peak. A limiter with 0.7 ms of look-ahead
  now holds the mix under that point and lets go over about 100 ms; a note or two at an ordinary level
  goes through untouched. Loud chords are a little quieter than before, and clean.
- A voice taken over while it still sounds (fast runs on eight voices) no longer jumps: the new note
  starts where the old one was.
- COZY's DUST pops are half as loud. They were the loudest thing in the mix.

**Velocity**
- Notes from a MIDI keyboard (USB or TRS) play at their velocity: about 20 dB from the softest to the
  hardest, and darker the softer they are. The FM-1's own keys play at full, as before.
- The loop and the step sequencer record the velocity and play it back.

**Layers**
- LAYERS is on by default, and comes on with the update. Record a loop, change instrument, press REC
  and play over it: that is a new layer. SEQ + REC still turns it off.
- Each layer keeps its own settings: the instrument, the algorithm, the four knobs, ENV and LFO, as
  they were when its take ended. Record a bass on COZY, turn the same COZY into a pad and record over
  it: the bass stays a bass. (The effects are still one chain, following the instrument in hand.)
- The screen says so: changing instrument over a loop shows `REC: NEW LAYER`, a take shows
  `LAYER 2`, `LAYER 3`, and a dot for each layer sits by the loop's progress line.

**The loop survives a power-off**
- The loop and its layers are saved to flash once the loop is stopped and nothing sounds (stop it with
  PLAY), and come back after a restart. They go in a sector pair of their own (0xDE000) through the
  platform's storage, which knows both flash chips (P25Q80 and UC25HQ80); the boot loader and the
  panel's calibration are not touched.

**USB audio and MIDI out**
- The FM-1 is a USB audio input beside its USB MIDI: a computer or a phone records it straight off the
  cable, at MASTER.
- MIDI out over USB: the keys, the arpeggiator and the sequencer's notes on channel 1, and CC 20-23 as
  the four knobs turn. Notes and an all-notes-off (CC 123) that came in over MIDI are not sent back.
  (The FM-1's TRS jack is an input only, so there is no MIDI out there.)

**Under the hood**
- Saved state version 8. A 0.2.0 or 0.2.1 state (version 6) loads as it was, with LAYERS turned on. A
  0.2.1 or older firmware does not read a version 8 state: going back loses the settings.

## 0.2.1

EDIT held and MASTER: the instrument's volume, and MASTER waits for the knob to come back. The CC0
recordings named in fmhub.json.

## 0.2.0

The graphics pass, BARD and TWANG on CC0 recordings, and each instrument's own volume (EDIT held and
SELECT).

## 0.1.0

The first release: fourteen instruments, the loop recorder and step sequencer, LAYERS, the
arpeggiator and the metronome.
