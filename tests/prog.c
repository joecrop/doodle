/* CHORDS' PROG (core/chords.c), on the core alone. Run by tests/run_tests.sh.
 *
 *   FREE     by hand, as ever; any other: one tap starts it, and it goes on by one every bar, no key down
 *   a key    jumps there, and it goes on from that chord; D# C# on and back; F# changes the one that sounds
 *   PLAY     stops it, and so do HUSH, FREE, ARP held and, on a plain instrument, PRESETS; nothing is left sounding
 *   B-SIDE   it goes on under any other instrument, whose keys are notes, LAYERS on or off: on the bar lines, no chord
 *            missing or doubled, OCT the hand's alone; PLAY from there stops it, PLAY in B-SIDE starts it at the first chord
 *   two      PROGs: B-SIDE's own, and one for all the others, on FREE until it is turned there
 *   a take   of it is the loop's from where it closes; one played over it has only what was played
 *   ARP held opens the river on every instrument, and B-SIDE's records again; STRUM is on the ARP page while that is off
 *   saved    PROG and STRUM; a SET of 0.8.0's that was a song is that song; a note of MOCHI's GRAND is its STAGE's */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
#define PC(a, b, c, d) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d))
static const uint32_t AX[4] = {PC(0, 4, 7, 11), PC(7, 11, 2, 5), PC(9, 0, 4, 7), PC(5, 9, 0, 4)};      /* I V vi IV, in C */
static void go(int msec)
{
    static int32_t out[128];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u)
            h1_frame(ms += 17);
    }
}
static void hold(int b, int t) { h1_button(b, 1); go(t); h1_button(b, 0); go(40); }
static void key(int k) { h1_key(k, 1); go(60); h1_key(k, 0); go(40); }
/* the chord's notes held, band: B-SIDE's (on KEYS), else the instrument's own; and their pitch classes */
static int held(int band, uint32_t *m)
{
    int i, n = 0;
    *m = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].seq != SEQ_BAND && (voices[i].from != 0) == band) {
            n++;
            *m |= 1u << voices[i].note % 12;
        }
    return n;
}
static int is(int band, uint32_t want) { uint32_t m; return held(band, &m) == 4 && m == want; }
static int none(void) { int i, n = 0; for (i = 0; i < NVOICE; i++) n += voices[i].stage && voices[i].gate; return !n; }
static int lowest(int band) { int i, n = 128; for (i = 0; i < NVOICE; i++) if (voices[i].stage && voices[i].gate && voices[i].seq != SEQ_BAND && (voices[i].from != 0) == band) n = imin(n, voices[i].note); return n; }
static void inst(int i) { h1_encoder(H1_ENC_PRESET, i - st.inst); go(150); }
static void prog(int i) { chords_turn(2, i); }
static void fresh(int i)
{
    int k;
    h1_init(44100);
    for (k = 0; k < 9000 && eng_vcap() < 8; k++) eng_load(0);       /* (all the voices) */
    go(50);
    st.glo[0] = 240;                             /* a bar a second */
    inst(i);
}
static void middle(void) { while (absf(eng_bar() - 2.0f) > 0.06f) go(4); }

