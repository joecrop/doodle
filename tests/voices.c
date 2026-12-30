/* How many notes sound at once (core/synth.c, eng_cost), on the core alone. Run by tests/run_tests.sh.
 *
 *   light    MOCHI and PIP have all NVOICE; the dearest eight, as ever; the rest between; never over what may be spent
 *   strings  TWANG and BARD, alone and mixed with light notes: no two on one delay line, none silent
 *   B-SIDE   a chord whole, the drums and bass, and a solo over them
 *   two      cores: the same to the bit, with every voice in use */
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static int over, shared;                         /* blocks over the budget for long; strings on one line */
static void look(void)
{
    static int run;
    int i, c = 0, lines = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage) {
            int k = PART_INST(voices[i].part);
            c += eng_cost(voices[i].part);
            if (insts[k] == &inst_twang || insts[k] == &inst_bard) {
                shared += voices[i].line >= NSTRING || (lines >> voices[i].line & 1);
                lines |= 1 << voices[i].line;
            }
        }
    run = c > 4 * 8 + 3 ? run + 1 : 0;           /* (a few ms, while one makes room) */
    over += run > 20;
}
static uint32_t sum;
static void go(int msec)
{
    static int32_t out[128];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    int i;
    while (frames < end) {
        h1_render(out, 64);
        for (i = 0; i < 128; i++) sum = sum * 31u + (uint32_t)out[i];
        frames += 64;
        look();
        if (frames / 750u != (frames - 64) / 750u)
            h1_frame(ms += 17);
    }
}
static int held(void) { int i, n = 0; for (i = 0; i < NVOICE; i++) n += voices[i].stage && voices[i].gate; return n; }
static void fresh(int i)
{
    int k;
    h1_init(44100);
    for (k = 0; k < 9000 && eng_vcap() < 8; k++) eng_load(0);
    go(30);
    if (i != st.inst) h1_encoder(H1_ENC_PRESET, i - st.inst);
    go(150);
}
static void alone(void)
{
    int i, k;
    for (i = 0; i < 15; i++) {
        int want = imin(NVOICE, 32 / eng_cost(PART(i, st.ip[i].algo)));
        if (insts[i] == &inst_bonk || insts[i] == &inst_tilt || insts[i] == &inst_plunk) continue;
        fresh(i);
        st.ip[i].env[2] = 100;
        for (k = 0; k < 20; k++) { h1_midi(0x90, (uint8_t)(40 + k * 2), 100); go(20); }
        CHECK(held() == want, "twenty keys down: as many as it may have");
        for (k = 0; k < 20; k++) h1_midi(0x80, (uint8_t)(40 + k * 2), 0);
        go(20);
        CHECK(!held(), "and none hangs");
    }
    CHECK(eng_cost(PART(14, 0)) == 2 && eng_cost(PART(6, 0)) == 4, "MOCHI is light, TWANG dear");
}
static void mixed(void)                          /* one instrument's notes ringing under another's, round and round */
{
    static const uint8_t I[6] = {14, 6, 10, 3, 6, 14};
    int n, k, silent = 0;
    fresh(0);
    st.seq[6] = 1;
    for (n = 0; n < 24; n++) {
        h1_encoder(H1_ENC_PRESET, I[n % 6] - st.inst); go(10);
        st.ip[I[n % 6]].env[3] = 80;
        for (k = 0; k < 6; k++) { h1_key(k * 3 + n % 3, 1); go(12); }
        go(60);
        for (k = 0; k < NVOICE; k++)
            silent += voices[k].stage && voices[k].gate && voices[k].age > 0.03f && voices[k].age < 0.2f && voices[k].last == 0.0f;
        for (k = 0; k < 6; k++) h1_key(k * 3 + n % 3, 0);
    }
    CHECK(!shared, "no two strings on one delay line");
    CHECK(!silent, "every note sounds");
}
static void solo(int in, int notes)
{
    static const uint8_t K[5] = {12, 16, 19, 23, 9};
    int i, j, k, few = 0, thin = 0, drums = 0;
    fresh(I_BAND);
    st.glo[0] = 240;
    chords_turn(2, 2);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    h1_encoder(H1_ENC_PRESET, in - I_BAND); go(200);
    for (i = 0; i < 16; i++) {
        for (j = 0; j < notes; j++) h1_key(K[j], 1);
        for (k = 0; k < 8; k++) {
            int s = 0, c = 0, d = 0;
            go(40);
            for (j = 0; j < NVOICE; j++)
                if (voices[j].stage && (voices[j].gate || voices[j].seq == SEQ_BAND)) {
                    if (voices[j].seq == SEQ_BAND) d++; else if (voices[j].from) c++; else s++;
                }
            few += s < notes;
            drums += d;
            if (eng_bar() > 0.8f && eng_bar() < 3.7f) thin += c < 4;
        }
        for (j = 0; j < notes; j++) h1_key(K[j], 0);
        go(60);
    }
    if (few || thin) printf("inst %d notes %d: few %d thin %d drums %d\n", in, notes, few, thin, drums);
    CHECK(!few, "a solo's notes all sound");
    CHECK(!thin, "over the chord, whole");
    CHECK(drums > 128, "and the drums and the bass");
}

