/* CHORDS (core/chords.c), on the core alone. Run by tests/run_tests.sh.
 *
 *   ARP      a tap opens its page on the way up; held, CHORDS on, and off
 *   a key    four notes of the key's chord, let go of together; C# D# the set's order; F# G# A# alter; a kit's keys its drums
 *   SPREAD   in every set and COLOR: four notes, the same each time a key is played, each SPREAD its own
 *   STRUM    the notes one after another; let go of early the rest never come; with HOLD they all do
 *   HOLD     the chord stays until the next, OCT moves the one held, HUSH and an instrument change leave none
 *   a take   a chord snaps as one, its strum kept, and ends; one step in STEP; D# held is even
 *   saved    the knobs, through a power-off and an instrument's reset; not that it is on
 *   HOME     the river or the instrument's own picture, the knobs with it; a loop takes the notes */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

#define STRUM(v) (*chords_strum() = (v), chords_pack())
static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u)
            h1_frame(ms += 17);
    }
}
static int held(uint32_t *pcs)                   /* notes held, and their pitch classes */
{
    int i, n = 0;
    uint32_t m = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate) {
            n++;
            m |= 1u << (voices[i].note % 12);
        }
    if (pcs) *pcs = m;
    return n;
}
static int low(void) { int i, n = 127; for (i = 0; i < NVOICE; i++) if (voices[i].stage && voices[i].gate && voices[i].note < n) n = voices[i].note; return n; }
/* every note struck, when and which, since log_n was put to 0 */
static struct { float ms; int note, loop; } logd[256];
static int log_n;
static void watch(int msec)
{
    static uint32_t ser[NVOICE];
    static int32_t out[128];
    uint32_t end = frames + (uint32_t)imax(msec, 0) * 441u / 10u;
    int i;
    for (i = 0; i < NVOICE && !log_n; i++)
        ser[i] = voices[i].serial;
    while (frames < end) {
        h1_render(out, 32);
        frames += 32;
        for (i = 0; i < NVOICE; i++)
            if (voices[i].serial != ser[i]) {
                ser[i] = voices[i].serial;
                if (log_n < 256) {
                    logd[log_n].ms = (float)frames / 44.1f;
                    logd[log_n].note = voices[i].note;
                    logd[log_n++].loop = voices[i].seq;
                }
            }
        if (frames / 750u != (frames - 32) / 750u)
            h1_frame(ms += 17);
    }
}
static int arp_lit(void)                         /* the ARP button over two seconds: 0 dark, 2 steady, 1 blinking */
{
    int i, n = 0;
    for (i = 0; i < 100; i++) {
        go(20);
        n += h1_button_leds() >> H1_BTN_ARP & 1u;
    }
    return n == 100 ? 2 : n > 0;
}
static void hold(int b, int t) { h1_button(b, 1); go(t); h1_button(b, 0); go(40); }
#define PC(a, b, c, d) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d))