static void plain(void)
{
    uint32_t m;
    int i, ok = 1;
    fresh(0);
    hold(H1_BTN_ARP, 700);
    key(7);
    CHECK(none() && !chords_running(), "FREE: a tap is a tap");
    prog(2);
    key(7);
    CHECK(chords_running() && is(0, AX[0]), "PROG: a tap, and the chord stays");
    CHECK(h1_button_leds() >> H1_BTN_PLAY & 1u, "PLAY is lit");
    go(500);
    for (i = 1; i < 9; i++) {
        static const uint8_t K[4] = {7, 14, 16, 12};
        go(1000);
        ok &= is(0, AX[i & 3]) && (h1_key_leds() >> K[i & 3] & 1u);
    }
    CHECK(ok, "on by one every bar, round and round, its key lit");
    key(16);
    CHECK(is(0, AX[2]), "another key: there at once");
    go(1000);
    CHECK(is(0, AX[3]), "and on from there");
    key(10);
    CHECK(is(0, AX[0]), "D#: the next, now");
    key(8);
    CHECK(is(0, AX[3]), "C#: back");
    key(7); key(13);
    CHECK(is(0, PC(0, 3, 7, 10)), "F#: the one that sounds");
    go(1000);
    CHECK(is(0, AX[1]), "and the next is as it was");
    chords_turn(3, 2);
    go(1000);
    CHECK(is(0, PC(9, 0, 4, 7)), "SET turned: the same place in the order, its chords");
    go(1000);
    CHECK(is(0, PC(5, 9, 0, 4)), "and on");
    chords_turn(3, 0);
    hold(H1_BTN_PLAY, 40);
    CHECK(none() && !chords_running() && !(h1_button_leds() >> H1_BTN_PLAY & 1u), "PLAY stops it, and starts nothing");
    go(1500);
    CHECK(none(), "for good");
    for (i = 0; i < 5; i++) {
        key(7); go(300);
        CHECK(is(0, AX[0]), "started again");
        if (i == 0) hold(H1_BTN_HOME, 800);
        if (i == 1) { prog(0); go(60); prog(2); }
        if (i == 2) { hold(H1_BTN_ARP, 700); CHECK(!chords_on(), "ARP held: off"); }
        if (i == 3) inst(1);
        if (i == 4) { h1_midi(0xB0, 123, 0); go(60); }
        CHECK(none() && !chords_running(), "HUSH, FREE, ARP held, PRESETS, all notes off: each stops it");
        if (i == 2) hold(H1_BTN_ARP, 700);
        if (i == 3) inst(0);
    }
    st.keys[3] = 1;                              /* HOLD on: the same */
    key(7); go(1000);
    CHECK(is(0, AX[1]), "with HOLD on too");
    hold(H1_BTN_PLAY, 40);
    CHECK(none(), "and PLAY leaves nothing");
    st.keys[3] = 0;
    prog(1);
    key(7); go(1000); held(0, &m);
    CHECK(held(0, &m) == 4 && m != AX[0], "OWN on a set without an order: on to what goes well");
    chords_turn(3, 10);                          /* CIRCLE: 1 4 7 .. */
    key(7); go(1000);
    CHECK(is(0, AX[3]), "OWN: the set's order");
    hold(H1_BTN_PLAY, 40);
    chords_turn(3, 0);
    prog(2);
    st.ip[0].arp[0] = 1;                         /* the ARP on */
    key(7); go(400);
    held(0, &m);
    CHECK(chords_running() && m && !(m & ~AX[0]), "the ARP plays them");
    hold(H1_BTN_PLAY, 40);
    go(200);
    CHECK(none(), "and stops with it");
    st.ip[0].arp[0] = 0;
    eng_post(EV_REC, 0); go(40);                 /* a take of it: two bars */
    st.seq[1] = 1;
    key(7);
    for (i = 0; i < 600; i++) {
        SeqInfo q;
        eng_seq_info(&q);
        if (q.loop_state == LOOP_PLAY) break;
        go(10);
    }
    CHECK(i < 600 && !chords_running(), "a take of it: once it closes the loop has it");
    go(400);
    CHECK(is(0, AX[0]), "whole in its first bar");
    go(1000);
    CHECK(is(0, AX[1]), "and in its second");
    hold(H1_BTN_PLAY, 40);
    CHECK(none(), "PLAY stops the loop");
}

