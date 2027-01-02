/* h1 - the public calls that are not the UI's or the engine's own: start-up and saved state. */
#include "internal.h"
#include "beat.h"

SMALL void knobs_default(int inst, int algo)
{
    int a, k;
    for (a = 0; a < NALGO; a++)
        if (algo < 0 || a == algo || inst == I_BAND)
            for (k = 0; k < 4; k++)
                KNOBS(inst, a)[k] = insts[inst]->def.knob0[k];
}

SMALL static void inst_default(int i)
{
    st.ip[i] = insts[i]->def;
    knobs_default(i, -1);
    st.ink[i][0] = insts[i]->ink[0];
    st.ink[i][1] = insts[i]->ink[1];
    st.ink[i][2] = insts[i]->ink[2];
}

SMALL static void defaults(void)
{
    int i;
    uint8_t *p = (uint8_t *)&st;
    for (i = 0; i < (int)sizeof st; i++)
        p[i] = 0;
    st.magic = H1_MAGIC;
    st.version = H1_VERSION;
    st.glo[0] = 112;                             /* tempo */
    st.glo[2] = 50;                              /* tune: centre */
    st.glo[3] = 100;                             /* bright */
    st.seq[1] = BARS_FREE;
    st.seq[3] = 1;                               /* the loop snaps to 1/16 */
    st.seq[4] = 1;                               /* steps of 1/16 */
    st.seq[6] = 1;                               /* LAYERS: record, change instrument, record over it */
    st.ninst = NINST;
    st.inst = I_FIRST;
    for (i = 0; i < NINST; i++)
        inst_default(i);
    st.seq[7] = (uint8_t)(st.ip[0].fx[1] + 1u);
}

/* a state or a loop from when TIME was each instrument's takes the one of the instrument in hand */
SMALL static void time_tidy(void)
{
    if (st.seq[7] < 1 || st.seq[7] > 8)
        st.seq[7] = (uint8_t)((st.ip[st.inst < NINST ? st.inst : 0].fx[1] & 7u) + 1u);
}

uint8_t opt[NOPT];
static const uint8_t OPT_MAX[NOPT] = {16, 2, 1, 1, 1, 1, 2, 2, 2, 8, 7, 24};
const uint8_t KEYVEL[7] = {127, 112, 96, 80, 64, 48, 32};

/* rsv[0]: the channel (0 all, 1..16), PEDAL << 5, WHEEL << 6, LEDS << 7. rsv[1]: BEND, ANIM << 2, EGGS << 3,
 * SCREEN << 4, (0.4.0's FX ALL << 6, no longer read), LEDS' SCALE << 7 (0.4.0). rsv[2]: MAXVOL, KEYVEL << 4 (TOUCH
 * 0, 127 7, 112 down to 32 1..6: a state from when 0 was 127 plays at TOUCH). rsv[3]: TRANS + 4 (0.4.0; never 0, so an older state's
 * 0 reads as no transpose), CLOCK << 5. */
static uint32_t song_saved, song_given;       /* the song's hash as saved, and as last given (h1_song) */
static uint32_t song_hash(void);

SMALL void opt_unpack(void)
{
    int i;
    opt[OPT_CHAN] = st.rsv[0] & 31u;
    opt[OPT_PEDAL] = st.rsv[0] >> 5 & 1u;
    opt[OPT_WHEEL] = st.rsv[0] >> 6 & 1u;
    opt[OPT_LEDS] = st.rsv[0] >> 7 & 1u;
    opt[OPT_BEND] = st.rsv[1] & 3u;
    opt[OPT_ANIM] = st.rsv[1] >> 2 & 1u;
    opt[OPT_EGGS] = st.rsv[1] >> 3 & 1u;
    opt[OPT_SCREEN] = st.rsv[1] >> 4 & 3u;
    if (st.rsv[1] >> 7)
        opt[OPT_LEDS] = 2;
    opt[OPT_MAXVOL] = st.rsv[2] & 15u;
    i = st.rsv[2] >> 4;
    opt[OPT_KEYVEL] = (uint8_t)(i == 7 ? 1 : i && i < 7 ? i + 1 : 0);
    opt[OPT_TRANS] = (st.rsv[3] & 31u) ? (uint8_t)((st.rsv[3] & 31u) - 4u) : TRANS_MID;
    opt[OPT_CLOCK] = st.rsv[3] >> 5 & 3u;
    for (i = 0; i < NOPT; i++)
        if (opt[i] > OPT_MAX[i])
            opt[i] = i == OPT_TRANS ? TRANS_MID : 0;
    opt_pack();
    mfx_unpack();
}

