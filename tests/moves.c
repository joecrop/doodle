/* MOVES: a knob turned in a take is kept with the layer and plays back with it, a layer's volume too.
 * Built and run by tests/run_tests.sh. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static f32 loud;                                 /* the most heard since it was last set to 0 */
static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    int i;
    while (frames < end) {
        h1_render(out, 256);
        for (i = 0; i < 512; i++)
            loud = maxf(loud, absf((f32)out[i] / 8388608.0f));
        frames += 256;
        if (frames / 750u != (frames - 256) / 750u)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(20); h1_button(b, 0); go(20); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); }
static SeqInfo si;
static f32 lat(void) { eng_seq_info(&si); return si.lat; }
static void to(f32 bar) { int n = 0; while (absf(lat() - bar) > 0.02f && n++ < 20000) go(5); }
static int steps(int lay, int lane, int *lo, int *hi, int *first, int *last)   /* how many, their values and ticks */
{
    int i = 0, t, v, f, n = 0;
    *lo = 101; *hi = -1; *first = *last = -1;
    while ((i = eng_move_next(i, lay, lane, &t, &v, &f)) != 0) {
        if (!n++) *first = t;
        *last = t;
        *lo = imin(*lo, v);
        *hi = imax(*hi, v);
    }
    return n;
}
static int len_ticks(void) { uint32_t n; const uint8_t *p = h1_loop(&n); return p[8] | p[9] << 8; }
static void sweep(int enc, int from, int to_v, int msec)
{
    int i;
    for (i = 0; i <= 20; i++) { h1_control_set(enc, from + (to_v - from) * i / 20); go(msec / 20); }
}
static void inst(int i) { h1_control_set(H1_ENC_PRESET, i); go(1300); }
static const int WK[8] = {0, 2, 4, 6, 7, 9, 11, 12};
static void hold_lay(int l, int on)              /* PLAY and a layer's key: the mixer, on it */
{
    if (on) { h1_button(H1_BTN_PLAY, 1); go(300); h1_key(WK[l - 1], 1); go(60); }
    else { h1_key(WK[l - 1], 0); go(30); h1_button(H1_BTN_PLAY, 0); go(60); }
}

static const char *name_of(int enc)
{
    const char *nm = "", *tx = "";
    int lo, hi;
    h1_control(enc, &lo, &hi, &nm, &tx);
    return nm;
}
static const char *says(int enc)                 /* what a knob shows now */
{
    const char *nm = "", *tx = "";
    int lo, hi;
    h1_control(enc, &lo, &hi, &nm, &tx);
    return tx;
}