/* under another instrument: LAYERS off and on */
static void under(int lay, int other)
{
    uint32_t m;
    int i, k, ok = 1, low, solo = 0;
    fresh(I_BAND);
    st.seq[6] = (uint8_t)lay;
    prog(2);
    key(7);
    go(300);
    CHECK(is(1, AX[0]) && band_running(), "B-SIDE: it starts, and the band");
    low = lowest(1);
    middle(); middle();
    inst(other);
    CHECK(chords_running() && is(1, AX[0]) && band_running(), "another instrument: the chord goes on sounding");
    CHECK(!chords_live(), "its keys are notes");
    middle();
    if (!is(1, AX[1])) go(400), middle();
    for (i = 0; i < 9; i++) {
        uint32_t w = 0;
        for (k = 0; k < 4; k++) if (is(1, AX[k])) w = (uint32_t)k + 1;
        if (i && w != (uint32_t)solo % 4 + 1) ok = 0;
        solo = (int)w;
        h1_key(3 + i, 1); go(200);
        ok &= held(0, &m) == 1;
        h1_key(3 + i, 0); go(300);
        middle();
    }
    CHECK(ok, "a chord a bar, in order, four notes each, with a solo over it");
    hold(H1_BTN_OCTUP, 40);
    go(1000);
    while (!is(1, AX[0])) go(100);
    CHECK(lowest(1) == low, "OCT is the solo's: the chords stay where they were");
    hold(H1_BTN_OCTDN, 40);
    CHECK(h1_button_leds() >> H1_BTN_PLAY & 1u, "PLAY is lit");
    inst(I_BAND);
    CHECK(chords_running() && held(1, &m) == 4, "back in B-SIDE it still goes on");
    middle();
    for (k = 0; k < 4 && !is(1, AX[k]); k++) ;
    go(1000);
    CHECK(k < 4 && is(1, AX[(k + 1) & 3]), "a bar on, the next");
    inst(other);
    hold(H1_BTN_PLAY, 40); go(60);
    CHECK(none() && !chords_running() && !band_running(), "PLAY, from there, stops them all");
    go(1500);
    CHECK(none(), "for good");
    inst(I_BAND);
    hold(H1_BTN_PLAY, 40); go(300);
    CHECK(chords_running() && is(1, AX[0]) && band_running(), "PLAY in B-SIDE: from the first chord");
    inst(other);
    hold(H1_BTN_HOME, 800);
    CHECK(none() && !chords_running(), "HUSH stops it from there too");
}

static void takes(void)                          /* LAYERS: a solo recorded over it, and B-SIDE's own */
{
    const uint8_t *p;
    uint32_t n, i, m, notes = 0, band = 0;
    SeqInfo q;
    fresh(I_BAND);
    st.seq[6] = 1;
    st.seq[1] = 1;
    prog(2);
    key(7);
    inst(0);
    middle(); go(420);
    hold(H1_BTN_REC, 40);
    for (i = 0; i < 8; i++) key(9);
    for (i = 0; i < 600; i++) { eng_seq_info(&q); if (q.loop_state == LOOP_PLAY) break; go(10); }
    CHECK(i < 600, "the solo's take closes");
    CHECK(chords_running(), "and the progression goes on over it");
    p = (const uint8_t *)h1_loop(&n);
    for (i = 12; i + 8 <= n && i < 12u + 8u * (uint32_t)eng_loop_used(); i += 8)
        if (p[i + 3] & 1) { notes++; band += PART_INST(p[i + 4]) == I_BAND; }
    CHECK(notes == 8 && !band, "it has the solo and none of the chords");
    for (i = 0; i < 6; i++) { middle(); CHECK(held(1, &m) == 4 && (m == AX[0] || m == AX[1] || m == AX[2] || m == AX[3]), "whole chords over the loop"); go(500); }
    hold(H1_BTN_PLAY, 40); go(60);
    CHECK(none() && !chords_running(), "PLAY stops the loop, the band and the progression");
    eng_post(EV_CLEAR, 0); go(50);
    inst(I_BAND);
    hold(H1_BTN_REC, 40);
    key(7);
    for (i = 0; i < 600; i++) { eng_seq_info(&q); if (q.loop_state == LOOP_PLAY) break; go(5); }
    CHECK(i < 600 && !chords_running(), "a take of it closes: the loop has it");
    for (i = 0; i < 4; i++) {
        middle();
        CHECK(is(1, AX[i & 1]) && band_running(), "its chords, whole, from the very first bar");
        go(500);
    }
    hold(H1_BTN_PLAY, 40); go(60);
    CHECK(none(), "and PLAY stops it");
    for (i = 0; i < 5; i++) {                    /* FREE: closed by hand, a little before the line and after it */
        static const int AT[5] = {-120, -40, 10, 60, 150};
        int k, ok = 1, on[128] = {0}, bad = 0, ons = 0;
        eng_post(EV_CLEAR, 0); go(50);
        st.seq[1] = BARS_FREE;
        hold(H1_BTN_REC, 40);
        key(7);
        go(1200);                                /* (into the second bar) */
        if (AT[i] < 0)
            while (eng_bar() < 4.0f + (f32)AT[i] / 250.0f) go(4);
        else {
            while (eng_bar() < 3.0f) go(4);
            while (eng_bar() > 3.0f || eng_bar() < (f32)AT[i] / 250.0f) go(4);
        }
        hold(H1_BTN_REC, 20);
        for (k = 0; k < 400; k++) { eng_seq_info(&q); if (q.loop_state == LOOP_PLAY) break; go(5); }
        CHECK(k < 400, "a FREE take closes");
        middle();
        CHECK(held(1, &m) >= 4, "no hole where it closed");
        go(500);
        for (k = 1; k < 5; k++) {
            middle();
            ok &= is(1, AX[k & 1]);
            go(500);
        }
        CHECK(ok && !chords_running(), "FREE: two bars, two whole chords, whichever side of the line it was closed");
        p = (const uint8_t *)h1_loop(&n);
        for (k = 12; k < 12 + 8 * (int)eng_loop_used(); k += 8)
            if (p[k + 3] & 1) { ons++; bad += on[p[k + 2]]++; } else on[p[k + 2]] = 0;
        CHECK(ons == 8 && !bad, "its eight notes, each with its end");
        hold(H1_BTN_PLAY, 40); go(60);
        CHECK(none(), "nothing left");
    }
}