uint8_t mfx[NMFX];
SMALL void mfx_unpack(void)
{
    static const uint8_t NEW[NMFX] = {0, 0, 50, 50};
    int i;
    for (i = 0; i < NMFX; i++) {
        uint32_t v = st.ip[3 + i / 2].mix[1 + i % 2] - 1u;
        mfx[i] = v <= 100u ? (uint8_t)v : NEW[i];
    }
    mfx_pack();
}
SMALL void mfx_pack(void)
{
    int i;
    for (i = 0; i < NMFX; i++)
        st.ip[3 + i / 2].mix[1 + i % 2] = (uint8_t)(mfx[i] + 1);
}

SMALL void opt_pack(void)
{
    st.rsv[0] = (uint8_t)(opt[OPT_CHAN] | opt[OPT_PEDAL] << 5 | opt[OPT_WHEEL] << 6 | (opt[OPT_LEDS] == 1) << 7);
    st.rsv[1] = (uint8_t)(opt[OPT_BEND] | opt[OPT_ANIM] << 2 | opt[OPT_EGGS] << 3 | opt[OPT_SCREEN] << 4
                          | (opt[OPT_LEDS] == 2) << 7);
    st.rsv[2] = (uint8_t)(opt[OPT_MAXVOL] | (opt[OPT_KEYVEL] == 1 ? 7 : opt[OPT_KEYVEL] ? opt[OPT_KEYVEL] - 1 : 0) << 4);
    st.rsv[3] = (uint8_t)((opt[OPT_TRANS] + 4u) | opt[OPT_CLOCK] << 5);   /* (TRANS + 4: never 0, an older state's "none") */
}

SMALL void h1_init(uint32_t sample_rate)
{
    defaults();
    beat_reset();
    opt_unpack();
    eng_init(sample_rate);
    ui_init();
    song_saved = song_hash();
}

void h1_frame(uint32_t now_ms) { ui_frame(now_ms); }
void h1_render(int32_t *lr, uint32_t n) { eng_render(lr, n); }
void h1_stems(int16_t *(*get)(uint32_t off, uint32_t *run), uint32_t stride) { eng_stems(get, stride); }
void h1_midi_clock(uint8_t status, uint32_t t) { eng_clock_in(status, t); }
void h1_clock_source(uint32_t (*now)(void), uint32_t hz) { eng_clock_source(now, hz); }
void h1_clock_out(void (*fn)(uint8_t status, uint8_t d1, uint8_t d2, uint32_t frame)) { eng_clock_out(fn); }
void h1_midi_song_pos(uint32_t sixteenths) { eng_clock_pos(sixteenths); }

SMALL const void *h1_state(uint32_t *size)
{
    if (size)
        *size = (uint32_t)sizeof st;
    return &st;
}

/* Take a saved blob. Call it right after h1_init, before the audio starts. Anything that does not
 * look like a state of this version is refused, and every value is clamped to
 * its range.
 *
 * The blob is bytes at any address: it is copied out a byte at a time and nothing is read from it as
 * a word. (A byte buffer may sit at an odd address, and the FM-1's CPU stops on a word read from one:
 * reading the magic straight out of the blob kept the first h1 from starting once it had saved.) */
typedef char state_is_3344_bytes[sizeof(H1State) == 3344u ? 1 : -1];
typedef char the_slots_hold_the_instruments[NINST <= NSLOT && NSLOT * NALGO < 255 ? 1 : -1];
typedef char meta_holds_the_layers[H1_META_N == 6 + 3 * NLAYER ? 1 : -1];
typedef char state_fits_a_store_object[sizeof(H1State) <= 3840u ? 1 : -1];
SMALL static void bytes(void *to, const uint8_t *from, uint32_t n)
{
    uint8_t *d = (uint8_t *)to;
    while (n--)
        *d++ = *from++;
}

/* the song's part of the state (the sequencer's settings, the steps, the layers) brought into range: after the
 * state, and after a loop's record that carries them (h1_loop_load) */
