/* h1 - BAND: an instrument that is a whole band. It is called B-SIDE. A key plays a chord (chords.c), on another instrument, and two
 * record players, the drums on one and a bass on the other, start with the first and follow every one after it. They play
 * on when another instrument is taken in hand, until PLAY or a hush.
 *
 *   K1 DRUMS   how loud each is, and at 0 off     the algorithms are its styles, which share the knobs
 *   K2 BASS
 *   K3 KEYS    which instrument has the chords    they sound as it stands (its algorithm, knobs, ENV, LFO and FX), at the
 *   K4 BUSY    how much they play                 volume of both, and are recorded and layered as BAND's
 *
 * The drums and the bass are not recorded: a chord a take has of it brings them along again (its cue: internal.h). A style
 * is two sets of steps for each drum (what is always played, and what comes in as BUSY goes up) and two lines for the
 * bass, played by BONK and a bass on another instrument, in voices of their own (SEQ_BAND), as those instruments stand.
 * With the loop or a pattern running they are in its bar.
 * The first half is the engine's (band_tick, from block()), the rest the main loop's. */
#include "internal.h"

enum { KICK, SNARE, HAT, OPEN, RIM, NHIT };
enum { HOLD = 1, ROOT, THIRD, FIFTH, OCTAVE };   /* a step of the bass; 0: nothing */
typedef struct Style {
    uint8_t swing, kit, bass;               /* swing: ticks an odd step comes late. kit: BONK's algorithm. bass: a part */
    uint8_t lev[2];                              /* the drums and the bass against the chords, in 64ths */
    uint16_t hit[NHIT][2];                       /* a bit a step, the first highest: always, and with BUSY */
    uint8_t line[2][8];                          /* a nibble a step: BUSY under a half, and over */
} Style;
#define I_BONK 4                                 /* (insts[]'s order) */
static const Style STYLE[] = {
    {4, 2, PART(6, 6), {38, 54}, /* LO-FI: DUST, TWANG */
     {{0x8280, 0x0021}, {0x0808, 0x0104}, {0xAAAA, 0x4111}, {0x0000, 0x0002}, {0x0000, 0x0000}},
     {{0x21, 0x11, 0x11, 0x11, 0x21, 0x11, 0x11, 0x11}, {0x21, 0x11, 0x11, 0x00, 0x21, 0x04, 0x10, 0x51}}},
    {2, 1, PART(6, 6), {42, 51}, /* SOUL: SNAP, TWANG */
     {{0x9020, 0x0101}, {0x0808, 0x0050}, {0xAAAA, 0x1144}, {0x0000, 0x0200}, {0x0000, 0x0000}},
     {{0x21, 0x10, 0x00, 0x00, 0x21, 0x41, 0x00, 0x00}, {0x21, 0x02, 0x00, 0x41, 0x00, 0x51, 0x41, 0x00}}},
    {0, 3, PART(6, 6), {30, 45}, /* BOSSA: WOOD, TWANG */
     {{0x9999, 0x0000}, {0x0000, 0x0000}, {0xAAAA, 0x5555}, {0x0000, 0x0000}, {0x9224, 0x0000}},
     {{0x21, 0x11, 0x11, 0x41, 0x21, 0x11, 0x11, 0x41}, {0x21, 0x10, 0x41, 0x41, 0x21, 0x10, 0x41, 0x41}}},
    {0, 2, PART(5, 2), {34, 82}, /* DISCO: DUST, URCHIN */
     {{0x8888, 0x0002}, {0x0808, 0x0102}, {0x8888, 0x5555}, {0x2222, 0x0000}, {0x0000, 0x0000}},
     {{0x20, 0x00, 0x20, 0x00, 0x20, 0x00, 0x20, 0x00}, {0x20, 0x50, 0x20, 0x50, 0x20, 0x50, 0x20, 0x50}}},
    {2, 0, PART(7, 5), {62, 69}, /* REGGAE: BOOM, LAVA */
     {{0x0080, 0x8000}, {0x0080, 0x0003}, {0xAAAA, 0x1111}, {0x0000, 0x0002}, {0x0808, 0x0000}},
     {{0x21, 0x11, 0x00, 0x00, 0x41, 0x11, 0x21, 0x11}, {0x00, 0x21, 0x21, 0x41, 0x00, 0x51, 0x41, 0x21}}},
    {0, 1, PART(5, 2), {36, 89}, /* FUNK: SNAP, URCHIN */
     {{0xA024, 0x0100}, {0x0808, 0x0141}, {0xAAAA, 0x5555}, {0x0000, 0x0200}, {0x0000, 0x0000}},
     {{0x21, 0x00, 0x20, 0x00, 0x21, 0x00, 0x41, 0x00}, {0x20, 0x02, 0x00, 0x50, 0x20, 0x40, 0x02, 0x50}}},
    {0, 0, PART(6, 6), {44, 37}, /* ROCK: BOOM, TWANG */
     {{0x80A0, 0x0201}, {0x0808, 0x0002}, {0xAAAA, 0x0000}, {0x0000, 0x0002}, {0x0000, 0x0000}},
     {{0x21, 0x11, 0x11, 0x11, 0x21, 0x11, 0x11, 0x11}, {0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x41, 0x51}}},
    {8, 2, PART(6, 6), {49, 39}, /* JAZZ: DUST, TWANG */
     {{0x8080, 0x1011}, {0x0000, 0x1102}, {0xBBBB, 0x0000}, {0x0000, 0x0000}, {0x2222, 0x0000}},
     {{0x21, 0x11, 0x41, 0x11, 0x21, 0x11, 0x41, 0x11}, {0x21, 0x31, 0x41, 0x51, 0x41, 0x31, 0x21, 0x41}}},
    {0, 1, PART(5, 2), {42, 83}, /* POP: SNAP, URCHIN */
     {{0x9080, 0x0220}, {0x0808, 0x0001}, {0xAAAA, 0x0044}, {0x0000, 0x0002}, {0x0000, 0x0000}},
     {{0x21, 0x11, 0x11, 0x11, 0x21, 0x11, 0x11, 0x11}, {0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x50}}},
    {0, 0, PART(7, 5), {31, 88}, /* HOUSE: BOOM, LAVA */
     {{0x8888, 0x0000}, {0x0808, 0x0000}, {0x0000, 0x5555}, {0x2222, 0x0000}, {0x0000, 0x2490}},
     {{0x00, 0x21, 0x00, 0x21, 0x00, 0x21, 0x00, 0x21}, {0x00, 0x20, 0x02, 0x10, 0x20, 0x20, 0x05, 0x10}}},
    {0, 0, PART(7, 5), {46, 76}, /* TRAP: BOOM, LAVA */
     {{0x8020, 0x0201}, {0x0080, 0x0000}, {0xAAAA, 0x0157}, {0x0000, 0x0000}, {0x0000, 0x0012}},
     {{0x21, 0x11, 0x11, 0x11, 0x00, 0x21, 0x11, 0x11}, {0x21, 0x11, 0x11, 0x02, 0x00, 0x21, 0x11, 0x50}}},
    {0, 1, PART(5, 2), {36, 95}, /* REGGAETON: SNAP, URCHIN */
     {{0x8888, 0x0000}, {0x1212, 0x0001}, {0x8888, 0x2222}, {0x0000, 0x0000}, {0x0000, 0x0000}},
     {{0x21, 0x11, 0x10, 0x21, 0x21, 0x11, 0x10, 0x41}, {0x20, 0x02, 0x00, 0x20, 0x20, 0x04, 0x00, 0x50}}},
    {2, 3, PART(6, 6), {57, 50}, /* COUNTRY: WOOD, TWANG */
     {{0x8080, 0x0020}, {0x0808, 0x5252}, {0xAAAA, 0x0000}, {0x0000, 0x0000}, {0x0000, 0x0000}},
     {{0x21, 0x10, 0x00, 0x00, 0x41, 0x10, 0x00, 0x00}, {0x21, 0x10, 0x31, 0x10, 0x41, 0x10, 0x31, 0x10}}},
};
typedef char a_name_and_steps_for_each[sizeof STYLE / sizeof *STYLE == NSTYLE ? 1 : -1];
static const char *const MORE[NSTYLE - 8] = {"POP", "HOUSE", "TRAP", "REGGAETON", "COUNTRY"};
const char *algo_name(int inst, int a) { return inst == I_BAND && a >= 8 ? MORE[a - 8] : insts[inst]->algo[a]; }
#define STEP 24                                  /* ticks */
#define FILL 0x00AFu                             /* the snare at the end of every eighth bar */
enum { K_DRUMS, K_BASS, K_KEYS, K_BUSY };
#define ME (I_BAND & (NSLOT - 1))                /* (built with the 808 there is no such instrument, and nothing here runs) */