static void screens(void)
{
    static uint8_t keep[4096];
    const char *t;
    uint32_t n;
    int v, max, i;
    fresh(I_BAND);
    CHECK(!chords_view(), "B-SIDE: the records");
    hold(H1_BTN_ARP, 700);
    CHECK(chords_view() && ui_page() == PG_HOME, "ARP held: the river");
    hold(H1_BTN_FX, 40);
    hold(H1_BTN_ARP, 700);
    CHECK(chords_view() && ui_page() == PG_HOME, "from a page: the river");
    hold(H1_BTN_ARP, 700);
    CHECK(!chords_view(), "again: the records");
    fresh(0);
    CHECK(!strcmp(page_param(PG_ARP, 3)->name, "GATE"), "no chords: GATE");
    hold(H1_BTN_ARP, 700);
    CHECK(!strcmp(page_param(PG_ARP, 3)->name, "STRUM"), "chords, the ARP off: STRUM");
    v = st.ip[0].arp[3];
    hold(H1_BTN_ARP, 40);
    h1_control_set(H1_ENC_K1 + 3, 77); go(40);
    CHECK(*page_value(PG_ARP, 3) == 77 && st.ip[0].arp[3] == v, "and GATE is as it was");
    h1_control_set(H1_ENC_K1, 1); go(40);
    CHECK(!strcmp(page_param(PG_ARP, 3)->name, "GATE") && *page_value(PG_ARP, 3) == v, "the ARP on: GATE");
    h1_control_set(H1_ENC_K1, 0); go(40);
    prog(6);
    chords_turn(3, 9);
    memcpy(keep, h1_state(&n), n = (uint32_t)sizeof(H1State));
    h1_init(44100); go(60);
    CHECK(!h1_state_load(keep, n), "a state loads"); go(60);
    chords_knob(2, &v, &max, &t);
    CHECK(v == 6 && !strcmp(t, "12 BAR"), "PROG is kept");
    chords_knob(3, &v, &max, &t);
    CHECK(v == 9 && !strcmp(t, "CHOPIN"), "and SET");
    hold(H1_BTN_ARP, 700);
    CHECK(*page_value(PG_ARP, 3) == 77, "and STRUM");
    for (i = 0; i < 26; i++) {                   /* 0.8.0's twenty-six sets */
        static const char *const SONG[6] = {"I-V-VI-IV", "II-V-I", "50S", "CANON", "12 BAR", "ROYAL ROAD"};
        ((H1State *)(void *)keep)->ip[1].mix[1] = (uint8_t)(i + 1);
        ((H1State *)(void *)keep)->ip[1].mix[2] = ((H1State *)(void *)keep)->ip[2].mix[2] = 0;
        ((H1State *)(void *)keep)->inst = I_BAND;
        h1_state_load(keep, n); go(20);
        chords_knob(3, &v, &max, &t);
        CHECK(i < 20 ? v == i : !strcmp(t, i == 24 ? "BLUES" : "MAJOR"), "an older state's SET");
        chords_knob(2, &v, &max, &t);
        CHECK(!strcmp(t, i < 20 ? "FREE" : SONG[i - 20]), "and a song is B-SIDE's PROG");
    }
    fresh(0);
    hold(H1_BTN_ARP, 700);
    chords_knob(2, &v, &max, &t);
    CHECK(max == 18, "nineteen PROGs");
    for (i = 0; i <= max; i++) {                 /* each is kept, with a SET beside it; and every one plays through */
        static uint8_t two[4096];
        const char *o;
        int j, k, m1;
        prog(i); chords_turn(3, i);
        memcpy(two, h1_state(&n), n);
        prog(0); chords_turn(3, 0);
        h1_state_load(two, n); go(20);
        chords_knob(2, &v, &m1, &o);
        CHECK(v == i && o && g_text_w(o, 15.0f) < 200.0f, "each PROG is kept, and its name fits");
        chords_knob(3, &v, &m1, &o);
        CHECK(v == i, "and SET with it");
        chords_turn(3, 0);
        if (i < 2) continue;
        if (!chords_live()) hold(H1_BTN_ARP, 700);
        *chords_strum() = 0;
        for (j = 0; j < 12; j++) {
            uint32_t m;
            h1_key(10, 1); go(110); h1_key(10, 0); go(10);
            k = held(0, &m);
            CHECK(k == 4 && chords_running(), "D#, on through it: a chord each");
        }
        hold(H1_BTN_PLAY, 40);
        CHECK(none(), "and PLAY stops it");
    }
    {                                            /* two of them, chord by chord */
        static const uint32_t VI[4] = {PC(9, 0, 4, 7), PC(5, 9, 0, 4), PC(0, 4, 7, 11), PC(7, 11, 2, 5)};
        static const uint32_t AU[8] = {PC(2, 5, 9, 0), PC(7, 11, 2, 5), PC(0, 4, 7, 11), PC(5, 9, 0, 4), PC(11, 2, 5, 9), PC(4, 7, 11, 2), PC(9, 0, 4, 7), PC(9, 0, 4, 7)};
        for (i = 0; i < 12; i++) {
            if (i == 0) prog(8);
            if (i == 4) { hold(H1_BTN_PLAY, 40); prog(18); }
            h1_key(10, 1); go(110); h1_key(10, 0); go(10);
            CHECK(is(0, i < 4 ? VI[i] : AU[i - 4]), "VI-IV-I-V is Am F C G; AUTUMN Dm G C F Bdim Em Am Am");
        }
        hold(H1_BTN_PLAY, 40);
    }
    ((H1State *)(void *)keep)->ip[14].algo = 8;
    ((H1State *)(void *)keep)->steps[0][0] = 61;
    ((H1State *)(void *)keep)->step_part[0][0] = PART(14, 8);
    ((H1State *)(void *)keep)->layer[2].part = PART(14, 8);
    h1_state_load(keep, n); go(20);
    CHECK(st.ip[14].algo == 0 && st.step_part[0][0] == PART(14, 0) && st.layer[2].part == PART(14, 0), "what was MOCHI's GRAND is its STAGE");
}

