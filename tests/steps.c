/* Each step layer's own length (STEP_LAY), on the core alone. Run by tests/run_tests.sh.
 * BARS is the one in hand's: a bar goes on repeating under four; TRACKS has START, LENGTH and PLAYS; a pattern saved when
 * there was one length for all sounds as it did; over a longer loop, and with LAYERS off. */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static SeqInfo si;
static int ons[NLAYER + 1][16], bar_n, watching;
static uint32_t start;
static uint8_t gate_was[NVOICE], note_was[NVOICE];
static f32 place(void) { eng_seq_info(&si); return si.loop_state >= LOOP_REC ? si.lat : si.pat; }
static void go(int msec)
{
    static int32_t out[128];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    int i;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u) h1_frame(ms += 17);
        if (watching) {
            bar_n = (int)((frames - start) / 44100u);     /* (a bar a second) */
            for (i = 0; i < NVOICE; i++) {
                int g = voices[i].stage && voices[i].gate && voices[i].seq;
                if (g && (!gate_was[i] || note_was[i] != voices[i].note) && bar_n < 16) ons[voices[i].lay][bar_n]++;
                gate_was[i] = (uint8_t)g; note_was[i] = voices[i].note;
            }
        }
    }
}
static void tap(int b) { h1_button(b, 1); go(20); h1_button(b, 0); go(20); }
static void hold(int b, int t) { h1_button(b, 1); go(t); h1_button(b, 0); go(40); }
/* notes started in each of n bars from the top, as "2222"; the pattern started for it and stopped */
static const char *hear(int lay, int n)
{
    static char s[4][20];
    static int k;
    int i;
    k = (k + 1) & 3;
    for (i = 0; i < n; i++) s[k][i] = (char)('0' + (ons[lay][i] > 9 ? 9 : ons[lay][i]));
    s[k][n] = 0;
    return s[k];
}
static int going(void) { eng_seq_info(&si); return si.playing || si.loop_state >= LOOP_REC; }
static void quiet(void) { if (going()) tap(H1_BTN_PLAY); }      /* (PLAY held from a stop starts it) */
static void play(int bars)
{
    quiet();
    memset(ons, 0, sizeof ons); memset(gate_was, 0, sizeof gate_was);
    start = frames; watching = 1;
    h1_button(H1_BTN_PLAY, 1); h1_button(H1_BTN_PLAY, 0);
    go(bars * 1000 - 10);
    watching = 0;
    quiet();
}
#define IS(lay, want) (!strcmp(hear(lay, (int)strlen(want)), want) || (printf("  layer %d: %s, not %s\n", lay, hear(lay, (int)strlen(want)), want), 0))
static void bars(int v)                          /* BARS on the SEQ page */
{
    tap(H1_BTN_SEQ);
    h1_control_set(H1_ENC_K1 + 1, v + 1); go(40);        /* (FREE is below 1) */
    tap(H1_BTN_HOME); go(1600);
}
static void at(int step) { eng_seq_info(&si); if (step != si.cursor) h1_encoder(H1_ENC_SELECT, step - si.cursor); go(40); }
static void key(int k) { h1_key(k, 1); go(40); h1_key(k, 0); go(40); }
static void inst(int i) { h1_control_set(H1_ENC_PRESET, i); go(100); }
static const int WK[4] = {0, 2, 4, 6};
static void tracks(int lay, int knob, int v)     /* TRACKS, the layer's key held, a knob set */
{
    int was = going();
    h1_button(H1_BTN_PLAY, 1); go(300);
    h1_encoder(H1_ENC_SELECT, 1); go(20);
    h1_key(WK[lay - 1], 1); go(40);
    h1_control_set(H1_ENC_K1 + knob, v); go(40);
    h1_key(WK[lay - 1], 0); go(20);
    h1_encoder(H1_ENC_SELECT, -1); go(20);
    h1_button(H1_BTN_PLAY, 0); go(40);
    if (!was) quiet();
}
static const char *shows(int lay, int knob, int *max)
{
    static char s[40];
    const char *nm = "", *tx = "";
    int lo, was = going();
    h1_button(H1_BTN_PLAY, 1); go(300);
    h1_encoder(H1_ENC_SELECT, 1); go(20);
    h1_key(WK[lay - 1], 1); go(40);
    h1_control(H1_ENC_K1 + knob, &lo, max, &nm, &tx);
    snprintf(s, sizeof s, "%s %s", nm, tx);
    go(600);                                     /* (not a tap: that mutes) */
    h1_key(WK[lay - 1], 0); go(20);
    h1_encoder(H1_ENC_SELECT, -1); go(20);
    h1_button(H1_BTN_PLAY, 0); go(40);
    if (!was) quiet();
    return s;
}
/* TIDE a bar of two notes, PIP four bars with one in each and another in the third */
static void two(void)
{
    h1_init(44100); go(300);
    st.seq[6] = 1; st.glo[0] = 240; st.seq[4] = 1; st.seq[5] = CLICK_OFF;     /* 1/16; a bar a second */
    inst(2); st.ip[2].env[3] = 0;
    hold(H1_BTN_SEQ, 700);
    CHECK(st.seq[0] == SEQ_STEP, "STEP");
    bars(0);
    tap(H1_BTN_REC); at(0); key(7); at(8); key(9); tap(H1_BTN_REC);
    inst(3);
    bars(2);
}
int main(void)
{
    static uint8_t keep[H1_LOOP_MAX + H1_SONG_MAX], state[4096];
    uint32_t n, sn;
    int i, max;
    const void *p;
    two();
    CHECK(st.seq[1] == 2 && lay_len[0] == 1, "BARS turned on PIP: TIDE's is as it was");
    play(4);
    CHECK(IS(1, "2222"), "and it goes on, bar after bar");
    tap(H1_BTN_REC); at(0); key(2); at(16); key(2); at(32); key(2); at(40); key(4); at(48); key(2); tap(H1_BTN_REC);
    play(9);
    CHECK(IS(1, "222222222") && IS(2, "112111211"), "a bar repeats under four");
    inst(2); eng_seq_info(&si);
    CHECK(st.seq[1] == 0 && si.nsteps == 16 && si.pbars == 4.0f, "TIDE in hand: BARS is its own again");
    inst(3); eng_seq_info(&si);
    CHECK(st.seq[1] == 2 && si.nsteps == 64, "and PIP's");
    /* TRACKS */
    CHECK(!strcmp(shows(1, 0, &max), "START BAR 1") && max == 3, "START");
    CHECK(!strcmp(shows(1, 1, &max), "LENGTH 1 BAR") && max == 2, "LENGTH");
    CHECK(!strcmp(shows(1, 2, &max), "PLAYS REPEAT") && max == 2, "PLAYS");
    tracks(1, 2, 1); CHECK(!strcmp(shows(1, 2, &max), "PLAYS EVERY 2"), "every two bars");
    play(8); CHECK(IS(1, "20202020") && IS(2, "11211121"), "heard so");
    tracks(1, 0, 1); play(8); CHECK(IS(1, "02020202"), "START: a bar later");
    tracks(1, 2, 0); CHECK(!strcmp(shows(1, 2, &max), "PLAYS ONCE"), "ONCE");
    play(8); CHECK(IS(1, "02000200"), "once in the four");
    tracks(1, 0, 0); tracks(1, 2, 2); play(4); CHECK(IS(1, "2222"), "and as it was");
    tracks(1, 1, 1); CHECK(lay_len[0] == 2, "LENGTH 2"); play(4); CHECK(IS(1, "2020"), "its second bar is empty");
    inst(2); CHECK(st.seq[1] == 1, "BARS says so too");
    tap(H1_BTN_REC); at(16); key(11); tap(H1_BTN_REC); play(4);
    CHECK(ons[1][0] == 2 && ons[1][1] + ons[3][1] == 1 && ons[1][2] == 2, "and it can be filled");
    bars(0); play(4); CHECK(ons[1][1] + ons[3][1] == 2 + ons[3][1] && ons[1][1] == 2, "BARS back to 1");
    bars(1); play(2); CHECK(ons[1][1] + ons[3][1] == 1, "what was past the end was kept");
    tracks(2, 1, 0); play(2); CHECK(IS(2, "11"), "the longest made shorter");
    tracks(2, 1, 2);
    /* made shorter and longer as it plays: never off its beat */
    h1_button(H1_BTN_PLAY, 1); h1_button(H1_BTN_PLAY, 0); go(2600);
    { f32 a = place(), b; tracks(2, 1, 0); go(10); b = place(); a = b - a - 0.0f; (void)a;
      i = (int)(frames / 64u); go(1000); a = place(); CHECK(absf((a - b) - (f32)ifloor(a - b + 0.5f)) < 0.02f, "a bar later it is a bar on"); }
    tracks(2, 1, 2); quiet();
    /* kept; and one saved with one length for all */
    two(); tap(H1_BTN_REC); at(0); key(2); tap(H1_BTN_REC); tracks(1, 2, 1);
    p = h1_state(&n); memcpy(state, p, n);
    { uint32_t ln; p = h1_loop(&ln); memcpy(keep, p, ln); p = h1_song(&sn); memcpy(keep + ln, p, sn); sn += ln; }
    h1_init(44100); go(100); h1_state_load(state, n); CHECK(!h1_loop_load(keep, sn), "loads"); go(100);
    play(4); CHECK(lay_len[0] == 1 && lay_len[1] == 4 && IS(1, "2020") && IS(2, "1000"), "lengths and PLAYS are kept");
    for (i = 0; i < NLAYER; i++) { lay_len[i] = i < 2 ? 3072 : 0; lay_place.l[i].every = LAY_ONCE; }
    st.seq[1] = 2; go(100);
    play(8); CHECK(IS(1, "20002000") && IS(2, "10001000"), "one from before: as it sounded");
    /* under a longer loop */
    two(); tap(H1_BTN_REC); at(0); key(2); tap(H1_BTN_REC);
    hold(H1_BTN_SEQ, 700); CHECK(st.seq[0] == SEQ_LOOP, "LOOP"); inst(5); st.seq[1] = 3;
    tap(H1_BTN_REC); key(12);
    for (i = 0; i < 1200 && (eng_seq_info(&si), si.loop_state != LOOP_PLAY); i++) go(10);
    CHECK(si.lbars == 8.0f && si.pbars == 4.0f, "eight bars over four");
    play(8); CHECK(IS(1, "22222222") && IS(2, "10001000") && IS(3, "10000000"), "each as long as it is");
    CHECK(!strcmp(shows(1, 2, &max), "PLAYS REPEAT") && max == 3, "PLAYS goes up to the loop's length");
    tracks(1, 2, 0); play(16); CHECK(IS(1, "2000000020000000"), "ONCE is once in the loop");
    tracks(1, 2, 1); tracks(1, 0, 3); play(8); CHECK(IS(1, "00020002"), "EVERY 4 from bar 4");
    /* LAYERS off: one pattern, BARS its length, as ever */
    h1_init(44100); go(100); st.glo[0] = 240; st.seq[4] = 1; hold(H1_BTN_SEQ, 700); st.seq[6] = 0; bars(0);
    tap(H1_BTN_REC); at(0); key(7); tap(H1_BTN_REC); bars(1); eng_seq_info(&si);
    CHECK(si.nsteps == 32 && si.pbars == 2.0f, "LAYERS off: BARS is the pattern's");
    /* one gives way for another: it fades where it is, and a drum struck again on its track is one drum */
    { int k, n = 0, q = 0, most = 0; uint8_t on[NVOICE], nt[NVOICE];
      h1_init(44100); go(100); st.glo[0] = 240; st.seq[4] = 1; hold(H1_BTN_SEQ, 700); st.seq[6] = 1; inst(4); bars(0);
      tap(H1_BTN_REC); for (k = 0; k < 16; k += 2) { at(k); key(7); } tap(H1_BTN_REC);
      for (k = 0; k < 40; k++) { go(500); for (n = i = 0; i < NVOICE; i++) n += voices[i].stage != 0; if (!n) break; }    /* (those of writing them) */
      h1_button(H1_BTN_PLAY, 1); h1_button(H1_BTN_PLAY, 0);
      for (k = 0; k < 400; k++) { go(5); for (n = i = 0; i < NVOICE; i++) n += voices[i].stage && !voices[i].quick; if (n > most) most = n; }
      CHECK(most == 1, "a drum again and again: one at a time");
      quiet(); go(3000); inst(1);
      for (k = 0; k < 8; k++) h1_key(k * 2, 1);
      go(300);
      for (n = i = 0; i < NVOICE; i++) { n += voices[i].stage && voices[i].gate; on[i] = voices[i].gate; nt[i] = voices[i].note; }
      CHECK(n == 8, "eight of KOI held");
      h1_key(17, 1); go(4);
      for (n = i = 0; i < NVOICE; i++) { n += on[i] && voices[i].gate && voices[i].note != nt[i]; q += on[i] && !voices[i].gate; }
      CHECK(!n && q == 1, "a ninth: one fades where it was, none jumps to the new note");
      go(60); for (n = i = 0; i < NVOICE; i++) n += voices[i].stage != 0;
      CHECK(n == 8, "and is gone"); }
    printf("steps: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