static struct {
    volatile uint8_t run;
    volatile uint8_t cue;                        /* the chord they are on (0: none yet), and what is in it: */
    uint8_t pc, fifth, third;                    /* its lowest note, and what is over that */
    uint8_t lay;                                 /* the layer it came from (0: played), and how BAND stands there: */
    int algo;
    f32 k[4], g;                                 /* the knobs, 0..1, and its volume */
    uint8_t fresh;                               /* started, and yet to find where the bar is */
    int next, next_lay;                          /* a chord on its way, */
    f32 wait;                                    /* ticks until it is here (0: none) */
    volatile f32 pos;                            /* ticks into the bar */
    volatile int at, bar;                        /* the last step played (-1 none); bars since it began */
    f32 left;                                    /* ticks the bass still holds */
    int note;                                    /* it, or -1 */
    uint8_t part;
} B;

static const Style *style(void) { return &STYLE[(uint32_t)B.algo < NSTYLE ? B.algo : 0]; }
static int busy(void) { return (int)(B.k[K_BUSY] * 100.0f + 0.5f); }
static int steps(void) { return seq_bar_ticks() / STEP; }

/* how hard a drum is struck on a step, 0 not at all */
static SMALL int hit(int w, int s, int bar)
{
    static const uint8_t VEL[NHIT] = {115, 108, 64, 84, 88};
    const Style *y = style();
    uint32_t bit = 0x8000u >> (s & 15);
    int much = busy();
    if (w == SNARE && (bar & 7) == 7 && much >= 15 && (FILL & bit))
        return 72 + 4 * (s & 15) - 16;
    if (y->hit[w][0] & bit)
        return w != HAT ? VEL[w] : !(s & 3) ? 84 : much < 20 ? 0 : VEL[HAT];
    return (y->hit[w][1] & bit) && much > 50 + (s * 7 & 15) * 3 ? VEL[w] * 5 / 8 : 0;
}
static int line(int s) { return style()->line[busy() >= 50][s >> 1 & 7] >> (s & 1 ? 0 : 4) & 15; }
static SMALL int line_len(int s)
{
    int n = 1;
    while (n < 16 && (s & 15) + n < 16 && line(s + n) == HOLD)
        n++;
    return n;
}
static int line_note(int c)
{
    return 28 + (B.pc + 8) % 12 + (c == FIFTH ? B.fifth : c == THIRD ? B.third : c == OCTAVE ? 12 : 0);     /* (from the low E) */
}