/* a solo of three notes at once over it, for eight bars: all three sound until they are let go of, and the chord keeps what
 * says which it is. The CPU guard down to cap voices: it still has two of its own (one at four) */
static void solo(int cap, int other, int busy)
{
    static const uint32_t SAYS[4] = {1u << 4 | 1u << 11, 1u << 11 | 1u << 5, 1u << 0 | 1u << 7, 1u << 9 | 1u << 4};   /* third, seventh */
    int i, j, k, want = cap > 7 ? 3 : cap > 4 ? 2 : 1, few = 0, thin = 0, vague = 0, bass = 0;
    uint32_t m;
    fresh(I_BAND);
    KNOBS_NOW(I_BAND)[3] = (uint8_t)busy;
    prog(2);
    key(7);
    inst(other);
    for (i = 0; i < 60 && eng_vcap() > cap; i++) eng_load(100);
    for (i = 0; i < 24; i++) {
        static const uint8_t K[3] = {12, 16, 19};
        for (j = 0; j < 3; j++) h1_key(K[j], 1);
        for (k = 0; k < 6; k++) {
            int n;
            go(40);
            few += held(0, &m) < want;
            n = held(1, &m);
            if (eng_bar() > 0.8f && eng_bar() < 3.7f) {        /* (not while a chord is on its way) */
                thin += n < (cap > 6 ? 3 : 2);
                for (n = j = 0; j < 4; j++) n |= (m & SAYS[j]) == SAYS[j];
                vague += !n;
            }
        }
        for (j = 0; j < 3; j++) h1_key(K[j], 0);
        go(90);
        for (j = 0; j < NVOICE; j++) bass += voices[j].stage && voices[j].seq == SEQ_BAND && PART_INST(voices[j].part) != 4;
    }
    if (few || thin || vague || !bass) printf("cap %d inst %d busy %d: few %d thin %d vague %d bass %d\n", cap, other, busy, few, thin, vague, bass);
    CHECK(!few, "a solo's notes sound together");
    CHECK(!thin && !vague, "over a chord that keeps its third and seventh");
    CHECK(bass, "and the bass");
    hold(H1_BTN_PLAY, 40);
    CHECK(none(), "PLAY leaves nothing");
}

