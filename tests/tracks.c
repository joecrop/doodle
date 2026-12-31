/* The step pattern and the loop together, and TRACKS: a take stays where it was played, and is moved or repeated after.
 * Built and run by tests/run_tests.sh. */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 256);
        frames += 256;
        if (frames / 750u != (frames - 256) / 750u)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(20); h1_button(b, 0); go(20); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); }

static uint32_t loop_ticks(void)
{
    uint32_t n;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    return (uint32_t)p[8] | (uint32_t)p[9] << 8;
}
/* the tick of the note-on of MIDI note nt (-1: none), and how many note-ons there are */
static int on_at(int nt, int *count)
{
    uint32_t n, i, ne;
    int at = -1, c = 0;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++) {
        const uint8_t *e = p + 12 + i * 8;
        if (e[3] & 1) {
            c++;
            if (e[2] == nt)
                at = (int)((uint32_t)e[0] | (uint32_t)e[1] << 8);
        }
    }
    if (count) *count = c;
    return at;
}
static int count_of(int nt)
{
    int c = 0;
    uint32_t n, i, ne;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++)
        if ((p[12 + i * 8 + 3] & 1) && p[12 + i * 8 + 2] == nt)
            c++;
    return c;
}
static int ordered(void)
{
    uint32_t n, i, ne;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 1; i < ne; i++)
        if ((p[12 + i * 8] | p[13 + i * 8] << 8) < (p[4 + i * 8] | p[5 + i * 8] << 8))
            return 0;
    return 1;
}
static int playing(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_state == LOOP_PLAY;
}
static void clear(void)
{
    h1_button(H1_BTN_REC, 1);
    go(3500);
    h1_button(H1_BTN_REC, 0);
    go(50);
    tap(H1_BTN_REC);
    go(300);
}


#define NT(k) (53 + (k))
#define BAR 2000                                 /* ms: a bar of 4/4 at 120 */
static const int W[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static uint32_t t0;
static void upto(double bar) { double w = (bar - 1) * BAR - (frames - t0) / 44.1; if (w > 0) go((int)(w + 0.5)); }
/* where note nt starts, in bars from 1, in order; how many */
static int bars_of(int nt, f32 *to)
{
    uint32_t n, i, ne; int c = 0;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++) {
        const uint8_t *e = p + 12 + i * 8;
        if ((e[3] & 1) && e[2] == nt && c < 16) to[c++] = 1.0f + (f32)(e[0] | e[1] << 8) / 384.0f;
    }
    return c;
}
static int at_bars(int nt, int n, const f32 *want)
{
    f32 got[16]; int c = bars_of(nt, got), i, ok = c == n;
    for (i = 0; ok && i < n; i++) ok = absf(got[i] - want[i]) < 0.03f;
    if (!ok) { printf("  note %d at", nt); for (i = 0; i < c; i++) printf(" %.2f", (double)got[i]); printf("\n"); }
    return ok;
}
#define AT(nt, ...) at_bars(nt, (int)(sizeof((f32[]){__VA_ARGS__}) / sizeof(f32)), (f32[]){__VA_ARGS__})
/* every note-on has its end after it, going round */
static int paired(void)
{
    uint32_t n, i, j, ne; const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++) {
        const uint8_t *e = p + 12 + i * 8, *o = 0;
        for (j = 1; j < ne && !o; j++) { const uint8_t *x = p + 12 + ((i + j) % ne) * 8; if (x[2] == e[2] && x[5] == e[5]) o = x; }
        if (!o || (o[3] & 1) == (e[3] & 1)) return 0;
    }
    return ordered();
}
static void hold(int b, int msec) { h1_button(b, 1); go(msec); h1_button(b, 0); go(20); }
static void base(void)                           /* an 8-bar loop with one note, stopped */
{
    clear(); clear(); st.seq[1] = 3; tap(H1_BTN_REC); note(0, 100); go(16200); if (playing()) tap(H1_BTN_PLAY); go(200);
}
static void start(void) { h1_button(H1_BTN_PLAY, 1); t0 = frames; go(20); h1_button(H1_BTN_PLAY, 0); }
static void view(void) { hold(H1_BTN_PLAY, 800); }        /* (stopped or not: the view stays) */
static void turn(int lay, int enc, int d) { int i; h1_key(W[lay], 1); go(500); for (i = 0; i < (d < 0 ? -d : d); i++) { h1_encoder(enc, d < 0 ? -1 : 1); go(120); } h1_key(W[lay], 0); go(60); }
static const char *says(int lay, int enc) { static char b[24]; const char *nm, *tx; int lo, hi; h1_key(W[lay], 1); go(500); h1_control(enc, &lo, &hi, &nm, &tx); snprintf(b, sizeof b, "%s", tx); h1_key(W[lay], 0); go(60); return b; }