/* ---- the engine's ------------------------------------------------------------------------------ */
static f32 gain(int k) { return B.k[k] * B.k[k] * B.g * (f32)style()->lev[k == K_BASS] * (1.78f / 64.0f); }
static void bass_off(void)
{
    if (B.note >= 0)
        eng_band_off(B.part, B.note);
    B.note = -1;
}
static void bass_on(int note, f32 ticks)
{
    bass_off();
    B.part = style()->bass;
    B.note = note;
    B.left = ticks;
    eng_band_on(B.part, note, 100, gain(K_BASS));
}
SMALL void band_stop(void)
{
    if (!B.run)
        return;
    bass_off();
    eng_band_off(0, 0);
    B.run = 0;
    B.at = -1;
    B.pos = 0.0f;
}
void band_start(void)
{
    if (B.run)
        return;
    B.run = B.fresh = 1;
    B.bar = 0;
}
static SMALL void step(int s)
{
    static const uint8_t DRUM[NHIT] = {60, 62, 66, 70, 61};       /* BONK's keys */
    int w, v, c;
    eng_band_off(0, 0);                          /* (the drums before ring out, and are the first to be taken over) */
    for (w = 0; w < NHIT && B.k[K_DRUMS] > 0.0f; w++)
        if ((v = hit(w, s, B.bar)) != 0)
            eng_band_on(PART(I_BONK, style()->kit), DRUM[w], v, gain(K_DRUMS));
    if (B.k[K_BASS] > 0.0f && (c = line(s)) >= ROOT)
        bass_on(line_note(c), (f32)(line_len(s) * STEP - 3));
}
/* a chord struck: they start with it, or the bass goes over to it */
static SMALL void take(int cue, int lay)
{
    static const uint8_t F5[5] = {6, 8, 7, 7, 7}, T3[5] = {3, 4, 3, 4, 12};
    int was = B.pc, nx = B.at + 1;
    if (!cue)
        cue = eng_band_heard(lay);
    if (!cue || cue > 60 || !eng_band_as(lay, &B.algo, B.k, &B.g))
        return;
    B.cue = (uint8_t)cue;
    B.lay = (uint8_t)lay;
    B.pc = (uint8_t)((cue - 1) % 12);
    B.fifth = F5[(cue - 1) / 12];
    B.third = T3[(cue - 1) / 12];
    band_start();
    if (B.fresh || B.pc == was || B.note < 0 || B.k[K_BASS] <= 0.0f)
        return;
    if (nx < steps() ? line(nx) >= ROOT && (f32)(nx * STEP) - B.pos < 14.0f : (f32)seq_bar_ticks() - B.pos < 14.0f)
        return;                                  /* (its next note is about to come: a chord struck a little early) */
    bass_on(line_note(ROOT), maxf(B.left, 12.0f));
}
void band_chord(int cue, int lay, f32 ticks)
{
    if (B.wait > 0.0f && B.next)
        take(B.next, B.next_lay);
    B.next = cue;
    B.next_lay = lay;
    B.wait = cue ? ticks : maxf(ticks, 0.001f);  /* (listened for once every note of this block is in) */
    if (B.wait <= 0.0f)
        take(cue, lay);
}
int band_running(void) { return B.run; }
f32 band_trim(int inst)                          /* a chord on it, as loud against the records as on any other */
{
    static const uint8_t T[15] = {61, 67, 45, 48, 0, 61, 74, 45, 67, 48, 80, 51, 0, 0, 51};      /* 64ths, in insts[]'s order */
    return (f32)T[imin(inst, 14)] * (1.0f / 64.0f);
}
int band_fresh(void) { return B.run && B.fresh; }
int band_lay(void) { return B.lay; }
int band_root(void) { return B.next ? (B.next - 1) % 12 : B.cue ? B.pc : -1; }
int band_inst(int knob)
{
    static const uint8_t KEYS[12] = {14, 0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11};     /* (insts[]'s order, MOCHI first and without the drums) */
    return KEYS[iclamp(knob * 12 / 100, 0, 11)];
}
int band_keys(int lay)
{
    f32 k[4], g;
    int a;
    if (!eng_band_as(lay, &a, k, &g))
        k[K_KEYS] = 0.0f;
    return band_inst((int)(k[K_KEYS] * 100.0f + 0.5f));
}
f32 band_bar(void) { return B.pos; }
/* where: ticks into the loop or the pattern, -1 with neither running */
void band_tick(f32 dticks, f32 where)
{
    f32 bt = (f32)seq_bar_ticks(), p, sw;
    int c;
    if (B.wait > 0.0f && (B.wait -= dticks) <= 0.0f)
        take(B.next, B.next_lay);
    if (!B.run)
        B.lay = 0;
    if (!eng_band_as(B.lay, &B.algo, B.k, &B.g))  /* (the layer it came from is gone, or muted) */
        band_stop();
    if (!B.run)
        return;
    if (B.note >= 0 && ((B.left -= dticks) <= 0.0f || B.k[K_BASS] <= 0.0f))
        bass_off();
    p = where >= 0.0f ? where : B.fresh ? 0.0f : B.pos + dticks;
    p -= (f32)ifloor(p / bt) * bt;
    if (!B.fresh && p < B.pos - 0.5f * bt) {
        B.bar++;
        B.at = -1;
    }
    B.pos = p;
    c = imin((int)(p * (1.0f / (f32)STEP)), steps() - 1);
    p -= (f32)(c * STEP);
    sw = maxf((f32)style()->swing, (f32)st.glo[1] * 0.0816f);
    if ((c & 1) && p < sw)
        c--;
    if (B.fresh && p > 8.0f && c)                /* (come in over a loop between two steps: from the next, but a bar's first) */
        B.at = c;
    B.fresh = 0;
    if (c != B.at) {
        B.at = c;
        step(c);
    }
}