SMALL static void song_tidy(void)
{
    uint32_t n;
    int i, j;
    st.seq[0] &= 1;
    if (st.seq[1] > BARS_FREE) st.seq[1] = 1;      /* bars: 1 to 128, FREE (0.2.2 had 1 to 8) */
    if (st.seq[3] > 3) st.seq[3] = 1;
    if (st.seq[4] > 3) st.seq[4] = 1;
    if (st.seq[5] > 2) st.seq[5] = CLICK_REC;
    st.seq[6] &= 1;
    time_tidy();
    for (i = 0; i < NSTEP; i++)
        for (j = 0; j < NSNOTE; j++) {
            if (st.steps[i][j] > 128) st.steps[i][j] = 0;
            if (st.step_vel[i][j] > 127) st.step_vel[i][j] = 127;
            if (st.step_lay[i][j] >= SLAY_N * NSLEN) st.step_lay[i][j] = 0;
            st.step_part[i][j] = part_as(st.step_part[i][j]);
        }
    for (i = 0; i < NLAYER; i++) {
        Layer *l = &st.layer[i];
        if (lay_send[i][0] > 101) lay_send[i][0] = 0;
        if (lay_send[i][1] > 101) lay_send[i][1] = 0;
        lay_place.l[i].at &= 127u;
        lay_place.l[i].nudge = (int8_t)iclamp(lay_place.l[i].nudge, -NUDGE_MAX, NUDGE_MAX);
        l->part = part_as(l->part);
        if (!l->part) {
            uint8_t *p = (uint8_t *)l;
            for (n = 0; n < sizeof *l; n++)
                p[n] = 0;
            continue;
        }
        l->open = 0;
        if (l->rsv[0] > 100) l->rsv[0] = 0;      /* how far the layer is turned down */
        for (j = 0; j < 4; j++) {
            if (l->knob[j] > 100) l->knob[j] = 100;
            if (l->env[j] > 100) l->env[j] = 100;
            if (j == 1)                          /* RATE: free 0..100, SYNC's note lengths, or KEY's 0..100 */
                l->lfo[1] = (uint8_t)(l->lfo[1] >= LFO_KEY ? imin(l->lfo[1], LFO_KEY + 100)
                                      : l->lfo[1] >= LFO_SYNC ? imin(l->lfo[1], LFO_SYNC + LFO_NDIV - 1) : imin(l->lfo[1], 100));
            else
                l->lfo[j] = (uint8_t)iclamp(l->lfo[j], page_param(PG_LFO, j)->min, page_param(PG_LFO, j)->max);
        }
    }
    if (lay_place.bars > BARS_FREE + 1) lay_place.bars = 0;
    songp.on &= 1;                               /* SONG's parts */
    if (songp.n > NSONG) songp.n = 0;
    if (!songp.n) songp.on = 0;
}

SMALL static int state_take(const void *blob, uint32_t size)
{
    const uint8_t *b = (const uint8_t *)blob;
    uint8_t *d = (uint8_t *)&st;
    uint32_t magic = 0, n;
    int i, j, pg, a, had;
    if (!blob || size != sizeof st)
        return -1;
    for (n = 0; n < 4u; n++)
        ((uint8_t *)&magic)[n] = b[n];
    if (magic != H1_MAGIC || b[offsetof(H1State, version)] != H1_VERSION)
        return -1;                               /* (refused: nothing has been touched) */
    bytes(d, b, (uint32_t)sizeof st);
    had = st.ninst < NINST ? st.ninst : NINST;
    for (i = had; i < NSLOT; i++) {              /* instruments that came after the state was saved: as new */
        uint8_t *p = (uint8_t *)&st.ip[i];
        for (n = 0; n < sizeof st.ip[i]; n++)
            p[n] = 0;
        for (n = 0; n < 3u; n++)
            st.ink[i][n] = 0;
        for (a = 0; a < NALGO; a++)
            for (j = 0; j < 4; j++)
                st.knob[i][a][j] = 0;
        if (i < NINST)
            inst_default(i);
    }
    opt_unpack();                                /* (0.3.0 and before kept zeros there: every setting as it was) */
    st.ninst = NINST;
    st.version = H1_VERSION;
    if (st.inst >= NINST) st.inst = 0;
    time_tidy();
    st.octave = (int8_t)iclamp(st.octave, -3, 3);
    st.hud &= 1;
    page_own = 1;
    for (i = 0; i < NINST; i++) {
        uint8_t keep = st.inst;
        st.inst = (uint8_t)i;
        for (j = 0; j < 4; j++) {
            if (st.ip[i].knob0[j] > 100) st.ip[i].knob0[j] = 100;
            for (a = 0; a < NALGO; a++)
                if (KNOBS(i, a)[j] > 100) KNOBS(i, a)[j] = 100;
        }
        if (st.ip[i].algo >= NALGOS(i)) st.ip[i].algo = 0;
        if (PIANO(i))                            /* (its first builds saved a paler pink: always this build's) */
            for (j = 0; j < 3; j++)
                st.ink[i][j] = insts[i]->ink[j];
        if (st.ip[i].mix[IP_CUT] > 100) st.ip[i].mix[IP_CUT] = 0;           /* (not a volume: full, rather than an instrument gone quiet) */
        for (pg = 1; pg < NPAGE; pg++)
            for (j = 0; j < 4; j++) {
                uint8_t *v = page_value(pg, j);
                *v = (uint8_t)iclamp(*v, page_param(pg, j)->min, page_param(pg, j)->max);
            }
        st.inst = keep;
    }
    page_own = 0;
    song_tidy();
    return 0;
}

