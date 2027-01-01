# How Doodle is built

Doodle is built on [h1](https://github.com/jakehandy/h1), and the code keeps that name: `h1.h`, `h1_…`, `H1_…`.
So do the saved data's markers and the SysEx request, so nothing saved is lost.

```
core/        the whole firmware: portable C99, single-precision float, no libc, no malloc
  h1.h         the public face: panel in, sound and picture out
  synth.c      voices, envelopes, LFO, arp, loop recorder, step sequencer, the event queue from the UI
  fx.c         echo and space, sent to by each instrument; tone, over an instrument
  gfx.c        anti-aliased lines, discs, rings, ellipses, filled polygons, a stroke font
  ui.c         what every control does, the name flash, the knob strip, the settings pages
  inst_*.c     one file per instrument: its sound and its picture, side by side
  smp.c        plays the recordings BARD and TWANG are built on (smp_data.c, written by tools/samples)
  plunk_data.c  PLUNK's recorded hits (written by tools/samples/drums.py; inst_plunk.c plays them)
  cat.c        MOCHI's picture, from outlines (cat_data.h, written by tools/mock/cat_pack.py); hamster.c is
               another for it, built with -DH1_HAMSTER
  beat.c, inst_eight.c   an 808 with a step grid on the screen, built with -DH1_808 (off as it comes)
  str.h        the string those recordings' plucks are fed into
port/rfm1/   the core as an .rfm1 (WebAssembly behind the fm1core ABI) for the FM-1 browser simulator
port/host/   a script runner that writes images and WAVs: where art is tuned and tests run
app/         the device, on fm1-base (base/, a submodule): built by ./build.sh
tools/       build scripts, and samples/, which cuts the recordings down to what the firmware carries
dist/        doodle.rfm1, the build the simulator loads
```

## The rule that keeps the simulator honest

The ports contain no behaviour. Everything Jake sees and hears in the browser is `core/`, and the
device compiles the same files. A port only moves bytes: keys, buttons and encoder detents in;
audio frames, LED bits and changed screen rectangles out.

## Two threads

`h1_render` runs in the audio interrupt. Everything else (`h1_key`, `h1_button`, `h1_encoder`,
`h1_frame`, `h1_present`) runs in the main loop. The UI reaches the engine through a small
single-writer event queue; the engine publishes a snapshot (voice envelopes, levels, a scope
buffer) that the picture reads.

## Two cores

The FM-1's chip has a second core, and fm1-base can hand it one job at a time from the audio
interrupt (`base/docs/SECOND-CORE.md`). `h1_two_cores(run, wait)` tells the core a port has one.
The engine then renders a part's voices half on each: a voice's control block (`voice_block`: its
envelope, its glide, the instrument's `render`) touches the voice and its own buffer in `vt` and
nothing else, so the second core takes every other voice while the first does the rest, and the
first mixes them afterwards in voice order. The sound is the same to the bit as on one core. The reverb's two
sides share nothing either: the second core makes the right one while the first makes the left (`rev_side` in `fx.c`).
`tests/cores.c` plays everything on one core and on two (a real thread) and compares.

What that asks of an instrument: `render` may write the voice it is given and its output, and read
anything `block` and `note` set up. It must not write memory another voice's `render` reads. (COZY
and BARD each set a `sounding` flag from `render`; both cores only ever set it, and `post` reads it
after they are done.)

The second core is in the default build (`cpu2 = true` in `app/fm1.toml`). On an FM-1 playing 16
notes a second it took the picture from 34 to 44 frames a second on average, and the slowest
setting from 12 to 28. `FM1B_CPU2=0 ./build.sh` makes the build without it, and CI keeps both
packages. Some FM-1s misread memory on the second core. fm1-base checks each job it hands over,
and `app/fm1.toml` sets `cpu2_fallback`, so an FM-1 that fails a check goes on with one core until
it is switched off. A misread inside a job's own data is not checked. The timing readout ends with
`CORES 2` and how deep the second core's stack has gone, or `CORES 1` and why.

## The picture

Instruments draw into a 240 x 240 buffer of 8-bit ink levels: 0 is the bezel's black, 255 is
full ink. A 256-entry palette turns ink into the instrument's colour when the frame is sent.
`h1_present` compares the frame with what the panel already shows, in tiles of 8 pixels, and
reports rectangles of at most 20 rows, so the device sends only what moved. Two ink levels that
come out as the same colour count as no change. It also returns the byte count, which the
simulator turns into its screen-link meter.

The device takes the same thing in pieces, because sending is as slow as drawing there (a full
screen is 21 ms of SPI). `h1_present_begin` finds what changed, copies it to the panel's copy and
queues the rectangles; `h1_present_next` hands them out; their pixels are read from `h1_panel()`,
which the next frame's drawing does not touch. The drawing primitives call a hook
(`h1_while_drawing`), and `app/app.c` sends a rectangle from it whenever the panel has finished
the last one. A frame costs the longer of drawing and sending, not their sum.

KNOT VOID clears a path through the picture before it draws its cord. It marks the path in a
1-bit mask (`g_bed_move`, `g_bed_to`) and clears the framebuffer under the mask once
(`g_bed_clear`), so a cord that crosses itself is not cleared stroke by stroke.

Most of a frame is lines (URCHIN draws about 950 of them over 49,000 pixels), and a pixel of a line
costs the FM-1 far more than it costs a desktop. `g_line` sets up a line in floats and then steps a
pixel's distance from it in integers, down each column and from column to column. In a path
(`g_poly`, `g_arc`) a stroke's round start lies inside the stroke before it, so it is left out. The
old way, a float distance at every pixel, is kept for a line too long, too far off the screen or too
wide for the integers. `tests/lines.c` holds `g_line` to within one ink level of 255 of a float
distance at every pixel, over random lines, paths and arcs.

Soft things (steam, candle glow, light shafts, rain, comet tails) are not lines. `g_glow` is a round
falloff and `g_beam` a stroke whose width and ink both taper along it; both dither their faint ink on
a 4x4 pattern so a gradient costs no float per pixel and no banding. In `G_PAINT` they darken what is
under them. `g_fillv` fills a polygon with ink that changes down its rows (ghost cloth, candle wax),
and `g_comet` builds a comet from beams, a glow and a few grains. A soft shape changes every pixel it
covers, so it also costs bytes to the panel: keep the ones that move small.

Motion uses springs integrated with the real frame time, so the art moves the same at any frame
rate and never snaps.

## An instrument

One `InstDef`: a name, an ink colour, four knob names, eight algorithm names, defaults, and five
functions: `block` (once per 32 frames), `note`, `render` (one voice), an optional `post` (the
mix), and `draw`. Adding an instrument is one new file, one line in the table and `NINST` plus one.

An instrument holds the numbers of one algorithm at a time. With LAYERS on, more than one of its
algorithms can sound in the same block, so `block` is called again for each before that
algorithm's voices are rendered. `Blk.step` is the time that has passed: the control block's the
first time `block` is called in it, 0 on the later calls. Anything in `block` that moves on its
own (a phase, a wander) must advance by `Blk.step`, or it would run faster with every layer.

The four home knobs belong to the algorithm: `st.knob[instrument][algorithm][4]`, read through
`KNOBS` and `KNOBS_NOW`. Every algorithm starts on the instrument's `def.knob0`. The engine eases
the knobs of the algorithm an instrument is on (`inst_touch`), which are the only ones a hand can
turn, and they ease across a change of algorithm too. A part that goes on sounding on another
algorithm gets that algorithm's knobs as they stand (`part_set`). What an instrument keeps for all
its voices follows the algorithm in hand: its `post`, and a clock in `block` whose rate is a knob. `tests/knobs.c` holds all of it, and the three resets on ENV.
`post` runs once per instrument, on that instrument's own mix.

Every instrument has a volume of its own beside MASTER (EDIT held, and SELECT or MASTER): `INST_VOL`, 0 to
100, kept in `InstParams.mix[IP_CUT]` as how far it is turned down, so the zero that a state from
before it holds there is full. The engine takes an instrument's mix into the sum at that volume
after its `post`, as a square like MASTER's, eased over about ten milliseconds and ramped across
the block. At full the samples go in untouched, so nothing sounds different until one is turned.
It is the instrument's: saved with it, back at full on the instrument's reset, left alone by the
algorithm's. The ring that shows either volume is `draw_volume` in `ui.c`. MASTER's gain is the port's, as
it was, but the port asks `h1_global_volume()` first: once the knob has been the instrument's
(turned with EDIT held) the volume of everything is held where it was, and the port uses that
until the knob, turned without EDIT, comes back through it. `tests/volume.c` holds
all of it.

## The sequencer

Time is 96 ticks per quarter note. A bar is 384, 288, 480, 288 or 336 ticks for 4/4, 3/4, 5/4,
6/8 and 7/8. A loop is 1 to 128 bars (`st.seq[1]` is log2 of the bars; 128 bars of 5/4 is 61,440 ticks,
inside the events' 16-bit tick). `st.seq[1]` 8 is FREE (`BARS_FREE`), the default; the SEQ page turns it below 1
(`param_pos`, `pos_value` in ui.c) while the saved value stays 8, so older states and loop records read as they were. FREE: a loop's first take runs with the loop
as long as it may be (`free_cap`) until REC or a stop, and `free_end` makes it the nearest whole bars. Short of
it, the take records on to the end as any take does; past it, the events after the end are moved to the start,
each into its place by tick (the few played between the line and REC), the keys still down end there, and the
take is closed. While it runs `eng_seq_info` gives the bars so far and the place in the last one, and the keys'
lights show that bar. FREE over a loop (`free_dub`, from `take_fit`; not with SONG on, which moves on as the loop
comes round): the take's events are tagged as a short take's are, and as the take reaches the loop's end the
loop is not wrapped but made longer by its old length (`free_base`), the untagged events of its last stretch
copied on (`dub_extend`). REC (`dub_end`, `dub_len`) measures the take from the bar of its first note
(`free_first`, an eighth early counting as the next bar) in whole bars, whatever the loop's; the loop stays its length,
or as many times it as the take needs. Short of that end, `free_stop` holds it until then; at it (`dub_finish`) the repeats past
the loop's new length are dropped, the take's events past it go round by it, everything is sorted again (`lev_sort`, a shell sort with a note-off ahead of a note-on of its tick),
and `take_close` notes where the take is (`lay_put`). A short BARS take is closed the same way, by `take_left`, which
starts at its first note (`TAKE_WAIT` until then). The loop recorder stores timed events (eight bytes each: tick, note, on, part, layer,
velocity) in RAM, 2,048 of them (`NLEV`), kept in order of tick so that each audio block finds the ones it
plays by halving (reading them all every block would cost more than the loop's sound). A note-on goes in
only with room kept for its note-off, and a note the full loop turns away moves `eng_loop_full`, which the
UI shows as LOOP FULL. The saved loop is the header and those events as they lie in RAM (`eng_loop_blob`,
little-endian, no copy), and the device keeps them in a ring of its own in the data area (app.c `ring_step`,
0xC8000..0xDBFFF: four slots of five sectors, `h1_loop` / `h1_loop_load`). A store save would erase
first, and an erase stalls the sound for about 50 ms, so a save is a record written into erased space,
up to a 256-byte page a frame (every write stops the render while the flash programs, so one is only made when it is over
before the next block is due, as big a piece as fits, by how long each size has taken: `ring_room`; with none fitting the save waits), with a header page (magic `H1LR`, sequence, length, CRC-32) written last. That
happens as soon as no take is going in, while the loop plays (#39). A slot takes records one after
another, page-aligned, so a loop that never stops has room for many saves, not one a slot (0.3.0's first
builds lost the fourth take that way). The newest record whose header reads right is the loop. A save
given up part-way (a take moved the events under it, or a write failed) gets a dead header (`H1LX`, how
far it got), so the records after it are still found; a slot whose next header is blank but whose bytes
after it are not (a power-off mid-save) takes no more until it is erased. Slots other than the loop's are
erased at start, before the sound, or once the loop is stopped and nothing sounds. A record holds a blob
of up to 20,224 bytes (`H1_LOOP_MAX` must stay under it). Before
the ring the loop was store object `OBJ_LOOP` (0xDE000); it is read once, when the ring holds none.

Slots: eight copies of the loop, its song and the state, kept apart from the ring, under it (app.c `slot_put` / `slot_get` / `slot_clear`,
0x97000..0xC6FFF, six sectors each, one record at a slot's start: a header page, magic `H1SS`, length and CRC-32,
then the loop and song blobs as the ring has them and the state's; at most 22,620 bytes, of 24,320). A record of
the loop and song alone (unreleased builds, five sectors a slot) loads those and leaves the state. The core does the gestures (`h1_slots`: SAVE or SEL with a white key, SAVE and REC with one to clear, which erases the slot's first sector) and
the port the flash. A store erases its six sectors at once, so it is refused while the sequencer runs. A load
is `EV_LOAD`: the engine stops what plays, takes the record straight from the flash with `slot_take` (in the
render, which runs only when no erase or write is under way): the state, then `eng_init`, then the loop and song with
`h1_loop_load`; with no record (an empty slot), the state as new and the loop empty. It starts again if it played, and
the UI, seeing `eng_loaded` move, follows the state on its next frame and marks it to be saved; `slot_get` sets
`ring_force` when it is asked for a load (the view only looks, for `h1_song_layers`' dots), so the ring then keeps the loaded loop through a power-off. The step
pattern is 64 steps of up to eight notes, on a 1/4, 1/8, 1/16 or 1/32 grid, and is saved with the
rest of the state. A note's length in steps is a code in the byte of its layer (`SLAY`, `SLEN`), so nothing saved got bigger;
each note sounding has its own time left (`step_left`). `eng_seq_info` gives the picture what it needs to draw the progress line or
the notches.

Every recorded note also stores its part: the instrument and algorithm it was played on, in one
byte (`PART`: 1 + instrument × 9 + algorithm, 0 for none, so sixteen instruments of nine algorithms
fit). Every voice carries the part it sounds and whether the sequencer started it. With
LAYERS off (`st.seq[6] == 0`) the stored parts are ignored and recorded notes go through the same
path as a key, on the instrument in hand. With LAYERS on, the sequencer starts voices on the
stored part directly, past the arpeggiator (the loop records what the arpeggiator played, not the
keys held). The engine then renders the voices part by part into a mix per instrument, runs each
instrument's `post` on its mix and its own TONE (`fx_tone`), and sums them. Each instrument also
sends its mix to the one echo and the one reverb at its own ECHO and SPACE (`inst_out`, eased across the
block), and a closed layer at its own (`lay_send`, saved with
the song): where an instrument's parts send different amounts, its mix is sent at the least of them, after its post, and
what each sends over that is taken from the part itself (`sends_set`, `part_out`). The echo's feedback and the reverb's room
(and how much of the echo goes into the reverb) are those of the largest ECHO and SPACE among the
instrument in hand and those heard in the last two seconds or on a playing layer (`FX_HOLD`), so the echo
between a drum layer's hits keeps its repeats. TIME is everyone's: `st.seq[7]`, TIME + 1, saved with the
state and the loop's song; 0 there is a state or a loop from before, which takes the TIME the instrument in
hand had (`time_tidy`). MASTER FX (`mfx`, in spare bytes of the state, `mfx_pack`) adds
the whole mix to the reverb's input, can set the room and its damping outright, and runs `fx_tone` over the
lot after `fx_block`. The reverb stops running once nothing has been sent to it for longer than its
longest tail. An instrument that is not in hand and has gone quiet keeps
its `post` running for a third of a second, fading, so its tail is not cut. The snapshot for the picture
leaves out the voices of other instruments.

Since 0.2.2 LAYERS is on by default, and each take is a layer of its own (`st.layer`, sixteen of them):
the part, and that part's four knobs, ENV and LFO, copied when the take ends (REC, the loop coming
round from its first take, PLAY, another instrument, step-write off). A loop event and a step note
keep their layer. While the take goes on the layer sounds as the instrument does; once it is closed
its voices are a group of their own in `block()` (key: the part, with the layer above it), on their
own LFO, envelope rates and knobs (`lay_set`). A layer no note is on any more is let go when a new one
needs its slot. Notes with no layer (recorded before 0.2.2) follow their part as it stands, as before.
A freed slot is taken again by the next new layer, so a slot's number says nothing of its age: `lay_born`
counts the layers as they are made, for holding REC (`eng_last_layer`: the newest of the instrument in hand
with notes in the loop, or the steps). It is not saved; after a load the higher slot counts as the newer.

A layer's length (`lay_len`, ticks) is its take's, set as it closes (`layers_close`): a short BARS or FREE take's
`take_len`, else the loop's. `lay_place` says where that is: its first bar, its nudge, and how often it comes round
(`every`: `LAY_ONCE`, so many bars, or 0, as often as it is long, which is all a layer from before 0.7.0 did). A layer's repeats are events of the loop like any
other, with `COPY_TAG` in `rsv` (saved with them), so playing costs nothing more; `lay_edit` (`eng_post_place`, from the TRACKS page, in the main loop: the sequencers wait for it, `lev_busy`) takes them
off, moves what was played and makes them again. With SONG
on a part plays the loop from the top for the longest period among the layers it lets be heard (`part_end`, `lay_period`) and
the shorter ones repeat inside it; a layer with no length, or one heard once a loop, makes it the whole loop.
Recording over the song (`LOOP_DUB`) runs the whole loop. A short take given up leaves its layers the loop's
length (its notes stay once), and a loop made longer gives the layers with no length the old one (`lay_len_keep`).
The places are saved last before the beats (`SONG_PLACE`).

**MOVES** (a knob turned in a take) are events of the loop too: `note` is `MV_NOTE` (0x80) and a lane (0..3 the sound knobs,
`MV_VOL` the layer's volume), `vel` the value, never a note-on, so an older firmware reads them as the ends of notes that never
began. `mv_take` puts them in as `EV_TURN` comes, `mv_close` settles them as the take ends, `loop_play_range` hands them to
`mv_now`, which `lay_set` and `lay_gain` read. A lane with a step outside its layer's own length is the whole loop's (`mv_whole`):
`lay_edit` moves it with the layer but does not repeat it. A layer's MOVES switch is a bit of `lay_place.rsv`.
`eng_moves_clear` (the MOVES screen, `draw_moves`) takes whole lanes out in the audio code, not while a take records; a fade's first value goes back into the layer's level.
With no key held that screen's knobs are the layer's own (`mvs_turn`): `Layer.knob` for a still one, and for one that moves `eng_moves_shift`, which adds the same to
every step of it, in the audio code, no further than its highest or lowest allows.

With LAYERS on every step layer has its own length: bars in `lay_len` (`STEP_LAY`; a take's ticks there are never under 128), and `lay_place`'s `at`
and `every` as a take's. The pattern goes round in the longest (`step_bars`), and `step_fire` asks for each layer which of its own bars it is in
(`eng_step_src`). BARS is the length of the one in hand: `eng_step_sync` sets it as the instrument changes, and gives layers saved before 0.12 the
one length they had. `tests/steps.c`.

With LAYERS on the step pattern and the loop run together: `block` runs `loop_tick`, then `step_tick`, which makes up what little
the pattern has strayed from the loop in its bar (`step_stray`), and leaves the clicks and SONG to the loop. The pattern's voices are
`seq` 3, the loop's 1, so the loop coming round lets go of its own only. A first take over a pattern is an overdub of an empty loop
as long as the pattern (`take_go`), and one over a loop that does not come out even with the pattern has the loop repeated out until it does
(`pat_fit`). `st.seq[1]` is the BARS of the sequencer in hand, `lay_place.bars` the other's.

The lengths are saved after SONG's parts in the song record, whose magic is `H1SL` since; an `H1SG` record has
none, and its layers are the whole loop's.

LFO SYNC is in the LFO's RATE byte: 0..100 free, `LFO_SYNC` (128) and up a note length (`lfo_div_ticks`), so a
layer's copy of the LFO page carries it. A synced LFO's phase is `lfo_clock` over the length: the ticks the
sequencer moves (the tempo's, or MIDI clock's), set to the loop's place as the sequencer starts and wrapping at 72
bars, a whole number of every length's cycles. STEP and DRIFT move on as the phase comes round, as free.
LFO KEY is `LFO_KEY` (150) and up, RATE 0..100 above it. `lfo_key()` in `voice_on_part` sets the phase to 0
when a note starts with no other voice held on its instrument (or on its closed layer, whose own LFO it resets).
The picture's beat (`beat_out`, `Vis.beat`) is `lfo_clock` too, so it falls on the loop's beats. Tap tempo
(EDIT held, key 0: `tap_tempo` in `ui.c`) times the taps on the port's clock (`eng_clock_since`; the frames are
17 ms apart) and sets TEMPO from the mean of the last four gaps; `EV_TAP` starts the beat there when nothing
runs. While EDIT is held the toast is the tempo, drawn as a white band with the number cut out of it for the
first 75 ms of each beat, as an instrument's name comes up.

The battery is the port's `plat_battery` (0..3 bars, 4 USB power, -1 not read), passed each frame with
`h1_battery`. `batt_keys` in `ui.c` fills the white keys at 30 ms a key, four a bar, and comes first in
`h1_key_leds`; the gauge's unlit white keys are `h1_key_dim`'s. It shows for two seconds after the first reading,
if that comes within five seconds of start, and while HOME's hold (HUSH) lasts. Bar 0 toasts `BATTERY LOW`, again
every five minutes while it lasts.

Every note carries a velocity: the panel's keys KEY VEL's (127 unless set), or with KEY VEL on TOUCH what
the port read from the key (`h1_key_vel`: on the device fm1-base's lib/touch, which app.c turns on only
then, `h1_key_touch`), MIDI what it was sent with. A voice turns it into
a gain (about 20 dB from 1 to 127) and a two-pole low-pass in the mix (open at 127), so the keys sound
as they did to the bit. A voice taken over while it still sounds starts the new note from where the
old one was and lets the difference go over a millisecond or two (`Voice.tail`).

At the end of the mix a limiter with one control block of look-ahead keeps everything under 0.7
(`lim_block`): six keys at once on most instruments came to two to five times that, and the soft clip
that follows used to bend every peak. Under 0.7 it does nothing.

MIDI out (`h1_midi_out`): what the keys, the arpeggiator and the sequencer play, on channel 1, and
CC 20-23 as the home knobs turn. Never a note or a CC 123 that came in over MIDI, so a computer that
echoes its input does not loop. A note-on or a knob goes out only while the USB queue has room to spare
(app.c), so a full queue never leaves a note-off out. The device sends it over USB; the FM-1's TRS jack is an input only.

MIDI clock (PLAY's CLOCK). In: the port hands each F8, FA, FB and FC to `h1_midi_clock` from the main loop
with the time it came in (fm1.toml `midi_stamp`: within 0.05 ms of landing), on a clock the engine can read
too (`h1_clock_source`). The main loop keeps the pulses' count and their period, eased; the engine reads
them (a sequence count keeps it off a half-written copy) and, each control block, works out where they put
the sequencer at the time the block is heard and moves it there (`clock_follow`): the ticks it moves are
the ticks the loop, the steps, the arpeggiator and the metronome move. A pulse reaches the engine only once
the main loop reads it, a frame or more late, so between pulses the position runs on at the period, for
150 ms at most. Positions are counted from a recent pulse, never from the start, so they stay small enough
for a float. No pulse for 0.3 s: h1's own tempo. A start holds the sequencer at the top until the pulses
after it give a tempo. Out: the engine calls the port's `h1_clock_out` from the render with F8 every 4
ticks, FA and an F8 as the sequencer starts, FC as it stops, and the frame of the render each is heard at;
app.c queues them and its 1 kHz `app_tick` sends each when its frame comes. From the render itself they
would go out in bunches a block (5.8 ms) apart. With CLOCK OUT on, `mout` gives the notes the same way (the
block's frame, as the pulses), so a note on the beat leaves with its pulse; a full queue sends a note at once
rather than lose its note-off. Song position: fm1-base's MIDI ring drops F2, so app.h hooks
`FELUCCA_MIDI_IN_RAW` (USB's packets in the ISR, before the ring) and `midi_in` hands it on before the next
message; the TRS jack's parser drops it with no hook. `ci_cont` (pulses) is where FB starts: F2 sets it, FA
zeroes it, FC adds the pulses since the start or continue. `EV_CLOCK` 2 starts the loop there (with SONG on,
the parts' lengths, `part_end`, counted off from the top, give the part and the place in it) or the steps (`step_start_at`). The host simulator's `plat_ticks24` is the computer's own
time, so app.c's clock is `plat_ms` there. `tests/clock.c` holds both on the core alone (pulses stamped
on time and handed over late), `tests/touch.txt` the device's velocity and clock out.

The saved state is version 10 (3344 bytes). It has room for 16 instruments (`NSLOT`) of nine algorithms
each, and keeps in `ninst` how many instruments it was saved with: on a load, the slots from there on
come up as new, so adding an instrument needs no new version. Add it last in `insts`, so that no other
instrument's number, which a recorded note's part holds, moves. Taking ORBIT and HAUNT out moved them,
so a state of any other version is refused and h1 starts as new; the same goes for a loop (`LOOP_VERSION`)
and its song (`SONG_MAGIC`), and a slot stored before loads as an empty one. A step note with no part kept belongs
to whichever instrument is in hand.

A piano has a pedal, not a sustain level (`PIANO`, only MOCHI): there `piano_env` makes ENV's SUSTAIN how long a note
rings once let go, and `halo` in `inst_mochi.c` lets 28 strings nobody plays sing with it.

## The guide

`core/guide.c` draws it, and `ui.c` (`guide_ask`, `guide_tap`, `guide_held`) opens it on HOME twice and turns the buttons' taps into its
topics. The words are `docs/guide.txt`; after a change run `tools/guide.py`, which packs them into `core/guide_data.h` (byte pairs, 4.5 KB in
2.6). The knobs' names are not in it: they come from the instrument or the page. `tests/guide.c` checks that every line fits, and with a
folder as its argument writes every screen there as a picture.

## How many voices

There are `NVOICE` (12) voices, and what may sound is what they cost: `eng_cost` rates a part at 2, 3 or 4 quarters of the dearest, and
all of them together may cost eight of the dearest (`vcap`, which the CPU guard takes down to three). So nothing asks for more
time than eight of the dearest always did. The ratings come from timing the core on a computer, rounded up, with the sounds that
were known to be heavy on the FM-1 at 4; read there since, as a share of a block: silence 20 %, a KOI note about 5, a PIP note about 1.5, B-SIDE alone 67 with peaks of 75.
The guard (`eng_load`) takes a step off over 84 % and gives it back under 74. `shed` has a note go in a few ms when a dear one
took over a light one. A string (TWANG, BARD) needs one of eight delay lines, which `line_take` hands out: more would not fit in RAM.
The mask of voices for the second core is 16 bits of its argument. `tests/voices.c` holds all of it.

## Chords

`core/chords.c` is the chords and their picture. It runs on the main loop, between `h1_key_vel` and the event
queue: a white key becomes four notes (`EV_CHORD`), and from there the engine has notes like any others. So
nothing after the queue knows about chords, with two exceptions.

- **Time.** A strummed note is posted with how long to wait (up to 510 ms), and the engine counts it down
  (`late`). A chord that is to change on a bar line (D# held) is posted a frame or two before it with the time left, its
  predecessor's note-offs too, so the frame rate is not heard.
- **Takes.** SNAP moves a chord's first note, and the others by as much (`chord_shift`); each on its own would go
  to the 1/16 nearest it, half a chord one way and half the other. Its note-offs keep clear of notes that moved.

A set is seven chords, a byte each (root and kind), and an order (`SETS`). `make` gives a chord's four notes over its root
and its name, `place` lays them out as SPREAD says, from nothing but the chord and SPREAD: a key gives the same notes
whatever came before it, and no two SPREADs give a chord the same notes. The order
of `SETS` and of `PROGS` is saved (SET and PROG are indexes): add new ones at the end.

A progression (`C.run`) is one key's worth of state: a key starts it, `chords_beat` goes on by one at each bar line, as it does for
D# held, and `PROGS` or the set gives the order. `lead` lays its chords out: each note goes to the nearest
of where the home chord's four lie, and not of the chord before, so a lap is always the same. Under another instrument B-SIDE's goes on (`away`): the notes go by `EV_PROG`
to voices with `seq` `SEQ_PROG`, on B-SIDE's part, which no take, no key's light and no MIDI out hears of. What sounds as the
instrument changes is handed over (`inst_leave`). A take that closes ends it at that bar line (`eng_take_ends`), or, closed by
hand after the line, at the next one, and leaves out the chord it had just gone on to (`prog_late`).

PLAY remembers what it stopped (`C.back`, `chords_play`): `EV_PLAY` with 1 starts the band whatever is in hand. A band that a
layer of the loop was playing (`band_lay`) is left to the loop.

There are two PROGs (`C.prog`): B-SIDE's, and one for every other instrument. `PROG` is the one that counts now: B-SIDE's also under another
instrument while its progression runs.

COLOR, SPREAD, STRUM, SET and B-SIDE's PROG are kept in `mix[1]` and `mix[2]` of the first instrument and of the second, the other PROG in the
third's `mix[2]`, bytes
that were zero in every state before (`chords_pack`). Up to 0.8.0 six of the sets were songs: `unpack` makes them PROGs.

The river keeps its shoreline in LAVA's field (`h1_scratch`): only one of the two is ever drawn in a frame.
`tests/chords.c` and `tests/prog.c` hold all of it but the picture.

### BAND

`core/band.c` (B-SIDE on the screen) is an instrument with no sound of its own. `chords_live` is always so with it in hand,
and `voice_on_part` starts its notes on the instrument KEYS names (`band_keys`), as that one stands: `Voice.part` is that
instrument's and `lay` 0, and `from` and `flay` keep the part and the layer the note is recorded as, which is what a
note-off, a mute and the pictures go by (`own_part`, `own_lay`). `Voice.vg` is its volume, or its layer's, over the
instrument's. The ENV, LFO and FX pages turn the KEYS instrument's (`sound_inst`). The drums and the bass are ordinary voices with `seq` `SEQ_BAND` and
no layer, on BONK's part and the style's bass's, so they sound as those instruments stand; with no voice free
`share_voice` has whichever of the solo, the band and the chord is furthest over its share give one up. It has more styles (`NSTYLE`)
than `NALGO`: as the last instrument its parts may run on past the others', and its styles share one set of knobs, so the
saved state is laid out as before. A style is in the flash alone:
two masks of sixteen steps for each of five drums (always, and as BUSY goes up) and two lines for the bass.

`band_tick` runs in `block()` after the loop and the pattern. With either of them running it takes its place in the bar
from there; alone it counts its own, which is also what a take, the metronome and `any_running` then go by (`own_on`,
`own_bar`, as for the 808).

A chord is told to it as a cue, 1..60: twelve roots by five shapes (`CUE`, internal.h). `chords.c` posts it (`EV_BAND`)
ahead of the notes, and every note a take has of them carries it in `LEv.on`, bits 1 to 6, so a strum, SNAP or the ARP
can't hide what the chord was. The loop's version is the same: those bits were always zero, and a zero means the chord is
listened for (`eng_band_heard`: the lowest note held is the root), as it is for a pattern's steps and for MIDI. SPREAD pins
the root under the others so that this holds.

A take that finds it stopped starts its bar at the first chord. Over one already playing, a first note up to an eighth
before the bar line begins the take at a negative `loop_pos`, so the band's bar goes on and the note is on the line.

`B.lay` is the layer the last chord came from. `eng_band_as` gives the style, the knobs and the volume as that layer was
left, or as they are in hand, and stops the band when the layer is muted or gone. With `-DH1_808` the 808 has its
place in `insts[]`, and `I_BAND` is -1.
`tests/band.c` holds all of it but the picture.

## Controls as values

`h1_control` reports what each encoder currently means (its name, range, value and value text)
and `h1_control_set` sets it outright. On the device, `app/app.c` reads `h1_control` to tell a
screen reader a control's name and value. The simulator reaches both through the rfm1 port's sim1
exports to
show each control as a labelled slider, while its nudge buttons, the mouse wheel and the number
keys still send real encoder detents.

## The recordings

BARD and TWANG are recordings of real instruments, all CC0 (`docs/SAMPLES.md` lists each one, where it
came from and its licence). `tools/samples/build.py` fetches them, cuts them and writes
`core/smp_data.c`: 162 KB of 8-bit mu-law at 22.05 kHz, 56 cuts in 16 banks. It needs ffmpeg, numpy and
scipy, and only runs when a recording changes; the firmware build just compiles its output.

A plucked instrument is not played back as a recording, which would cost a second or more of storage a
note. The script fits the string model of `core/str.h` (a delay line with a loss filter in its loop) to
each recorded note's decay, then runs the note's first tenth of a second through that loop backwards.
What is left is what the string was fed: the pluck and the body's answer. The firmware feeds that to
the same string, played faster or slower for the notes between two recordings, and the note comes out
with the recording's attack and a decay the model makes. `tools/samples/dsp.py` holds the script's copy
of the loop: change `str.h` and it has to change too.

A held instrument (the bowed ones, the reeds, the organ, the drone) is a recorded start and a stretch
that repeats, a whole number of periods long and crossfaded into itself.

Every cut is stored with its highs lifted and the player (`smp_read`) lowers them again, which puts the
8 bits' noise under the sound instead of over it.

PLUNK's kits are another matter: 33 single hits (`sources.DRUMS`, all from VCSL), cut by
`tools/samples/drums.py` into `core/plunk_data.c`, 25.7 KB. A drum is short and can take some grit, so
they are 4-bit IMA ADPCM, each at the lowest rate its top allows (5.5 to 22.05 kHz), a tenth of a second
or so. The hit's own dying away is divided out before it is stored and the player multiplies it back,
longer or shorter with DECAY; a ringing hit (gong, bells, cymbal) keeps a short stretch that repeats
while the player lets it fade. Five kits are picks and tunings from that pool, and three more are
treatments of it (slowed, small, shuffled): eight separate sampled kits would not have fitted the flash.

## RAM and flash on the device

As the build prints them (CI's one-core build of what became v0.2.0; v0.1.0's image was 304,848 bytes,
and the recordings are 162,048 of the difference):

| | Bytes | Of |
|---|---|---|
| App image | 526,284 | the 581,564-byte app slot, with 55,280 free |
| RAM code | 5,100 | |
| `.data` + `.bss` | 55,944 | |
| Pool | 355,172 | |
| SRAM in all | 416,220 | 475,136, with 58,916 free (the build keeps 8,192 spare) |

Since then the RAM code has grown to 68,520 bytes (the voices and the second core's jobs), and with LFO
KEY, the last layer's clear and the clock's song position the image reached 580,988 of the 581,564.
`boot_pack = true` (fm1.toml) stores the RAM code and `.data` LZMA-packed, 68,960 bytes as 34,444,
unpacked by the boot: the image is 546,472, RAM unchanged.

`app/fm1.toml` sets `ram_layout = "packed"`: RAM code, `.data`/`.bss` and the pool share one
budget. fm1-base's default map gives the pool a fixed 336 KB, which h1 overflows. `app/app.h`
also cuts fm1-base's own canvas to a 48-row strip (23 KB, down from 69 KB), since h1 draws with
its own framebuffer and the platform only needs the strip for its update and safe-mode text.

What h1 puts in the pool, about 321 KB:

| Buffer | KB |
|---|---|
| Framebuffer and the copy of what the panel shows | 115 |
| String delay lines (8 strings, 2 each) | 66 |
| Echo | 64 |
| Reverb | 48 |
| Two RGB565 bands for the panel | 19 |
| LAVA's field and INK's scroll history | 7 |

These are link-time numbers. Stack depth has not been measured on hardware. Frame and audio time
can be: send MIDI CC 119 to the FM-1 while a screen reader is listening (`base/tools/fm1_remote.py
listen`) and it says `PERF. FPS n. DRAW avg MAX max. SEND avg MAX max. AUDIO avg MAX max. KB n RECTS n.
STACK main interrupt`: the times in milliseconds a frame, the audio as a percentage of each block, the
kilobytes and rectangles sent to the panel a frame, all since it was last asked, and the bytes of each
stack never used since the start. A build with the second core (the default) adds `CORES 2 n` or `CORES 1 why`. If RAM gets tight again, the first things to shrink are the string lines and the reverb
(16-bit samples halve both).

## What the FM-1 does not forgive

A computer shrugs at things that stop the FM-1's CPU, and a start that stops twice in a row is safe
mode. The first h1 did exactly that: it read its saved state's magic as a word straight out of a byte
buffer, the buffer sat at an odd address, and from the first save on it never started again. The rules
that came out of it:

- Bytes from outside (a saved state) are copied out a byte at a time before anything reads them.
  `h1_state_load` takes a blob at any address, and clamps every value it keeps.
- Nothing is read or written a word at a time through a byte pointer. A byte array sits wherever the
  linker has room, odd addresses included: what is cleared or compared by words (the framebuffer) is
  declared as words. `tools/build_host.sh` makes a cast that raises alignment an error; a cast through
  `void *` hides from it, so there are none.
- A number that came from a float is masked or clamped before it indexes anything (`tsin`, the string
  and echo lines), and a loop that runs on a float has a bound.
- A counter that runs for as long as the unit is on stays a whole number and is never turned into a
  float: a float keeps 24 bits, so the fraction is gone after a few minutes. ECHO's read position did
  that until 0.3.0 and the echo went grainy the longer the unit was on (`tests/echo.c`).
- A rectangle sent to the panel is at most 20 rows: the device converts it in a buffer that size.
- After a start that failed, `app_init` leaves the saved state alone and comes up as new, so one bad
  start cannot become two.
- `tests/fuzz.c` holds all of this to account: any saved state from an odd address, any panel input
  on every instrument, and the sound on a second thread, under `-fsanitize=address,undefined`.
- `app/fm1.toml` keeps the crash history in flash (`base/tools/fm1_remote.py crashes`), and the stacks
  are painted at every start so the PERF readout can say how much of each was never used.

## Building

- `tools/build_host.sh` then `build/h1host OUTDIR script...` for images and WAVs.
- `tools/build_rfm1.sh [VERSION]` for `dist/doodle.rfm1` (clang with the wasm32 target and wasm-ld). Run it in the
  [FM-1 browser simulator](https://github.com/jakehandy/fm1-browser-simulator): open the page and drop the file
  on it.
- `./build.sh` builds the device package: fm1-base's `tools/build.py` with `app/` as the app.
- `sh tests/run_tests.sh` runs the device app in fm1-base's host simulator.
- `sh tests/run_fuzz.sh [SEEDS]` runs the crash hunt.