/* ---- the main loop's ------------------------------------------------------------------------------ */
int band_playing(int deck) { return B.run && B.k[deck] > 0.0f; }
SMALL void band_init(void)
{
    B.run = B.fresh = B.cue = B.lay = 0;
    B.wait = B.pos = 0.0f;
    B.at = B.note = -1;
}

#define NEEDLE 0.09f                             /* where the arm is down, in turns */
static struct Deck { f32 ph, v, arm, lv; } deck[2];
static int seen;
static f32 near0(f32 x) { return x - (f32)ifloor(x + 0.5f); }
static f32 glow(int ago) { return ago < 0 ? 0.0f : exp2fx(-(f32)ago * 0.9f); }

static SMALL void moved(f32 dt)
{
    f32 bt = (f32)seq_bar_ticks(), rate = (f32)iclamp(st.glo[0], 40, 240) * 1.6f / bt;      /* turns a second */
    int j, w, s = B.at;
    for (j = 0; j < 2; j++) {
        struct Deck *d = &deck[j];
        int on = band_playing(j);
        d->arm += ((f32)on - d->arm) * minf(1.0f, dt * 9.0f);
        d->v += ((on ? rate : 0.0f) - d->v) * minf(1.0f, dt * (on ? 14.0f : 3.0f));
        d->ph += d->v * dt;
        if (on)                                  /* (and to where the bar is, soon) */
            d->ph += near0(B.pos / bt - d->ph) * minf(1.0f, dt * 12.0f);
        d->ph -= (f32)ifloor(d->ph);
        d->lv *= exp2fx(-dt * (j ? 3.0f : 7.0f));
    }
    if (s != seen && s >= 0) {
        for (w = 0; w < NHIT && band_playing(0); w++)
            deck[0].lv = maxf(deck[0].lv, (f32)hit(w, s, B.bar) * (w == HAT ? 0.005f : 0.0086f));
        if (band_playing(1) && line(s) >= ROOT)
            deck[1].lv = 0.95f;
    }
    seen = s;
}