SMALL int h1_state_load(const void *blob, uint32_t size)
{
    if (state_take(blob, size))
        return -1;
    eng_init(0);
    ui_init();
    song_saved = song_hash();                    /* (the state has it: no record needed until it moves) */
    return 0;
}

int h1_instrument(void) { return st.inst; }
const char *h1_instrument_name(int i) { return i >= 0 && i < NINST ? insts[i]->name : ""; }
int h1_algorithm(void) { return st.ip[st.inst].algo; }
int h1_page(void) { return ui_page(); }
int h1_layers(void) { return st.seq[6] == 1; }
int h1_instrument_volume(int inst) { return inst >= 0 && inst < NINST ? INST_VOL(inst) : 0; }
void h1_two_cores(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void)) { eng_two_cores(run, wait); }
int h1_instrument_count(void) { return NINST; }
const char *h1_knob_name(int inst, int k) { return inst >= 0 && inst < NINST && k >= 0 && k < 4 ? insts[inst]->knob[k] : ""; }
const char *h1_algo_name(int inst, int a) { return inst >= 0 && inst < NINST && a >= 0 && a < NALGOS(inst) ? algo_name(inst, a) : ""; }
uint32_t h1_voices_active(void) { return eng_voices(); }
int h1_silent(void) { return eng_silent(); }
void h1_load(int pct) { eng_load(pct); }
int h1_screen(void) { return opt[OPT_SCREEN]; }
int h1_midi_channel(void) { return opt[OPT_CHAN]; }
int h1_volume_cap(void) { return 1000 - 100 * opt[OPT_MAXVOL]; }

SMALL void h1_ink(int inst, uint8_t rgb[3])
{
    int i;
    for (i = 0; i < 3; i++)
        rgb[i] = inst >= 0 && inst < NINST ? st.ink[inst][i] : 255;
}

SMALL void h1_set_ink(int inst, uint8_t r, uint8_t g, uint8_t b)
{
    if (inst < 0 || inst >= NINST)
        return;
    st.ink[inst][0] = r;
    st.ink[inst][1] = g;
    st.ink[inst][2] = b;
}

/* ---- the loop, saved apart (h1.h) ---------------------------------------------------------------- */
static uint32_t loop_saved_gen, loop_given_gen;

/* The song (0.3.3): what goes with the loop besides its notes, the sequencer's settings, the steps and the
 * layers, saved with it in its record (h1_song). The state holds them too, but the state is saved only once
 * nothing sounds, so a pattern or a layer made while the loop played was lost at a power-off (#39, #71). */
#define SONG_MAGIC 0x33533148u                   /* "H1S3", and its last digit up by what is in it: as LOOP_VERSION, another
                                                  * when what it says means something else */
