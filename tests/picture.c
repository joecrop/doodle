/* A picture is moved by its own instrument alone: with a loop, B-SIDE's band or a progression going on another one, every
 * picture is drawn as it is in silence; and its own notes still move it. */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
static uint32_t ms; static int n, fails; static f32 rest[NINST];
#define CHECK(c, ...) do { n++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void go(int k) { static int32_t b[735 * 2]; while (k--) { ms += 17; h1_render(b, 735); h1_frame(ms); } }
static void to(int inst) { h1_control_set(H1_ENC_PRESET, inst); }      /* (-DI_FIRST=0: insts[]'s order) */
static void tap(int b) { h1_button(b, 1); go(2); h1_button(b, 0); go(2); }
static void look(Vis *v) { memset(v, 0, sizeof *v); eng_snapshot(v); }
static void loop_on(int inst)                    /* two bars of eighths on it, played round */
{
    int i;
    h1_init(44100); st.seq[1] = 0; go(4); to(inst); go(30);
    tap(H1_BTN_REC);
    for (i = 0; i < 9; i++) { h1_key_vel(5 + i, 1, 110); go(8); h1_key(5 + i, 0); go(8); }
    go(120);
}
static int alone(const char *what, int inst, int k)       /* nothing of anyone else's in what it is given, from its first frame on */
{
    static Vis a, b; int i, j, bad = 0;
    to(inst); look(&a);
    for (j = 0; j < k; j++) {
        go(1); look(&b);
        for (i = 0; i < NVOICE; i++)
            bad += b.v[i].on || b.v[i].serial != a.v[i].serial;
        bad += b.notes != a.notes || b.hand != a.hand || (j > 30 && b.level > 1.6f * rest[inst] + 0.003f);
    }
    CHECK(!bad, "%s: %s's picture is moved by it (%d)", what, insts[inst]->name, bad);
    return bad;
}
int main(void)
{
    static const int ON[3] = {1, 4, 14}; int i, k;
    static Vis v;
    for (i = 0; i < NINST - 1; i++) {            /* a key on it moves it */
        h1_init(44100); go(4); to(i); for (k = 0; k < 90; k++) { go(1); look(&v); if (k > 40) rest[i] = maxf(rest[i], v.level); } { uint32_t a = v.notes, h = v.hand; int on = 0, j; f32 lv = 0;
        h1_key_vel(7, 1, 120); for (j = 0; j < 12; j++) { go(1); look(&v); on |= v.v[0].on | v.v[1].on | v.v[2].on | v.v[3].on | v.v[4].on | v.v[5].on | v.v[6].on | v.v[7].on | v.v[8].on | v.v[9].on | v.v[10].on | v.v[11].on; lv = maxf(lv, v.level); }
        h1_key(7, 0); go(i == 10 || i == 14 ? 600 : 4);      /* (BARD's drone and MOCHI's ring are their own: to the end) */
        CHECK(v.notes == a + 1 && v.hand == h + 1 && on && lv > 0.002f, "a key moves %s (%d %d %g)", insts[i]->name, (int)(v.notes - a), on, lv); }
    }
    for (k = 0; k < 3; k++) {                    /* KOI, BONK, MOCHI going round */
        loop_on(ON[k]);
        for (i = 0; i < NINST; i++)
            if (i != ON[k]) alone("a loop", i, 45);
        to(ON[k]); look(&v); { uint32_t was = v.notes; go(150); look(&v); CHECK(v.notes > was, "its own loop moves %s", insts[ON[k]]->name); }
    }
    h1_init(44100); go(4); to(I_BAND); go(30); KNOBS_NOW(I_BAND)[3] = 100;       /* the band, its chords on MOCHI, its drums on BONK */
    h1_key_vel(5, 1, 110); go(60);
    for (i = 0; i < NINST - 1; i++) alone("the band", i, 90);
    printf("picture: %d checks, %d failed\n", n, fails);
    return fails != 0;
}