/* the CPU guard in, as far as it goes: two KOI notes at a time leave the drums and the bass going */
static void guarded(int cap)
{
    static const int P[8] = {12, 16, 19, 21, 24, 19, 14, 9};
    int s, i, j, k, quiet[2], most[2] = {0, 0};
    for (s = 0; s < 18; s += 6) {
        fresh(I_BAND);
        st.glo[0] = 120;
        h1_encoder(H1_ENC_ALGO, s);
        chords_turn(2, 2);
        h1_key(7, 1); go(60); h1_key(7, 0); go(100);
        h1_encoder(H1_ENC_PRESET, 1 - I_BAND); go(200);
        quiet[0] = quiet[1] = 0;
        for (i = 0; i < 24; i++) {
            h1_key(P[i & 7], 1); h1_key(P[(i + 3) & 7], 1);
            for (k = 0; k < 25; k++) {
                int on[2] = {0, 0};
                while (eng_vcap() > cap) eng_load(150);
                if (k == 20) { h1_key(P[i & 7], 0); h1_key(P[(i + 3) & 7], 0); }
                go(10);
                for (j = 0; j < NVOICE; j++)
                    if (voices[j].stage && voices[j].seq == SEQ_BAND && voices[j].env * voices[j].vamp > 0.02f)
                        on[insts[PART_INST(voices[j].part)] == &inst_bonk] = 1;
                for (j = 0; j < 2; j++) {
                    quiet[j] = on[j] ? 0 : quiet[j] + 10;
                    most[j] = imax(most[j], quiet[j]);
                }
            }
        }
    }
    CHECK(most[1] < 600, "the drums go on under a solo, with the guard in");
    CHECK(most[0] < 1000, "and the bass");
}

/* a slow picture (frames of ms, now and then twice that) under a progression: a chord at every bar all the same */
static void slow(int frame)
{
    static int32_t out[128];
    static uint32_t rnd = 7;
    uint32_t end, next, was = 0;
    int i, bars = 0, struck = 0, due = 0;
    f32 at = 9.0f;
    fresh(I_BAND);
    st.glo[0] = 120;
    chords_turn(1, 2); chords_turn(2, 2);
    h1_key(7, 1); go(20); h1_key(7, 0);
    for (end = frames + 44100u * 40u, next = frames; frames < end; frames += 64) {
        uint32_t s = 0;
        h1_render(out, 64);
        if (frames >= next) {
            rnd = rnd * 1664525u + 1013904223u;
            ms = (uint32_t)((uint64_t)frames * 10u / 441u);
            h1_frame(ms);
            next = frames + (uint32_t)imin(frame * (rnd >> 30 == 0 ? 2 : 1), 300) * 441u / 10u;
        }
        for (i = 0; i < NVOICE; i++) s += voices[i].from ? voices[i].serial : 0;
        if (eng_bar() < at - 1.0f) { bars++; due = 1; }
        if (due && s != was && eng_bar() < 0.5f) { struck++; due = 0; }
        at = eng_bar();
        was = s;
    }
    if (struck < bars - 1) printf("frames of %d ms: %d chords in %d bars\n", frame, struck, bars);
    CHECK(bars > 17 && struck >= bars - 1, "a chord at every bar, however slow the picture is");
}