int main(void)
{
    static const uint8_t W[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    static const uint32_t C7[7] = {PC(5, 9, 0, 4), PC(7, 11, 2, 5), PC(9, 0, 4, 7), PC(11, 2, 5, 9), PC(0, 4, 7, 11), PC(2, 5, 9, 0), PC(4, 7, 11, 2)};
    uint32_t m;
    int i, k, r, s, c, p, bad = 0, moved = 0, same = 0;
    h1_init(44100);
    go(1500);
    hold(H1_BTN_ARP, 60);
    CHECK(ui_page() == PG_ARP, "a tap of ARP opens its page");
    hold(H1_BTN_ARP, 60);
    CHECK(ui_page() == PG_HOME && !chords_on(), "and again, home");
    h1_key(7, 1); go(100);
    CHECK(held(&m) == 1 && m == 1u, "off: a key is a note");
    h1_key(7, 0); go(100);
    CHECK(arp_lit() == 0, "the ARP button dark");
    st.ip[st.inst].arp[0] = 1;
    CHECK(arp_lit() == 1, "with the ARP on it blinks");
    hold(H1_BTN_ARP, 700);
    CHECK(chords_on() && ui_page() == PG_HOME, "ARP held: CHORDS on");
    CHECK(arp_lit() == 2, "and the button steady, the ARP on");
    st.ip[st.inst].arp[0] = 0;
    CHECK(arp_lit() == 2, "or off");
    CHECK(h1_key_leds() == 1u << 7, "home lit to start from");
    STRUM(0);
    for (i = 0; i < 16; i++) {
        h1_key_vel(W[i], 1, 90); go(100);
        CHECK(held(&m) == 4 && m == C7[i % 7], "a white key: the four notes of its seventh chord");
        CHECK(h1_key_leds() >> W[i] & 1u, "its key lit");
        h1_key(W[i], 0); go(100);
        CHECK(held(0) == 0, "and let go of together");
    }
    h1_key(13, 1); go(100);
    CHECK(held(0) == 0, "F# alone: nothing");
    h1_key(13, 0);
    h1_key(7, 1); go(60); h1_key(9, 1); go(60);
    CHECK(held(&m) == 4 && m == C7[5], "the next key takes over");
    h1_key(7, 0); go(60);
    CHECK(held(0) == 4, "the first one let go of changes nothing");
    h1_key(9, 0); go(60);
    CHECK(held(0) == 0, "the second does");

    for (s = 0; s < 20; s++)                     /* every set, colour and spread, the keys going round */
        for (c = 0; c < 13; c++) {
            uint8_t was[8][4];
            r = (s * 5 + c * 7) % 16;
            chords_turn(3, s); chords_turn(0, c);
            st.keys[0] = (uint8_t)((s + c) % 12);
            for (p = 0; p < 8; p++) {
                chords_turn(1, p);
                for (i = 0; i < 2; i++) {        /* after one key, and after another */
                    uint8_t got[NVOICE];
                    int n = 0, j;
                    h1_key(W[(r + 3 + i * 6) % 16], 1); go(6); h1_key(W[(r + 3 + i * 6) % 16], 0); go(6);
                    h1_key(W[r], 1); go(6);
                    for (j = 0; j < 128; j++)
                        for (k = 0; k < NVOICE; k++)
                            if (voices[k].stage && voices[k].gate && voices[k].note == j) got[n++] = (uint8_t)j;
                    if (n != 4 || got[0] == got[1] || got[1] == got[2] || got[2] == got[3] || got[0] < 12 || got[3] > 112) bad++;
                    else if (!i) memcpy(was[p], got, 4);
                    else moved += memcmp(was[p], got, 4) != 0;
                    h1_key(W[r], 0); go(6);
                }
                for (i = 0; i < p; i++)
                    same += !memcmp(was[i], was[p], 4);
            }
        }
    CHECK(!bad, "every chord: four different notes, in range");
    CHECK(!moved, "a key's chord is the same notes whatever was played before it");
    CHECK(!same, "and every SPREAD sets it another way");
    st.keys[0] = st.keys[1] = 0;
    chords_turn(0, 6); chords_turn(1, 5);

    {                                            /* SPREAD, on C: from the root up */
        static const uint8_t V[8][4] = {{0, 4, 7, 11}, {4, 7, 11, 12}, {7, 11, 12, 16}, {0, 5, 9, 16}, {0, 8, 15, 19}, {0, 7, 11, 16}, {0, 7, 16, 23}, {0, 16, 19, 23}};
        static const int8_t LOW[8] = {0, 4, 7, -5, -8, 0, 0, -12};
        for (p = 0; p < 8; p++) {
            const char *t;
            int v, max, ok = 1;
            chords_turn(3, 0);
            h1_key(7, 1); go(60);
            chords_turn(1, p); go(60);           /* (while it is held: it takes the new shape) */
            for (i = 0; i < 4; i++) {
                int want = 48 + (LOW[p] < 0 ? LOW[p] + V[p][i] : V[p][i]), there = 0;
                for (k = 0; k < NVOICE; k++) there |= voices[k].stage && voices[k].gate && voices[k].note == want;
                ok &= there;
            }
            chords_knob(1, &v, &max, &t);
            CHECK(ok && held(0) == 4, "SPREAD's shape, taken at once by the chord held");
            CHECK(v == p && max == 7 && t && t[0], "and it has a name");
            h1_key(7, 0); go(60);
        }
        chords_turn(1, 5);
    }

    {                                            /* the sets: what a key gives, in C, in sevenths */
        static const struct { uint8_t set, key; uint32_t pcs; const char *what; } K[] = {
            {1, 12, PC(5, 9, 0, 3), "DORIAN IV: F7"}, {2, 7, PC(0, 4, 7, 10), "MIXOLYDIAN I: C7"},
            {3, 18, PC(10, 1, 5, 8), "PHRYGIAN bVII: Bbm7"}, {4, 9, PC(2, 6, 9, 0), "LYDIAN II: D7"},
            {5, 12, PC(5, 8, 0, 3), "BORROWED iv: Fm7"}, {6, 14, PC(7, 11, 2, 5), "ANDALUSIAN V: G7"},
            {8, 18, PC(11, 2, 5, 8), "DIM DESCENT vii: Bdim7"}, {11, 11, PC(4, 8, 11, 2), "SECONDARY V/vi: E7"},
            {12, 18, PC(1, 5, 8, 11), "TRITONE bII: Db7"}, {13, 14, PC(7, 11, 3, 5), "ALTERED V: G7+5"},
            {14, 12, PC(11, 3, 6, 9), "COLTRANE VII: B7"}, {16, 11, PC(4, 8, 11, 3), "MEDIANTS III: EMAJ7"},
            {17, 9, PC(1, 4, 7, 10), "OMNIBUS #i: C#dim7"}, {19, 7, PC(0, 4, 7, 10), "BLUES I: C7"}};
        static const struct { uint8_t color, key; uint32_t pcs; const char *what; } Q[] = {
            {0, 7, 1u | 1u << 7, "POWER"}, {1, 7, 1u | 1u << 4 | 1u << 7, "TRIADS"}, {2, 7, 1u | 1u << 2 | 1u << 7, "SUS 2"},
            {3, 7, 1u | 1u << 5 | 1u << 7, "SUS 4"}, {3, 12, 1u << 5 | 1u << 7 | 1u, "SUS 4 on IV: SUS 2, in the key"},
            {4, 7, PC(0, 4, 7, 2), "ADD 9"}, {5, 7, PC(0, 4, 7, 9), "SIXTHS"}, {5, 16, PC(9, 0, 4, 7), "SIXTHS on vi: its seventh, in the key"},
            {7, 7, 1u | 1u << 4 | 1u << 11, "SHELLS"}, {8, 14, PC(7, 11, 9, 5), "NINTHS on V"}, {8, 11, PC(4, 7, 11, 2), "NINTHS on iii: its seventh"},
            {9, 9, PC(2, 5, 0, 7), "ELEVENTHS on ii"}, {10, 9, PC(2, 7, 0, 5), "FOURTHS on ii"}, {10, 7, PC(0, 5, 11, 4), "FOURTHS on I, in the key"},
            {11, 7, PC(0, 7, 2, 9), "FIFTHS"}, {12, 12, PC(5, 0, 4, 7), "SLASH on IV: C/F"}, {12, 7, PC(0, 7, 11, 2), "SLASH on I: G/C"},
            {12, 9, PC(2, 9, 0, 4), "SLASH on ii: Am/D"}, {12, 14, PC(7, 2, 5, 9), "SLASH on V: Dm/G"}, {12, 18, PC(11, 5, 9, 0), "SLASH on vii: F/B"}};
        for (i = 0; i < (int)(sizeof K / sizeof K[0]); i++) {
            chords_turn(3, K[i].set);
            h1_key(K[i].key, 1); go(60);
            CHECK(held(&m) == 4 && m == K[i].pcs, K[i].what);
            h1_key(K[i].key, 0); go(60);
        }
        chords_turn(3, 0);
        for (i = 0; i < (int)(sizeof Q / sizeof Q[0]); i++) {
            chords_turn(0, Q[i].color);
            h1_key(Q[i].key, 1); go(60);
            CHECK(held(&m) == 4 && m == Q[i].pcs, Q[i].what);
            h1_key(Q[i].key, 0); go(60);
        }
        chords_turn(0, 12);
        for (p = 0; p < 8; p++) {
            chords_turn(1, p);
            h1_key(12, 1); go(60);
            CHECK(low() % 12 == 5, "C/F: F at the bottom, whatever SPREAD is");
            h1_key(12, 0); go(60);
        }
        chords_turn(1, 5);
        for (i = 0; i < 3; i++) {
            static const uint8_t MODKEY[3] = {13, 15, 17};
            const uint32_t WANT[3] = {PC(5, 0, 3, 7), PC(5, 0, 4, 10), 1u << 5 | 1u | 1u << 7};
            h1_key(12, 1); go(60); h1_key(MODKEY[i], 1); go(60); h1_key(MODKEY[i], 0); go(60);
            CHECK(held(&m) == 4 && m == WANT[i] && low() % 12 == 5, "C/F with F#, G#, A#: Cm/F, C7/F, CSUS4/F");
            h1_key(12, 0); go(60);
        }
        chords_turn(0, 6);
        chords_turn(3, 18);                      /* CHROMATIC BASS: C, C/B, C/Bb .. */
        for (i = 0; i < 6; i++) {
            static const uint8_t KEY[6] = {7, 9, 11, 12, 14, 16};
            h1_key(KEY[i], 1); go(60);
            held(&m);
            CHECK(low() % 12 == (12 - i) % 12 && (m & 0x11u) == 0x11u, "CHROMATIC BASS: the bass goes down, C and E stay");
            h1_key(KEY[i], 0); go(60);
        }
    }

    {                                            /* C# D#: the order; lights; a bar at a time */
        static const uint32_t AX[4] = {PC(0, 4, 7, 11), PC(5, 9, 0, 4), PC(11, 2, 5, 9), PC(4, 7, 11, 2)};
        chords_turn(3, 0);
        chords_turn(3, 10);
        for (i = 0; i < 8; i++) {
            h1_key(10, 1); go(60);
            CHECK(held(&m) == 4 && (i > 3 && i < 7 ? m != AX[0] : m == AX[i % 7]), "D#: CIRCLE, I IV vii iii .., round and round");
            h1_key(10, 0); go(60);
        }
        h1_key(8, 1); go(60);
        CHECK(held(&m) == 4 && m == PC(7, 11, 2, 5), "C#: back");
        h1_key(8, 0); go(60);
        h1_key(12, 1); go(60); h1_key(12, 0); go(60);
        CHECK(h1_key_leds() == (1u << 6 | 1u << 18), "played by hand: vii lit after IV");
        h1_key(10, 1); go(60);
        CHECK(held(&m) == 4 && m == AX[2], "and D# goes on from there");
        h1_key(10, 0); go(60);
        st.glo[0] = 240;                         /* a bar a second */
        for (i = 0; i < 4; i++) { h1_key(10, 1); go(60); h1_key(10, 0); go(60); }
        h1_key(22, 1); go(500);
        CHECK(held(&m) == 4 && m == AX[0], "D# held: the first");
        go(1000);
        CHECK(held(&m) == 4 && m == AX[1], "a bar on, the next");
        go(1000);
        CHECK(held(&m) == 4 && m == AX[2], "and the next");
        h1_key(22, 0); go(100);
        CHECK(held(0) == 0, "let go of, it stops");
        go(1200);
        CHECK(held(0) == 0, "and stays stopped");
        st.glo[0] = 112;
        chords_turn(3, 19); chords_turn(2, 6);    /* 12 BAR, from its first, a D# at a time */
        for (i = 0, k = 0; i < 12; i++) {
            static const uint8_t B[12] = {0, 0, 0, 0, 5, 5, 0, 0, 7, 5, 0, 7};
            h1_key(10, 1); go(40); held(&m); h1_key(10, 0); go(40);
            k += m == (1u << B[i] | 1u << (B[i] + 4) % 12 | 1u << (B[i] + 7) % 12 | 1u << (B[i] + 10) % 12);
        }
        chords_turn(2, 0); go(60);
        CHECK(k == 12, "12 BAR: all twelve");
        chords_turn(3, 0);
    }

    h1_key(13, 1); h1_key(7, 1); go(60);         /* F# G# A# */
    CHECK(held(&m) == 4 && m == PC(0, 3, 7, 10), "F# held: C is Cm7");
    h1_key(7, 0); h1_key(13, 0); go(60);
    h1_key(9, 1); go(60); h1_key(13, 1); go(60);
    CHECK(held(&m) == 4 && m == PC(2, 6, 9, 0), "struck over Dm7: D7");
    h1_key(13, 0); go(60); h1_key(13, 1); go(60);
    CHECK(held(&m) == 4 && m == PC(2, 5, 9, 0), "and again: back");
    h1_key(13, 0); h1_key(9, 0); go(60);
    h1_key(15, 1); h1_key(7, 1); go(60);
    CHECK(held(&m) == 4 && m == PC(0, 4, 7, 10), "G#: C7");
    h1_key(7, 0); h1_key(15, 0); go(60);
    h1_key(17, 1); h1_key(7, 1); go(60);
    CHECK(held(&m) == 4 && m == (1u | 1u << 5 | 1u << 7), "A#: CSUS4");
    h1_key(7, 0); h1_key(17, 0); go(60);
    CHECK(held(0) == 0, "nothing left");

    for (i = 0; i < 2; i++) {                    /* all five are taps over a key held; and over what HOLD keeps */
        const char *t = i ? "tapped over HOLD's chord, it stays" : "tapped over a key held, it stays";
        uint8_t n0[NVOICE], n1[NVOICE];
        int a, b;
        st.keys[3] = (uint8_t)i;
        chords_turn(3, i ? 10 : 0);              /* (a set with an order, and one with none) */
#define TAP(key) (h1_key(key, 1), go(60), h1_key(key, 0), go(200), held(&m))
#define NOTES(to) memset(to, 0, NVOICE); b = 0; for (a = 0; a < 128; a++) for (k = 0; k < NVOICE; k++) if (voices[k].stage && voices[k].gate && voices[k].note == a && b < NVOICE) to[b++] = (uint8_t)a
        h1_key(7, 1); go(60);
        if (i) { h1_key(7, 0); go(60); }
        NOTES(n0);
        CHECK(TAP(15) == 4 && m == PC(0, 4, 7, 10), t);       /* G#: C7 */
        CHECK(TAP(8) == 4 && m == PC(0, 4, 7, 11), "and C# takes it back");
        NOTES(n1);
        CHECK(!memcmp(n0, n1, sizeof n0), "to the very same notes");
        CHECK(TAP(13) == 4 && m == PC(0, 3, 7, 10), t);       /* F#: Cm7 */
        CHECK(TAP(17) == 4, t);
        CHECK(TAP(8) == 4 && m == PC(0, 4, 7, 11), "C# takes all of it back at once");
        CHECK(TAP(10) == 4 && m != PC(0, 4, 7, 11), t);       /* D#: another chord */
        CHECK(TAP(8) == 4 && m == PC(0, 4, 7, 11), "D#, then C#: back");
        if (i) hold(H1_BTN_HOME, 800); else { h1_key(7, 0); go(60); }
        CHECK(held(0) == 0, "the white key let go of (or HUSH), it all stops");
    }
    st.keys[3] = 0;
    chords_turn(3, 0);
    h1_key(7, 1); go(60); h1_key(10, 1); go(60); h1_key(7, 0); go(100);
    CHECK(held(0) == 4, "the white key let go of first: D# still down has it");
    h1_key(10, 0); go(60);
    CHECK(held(0) == 0, "until it is let go of too");
    st.glo[0] = 240;                             /* D# held over a white key: on every bar, and let go of it stays */
    chords_turn(3, 10);
    h1_key(7, 1); go(60); h1_key(10, 1); go(1500);
    h1_key(10, 0); go(1500);
    CHECK(held(&m) == 4 && m == PC(11, 2, 5, 9), "D# held over a key: a bar on; let go of, it stops there");
    h1_key(7, 0); go(60);
    CHECK(held(0) == 0, "and the key ends it");
    st.glo[0] = 112;
    chords_turn(3, 0);

    STRUM(100);                         /* STRUM: 80 ms apart */
    h1_key(7, 1); go(40);
    CHECK(held(0) == 1, "STRUM: the lowest first");
    go(80);
    CHECK(held(0) == 2, "then the next");
    h1_key(7, 0); go(400);
    CHECK(held(0) == 0, "let go of early: the rest never come");
    h1_key(7, 1); go(400);
    CHECK(held(0) == 4, "held: all four");
    h1_key(7, 0); go(60);
    st.keys[3] = 1;
    h1_key(9, 1); go(20); h1_key(9, 0); go(400);
    CHECK(held(&m) == 4 && m == C7[5], "HOLD: tapped, the whole chord stays");
    h1_key(7, 1); go(400); h1_key(7, 0); go(100);
    CHECK(held(&m) == 4 && m == C7[4], "until the next");
    hold(H1_BTN_HOME, 800);
    CHECK(held(0) == 0, "HUSH");
    st.keys[3] = 0;
    STRUM(0);

    h1_key(7, 1); go(60);
    k = low();
    hold(H1_BTN_OCTUP, 40);
    CHECK(held(0) == 4 && low() == k + 12, "OCT+ moves the chord held");
    h1_key(7, 0); go(60);
    CHECK(held(0) == 0, "and it lets go");
    hold(H1_BTN_OCTDN, 40);

    k = KNOBS_NOW(st.inst)[0];
    h1_encoder(H1_ENC_K1, 3);
    CHECK(KNOBS_NOW(st.inst)[0] == k, "the river: K1 is COLOR");
    hold(H1_BTN_HOME, 60);
    CHECK(!chords_view() && chords_live(), "HOME: the instrument's picture, the chords still on");
    h1_encoder(H1_ENC_K1, k > 50 ? -3 : 3);
    CHECK(KNOBS_NOW(st.inst)[0] != k, "and its knobs");
    hold(H1_BTN_HOME, 60);
    CHECK(chords_view(), "and back");

    h1_key(7, 1); go(60);
    h1_encoder(H1_ENC_PRESET, 1); go(300);
    CHECK(held(0) == 0, "an instrument change lets go");
    h1_key(7, 0); go(60);
    for (i = 0; insts[i] != &inst_bonk; i++) ;
    h1_control_set(H1_ENC_PRESET, i); go(300);
    CHECK(chords_on() && !chords_live(), "a kit has no chords");
    k = (int)eng_loop_used();
    h1_key(7, 1); go(5);
    CHECK(held(0) == 1, "its keys are its drums");
    h1_key(7, 0); go(100);
    h1_control_set(H1_ENC_PRESET, 0); go(300);
    CHECK(chords_live(), "the next instrument has them again");

    h1_button(H1_BTN_REC, 1); h1_button(H1_BTN_REC, 0); go(50);
    h1_key(7, 1); go(200); h1_key(7, 0); go(100);
    CHECK(eng_loop_used() == k + 8, "a take has the four notes");
    h1_button(H1_BTN_PLAY, 1); h1_button(H1_BTN_PLAY, 0); go(100);
    st.ip[st.inst].arp[0] = 1;
    h1_key(7, 1); go(700);
    CHECK(held(0) <= 2, "the ARP plays them one by one");
    h1_key(7, 0); go(400);
    CHECK(held(0) == 0, "and stops");
    st.ip[st.inst].arp[0] = 0;
    {                                            /* a take: played early and late, held and tapped, at three tempos */
        static const uint8_t KEY[4] = {7, 16, 12, 14}, BPM[3] = {90, 120, 173};
        static const int OFF[4] = {0, -45, 38, 55};
        int b, lay, len, q, split = 0, uneven = 0, short_ = 0, hung = 0, count = 0;
        eng_post(EV_CLEAR, 0); go(50);
        st.seq[1] = 0;                           /* one bar */
        chords_turn(3, 0); chords_turn(0, 6); chords_turn(1, 5); STRUM(25);
        for (lay = 0; lay < 2; lay++)
            for (b = 0; b < 3; b++)
                for (len = 0; len < 2; len++) {
                    float beat = 60000.0f / BPM[b], t = 0.0f;
                    st.seq[6] = (uint8_t)lay; st.glo[0] = BPM[b]; go(60);
                    hold(H1_BTN_REC, 40);
                    for (q = 0; q < 4; q++) {
                        float at = q * beat + OFF[q], down = len ? 75.0f : beat * 0.8f - 60.0f;
                        watch((int)(at - t));
                        h1_key(KEY[q], 1); watch((int)down); h1_key(KEY[q], 0);
                        t = (float)(int)(at - t) + t + (float)(int)down;
                    }
                    watch((int)(4.0f * beat - t) - 100);      /* nearly round to the start */
                    log_n = 0;
                    watch((int)(4.0f * beat));
                    for (q = 0, k = 0; k < log_n; q++) {     /* chord by chord: a gap over 90 ms is the next */
                        int n = 1;
                        while (k + n < log_n && logd[k + n].ms - logd[k].ms < 90.0f) {
                            float gap = logd[k + n].ms - logd[k + n - 1].ms;
                            if (absf(gap - 20.0f) > 3.0f + 0.5f * 60000.0f / 96.0f / BPM[b]) uneven++;   /* (a tick, and a block or two) */
                            n++;
                        }
                        if (n != 4) split++;
                        k += n;
                    }
                    count += q;
                    if (q != 4) short_++;
                    if (len) {                               /* tapped: silent again before each next */
                        watch((int)(beat * 0.75f));
                        if (held(0)) hung++;
                    }
                    hold(H1_BTN_PLAY, 40);
                    eng_post(EV_CLEAR, 0); go(50);
                    if (held(0)) hung++;
                }
        CHECK(!split && !short_ && count == 48, "a take: every chord comes back whole, one a beat");
        CHECK(!uneven, "its strum as it was struck");
        CHECK(!hung, "and none of it hangs");
        st.glo[0] = 120;
        log_n = 0;
        chords_turn(3, 10);
        h1_key(10, 1); watch(8300); h1_key(10, 0); go(60);
        for (k = 4; k < log_n; k++)
            if (absf(logd[k].ms - logd[k - 4].ms - 2000.0f) > 5.0f) break;
        CHECK(log_n == 20 && k == log_n, "D# held: a bar apart, to 5 ms");
        hold(H1_BTN_REC, 40);                    /* D# held over a loop: on its bar lines, wherever it was pressed */
        h1_key(7, 1); go(300); h1_key(7, 0);
        go(2500);
        CHECK(eng_bar() >= 0.0f, "a loop plays");
        for (q = 0; q < 3; q++) {
            static const float AT[3] = {3.75f, 1.0f, 3.0f}, FIRST_IN[3] = {4.25f, 3.0f, 5.0f};       /* beats: a little early is the bar it was meant for */
            uint32_t newest = 0;                 /* the last note struck by hand (not one the loop took the voice of) */
            int changes = 0, off = 0;
            float first = 0.0f, last = 0.0f, t0, b0;
            while (absf(eng_bar() - AT[q]) > 0.05f) go(5);
            b0 = eng_bar();
            t0 = (float)frames / 44.1f;
            h1_key(10, 1); go(150);
            for (i = 0; i < 1300; i++) {
                uint32_t n = newest;
                watch(5);
                for (k = 0; k < NVOICE; k++) if (voices[k].stage && voices[k].gate && !voices[k].seq && voices[k].stamp > n) n = voices[k].stamp;
                if (n != newest && (float)frames / 44.1f - t0 > 200.0f) {
                    float bar = eng_bar(), d = bar > 2.0f ? 4.0f - bar : bar;
                    float at = ((float)frames / 44.1f - t0) / 500.0f + b0 - AT[q];
                    if (!changes) first = at;
                    if (!changes || at - last > 1.0f) changes++;       /* (its other notes are the strum) */
                    last = at;
                    if (d > 0.17f) off++;        /* (the strum: 60 ms) */
                }
                newest = n;
            }
            h1_key(10, 0); go(60);
            CHECK(changes == 3 && !off, "D# held over a loop: it changes on the bar lines");
            CHECK(absf(first - FIRST_IN[q]) < 0.15f, "the first of them the one it was pressed for");
        }
        hold(H1_BTN_PLAY, 40);
        eng_post(EV_CLEAR, 0); go(50);
        st.seq[0] = SEQ_STEP;                    /* STEP, written while it plays: a chord in one step */
        eng_post(EV_SEQ_MODE, 0); go(40);
        hold(H1_BTN_REC, 40); hold(H1_BTN_PLAY, 40);
        STRUM(60);
        for (q = 0; q < 6; q++) { h1_key(KEY[q & 3], 1); go(290); h1_key(KEY[q & 3], 0); go(37); }
        for (split = 0, q = 0, i = 0; i < NSTEP; i++) {
            for (k = 0; k < NSNOTE && st.steps[i][k]; k++) ;
            split += k % 4 != 0;
            q += k;
        }
        CHECK(q >= 16 && !split, "STEP: each chord in one step");
        hold(H1_BTN_PLAY, 40); hold(H1_BTN_REC, 40);
        eng_post(EV_CLEAR, 0);
        st.seq[0] = SEQ_LOOP;
        eng_post(EV_SEQ_MODE, 0); go(40);
        chords_turn(3, 0);
    }

    h1_key(7, 1); go(60);
    STRUM(77);
    hold(H1_BTN_ARP, 700);
    CHECK(!chords_on() && held(0) == 0, "ARP held again: off, and nothing left sounding");
    h1_key(7, 0); go(60);
    {                                            /* saved */
        static uint8_t keep[4096];
        uint32_t n;
        const void *p0;
        int v[4], max;
        const char *t;
        chords_turn(0, 8); chords_turn(1, 7); chords_turn(2, 5); chords_turn(3, 14);
        h1_control_set(H1_ENC_PRESET, 0); go(100);
        hold(H1_BTN_ENV, 2500);
        p0 = h1_state(&n);
        memcpy(keep, p0, n);
        h1_init(44100); go(100);
        chords_knob(3, &v[3], &max, &t);
        CHECK(v[3] == 0 && !strcmp(t, "MAJOR"), "a new h1: the first set");
        CHECK(!h1_state_load(keep, n), "the state loads");
        go(100);
        for (i = 0; i < 4; i++) chords_knob(i, &v[i], &max, &t);
        CHECK(v[0] == 8 && v[1] == 7 && v[2] == 5 && v[3] == 14 && !strcmp(t, "COLTRANE"), "the four knobs are kept, through ENV's reset too");
        CHECK(!chords_on(), "and CHORDS starts off");
        ((H1State *)keep)->ip[0].mix[1] = ((H1State *)keep)->ip[0].mix[2] = ((H1State *)keep)->ip[1].mix[1] = ((H1State *)keep)->ip[1].mix[2] = ((H1State *)keep)->ip[2].mix[2] = 0;
        h1_state_load(keep, n); go(100);
        for (i = 0; i < 4; i++) chords_knob(i, &v[i], &max, &t);
        CHECK(v[0] == 6 && v[1] == 5 && v[2] == 0 && v[3] == 0, "a state from before CHORDS: as new");
        ((H1State *)keep)->ip[0].mix[1] = ((H1State *)keep)->ip[0].mix[2] = ((H1State *)keep)->ip[1].mix[1] = ((H1State *)keep)->ip[1].mix[2] = ((H1State *)keep)->ip[2].mix[2] = 255;
        h1_state_load(keep, n); go(100);
        for (i = 0; i < 4; i++) { chords_knob(i, &v[i], &max, &t); CHECK(v[i] >= 0 && v[i] <= max, "any bytes there: in range"); }
    }
    printf("chords: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