/* what is on a record: the bar it is in, half behind the needle and half on its way */
static SMALL void marks(int j, f32 cx, f32 cy)
{
    int n = steps(), at = imax(B.at, 0), i;
    for (i = at - n / 2 + 1; i < at + n / 2 + 1; i++) {
        int s = (i + n) % n, bar = B.bar + (i < 0 ? -1 : i >= n), ago = band_playing(j) ? at - i : -1;
        f32 a = NEEDLE + deck[j].ph - (f32)s / (f32)n, g = glow(ago), x = cx + 40.0f * cos_turns(a), y = cy + 40.0f * sin_turns(a);
        if (bar < 0)
            continue;
        if (j) {
            int c = line(s);
            if (c >= ROOT)
                g_arc(cx, cy, 34.0f + 0.5f * (f32)(line_note(c) - 28), a - ((f32)line_len(s) - 0.45f) / (f32)n, a, 6.0f,
                      ago >= 0 && ago < line_len(s) ? 1.0f : 0.5f);
        } else {
            int k = hit(KICK, s, bar), sn = hit(SNARE, s, bar) + hit(RIM, s, bar), h = hit(HAT, s, bar), o = hit(OPEN, s, bar);
            if (k)
                g_disc(x, y, 5.6f + 2.4f * g, 0.6f + 0.4f * g);
            if (sn)
                g_ring(x, y, (k ? 9.5f : 5.4f) + 2.4f * g, 2.0f, 0.65f + 0.35f * g);
            else if (!k && (h || o))
                g_disc(x, y, (o ? 3.8f : 2.2f) + 1.6f * g, 0.5f + 0.5f * g);
        }
    }
}