int main(void)
{
    int lo, hi, a, b, n, i, keep, vals[8];
    h1_init(44100);
    go(300);
    CHECK(st.seq[6], "LAYERS are on");
    st.seq[3] = 0; st.seq[1] = 2;                /* no SNAP, 4 bars (at 120: 8 s) */

    /* ---- a knob turned with the notes: the take's own layer's */
    inst(14);
    h1_control_set(H1_ENC_K1, 20);
    tap(H1_BTN_REC); note(0, 200);
    to(1.0f); sweep(H1_ENC_K1, 20, 80, 2000);
    note(4, 200); to(0.2f); go(200);
    eng_seq_info(&si);
    CHECK(si.loop_state == LOOP_PLAY && eng_layer_count() == 1 && eng_moves(1) == 1, "one layer, with its first knob's movement");
    n = steps(1, 0, &lo, &hi, &a, &b);
    CHECK(n > 10 && n < 60 && lo == 20 && hi == 80 && a == 0 && b > 384 && b < 800, "from where it stood, at the start, to where it went");
    h1_control_set(H1_ENC_K1, 50); go(50);       /* (the live knob is another thing) */
    to(0.6f); vals[0] = mv_now[0][0] - 1;
    to(1.5f); vals[1] = mv_now[0][0] - 1;
    to(3.0f); vals[2] = mv_now[0][0] - 1;
    to(0.3f); vals[3] = mv_now[0][0] - 1;
    CHECK(vals[0] == 20 && vals[1] > 30 && vals[1] < 72 && vals[2] == 80 && vals[3] == 20, "it plays back, every time round");

    /* ---- volume, on a layer that is there: no new layer, the loop as long as it was, however long it takes */
    st.seq[1] = BARS_FREE;
    st.layer[0].rsv[0] = 20;                     /* (at 80) */
    to(0.1f); tap(H1_BTN_REC); hold_lay(1, 1);
    to(1.0f); sweep(H1_ENC_K1, 80, 0, 3500);
    hold_lay(1, 0); to(0.5f); to(2.0f);
    tap(H1_BTN_REC); go(100);
    eng_seq_info(&si);
    n = steps(1, MV_VOL, &lo, &hi, &a, &b);
    CHECK(si.loop_state == LOOP_PLAY && eng_layer_count() == 1 && len_ticks() == 4 * 384, "a fade over the loop: no layer more, and no longer");
    CHECK(n > 10 && lo == 0 && hi == 80 && a == 0 && eng_moves(1) == (1 | 1 << MV_VOL), "from the level it was at, to nothing");
    CHECK(h1_loop_dirty(), "and it is saved");
    to(0.5f); vals[0] = mv_now[0][MV_VOL] - 1; to(3.5f); vals[1] = mv_now[0][MV_VOL] - 1;
    CHECK(vals[0] == 80 && vals[1] == 0, "the level moves");
    hold_lay(1, 1); h1_control_set(H1_ENC_K1, 50); hold_lay(1, 0);
    CHECK(st.layer[0].rsv[0] == 50 && steps(1, MV_VOL, &lo, &hi, &a, &b) == n, "VOLUME with no take: over the whole of it");

    /* ---- MOVES off, and on */
    h1_button(H1_BTN_PLAY, 1); go(300); h1_encoder(H1_ENC_SELECT, 1); go(30); h1_key(WK[0], 1); go(60);
    h1_control_set(H1_ENC_K4, 0); go(50);
    CHECK(MOVES_OFF(0), "KNOB 4 on TRACKS: MOVES off");
    to(3.5f); CHECK(mv_now[0][0] == 21 && mv_now[0][MV_VOL] == 81, "off: each stays where it started");
    h1_control_set(H1_ENC_K4, 1); go(50);
    CHECK(!MOVES_OFF(0) && mv_now[0][0] == 81 && mv_now[0][MV_VOL] == 1, "on: at once where it should be");
    h1_encoder(H1_ENC_SELECT, -1); go(30); h1_key(WK[0], 0); go(30); h1_button(H1_BTN_PLAY, 0); go(60);

    /* ---- a knob before the first note, over an older layer of the same instrument: the new layer's */
    keep = steps(1, 0, &lo, &hi, &a, &b);
    h1_control_set(H1_ENC_K1, 10); go(50);
    to(0.1f); tap(H1_BTN_REC); to(0.3f); sweep(H1_ENC_K1, 10, 40, 600);
    CHECK(mv_now[0][0] - 1 >= 38, "heard on the older one while there is no other");
    to(1.05f); note(7, 200); sweep(H1_ENC_K1, 40, 60, 600); to(1.98f); tap(H1_BTN_REC); go(900);
    eng_seq_info(&si);
    CHECK(eng_layer_count() == 2 && steps(1, 0, &lo, &hi, &a, &b) == keep && lo == 20 && hi == 80, "a note came: the older layer's as it was");
    n = steps(2, 0, &lo, &hi, &a, &b);
    CHECK(n > 3 && lo == 40 && hi == 60 && a == 384 && b < 768 && lay_place.l[1].at == 1, "the new one's from its first bar on");

    /* ---- moved and repeated with its layer; the volume's is the loop's */
    eng_post_place(2, PLACE_EVERY, 1); go(100);
    CHECK(steps(2, 0, &lo, &hi, &a, &b) == 4 * n && a == 0, "PLAYS: the knob comes round with it");
    eng_post_place(2, PLACE_EVERY, LAY_ONCE); eng_post_place(2, PLACE_START, 129); go(100);
    CHECK(steps(2, 0, &lo, &hi, &a, &b) == n && a == 768, "START: it goes along");
    keep = steps(1, MV_VOL, &lo, &hi, &a, &b); i = b;
    eng_post_place(1, PLACE_NUDGE, 130); eng_post_place(1, PLACE_NUDGE, 126); go(100);
    CHECK(steps(1, MV_VOL, &lo, &hi, &a, &b) == keep && b == i, "a layer moved: its fade stays where it is in the loop");

    /* ---- a knob alone, on the newest layer: over the whole loop, as it was played, and over what it had */
    to(0.02f); tap(H1_BTN_REC); to(0.1f); sweep(H1_ENC_K2, 0, 100, 6500); tap(H1_BTN_REC); go(100);
    n = steps(2, 1, &lo, &hi, &a, &b);
    CHECK(eng_layer_count() == 2 && n > 15 && hi == 100 && b > 1000, "a sweep of the whole loop on a layer that is a bar long");
    eng_post_place(2, PLACE_EVERY, 1); go(100);
    CHECK(steps(2, 1, &lo, &hi, &a, &b) == n, "PLAYS leaves that one be");
    to(1.0f); tap(H1_BTN_REC); sweep(H1_ENC_K2, 50, 50, 100); sweep(H1_ENC_K2, 51, 55, 1500); tap(H1_BTN_REC); go(100);
    for (i = a = 0; (i = eng_move_next(i, 2, 1, &lo, &hi, &b)) != 0;)
        a += lo > 420 && lo < 680 && (hi < 50 || hi > 55);
    CHECK(!a && steps(2, 1, &lo, &hi, &a, &b) > 8 && hi == 100, "turned again over a part of it: that part is new, the rest stays");

    /* ---- saved, and there again */
    {
        static uint8_t lb[H1_LOOP_MAX + H1_SONG_MAX];
        uint32_t ln, sn;
        const void *p = h1_loop(&ln);
        int c[3], d[3];
        memcpy(lb, p, ln);
        p = h1_song(&sn); memcpy(lb + ln, p, sn);
        c[0] = steps(1, 0, &lo, &hi, &a, &b); c[1] = steps(1, MV_VOL, &lo, &hi, &a, &b); c[2] = steps(2, 1, &lo, &hi, &a, &b);
        tap(H1_BTN_PLAY); go(200);
        CHECK(h1_loop_load(lb, ln + sn) == 0, "loads");
        d[0] = steps(1, 0, &lo, &hi, &a, &b); d[1] = steps(1, MV_VOL, &lo, &hi, &a, &b); d[2] = steps(2, 1, &lo, &hi, &a, &b);
        CHECK(!memcmp(c, d, sizeof c) && st.layer[0].rsv[0] == 50, "every movement is there after a power-off");
        tap(H1_BTN_PLAY); go(100);
        CHECK(mv_now[0][MV_VOL] == 81, "and stands right from the first beat");
    }

    /* ---- the MOVES screen: a tap shows a layer; its key held, KNOB 1 picks, EDIT twice clears */
    {
        int notes = eng_loop_used(), m1 = eng_moves(1), m2 = eng_moves(2), q, mute = st.layer[1].rsv[1], c0, cv;
        c0 = steps(1, 0, &lo, &hi, &a, &b); cv = steps(1, MV_VOL, &lo, &hi, &a, &b);
        h1_button(H1_BTN_PLAY, 1); go(300); h1_encoder(H1_ENC_SELECT, 1); go(30); h1_encoder(H1_ENC_SELECT, 1); go(60);
        CHECK(m1 == (1 | 1 << MV_VOL) && m2 == 3, "one with a knob and a fade, one with two knobs");
        h1_key(WK[1], 1); go(60); h1_key(WK[1], 0); go(60);
        CHECK(st.layer[1].rsv[1] == mute, "a tap there does not mute");
        h1_key(WK[1], 1); go(60);
        h1_encoder(H1_ENC_K1, 1); go(30); CHECK(!strcmp(says(H1_ENC_K1), insts[PART_INST(st.layer[1].part)]->knob[1]), "KNOB 1: its next one that moves");
        h1_encoder(H1_ENC_K1, 1); go(30); CHECK(!strcmp(says(H1_ENC_K1), "ALL"), "and after the last, ALL");
        h1_encoder(H1_ENC_K1, 1); go(30); CHECK(!strcmp(says(H1_ENC_K1), "ALL"), "no further");
        h1_encoder(H1_ENC_K1, -1); go(30);
        tap(H1_BTN_EDIT); CHECK(eng_moves(2) == m2, "EDIT asks first");
        h1_encoder(H1_ENC_K1, -1); go(30); h1_encoder(H1_ENC_K1, 1); go(30);
        tap(H1_BTN_EDIT); CHECK(eng_moves(2) == m2, "a turn in between was a no: it asks again");
        tap(H1_BTN_EDIT); go(50);
        CHECK(eng_moves(2) == 1 && !mv_now[1][1] && eng_moves(1) == m1, "EDIT again: that one's gone, and no other");
        CHECK(!strcmp(says(H1_ENC_K1), insts[PART_INST(st.layer[1].part)]->knob[0]), "what is left is picked");
        h1_key(WK[1], 0); go(30); h1_key(WK[0], 1); go(60);
        h1_encoder(H1_ENC_K1, 1); go(30); CHECK(!strcmp(says(H1_ENC_K1), "VOLUME"), "the first layer's fade");
        q = eng_loop_used(); i = (100 - st.layer[0].rsv[0]);
        tap(H1_BTN_EDIT); tap(H1_BTN_EDIT); go(50);
        CHECK(eng_moves(1) == 1 && eng_loop_used() == q - cv && steps(1, 0, &lo, &hi, &a, &b) == c0, "cleared, the knob's stays");
        CHECK(100 - st.layer[0].rsv[0] == (i * 80 + 50) / 100 && !mv_now[0][MV_VOL], "its level is the one the fade began at, not full");
        h1_key(WK[0], 0); go(30); tap(H1_BTN_REC); go(50); eng_seq_info(&si); n = si.loop_state;
        tap(H1_BTN_EDIT); tap(H1_BTN_EDIT); go(50); CHECK(n == LOOP_DUB && eng_moves(1) == 1, "not while a take records");
        tap(H1_BTN_REC); go(50); q = eng_loop_used(); h1_key(WK[0], 1); go(60);
        h1_encoder(H1_ENC_K4, -1); go(50); CHECK(MOVES_OFF(0), "KNOB 4: MOVES off here too"); h1_encoder(H1_ENC_K4, 1); go(50); CHECK(!MOVES_OFF(0), "and on");
        CHECK(!songp.on && eng_layer_count() == 2 && notes > q, "EDIT did not touch SONG, nor any layer");
        h1_key(WK[0], 0); go(60);

        /* no key held: the four knobs are the layer's own sound */
        {
            uint8_t live[4], other[4], *own = st.layer[0].knob;
            int nl, was, f0, l0;
            memcpy(live, KNOBS_NOW(st.inst), 4); memcpy(other, st.layer[1].knob, 4);
            CHECK(!strcmp(name_of(H1_ENC_K1 + 3), insts[PART_INST(st.layer[0].part)]->knob[3]), "no key: the knobs have the instrument's names");
            was = own[3]; h1_loop_dirty();
            h1_control_set(H1_ENC_K1 + 3, 90); go(200);
            CHECK(own[3] == 90 && was != 90 && !strcmp(says(H1_ENC_K1 + 3), "90"), "a still one is set");
            CHECK(!memcmp(live, KNOBS_NOW(st.inst), 4) && !memcmp(other, st.layer[1].knob, 4), "what is in hand and the other layers stay as they are");
            CHECK(eng_moves(1) == 1, "and it is no movement");
            tap(H1_BTN_EDIT); tap(H1_BTN_EDIT); go(50); CHECK(eng_moves(1) == 1, "EDIT is on the one last turned: nothing there to clear");
            nl = steps(1, 0, &lo, &hi, &f0, &l0); i = lo; n = hi;
            was = atoi(says(H1_ENC_K1));
            h1_control_set(H1_ENC_K1, was + 10); go(60);
            CHECK(steps(1, 0, &lo, &hi, &a, &b) == nl && lo == i + 10 && hi == n + 10 && a == f0 && b == l0, "one that moves goes up whole, in its shape");
            h1_encoder(H1_ENC_K1, 1); h1_encoder(H1_ENC_K1, 1); go(60); steps(1, 0, &lo, &hi, &a, &b);
            CHECK(hi - lo == n - i && lo >= i + 12, "two clicks at once are two");
            h1_control_set(H1_ENC_K1, 100); go(60); steps(1, 0, &lo, &hi, &a, &b);
            CHECK(hi == 100 && lo == 100 - (n - i), "as far as its highest goes");
            h1_control_set(H1_ENC_K1, 0); go(60); steps(1, 0, &lo, &hi, &a, &b);
            CHECK(lo == 0 && hi == n - i, "and its lowest");
            CHECK(h1_loop_dirty(), "and it is saved");
            to(0.5f); CHECK(mv_now[0][0] - 1 <= hi, "heard as it is now");
            CHECK(eng_layer_count() == 2 && steps(2, 0, &lo, &hi, &a, &b) > 0 && !songp.on, "no layer more, and the other's movement as it was");
            tap(H1_BTN_REC); go(50); h1_control_set(H1_ENC_K1 + 3, 20); h1_control_set(H1_ENC_K1, 60); go(50);
            CHECK(own[3] == 90 && steps(1, 0, &lo, &hi, &a, &b) == nl && lo == 0, "not while a take records");
            tap(H1_BTN_REC); go(50);
            h1_encoder(H1_ENC_K1, 1); go(30); tap(H1_BTN_EDIT); CHECK(eng_moves(1) == 1, "EDIT asks"); tap(H1_BTN_EDIT); go(50);
            CHECK(!eng_moves(1), "and clears the one last turned");
            h1_control_set(H1_ENC_K1, 33); go(30); CHECK(own[0] == 33, "a still one now");
        }
        h1_encoder(H1_ENC_SELECT, -1); go(30); h1_encoder(H1_ENC_SELECT, -1); go(30); h1_button(H1_BTN_PLAY, 0); go(60);
    }

    /* ---- a layer cleared takes its movements along */
    eng_post(EV_CLEAR_LAY, 1); go(50);
    CHECK(!eng_moves(1) && !mv_now[0][0] && !mv_now[0][MV_VOL] && eng_moves(2), "a layer cleared");
    eng_post(EV_CLEAR, 0); go(50);
    eng_seq_info(&si);
    CHECK(!eng_moves(2) && !h1_loop_quiet() == 0 && si.loop_state == LOOP_EMPTY, "and all of it");

    /* ---- nothing to keep it for: a knob alone where the instrument has no layer; or LAYERS off */
    st.seq[1] = 1; inst(3); tap(H1_BTN_REC); note(0, 200); to(1.9f); go(500); inst(4);
    i = h1_loop_room();
    tap(H1_BTN_REC); sweep(H1_ENC_K1, 0, 90, 700); tap(H1_BTN_REC); go(100);
    eng_seq_info(&si);
    CHECK(h1_loop_room() == i && eng_layer_count() == 1 && si.loop_state == LOOP_PLAY, "BONK has nothing here: nothing is kept");
    st.seq[6] = 0; go(50); tap(H1_BTN_REC); sweep(H1_ENC_K1, 0, 90, 700); tap(H1_BTN_REC); go(100);
    CHECK(h1_loop_room() == i, "LAYERS off: no movement");
    st.seq[6] = 1; go(50);

    /* ---- a fade is heard: the layer at nothing is silent */
    eng_post(EV_CLEAR, 0); go(1500); st.seq[1] = 1; inst(7);
    tap(H1_BTN_REC); h1_key(0, 1); to(1.9f); h1_key(0, 0); go(700);
    loud = 0; go(500); vals[0] = loud > 0.02f;
    to(0.1f); tap(H1_BTN_REC); hold_lay(1, 1); sweep(H1_ENC_K1, 99, 0, 300); hold_lay(1, 0); tap(H1_BTN_REC);
    to(1.2f); loud = 0; go(400);
    CHECK(vals[0] && loud < 0.02f, "faded out: silent");
    to(0.12f); loud = 0; go(150); CHECK(loud > 0.02f, "and back as the loop comes round");

    /* ---- the loop full: nothing breaks */
    eng_post(EV_CLEAR, 0); go(200); st.seq[1] = 3; inst(14); tap(H1_BTN_REC); note(0, 100);
    for (i = 0; i < 400; i++) { h1_control_set(H1_ENC_K1 + (i & 3), (i * 37) % 101); go(40); }
    go(3000); CHECK(h1_loop_room() >= 0 && eng_loop_used() <= NLEV && eng_moves(1) == 15, "four knobs without a pause");
    printf("  four knobs turned for 8 bars: %d events of %d\n", eng_loop_used(), NLEV);
    printf("moves: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