/* the guard itself, fed what an FM-1 was read to take (percent of a block): full is it with all the voices, a step 6 less;
 * up to 8 more for a busy block. Gives the cap after secs of it, and how often it moved in the last half */
static int guard(int full, int secs, int *moves)
{
    int i, n = secs * 172, was;
    static uint32_t rnd = 7;
    for (*moves = i = 0; i < n; i++) {
        was = eng_vcap();
        rnd = rnd * 1664525u + 1013904223u;
        eng_load(imax(20, full - 6 * (8 - was)) + (rnd >> 28 == 0 ? 8 : (int)(rnd >> 24 & 3)));
        *moves += i > n / 2 && eng_vcap() != was;
    }
    return eng_vcap();
}
static void recovers(void)
{
    int i, m, c;
    fresh(0);
    for (i = 0; i < 60; i++) eng_load(93);       /* (B-SIDE's first moment) */
    CHECK(eng_vcap() < 8, "over its time: fewer voices");
    CHECK(guard(68, 5, &m) == 8 && !m, "B-SIDE going on alone: all of them again");
    CHECK(guard(70, 5, &m) == 8 && !m, "and with two of KOI");
    c = guard(100, 10, &m);
    CHECK(c < 8 && c > 3 && m < 2, "too much for it: fewer, and it settles there");
    c = guard(120, 5, &m);
    CHECK(c <= 4 && c >= 3 && !m, "far too much: about the fewest");
    CHECK(guard(68, 5, &m) == 8, "and back");
    for (i = 0; i < 24; i++) eng_load(140);
    CHECK(eng_vcap() < 7, "well over: it doesn't wait");
}

static void (*job)(uint32_t);
static uint32_t job_arg;
static pthread_t th;
static void *go2(void *a) { (void)a; job(job_arg); return 0; }
static int c2_run(void (*fn)(uint32_t), uint32_t arg) { job = fn; job_arg = arg; return !pthread_create(&th, 0, go2, 0); }
static int c2_wait(void) { pthread_join(th, 0); return 0; }
static uint32_t tune(void)
{
    int k;
    fresh(14);
    sum = 0;
    for (k = 0; k < 14; k++) { h1_midi(0x90, (uint8_t)(40 + k * 3), 100); go(8); }
    h1_encoder(H1_ENC_PRESET, -11); go(8);
    for (k = 0; k < 8; k++) { h1_midi(0x90, (uint8_t)(50 + k * 3), 100); go(8); }
    return sum;
}

static uint32_t apart(int two)                   /* (each in a process of its own: nothing before it is in it) */
{
    int p[2];
    uint32_t s = 0;
    fflush(stdout);
    if (pipe(p)) return 0;
    if (!fork()) {
        if (two) h1_two_cores(c2_run, c2_wait);
        s = tune();
        _exit(write(p[1], &s, 4) != 4);
    }
    wait(0);
    if (read(p[0], &s, 4) != 4) s = 0;
    return s;
}

int main(void)
{
    uint32_t a, b;
    alone();
    mixed();
    solo(14, 4);
    solo(3, 4);
    solo(0, 2);
    CHECK(!over, "never over what may be spent");
    slow(16);
    slow(90);
    slow(180);
    recovers();
    guarded(5);
    guarded(4);
    guarded(3);
    a = apart(0);
    b = apart(1);
    CHECK(a == b && a, "two cores: the same to the bit");
    printf("voices: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