/* how a progression's chords are laid: the same notes as by hand, but led: little movement, the same every time round */
static int notes(int band, int *n)
{
    int i, k, z = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].seq != SEQ_BAND && (voices[i].from != 0) == band) {
            for (k = z++; k > 0 && n[k - 1] > voices[i].note; k--) n[k] = n[k - 1];
            n[k] = voices[i].note;
        }
    return z;
}
static void step(void) { h1_key(10, 1); go(24); h1_key(10, 0); go(6); }
static void led(int band)
{
    static const uint8_t W[7] = {7, 9, 11, 12, 14, 16, 18};
    static uint32_t by[20][8][7];
    int pass, s, p, k, i, wrong = 0, far = 0, root = 0, again = 0, n[NVOICE], was[NVOICE], lap[4][4];
    uint32_t m;
    fresh(band ? I_BAND : 0);
    if (!band) hold(H1_BTN_ARP, 700);
    *chords_strum() = 0;
    for (pass = 0; pass < 2; pass++)
        for (s = 0; s < 20; s++)
            for (p = 0; p < 8; p++) {
                chords_turn(3, s); chords_turn(1, p); chords_turn(2, pass ? 2 : 0);
                for (k = 0; k < 7; k++) {
                    h1_key(W[k], 1); go(24);
                    i = held(band, &m);
                    if (!pass) by[s][p][k] = m;
                    else wrong += i != 4 || m != by[s][p][k];
                    h1_key(W[k], 0); go(6);
                }
            }
    CHECK(!wrong, "in every set and SPREAD a progression's chord has the notes the key has by hand");
    chords_turn(3, 0);
    for (p = 0; p < 7; p++) {                    /* (LOW ROOT is meant to leap) */
        chords_turn(1, p); chords_turn(2, 0); go(30); chords_turn(2, 8);
        for (k = 0; k < 9; k++) {
            step();
            if (notes(band, n) != 4) { wrong++; continue; }
            for (i = !band; i < 4 && k; i++) far += abs(n[i] - was[i]) > 3;
            root += !band && n[0] % 12 != (k % 4 == 0 ? 9 : k % 4 == 1 ? 5 : k % 4 == 2 ? 0 : 7);
            for (i = 0; i < 4; i++) {
                was[i] = n[i];
                if (k < 4) lap[k][i] = n[i];
                else again += lap[k & 3][i] != n[i];
            }
        }
    }
    CHECK(!wrong && !far, "VI-IV-I-V: no voice moves more than three semitones");
    CHECK(!root, "the root under it, where there is no bass to have it");
    CHECK(!again, "and it is the same every time round");
}