static SMALL void band_draw(const Vis *vis)
{
    static const char *const N[2] = {"DRUMS", "BASS"};
    static uint8_t was[3];                       /* KEYS and BUSY have no fader: they are told as they are turned */
    static f32 told[2] = {9.0f, 9.0f};
    const uint8_t *kn = KNOBS_NOW(ME);
    int i, j;
    char b[12];
    f32 up = chords_row() ? 5.0f : 0.0f;         /* (room for it) */
    moved(vis->dt);
    for (i = 0; i < 2; i++) {
        told[i] = kn[K_KEYS + i] != was[i] && was[2] == vis->algo && !vis->fresh ? 0.0f : told[i] + vis->dt;
        was[i] = kn[K_KEYS + i];
    }
    was[2] = (uint8_t)vis->algo;
    for (j = 0; j < 2; j++) {
        const struct Deck *d = &deck[j];
        f32 cx = 60.0f + 120.0f * (f32)j, cy = 62.0f, hx, hy, r = 18.0f + 2.0f * d->lv, fx = j ? 206.0f : 34.0f, a = kn[j] ? 1.0f : 0.4f;
        f32 fy = 194.0f - 0.56f * (f32)kn[j];
        g_ring(cx, cy, 56.0f, 2.6f, 1.0f);
        g_ring(cx, cy, 50.0f, 1.0f, 0.35f);
        g_ring(cx, cy, 28.0f, 1.0f, 0.2f);
        marks(j, cx, cy);
        g_disc(cx, cy, r, 0.15f + 0.35f * d->lv);
        g_ring(cx, cy, r, 2.0f, 1.0f);
        g_disc(cx, cy, 1.8f, 1.0f);
        for (i = 0; i < 3; i++)
            g_disc(cx + 12.0f * cos_turns(d->ph + (f32)i / 3.0f), cy + 12.0f * sin_turns(d->ph + (f32)i / 3.0f), 1.8f, 1.0f);
        hx = lerpf(cx + 53.0f, cx + 40.0f * cos_turns(NEEDLE), d->arm);      /* the arm, off the record or on it */
        hy = cy + 40.0f * sin_turns(NEEDLE) + 20.0f * (1.0f - d->arm);
        g_mode(G_PAINT);
        g_line(cx + 51.0f, cy - 44.0f, hx, hy, 8.0f, 0.0f);
        g_line(hx, hy, hx - 3.0f, hy + 6.0f, 12.0f, 0.0f);
        g_mode(G_MAX);
        g_disc(cx + 51.0f, cy - 48.0f, 5.5f, 1.0f);
        g_line(cx + 51.0f, cy - 48.0f, hx, hy, 2.8f, 1.0f);
        g_line(hx, hy, hx - 3.0f, hy + 6.0f, 7.0f, 1.0f);
        g_line(fx, 134.0f, fx, 198.0f, 1.4f, 0.35f);
        g_rect(fx - 10.0f, fy, 20.0f, 7.0f, a);
        for (i = 0; i < 7; i++)
            g_rect(fx + (j ? -24.0f : 16.0f), 192.0f - 9.0f * (f32)i, 8.0f, 5.0f, d->lv * 7.0f > (f32)i + 0.3f ? 1.0f : 0.18f);
        g_text(fx, 208.0f - up, N[j], 9.5f, 1.5f, 0.85f * a, 1);
    }
    g_line(0.0f, 125.0f, 240.0f, 125.0f, 1.0f, 0.3f);
    if (B.cue)
        chords_name(B.cue, 120.0f, 140.0f, 38.0f, 98.0f);
    else {
        g_text(120.0f, 146.0f, "PLAY", 13.0f, 1.9f, 0.9f, 1);
        g_text(120.0f, 165.0f, "A CHORD", 13.0f, 1.9f, 0.9f, 1);
    }
    g_text(120.0f, 189.0f - 0.6f * up, algo_name(ME, vis->algo), 12.0f, 1.8f, 1.0f, 1);
    if (told[1] < 1.4f && told[1] <= told[0])
        put_i(put_s(b, "BUSY "), kn[K_BUSY]);
    else
        put_s(b, insts[band_keys(0)]->name);
    g_text(120.0f, 208.0f - up, b, 9.5f, 1.5f, minf(told[0], told[1]) < 1.4f ? 1.0f : 0.75f, 1);
}

static void band_block(const Blk *b) { (void)b; }

const InstDef inst_band = {
    "B-SIDE",
    {0, 240, 205},
    {"DRUMS", "BASS", "KEYS", "BUSY"},
    {"LO-FI", "SOUL", "BOSSA", "DISCO", "REGGAE", "FUNK", "ROCK", "JAZZ"},
    {{75, 75, 0, 50}, 0, {0, 50, 100, 36}, {0, 55, 0, 0}, {0, 3, 14, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    band_block, mochi_note, mochi_render, 0, band_draw,
};