#define SONG_BEATS 1u                            /* "4": the 808's beats, the last part */
#define SONG_PLACE 4u                            /* and four more: where each layer is, after its ECHO and SPACE */
#define SONG_SENDS 2u                            /* "5", and "6" with the beats: each layer's ECHO and SPACE, before them */
static const struct { uint8_t *p; uint16_t n; } song_parts[] = {
    {st.seq, sizeof st.seq}, {&st.steps[0][0], sizeof st.steps}, {&st.step_part[0][0], sizeof st.step_part},
    {&st.step_vel[0][0], sizeof st.step_vel}, {&st.step_lay[0][0], sizeof st.step_lay},
    {(uint8_t *)st.layer, sizeof st.layer},
    {(uint8_t *)&songp, sizeof songp},           /* SONG's parts */
    {(uint8_t *)lay_len, sizeof lay_len},
    {&lay_send[0][0], sizeof lay_send},
    {(uint8_t *)&lay_place, sizeof lay_place},
#ifdef H1_808
    {(uint8_t *)&beat, sizeof beat},
#endif
};
#define SONG_N (4u + sizeof st.seq + 4u * sizeof st.steps + sizeof st.layer + sizeof songp + sizeof lay_len)
#define BEATS_N 1412u                            /* the beats: h1 without the 808 steps over them */
typedef char song_is_h1s[SONG_N + sizeof lay_send + sizeof lay_place + H1_BEAT_N == H1_SONG_MAX && sizeof songp == 36u ? 1 : -1];

static uint32_t song_size(const uint8_t *b, uint32_t at, uint32_t size, uint32_t *has)   /* the song's record at b + at: its size, 0 none */
{
    uint32_t m, n;
    *has = 0;
    if (size < at + SONG_N)
        return 0;
    m = (uint32_t)b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24;
    m = (m - SONG_MAGIC) >> 24 | (m - SONG_MAGIC) << 8;      /* (the digit, 0 to 7) */
    if (m > (SONG_BEATS | SONG_SENDS | SONG_PLACE))
        return 0;
    n = SONG_N + (m & SONG_SENDS ? sizeof lay_send : 0u) + (m & SONG_PLACE ? sizeof lay_place : 0u) + (m & SONG_BEATS ? BEATS_N : 0u);
    *has = m;
    return size >= at + n ? n : 0;
}

#define NPART (sizeof song_parts / sizeof song_parts[0])
#define NBASE (NPART - (H1_BEAT_N != 0u))        /* all but the beats */
static uint32_t parts_hash(uint32_t i, uint32_t to)      /* FNV-1a: it moves when any of them does */
{
    uint32_t h = 2166136261u, k;
    for (; i < to; i++)
        for (k = 0; k < song_parts[i].n; k++)
            h = (h ^ song_parts[i].p[k]) * 16777619u;
    return h;
}
static uint32_t beat_seen;                       /* the beats' part of it: as it was at the last pause in the editing */
static uint32_t song_hash(void)
{
    beat_seen = parts_hash(NBASE, NPART);
    return parts_hash(0, NBASE) ^ beat_seen;
}
/* for h1_loop_dirty: a step tapped or a knob turned as the beat runs is no save of its own, each would be a record in
 * the flash and there is room for few until it stops. They are saved together, once the hand has let it be a while. */
static uint32_t song_now(void) { return beat_settled() ? song_hash() : parts_hash(0, NBASE) ^ beat_seen; }

SMALL const void *h1_song(uint32_t *size)
{
    static uint8_t b[H1_SONG_MAX];
    uint32_t i, at = 4, none = (uint32_t)beat_as_new(), m = SONG_MAGIC + ((SONG_SENDS | SONG_PLACE | (none ? 0u : SONG_BEATS)) << 24);   /* (no beats: left out) */
    b[0] = (uint8_t)m; b[1] = (uint8_t)(m >> 8); b[2] = (uint8_t)(m >> 16); b[3] = (uint8_t)(m >> 24);
    for (i = 0; i < (none ? NBASE : NPART); at += song_parts[i].n, i++)
        bytes(b + at, song_parts[i].p, song_parts[i].n);
    *size = at;
    return b;
}

SMALL const void *h1_loop(uint32_t *size)
{
    uint32_t n;
    const void *p;
    loop_given_gen = eng_loop_gen();
    song_given = song_hash();
    p = eng_loop_blob(&n);
    if (size)
        *size = n;
    return p;
}