static int looping(void) { SeqInfo q; eng_seq_info(&q); return q.loop_state == LOOP_PLAY; }
/* PLAY brings back what it stopped, and nothing else. pr: with a progression, else a chord by hand and the band goes on */
static void back(int lay, int pr)
{
    uint32_t m;
    int i, want = pr ? 4 : 0;
#define PLAYED (hold(H1_BTN_PLAY, 40), go(300))
#define SILENT (none() && !band_running() && !chords_running())
#define GOING (band_running() && chords_running() == pr && held(1, &m) == want)
    fresh(I_BAND);
    st.seq[6] = (uint8_t)lay;
    prog(pr ? 2 : 0);
    inst(0);
    PLAYED;
    CHECK(SILENT, "B-SIDE never played: PLAY elsewhere doesn't bring it");
    PLAYED;
    inst(I_BAND);
    key(9);
    go(1300);
    inst(0);
    CHECK(GOING, "B-SIDE goes on under another");
    for (i = 0; i < 3; i++) {
        PLAYED;
        CHECK(SILENT, "PLAY stops it");
        go(500);
        if (i == 1) inst(4);                     /* (from a third one, a kit) */
        PLAYED;
        CHECK(GOING, "and PLAY again brings it back");
        CHECK(!pr || m == AX[0], "from its first chord");
        go(1000);
        CHECK(!pr || (held(1, &m) == 4 && m == AX[1]), "and it goes on, on the bar");
    }
    PLAYED;
    hold(H1_BTN_HOME, 800);
    PLAYED;
    CHECK(SILENT, "HUSH, and it is gone");
    PLAYED;
    inst(I_BAND);
    key(7); go(200);
    PLAYED;
    CHECK(SILENT, "stopped in B-SIDE");
    PLAYED;
    CHECK(GOING, "PLAY there starts it again");
    PLAYED;
    inst(0);
    PLAYED;
    CHECK(SILENT, "but stopped there and left, it is over");
    PLAYED;
    hold(H1_BTN_REC, 40);                        /* with a loop of another instrument's: both, together */
    st.seq[1] = 0;
    key(9);
    for (i = 0; i < 400 && !looping(); i++) go(10);
    PLAYED;
    CHECK(!looping(), "a loop, stopped");
    PLAYED;
    CHECK(looping() && !band_running(), "and PLAY has the loop alone");
    inst(I_BAND);
    key(7); go(300);
    inst(0);
    CHECK(GOING && looping(), "the loop and B-SIDE");
    PLAYED;
    CHECK(SILENT && !looping(), "PLAY stops both");
    PLAYED;
    CHECK(GOING && looping(), "and brings both");
    go(1000);
    CHECK(!pr || (held(1, &m) == 4 && m == AX[1]), "the progression on the loop's bars");
    PLAYED;
    CHECK(SILENT && !looping(), "and stops both");
}
/* B-SIDE's PROG is its own: nothing plays by itself on another instrument until PROG is turned there */
static void two(void)
{
    static uint8_t keep[4096];
    const char *t;
    uint32_t m, n;
    int v, max, i;
    fresh(I_BAND);
    prog(2);
    inst(1);
    hold(H1_BTN_ARP, 700);
    chords_knob(2, &v, &max, &t);
    CHECK(v == 0 && !chords_row(), "PROG set on B-SIDE: FREE on KOI");
    for (i = 7; i < 17; i += i == 7 ? 7 : 2) { key(i); go(1200); CHECK(none() && !chords_running(), "and a key there is a key"); }
    h1_key(7, 1); go(2300);
    CHECK(is(0, AX[0]), "held for two bars, the same chord");
    h1_key(7, 0); go(60);
    PLAYED;
    CHECK(!chords_running(), "PLAY starts none either");
    PLAYED;
    hold(H1_BTN_ARP, 700);
    inst(I_BAND);
    chords_knob(2, &v, &max, &t);
    CHECK(v == 2, "B-SIDE has its own still");
    key(7); go(300);
    inst(1); go(1000);
    CHECK(chords_running() && is(1, AX[1]), "and goes on under KOI, on FREE");
    PLAYED; CHECK(SILENT, "PLAY stops it from there");
    PLAYED; CHECK(chords_running() && is(1, AX[0]) && band_running(), "and brings it back");
    go(1000); CHECK(is(1, AX[1]), "in its own order");
    PLAYED;
    hold(H1_BTN_HOME, 800);
    hold(H1_BTN_ARP, 700);
    prog(8);                                     /* turned here: here alone, and on the other instruments */
    key(7); go(60);
    CHECK(chords_running() && !band_running(), "PROG turned on KOI: it plays by itself there");
    PLAYED;
    inst(2); chords_knob(2, &v, &max, &t);
    CHECK(v == 8, "the same on TIDE");
    memcpy(keep, h1_state(&n), n = (uint32_t)sizeof(H1State));
    h1_init(44100); go(60); h1_state_load(keep, n); go(60);
    chords_knob(2, &v, &max, &t); CHECK(v == 8, "kept");
    inst(I_BAND); chords_knob(2, &v, &max, &t); CHECK(v == 2, "and B-SIDE's");
    ((H1State *)(void *)keep)->ip[2].mix[2] = 0; /* as 0.10.0 saved it */
    h1_state_load(keep, n); go(60);
    chords_knob(2, &v, &max, &t); CHECK(v == 0, "a state with one PROG: the others are on FREE");
    inst(I_BAND); chords_knob(2, &v, &max, &t); CHECK(v == 2, "and it is B-SIDE's");
}
static void back_plain(void)                     /* a progression with no band */
{
    fresh(0);
    hold(H1_BTN_ARP, 700);
    prog(2);
    key(9); go(1200);
    PLAYED;
    CHECK(none(), "PLAY stops it");
    PLAYED;
    CHECK(is(0, AX[0]) && chords_running() && !band_running(), "and brings it back, from the first chord");
    PLAYED;
    inst(1);
    PLAYED;
    CHECK(none() && !chords_running(), "not on another instrument");
    fresh(0);
    PLAYED;
    CHECK(none(), "nor after starting afresh");
}
static void back_layer(void)                     /* B-SIDE as a layer: the loop brings it, once */
{
    uint32_t m;
    int i;
    fresh(I_BAND);
    st.seq[6] = 1; st.seq[1] = 1;
    prog(2);
    hold(H1_BTN_REC, 40);
    key(7);
    for (i = 0; i < 600 && !looping(); i++) go(10);
    inst(0); go(500);
    PLAYED; CHECK(SILENT && !looping(), "a layer of it stops");
    PLAYED;
    CHECK(looping() && band_running() && !chords_running() && held(1, &m) == 4, "and comes back as the layer, not twice");
    PLAYED;
}

int main(void)
{
    int c;
    setvbuf(stdout, 0, _IOLBF, 0);
    for (c = 4; c < 9; c++) {
        solo(c, 0, 40);
        solo(c, 14, 100);
    }
    for (c = 0; c < 4; c++)
        back(c & 1, c >> 1);
    two();
    back_plain();
    back_layer();
    led(0);
    led(1);
    plain();
    under(0, 0);
    under(1, 0);
    under(0, 14);                                /* the instrument KEYS has: one and the same under both */
    under(1, 14);
    under(1, 4);                                 /* a kit */
    takes();
    screens();
    printf("prog: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