int main(void)
{
    SeqInfo si; f32 g[16]; int i, n;
    static uint8_t blob[H1_LOOP_MAX + H1_SONG_MAX]; uint32_t ln, sn;
    h1_init(44100); go(300);
    st.seq[6] = 1; st.seq[3] = 0; st.seq[2] = 0; st.seq[5] = CLICK_OFF; st.glo[0] = 120; st.octave = 0; st.keys[1] = 0;

    /* ---- takes over 8 bars: each where it was played, once ---- */
    base(); st.seq[1] = BARS_FREE; start(); upto(4.8); tap(H1_BTN_REC); upto(5.25); note(5, 100); upto(6.25); note(6, 100); upto(6.95); tap(H1_BTN_REC); go(300);
    CHECK(AT(NT(5), 5.25f) && AT(NT(6), 6.25f), "2 bars at bar 5: there, once");
    CHECK(!strcmp(h1_toast_now(), "BARS 5-6 ONCE"), "and the screen says so");
    CHECK(lay_place.l[1].at == 4 && lay_len[1] == 768 && lay_place.l[1].every == LAY_ONCE, "its place kept");
    base(); st.seq[1] = BARS_FREE; start(); upto(4.8); tap(H1_BTN_REC); for (i = 0; i < 3; i++) { upto(5.25 + i); note(5 + i, 100); } upto(7.9); tap(H1_BTN_REC); go(300);
    CHECK(AT(NT(5), 5.25f) && AT(NT(6), 6.25f) && AT(NT(7), 7.25f) && lay_len[1] == 1152, "3 bars stay 3 bars");
    base(); st.seq[1] = 1; start(); upto(4.0); tap(H1_BTN_REC); upto(5.25); note(5, 100); upto(6.25); note(6, 100); upto(7.1); eng_seq_info(&si);
    CHECK(AT(NT(5), 5.25f) && AT(NT(6), 6.25f) && si.loop_state == LOOP_PLAY, "BARS 2, REC a bar early: 2 bars from the first note");
    base(); st.seq[1] = BARS_FREE; start(); upto(7.8); tap(H1_BTN_REC); upto(8.25); note(5, 100); upto(9.25); note(6, 100); upto(9.95); tap(H1_BTN_REC); go(300);
    CHECK(AT(NT(5), 8.25f) && AT(NT(6), 1.25f) && loop_ticks() == 8 * 384, "over the loop's end: round it, the loop still 8 bars");

    clear(); clear(); st.seq[1] = 7; tap(H1_BTN_REC); note(0, 100); tap(H1_BTN_REC); go(100); if (playing()) tap(H1_BTN_PLAY); st.seq[1] = BARS_FREE; start(); tap(H1_BTN_REC); upto(2.25); note(5, 100); upto(2.95); tap(H1_BTN_REC); go(300);
    CHECK(loop_ticks() == 128 * 384 && AT(NT(5), 2.25f), "one bar in 128");
    base(); st.seq[1] = BARS_FREE; start(); upto(4.8); tap(H1_BTN_REC); upto(5.25); note(5, 100); upto(6.4); tap(H1_BTN_REC); go(300);
    CHECK(AT(NT(5), 5.25f) && lay_len[1] == 384, "REC 0.4 of a bar late, nothing played in it: 1 bar");
    base(); st.seq[1] = BARS_FREE; start(); upto(4.8); tap(H1_BTN_REC); upto(5.25); note(5, 100); upto(6.1); note(6, 100); upto(6.4); tap(H1_BTN_REC); go(300); upto(7.1);
    CHECK(AT(NT(5), 5.25f) && AT(NT(6), 6.1f) && lay_len[1] == 768, "with a note in it: 2, and the note stays there");

    /* a take, and before the loop has come round another, on past its end: the first is heard again at once, and lets go */
    clear(); clear(); st.seq[1] = 2; tap(H1_BTN_REC); t0 = frames; note(0, 700); go(1000); note(2, 900); upto(3.0); tap(H1_BTN_REC);
    st.seq[1] = BARS_FREE; upto(3.6); tap(H1_BTN_REC); upto(4.05); note(5, 300); note(6, 300); upto(5.2);
    tap(H1_BTN_REC); go(100); eng_seq_info(&si);
    CHECK(si.loop_state == LOOP_PLAY && loop_ticks() == 4 * 384 && si.lat < 0.5f, "a second take over the end, closed in the first bar");
    upto(6.9);
    for (i = n = 0; i < NVOICE; i++) n += voices[i].stage && voices[i].gate;
    CHECK(!n, "no note left on"); if (n) printf("  %d left on\n", n);

    /* a take with nothing in it: no save (each write to the flash costs the sound time) */
    base(); st.seq[1] = BARS_FREE; { uint32_t q; h1_loop(&q); h1_song(&q); h1_loop_saved(); } start(); upto(2.0);
    CHECK(!h1_loop_dirty(), "saved");
    tap(H1_BTN_REC); upto(4.0); tap(H1_BTN_REC); go(200); eng_seq_info(&si);
    CHECK(si.loop_state == LOOP_PLAY && !h1_loop_dirty() && loop_ticks() == 8 * 384, "an empty take: nothing to save");
    tap(H1_BTN_REC); upto(8.9); go(1500); tap(H1_BTN_REC); go(200); eng_seq_info(&si);
    CHECK(si.loop_state == LOOP_PLAY && !h1_loop_dirty() && loop_ticks() == 8 * 384, "nor one on past the loop's end");
    tap(H1_BTN_REC); note(5, 100); tap(H1_BTN_REC); go(2500);
    CHECK(h1_loop_dirty(), "one with a note in it: saved");

    /* ---- TRACKS: moved, nudged, repeated, and back ---- */
    base(); st.seq[1] = BARS_FREE; start(); upto(4.8); tap(H1_BTN_REC); upto(5.25); note(5, 100); upto(6.9); h1_key(6, 1); upto(6.98); tap(H1_BTN_REC); h1_key(6, 0); go(300);
    view(); h1_encoder(H1_ENC_SELECT, 1); go(50);
    CHECK(!strcmp(says(1, H1_ENC_K1), "BAR 5") && !strcmp(says(1, H1_ENC_K2), "0") && !strcmp(says(1, H1_ENC_K3), "ONCE"), "TRACKS: BAR 5, 0, ONCE");
    turn(1, H1_ENC_K1, 2); CHECK(AT(NT(5), 7.25f) && AT(NT(6), 8.9f) && paired(), "START: two bars on");
    turn(1, H1_ENC_K1, 9); CHECK(AT(NT(5), 8.25f) && AT(NT(6), 1.9f) && paired(), "no further than the last bar, round the end");
    turn(1, H1_ENC_K1, -7); CHECK(AT(NT(5), 1.25f) && AT(NT(6), 2.9f) && paired(), "and back to the first");
    turn(1, H1_ENC_K2, -1); CHECK(AT(NT(5), 1.1875f) && paired() && !strcmp(says(1, H1_ENC_K2), "-1"), "NUDGE: a sixteenth early");
    turn(1, H1_ENC_K2, 1);
    turn(1, H1_ENC_K3, 1); CHECK(AT(NT(5), 1.25f, 5.25f) && paired() && !strcmp(says(1, H1_ENC_K3), "EVERY 4"), "PLAYS: every 4 bars");
    turn(1, H1_ENC_K3, 1); CHECK(AT(NT(5), 1.25f, 3.25f, 5.25f, 7.25f) && AT(NT(6), 2.9f, 4.9f, 6.9f, 8.9f) && paired() && !strcmp(says(1, H1_ENC_K3), "REPEAT"), "REPEAT: all through the loop");
    turn(1, H1_ENC_K1, 1); CHECK(AT(NT(5), 2.25f, 4.25f, 6.25f, 8.25f) && paired(), "moved while it repeats");
    { uint32_t q; eng_post_place(2, PLACE_NUDGE, 129); eng_post_place(2, PLACE_NUDGE, 127); go(500); CHECK(!h1_loop_dirty(), "being moved: not saved yet"); go(1500); CHECK(h1_loop_dirty(), "left alone: saved");
      h1_loop(&q); h1_song(&q); h1_loop_saved(); CHECK(!h1_loop_dirty(), "once"); }
    { int at = lay_place.l[1].at, k, on = 0, wrong = 0; f32 b;          /* (it is every 2 bars: moved a bar on, into the one that plays) */
      eng_seq_info(&si); if (si.loop_state != LOOP_PLAY) start();
      do { go(5); eng_seq_info(&si); b = si.lat; } while (b < 2.05f || b > 2.12f);
      eng_post_place(2, PLACE_START, 129);
      for (i = 0; i < 1300; i++) { go(5); eng_seq_info(&si); for (k = 0; k < NVOICE; k++) if (voices[k].stage && voices[k].gate && voices[k].lay == 2) { on++; wrong += si.lat > 2.0f && si.lat < 2.85f; } if (si.lat > 5.5f) break; }
      CHECK(on && !wrong, "moved into the bar that plays: heard from the next"); eng_post_place(2, PLACE_START, 127); go(50); CHECK(lay_place.l[1].at == at, "and back"); }
    ln = 0; { const uint8_t *p = (const uint8_t *)h1_loop(&ln); memcpy(blob, p, ln); p = (const uint8_t *)h1_song(&sn); memcpy(blob + ln, p, sn); }
    CHECK(h1_loop_load(blob, ln + sn) == 0 && lay_place.l[1].at == 1 && !lay_place.l[1].every, "saved and loaded"); go(100);
    turn(1, H1_ENC_K3, -2); CHECK(AT(NT(5), 2.25f) && AT(NT(6), 3.9f) && paired(), "and ONCE again, after a load: only what was played");
    h1_encoder(H1_ENC_SELECT, -1); go(30); CHECK(!strcmp(says(1, H1_ENC_K1), "100"), "SELECT back: the mixer, KNOB 1 its volume");
    hold(H1_BTN_PLAY, 800);
    /* one from before places were kept: its repeats are not marked */
    h1_loop_load(blob, ln + sn); go(50);
    { uint32_t k, ne = (uint32_t)blob[6] | (uint32_t)blob[7] << 8; for (k = 0; k < ne; k++) blob[12 + k * 8 + 7] = 0; blob[ln + 3] = '5'; }
    CHECK(h1_loop_load(blob, ln + sn - sizeof lay_place) == 0 && !lay_place.l[1].every && lay_len[1] == 768, "an older record loads"); go(100);
    n = bars_of(NT(5), g); eng_post_place(2, PLACE_EVERY, LAY_ONCE); go(50);
    CHECK(n == 4 && AT(NT(5), 2.25f) && paired(), "and its repeats come off too");

    /* 3 bars in 8 over and over: the last cut at the loop's end */
    base(); st.seq[1] = BARS_FREE; start(); upto(2.8); tap(H1_BTN_REC); upto(3.25); note(5, 100); upto(5.5); note(6, 100); upto(5.95); tap(H1_BTN_REC); go(300);
    eng_post_place(2, PLACE_EVERY, 0); go(50);
    CHECK(AT(NT(5), 3.25f, 6.25f) && AT(NT(6), 2.5f, 5.5f, 8.5f) && paired(), "3 bars repeated in 8: cut at both ends");
    eng_post_place(2, PLACE_EVERY, LAY_ONCE); go(50); CHECK(AT(NT(5), 3.25f) && AT(NT(6), 5.5f) && paired(), "and off again");

    /* ---- the pattern plays on under the loop ---- */
    clear(); clear(); tap(H1_BTN_PLAY); eng_seq_info(&si); if (si.playing || playing()) tap(H1_BTN_PLAY);
    st.seq[1] = BARS_FREE; hold(H1_BTN_SEQ, 700); st.seq[1] = 2; CHECK(st.seq[0] == SEQ_STEP, "STEP");
    tap(H1_BTN_REC); for (i = 0; i < 4; i++) { note(12, 60); go(60); } tap(H1_BTN_REC); go(100);
    start(); eng_seq_info(&si); CHECK(si.playing && si.nsteps == 64, "a 4-bar pattern plays");
    hold(H1_BTN_SEQ, 700); eng_seq_info(&si); CHECK(st.seq[0] == SEQ_LOOP && si.playing && si.nsteps == 64 && st.seq[1] == BARS_FREE, "to LOOP: it plays on, as long as it was, BARS the loop's own");
    CHECK(h1_button_leds() >> H1_BTN_PLAY & 1u, "PLAY lit");
    tap(H1_BTN_REC); eng_seq_info(&si); CHECK(si.playing && si.loop_state == LOOP_ARMED, "REC arms over it");
    upto(3.25); note(5, 900); upto(4.95); tap(H1_BTN_REC); go(200);
    CHECK(AT(NT(5), 3.25f) && loop_ticks() == 4 * 384, "a held note at the pattern's bar 3: a 4-bar loop, the note at bar 3");
    eng_seq_info(&si); CHECK(si.playing && si.loop_state == LOOP_PLAY && absf(si.lat - si.pat) < 0.01f, "both playing, at the same place");
    { f32 worst = 0.0f; st.glo[1] = 60; for (i = 0; i < 300; i++) { f32 d; go(1000); eng_seq_info(&si); d = absf(si.lat - si.pat); d = minf(d, 4.0f - d); worst = maxf(worst, d); } st.glo[1] = 0; printf("  five minutes, swing on: apart by %.2f ticks at most\n", (double)worst * 384.0); CHECK(worst * 384.0f < 1.0f, "and still, five minutes on"); }
    tap(H1_BTN_PLAY); eng_seq_info(&si); CHECK(!si.playing && si.loop_state == LOOP_IDLE, "PLAY stops both");
    start(); go(30); eng_seq_info(&si); CHECK(si.playing && si.loop_state == LOOP_PLAY && absf(si.lat - si.pat) < 0.01f, "and starts both");
    CHECK(eng_step_layers() == 1u && eng_layer_count() == 2, "a layer each");
    view(); h1_encoder(H1_ENC_SELECT, 1); go(200); CHECK(!strcmp(says(0, H1_ENC_K1), "BAR 1"), "TRACKS: the pattern's row has a START too (tests/steps.c)"); h1_encoder(H1_ENC_SELECT, -1); hold(H1_BTN_PLAY, 800);
    h1_key(W[0], 0); go(100);
    /* a short loop under a long pattern: a take longer than the loop is where it was in both */
    hold(H1_BTN_REC, 900); go(100); eng_seq_info(&si); CHECK(si.loop_state == LOOP_EMPTY && si.playing, "the loop's layer cleared, the pattern plays on");
    clear(); go(100); CHECK(!eng_step_layers() && !eng_layer_count(), "CLEAR ALL: the pattern too");

    /* ---- each instrument its own sequence: another's is not shown, heard under the cursor, or deleted ---- */
    eng_seq_info(&si); if (si.playing) tap(H1_BTN_PLAY);
    if (st.seq[0] != SEQ_STEP) hold(H1_BTN_SEQ, 700);
    { uint32_t was, is; uint8_t keep[4]; int other = 0;
    st.seq[1] = 0; h1_control_set(H1_ENC_PRESET, 14); go(1300); tap(H1_BTN_REC); for (i = 0; i < 4; i++) { note(i, 60); go(60); } tap(H1_BTN_REC);
    for (i = 0; i < 4; i++) keep[i] = st.steps[i][0];
    CHECK(keep[0] && keep[3] && eng_step_layers() && !st.layer[__builtin_ctz(eng_step_layers())].open, "MOCHI's sequence: a track once REC is off");
    eng_seq_leds(&was, 1, 0); CHECK(eng_step_own(0) && was, "shown on MOCHI");
    h1_control_set(H1_ENC_PRESET, 3); go(9000);
    eng_seq_leds(&is, 1, 0); CHECK(!eng_step_own(0) && !is, "PIP's is empty");
    tap(H1_BTN_REC);
    for (i = 0; i < 16; i++) { eng_seq_info(&si); if (!si.cursor) break; h1_encoder(H1_ENC_SELECT, -1); go(120); }
    for (i = 0; i < NVOICE; i++) other += voices[i].stage && voices[i].gate;
    CHECK(!si.cursor && !other, "the cursor on MOCHI's steps: not heard");
    note(7, 60); go(60); note(9, 60); go(60); CHECK(eng_step_own(0) && eng_step_own(1) && !eng_step_own(2), "two steps on PIP");
    for (i = 0; i < 2; i++) { h1_encoder(H1_ENC_SELECT, -1); go(120); }
    for (i = 0; i < 4; i++) tap(H1_BTN_EDIT);
    CHECK(!eng_step_own(0) && !eng_step_own(1) && eng_layer_count() == 1, "EDIT: PIP's are gone, and its track");
    tap(H1_BTN_REC); tap(H1_BTN_PLAY);
    for (i = 0; i < 4; i++) other |= st.steps[i][0] != keep[i] || st.steps[i][1];
    CHECK(!other, "MOCHI's are all there");
    for (i = n = 0; i < 20; i++) { int k; go(100); for (k = 0; k < NVOICE; k++) n |= voices[k].stage && voices[k].gate ? PART_INST(voices[k].part) == 14 ? 1 : 2 : 0; }
    CHECK(n == 1, "and play, as MOCHI");
    hold(H1_BTN_REC, 900); CHECK(st.steps[0][0] == keep[0] && !strcmp(h1_toast_now(), "PIP EMPTY"), "hold REC on PIP: MOCHI's stay");
    tap(H1_BTN_PLAY); h1_control_set(H1_ENC_PRESET, 14); go(1300); CHECK(eng_step_own(0) && eng_step_own(3), "back on MOCHI: there to edit");
    hold(H1_BTN_REC, 900); CHECK(!eng_step_layers(), "hold REC there: cleared"); }

    printf("tracks: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