SMALL const void *h1_loop_export(uint32_t *size, uint8_t meta[H1_META_N])
{
    uint32_t n;
    const void *p = eng_loop_blob(&n);
    int i;
    meta[0] = 1;
    meta[1] = st.glo[0];
    meta[2] = st.seq[2];
    meta[3] = st.seq[1];
    meta[4] = st.glo[1];
    meta[5] = NINST;
    for (i = 0; i < NLAYER; i++) {
        meta[6 + i] = st.layer[i].part;
        meta[22 + i] = st.layer[i].rsv[0];
        meta[38 + i] = st.layer[i].rsv[1] & (LAY_MUTE | LAY_SOLO);
    }
    if (size)
        *size = n;
    return p;
}

SMALL int h1_loop_load(const void *blob, uint32_t size)
{
    const uint8_t *b = (const uint8_t *)blob;
    uint32_t at = size >= 12u ? 12u + 8u * ((uint32_t)b[6] | (uint32_t)b[7] << 8) : size, i;
    int r;
    uint32_t has, sn = song_size(b, at, size, &has);
    songp.on = songp.n = 0;
    songp.known = 0;
    for (i = 0; i < NLAYER; i++)
        lay_zero(i);
    lay_place.bars = 0;
    beat_reset();
    if (sn) {
        for (at += 4u, i = 0; i < (has & SONG_BEATS ? NPART : NBASE); i++)
            if ((i != NBASE - 2u || (has & SONG_SENDS)) && (i != NBASE - 1u || (has & SONG_PLACE))) {   /* (the last two before the beats) */
                bytes(song_parts[i].p, b + at, song_parts[i].n);
                at += song_parts[i].n;
            }
        beat_tidy();
        song_tidy();                             /* (the record's song before its notes: they name its layers) */
    }
    r = eng_loop_load(b, size);
    loop_saved_gen = eng_loop_gen();
    song_saved = song_hash();
    return r;
}

SMALL uint32_t h1_song_layers(const void *blob, uint32_t size, uint16_t *muted)
{
    const uint8_t *b = (const uint8_t *)blob, *l;
    uint32_t at = size >= 12u ? 12u + 8u * ((uint32_t)b[6] | (uint32_t)b[7] << 8) : size, have = 0, i, has;
    *muted = 0;
    if (!song_size(b, at, size, &has))
        return 0;
    l = b + at + 4u + sizeof st.seq + 4u * sizeof st.steps;
    for (i = 0; i < NLAYER; i++, l += sizeof(Layer))
        if (l[offsetof(Layer, part)]) {
            have |= 1u << i;
            if (l[offsetof(Layer, rsv) + 1] & LAY_MUTE)
                *muted |= (uint16_t)(1u << i);
        }
    return have;
}

/* EV_LOAD, in the render: a slot's record (the loop, its song, then the state), or with none the state as the
 * device first came up, the loop empty. A record from before the slots kept the state has the loop and song alone. */
SMALL void slot_take(const void *blob, uint32_t size)
{
    const uint8_t *b = (const uint8_t *)blob;
    uint32_t at, has, sn = 0;
    if (!b || size < 12u || b[4] != LOOP_VERSION) {              /* (none, or one from before: as an empty slot) */
        defaults();
        opt_unpack();
        eng_init(0);
        songp.on = songp.n = 0;
        songp.known = 0;
        beat_reset();
        for (at = 0; at < NLAYER; at++)
            lay_zero((int)at);
        lay_place.bars = 0;
        song_saved = ~song_hash();               /* (the ring keeps the empty loop through a power-off) */
        return;
    }
    at = size >= 12u ? 12u + 8u * ((uint32_t)b[6] | (uint32_t)b[7] << 8) : size;
    if (at > size)
        at = size;
    sn = song_size(b, at, size, &has);
    if (size > at + sn && state_take(b + at + sn, size - at - sn) == 0)
        eng_init(0);
    h1_loop_load(b, at + sn);
}

uint32_t h1_loop_gen(void) { return eng_loop_gen(); }
int h1_loop_room(void) { return (NLEV - eng_loop_used()) / 2; }
int h1_loop_quiet(void) { return eng_loop_quiet(); }
int h1_loop_dirty(void) { return (eng_loop_gen() != loop_saved_gen || song_now() != song_saved) && !eng_loop_taking() && !eng_loop_moving(); }
void h1_loop_saved(void) { loop_saved_gen = loop_given_gen; song_saved = song_given; }
void h1_midi_out(void (*fn)(uint8_t status, uint8_t d1, uint8_t d2)) { eng_midi_fn = fn; }
