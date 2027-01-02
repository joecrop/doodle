/* h1 - the engine: voices, envelopes, LFO, arpeggiator, the sequencer (a loop recorder and a step
 * sequencer, one at a time) and the block loop that
 * calls the current instrument. Runs in the audio interrupt; the main loop talks to it through a
 * small lock-free queue (eng_post) and reads back plain floats for the picture. */
#include "internal.h"
#include "beat.h"
#include "dsp.h"

void fx_init(f32 sr);
void fx_block(f32 *l, f32 *r, const f32 *es, const f32 *ss, int time, f32 echo, f32 space, int size, int damp, f32 bpm,
              int (*c2_run)(void (*fn)(uint32_t), uint32_t arg), int (*c2_wait)(void));
void fx_tone(f32 z[2][2], int t, f32 *l, f32 *r);

f32 sin_tab[SIN_N + 1];
H1State st;
Voice voices[NVOICE];
int16_t ks_line[NSTRING][2][KS_LEN] __attribute__((aligned(4))) H1_POOL;
uint32_t eng_rng = 0x2F6E2B1u;

const InstDef *const insts[NINST] = {&inst_cozy, &inst_koi, &inst_tide, &inst_pip, &inst_bonk,
                                     &inst_urchin, &inst_twang, &inst_lava, &inst_knot, &inst_ink,
                                     &inst_bard, &inst_turbo, &inst_tilt, &inst_plunk,
                                     &inst_mochi,
#ifdef H1_808
                                     &inst_eight,
#else
                                     &inst_band,
#endif
};

/* Each algorithm against the rest, so that turning the encoder through the instruments is not a ride on
 * the volume: measured on the same phrase played on every one of them (the order is insts[]'s). */
static const f32 algo_gain[NINST][NALGO] = {           /* (0: an algorithm the instrument does not have) */
    /* COZY   */ {1.334f, 1.413f, 1.000f, 0.794f, 1.334f, 1.189f, 1.334f, 1.334f, 0.000f},
    /* KOI    */ {1.000f, 1.000f, 1.189f, 1.189f, 1.122f, 1.000f, 0.750f, 1.259f, 0.000f},
    /* TIDE   */ {1.000f, 1.000f, 1.334f, 1.259f, 0.891f, 1.334f, 1.259f, 0.841f, 0.000f},
    /* PIP    */ {0.841f, 1.000f, 1.000f, 1.000f, 0.841f, 1.585f, 1.000f, 1.000f, 0.000f},
    /* BONK   */ {0.794f, 1.000f, 1.000f, 1.000f, 0.668f, 0.794f, 0.708f, 1.000f, 0.000f},
    /* URCHIN */ {1.000f, 1.122f, 0.891f, 1.122f, 1.413f, 1.189f, 1.189f, 1.000f, 0.000f},
    /* TWANG  */ {1.000f, 1.189f, 0.841f, 0.750f, 1.000f, 1.000f, 1.000f, 1.000f, 0.000f},
    /* LAVA   */ {0.841f, 0.794f, 1.000f, 0.891f, 1.000f, 0.891f, 1.496f, 1.000f, 1.426f},
    /* KNOT   */ {1.000f, 0.891f, 1.000f, 0.668f, 0.841f, 1.259f, 0.841f, 0.841f, 0.000f},
    /* INK    */ {1.122f, 0.750f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 0.841f, 0.000f},
    /* BARD   */ {1.000f, 1.000f, 1.000f, 1.000f, 1.189f, 1.122f, 1.334f, 1.189f, 0.000f},
    /* TURBO  */ {1.189f, 1.000f, 1.000f, 1.189f, 1.585f, 1.000f, 1.259f, 1.000f, 0.000f},
    /* TILT   */ {0.750f, 0.668f, 0.750f, 0.750f, 1.059f, 1.000f, 1.189f, 0.447f, 0.000f},
    /* PLUNK  */ {1.000f, 1.189f, 1.000f, 1.122f, 1.000f, 0.891f, 1.334f, 1.122f, 0.000f},
    /* MOCHI  */ {1.000f, 1.122f, 1.189f, 0.944f, 1.189f, 1.000f, 1.000f, 1.122f, 1.365f},
#ifdef H1_808
    /* 808    */ {1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 0.000f},
#else
    /* BAND   */ {1.0f},                         /* (its chords are played by the others) */
#endif
};

SMALL APART int part_inst(int p) { return PART_SOME(p) ? imin((p - 1) / NALGO, NINST - 1) : 0; }
SMALL APART int part_algo(int p) { return PART_SOME(p) ? p - 1 - part_inst(p) * NALGO : 0; }
SMALL APART int part_ok(uint32_t p) { return PART_SOME(p) && part_algo((int)p) < NALGOS(part_inst((int)p)); }

/* a saved part, as it is now: MOCHI's ninth was a grand (0.6.0 to 0.8.0), and is its first; 0: there is none such */
SMALL APART uint8_t part_as(uint32_t p) { return (uint8_t)(part_ok(p) ? p : p == PART(14, 8) ? PART(14, 0) : 0u); }

static f32 SR = 44100.0f, ISR = 1.0f / 44100.0f;
static const InstDef *cur;
static int cur_i;
static volatile int pending_i = -1;
static int fade_blocks;
static Blk blk;                                  /* the numbers of the instrument in hand, for the picture */

/* What the engine keeps for each instrument while it sounds. With LAYERS on, notes that were recorded on
 * other instruments go on sounding beside the one in hand, so every one of them needs its own eased
 * knobs, LFO and envelope rates. */
typedef struct Lfo { f32 ph, sh, drift; } Lfo;
typedef struct Mod {                             /* what the LFO and ENV pages make of a control block */
    f32 kmod;                                    /* what the LFO adds to a knob, and which (-1: none) */
    int kmod_k;
    f32 vol, panmod, bend, lfo;
    f32 att, kd, sus, kr;                        /* the envelope's rates */
} Mod;
typedef struct IRun {
    Blk b;                                       /* its numbers for this control block */
    f32 knob_s[4];                               /* the knobs of the algorithm in hand, eased */
    Mod m;
    Lfo lf;                                      /* its own LFO, while it is not the one in hand */
    f32 ig;                                      /* what the mix takes of it after its post, as a gain, eased: the most any
                                                  * of its parts is at (mix_of) */
    f32 lv;                                      /* its volume (INST_VOL) as a gain, eased: what is played live on it */
    f32 tone[2][2];
    f32 es, ss;                                  /* its ECHO and SPACE sends, eased: the least any of its parts sends */
    f32 es0, ss0;                                /* and where they stood a block ago */
    f32 le, ls;                                  /* what is played live on it sends, eased */
    f32 xt[2][2], xl[2][2];                      /* what its parts send over that: TONE's poles, and its post's low-pass */
    uint8_t split, from;                         /* its parts send different amounts; the last to sound (a layer, or 0) */
    uint16_t fx_hold;                            /* control blocks its sends still set the echo's repeats and the room */
    f32 last_pitch;
    uint32_t notes, hand;                        /* for its picture: the notes played on it so far, those a hand played, */
    f32 note_p, hand_p;                          /* and the newest of each */
    uint32_t at;                                 /* the control block b is for */
    uint32_t adv;                                /* the control block its own clocks last moved in */
    uint16_t linger;                             /* control blocks its post still runs after its last voice */
    uint8_t owner;                               /* the part its block() was last called for */
} IRun;
#define LINGER 400                               /* 0.3 s */
static IRun ir[NINST];
/* a closed layer's numbers: its own LFO, envelope and knobs, as they were left (lay_set) */
typedef struct LRun { Blk b; Mod m; Lfo lf; uint32_t at; f32 g, pan, es, ss, kn[4]; uint16_t fx_hold; } LRun;
static LRun lrun[NLAYER];
static uint32_t blkno = 16;
static Lfo lfo_live;                             /* the LFO of the instrument in hand: one clock across instruments */
static uint32_t lfo_rng = 0x1F0C1F0Cu;
static int lay_was;
static uint16_t lay_born[NLAYER], lay_births;    /* (not saved: after a load, the higher slot is the newer) */
static f32 run_time;
static uint32_t stamp_ctr;
static f32 last_pitch = 60.0f;
static volatile f32 level_out;                   /* the instrument in hand alone */
static f32 hand_peak;
static int hand_lent;                            /* only B-SIDE sounds on it: that is B-SIDE's */
static volatile f32 lfo_out, lfo_raw;
static f32 lfo_clock, lfo_dticks;                /* LFO SYNC: ticks since the sequencer started, and this block's */
static int lfo_run_was;

/* longest first: 8 bars down to a bar (METER's), then 1/2 1/4. 1/2T 1/4 1/8. 1/4T 1/8 1/8T 1/16 1/16T 1/32 */
int lfo_div_ticks(int div)
{
    static const uint8_t T[LFO_NDIV - 4] = {192, 144, 128, 96, 72, 64, 48, 32, 24, 16, 12};
    div = iclamp(div, 0, LFO_NDIV - 1);
    return div < 4 ? (8 >> div) * seq_bar_ticks() : T[div - 4];
}
static volatile f32 beat_out, bar_out = -1.0f;

f32 eng_beat(void) { return beat_out; }
f32 eng_bar(void) { return bar_out; }

static f32 scope[SCOPE_N];
static volatile uint32_t scope_w;

/* ---- the queue from the main loop ------------------------------------------------------ */
static volatile uint32_t evq[64];
static volatile uint32_t ev_w, ev_r;

static void post(uint32_t e)
{
    uint32_t w = ev_w, nx = (w + 1u) & 63u;
    if (nx == ev_r)
        return;                                  /* full: drop (64 events inside one block) */
    evq[w] = e;
    ev_w = nx;
}
void eng_post(int type, int a) { post(((uint32_t)type << 8) | ((uint32_t)a & 255u)); }
/* bits 16..22 the velocity, bit 23 "it came in over MIDI" */
void eng_post_note(int on, int note, int vel, int from_midi)
{
    post(((uint32_t)(on ? EV_NOTE_ON : EV_NOTE_OFF) << 8) | ((uint32_t)note & 127u) |
         ((uint32_t)iclamp(vel, 1, 127) << 16) | (from_midi ? 1u << 23 : 0u));
}
void eng_post_chord(int note, int vel, int ms, int after)
{
    post(((uint32_t)EV_CHORD << 8) | ((uint32_t)note & 127u) | (after ? 128u : 0u) | (uint32_t)iclamp(vel, 1, 127) << 16 |
         (uint32_t)iclamp((ms + 1) / 2, 0, 255) << 24);
}
void eng_post_band(int cue, int ms)
{
    post((uint32_t)EV_BAND << 8 | (uint32_t)cue | (uint32_t)iclamp((ms + 1) / 2, 0, 255) << 24);
}
void eng_post_prog(int note, int vel, int ms)
{
    post(((uint32_t)EV_PROG << 8) | ((uint32_t)note & 127u) | (uint32_t)vel << 16 | (uint32_t)iclamp((ms + 1) / 2, 0, 255) << 24);
}
void eng_post_off(int note, int ms)
{
    post(((uint32_t)EV_NOTE_OFF << 8) | ((uint32_t)note & 127u) | (uint32_t)iclamp((ms + 1) / 2, 0, 255) << 24);
}
void eng_post_move(int from, int to, int vel)
{
    post(((uint32_t)EV_NOTE_MOVE << 8) | ((uint32_t)from & 127u) | ((uint32_t)to & 127u) << 16 |
         (uint32_t)iclamp(vel, 1, 127) << 24);
}

/* ---- MIDI out: what is played on the keys, the arpeggiator and the sequencer, on channel 1 (or MIDI's
 * CHAN). Not what came in over MIDI (a computer that sends a note in would hear it echoed back). ------ */
void (*eng_midi_fn)(uint8_t status, uint8_t d1, uint8_t d2);
static uint8_t mchan(uint8_t status) { return (uint8_t)(status | (opt[OPT_CHAN] ? (opt[OPT_CHAN] - 1u) & 15u : 0u)); }
void eng_mout3(uint8_t status, uint8_t d1, uint8_t d2)
{
    void (*fn)(uint8_t, uint8_t, uint8_t) = eng_midi_fn;
    if (fn)
        fn(mchan(status), d1, d2);
}
/* (with CLOCK OUT, a note goes with the clock: at its frame, not at the render, a block early) */
static void (*clk_out)(uint8_t status, uint8_t d1, uint8_t d2, uint32_t frame);
static uint32_t clk_t0, clk_at;                  /* the render's start on the port's clock, and its frames made so far */
static void mout(int on, int note, int vel)
{
    uint8_t s = on ? 0x90u : 0x80u, v = (uint8_t)(on ? iclamp(vel, 1, 127) : 0);
    if (note < 0 || note > 127)
        return;
    if (opt[OPT_CLOCK] == CLOCK_OUT && clk_out && eng_midi_fn)
        clk_out(mchan(s), (uint8_t)note, v, clk_at + CTRL);
    else
        eng_mout3(s, (uint8_t)note, v);
}

void dsp_init(void)
{
    int i;
    for (i = 0; i <= SIN_N; i++)
        sin_tab[i] = sin_turns((f32)i / (f32)SIN_N);
}

/* ---- scales --------------------------------------------------------------------------- */
static const uint16_t SCALE_MASK[] = {
    0xFFF,      /* CHROMA */
    0xAB5,      /* MAJOR   1 0 1 0 1 1 0 1 0 1 0 1 */
    0x5AD,      /* MINOR   1 0 1 1 0 1 0 1 1 0 1 0 */
    0x295,      /* PENTA   major pentatonic */
    0x4A9,      /* MINPENT minor pentatonic */
    0x4E9,      /* BLUES */
    0x6AD,      /* DORIAN */
    0x555,      /* WHOLE */
};

int scale_snap(int note)
{
    uint32_t mask = SCALE_MASK[st.keys[1] < 8 ? st.keys[1] : 0];
    int root = st.keys[0] % 12, i;
    for (i = 0; i < 12; i++) {
        int pc = ((note - i - root) % 12 + 12) % 12;
        if (mask & (1u << pc))
            return note - i;
    }
    return note;
}

/* ---- voices --------------------------------------------------------------------------- */
static int layers(void) { return st.seq[6] == 1; }
static uint8_t live_part(void) { return PART(cur_i, st.ip[cur_i].algo < NALGOS(cur_i) ? st.ip[cur_i].algo : 0); }
static const Blk *part_set(int part);

/* Velocity: louder, and brighter. The gain is a curve with about 20 dB between the softest note and the
 * hardest; the brightness is a low-pass on the voice (two poles, 12 dB an octave), wide open at 127, near
 * 6 kHz at 100, 2 kHz at 64 and 400 Hz at 1. The panel's keys play at 127, so they sound as they always
 * have, to the bit. */
static void vel_set(Voice *v, int vel)
{
    f32 x, fc;
    vel = iclamp(vel, 1, 127);
    v->vel = (uint8_t)vel;
    if (vel >= 127) {
        v->vamp = 1.0f;
        v->vk = 1.0f;
        return;
    }
    x = (f32)vel * (1.0f / 127.0f);
    v->vamp = 0.1f + 0.9f * x * x;
    fc = 12000.0f * exp2fx((x - 1.0f) * 5.0f);
    v->vk = 1.0f - exp2fx(-H1_TAU * fc * ISR * 1.442695f);
}

/* A note starts, on a part: an instrument and one of its algorithms. A voice that last sounded another
 * instrument is emptied first: what an instrument keeps in a voice means nothing to the next. */
static const Blk *part_set(int part);
static const Blk *lay_set(int part, int lay);
/* The CPU guard: the port says how much of each block's time the sound took (h1_load). Kept over 84 % for
 * a moment, fewer voices may sound at once (a new note takes over the oldest, and what is letting go dies
 * away quicker); under 74 % for a quarter of a second, they come back one at a time. (It was 60 %: B-SIDE alone is at 67 on
 * the FM-1, with peaks of 75, so what its first bar's 93 had taken away never came back. A step is worth some 6 %. Up to 90
 * it clicked, and left the picture 10 frames a second.) Four instruments layered on a loop could
 * take more than the block and crackle (#66). Without a port that tells it, it never steps in. */
volatile f32 eng_bend, eng_wheel;
#define VCAP 8
static volatile int vcap = VCAP;
static f32 load_s;
static uint32_t load_t;
void eng_load(int pct)
{
    f32 x = (f32)iclamp(pct, 0, 400);
    load_s += (x - load_s) * (x > load_s ? 0.5f : 0.02f);   /* (the peaks: an average under the limit still crackles) */
    static int8_t was;
    int8_t side = (int8_t)((load_s > 84.0f) - (load_s < 74.0f));
    load_t = side == was ? load_t + 1u : 0u;
    was = side;
    if (side > 0) {                        /* (just over: wait to see what the last step did; well over: at once) */
        if (load_t >= (load_s > 92.0f ? 8u : 24u)) {
            load_t = 0;
            if (vcap > 3)
                vcap--;
        }
    } else if (side < 0 && load_t >= 40u) {
        load_t = 0;
        if (vcap < VCAP)
            vcap++;
    }
}
int eng_vcap(void) { return vcap; }

/* What may sound at once is not so many voices but what they cost: eight of the dearest (or vcap, with the guard in), as it
 * always was, and so up to NVOICE of the light ones. In quarters of the dearest, rounded up. */
#define COST 4
int eng_cost(int part)
{
    const InstDef *d = insts[PART_INST(part)];
    return d == &inst_mochi || d == &inst_pip ? 2 : d == &inst_cozy || d == &inst_koi || d == &inst_twang || d == &inst_bard || d == &inst_tilt
        || (d == &inst_bonk && PART_ALGO(part) == 4) ? 4 : 3;
}
static int spent(int held)                       /* on what sounds and isn't on its way out, or only on what is held */
{
    int i, c = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && !voices[i].quick && (!held || voices[i].gate))
            c += eng_cost(voices[i].part);
    return c;
}
/* a string's delay line, kept while it sounds: none left, and it takes over a string that has one */
static int is_string(int i) { return insts[i] == &inst_twang || insts[i] == &inst_bard; }
static uint8_t line_of[NSTRING];                   /* the voice that had it last, 1 up */
static APART SMALL Voice *line_take(Voice *v, int inst)
{
    int i, j, used = 0, l = -1;
    Voice *o = 0;
    if (!is_string(inst))
        return v;
    for (i = 0; i < NVOICE; i++)
        if (&voices[i] != v && voices[i].stage && is_string(PART_INST(voices[i].part))) {
            used |= 1 << voices[i].line;
            if (!o || (o->gate != voices[i].gate ? o->gate : voices[i].stamp < o->stamp))
                o = &voices[i];
        }
    if (used == (1 << NSTRING) - 1)
        return o;
    for (i = 0; i < NSTRING; i++)
        if (!(used >> i & 1) && (l < 0 || line_of[i] == v->idx + 1))
            l = i;
    if (line_of[l] != v->idx + 1 || PART_INST(v->part) != inst)
        for (j = 0; j < KS_LEN; j++)
            ks_line[l][0][j] = ks_line[l][1][j] = 0;
    line_of[l] = (uint8_t)(v->idx + 1);
    v->line = (uint8_t)l;
    return v;
}
static int voice_key(const Voice *v);

/* LFO KEY: a note that starts with no other of its instrument (or its closed layer) held starts the LFO again */
static void lfo_key(const Voice *v)
{
    int i, k = voice_key(v), inst = PART_INST(v->part);
    Lfo *lf;
    if ((k >> 8 ? st.layer[(v->lay - 1) & (NLAYER - 1)].lfo[1] : st.ip[inst].lfo[1]) < LFO_KEY)
        return;
    for (i = 0; i < NVOICE; i++)
        if (&voices[i] != v && voices[i].stage && voices[i].gate
            && (k >> 8 ? voice_key(&voices[i]) == k : !(voice_key(&voices[i]) >> 8) && PART_INST(voices[i].part) == inst))
            return;
    lf = k >> 8 ? &lrun[(v->lay - 1) & (NLAYER - 1)].lf : inst == cur_i ? &lfo_live : &ir[inst].lf;
    lf->ph = 0.0f;
    lf->sh = rng_s(&lfo_rng);
}

/* what a voice is recorded as, and its layer: for BAND's chords not what it sounds as */
static int own_part(const Voice *v) { return v->from ? v->from : v->part; }
static int own_lay(const Voice *v) { return v->from ? v->flay : v->lay; }
static f32 inst_gain(int i), lay_gain(int lay);
static APART SMALL f32 from_gain(int l, int inst)            /* BAND's volume, for a chord of its layer l on another instrument */
{
    return band_trim(inst) * (l && l <= NLAYER && !st.layer[l - 1].open && PART_INST(st.layer[l - 1].part) == I_BAND ? lay_gain(l) : inst_gain(I_BAND & (NSLOT - 1)));
}

/* With no voice free and BAND playing, the voices are shared out: so many for what is played over it, for its drums and
 * bass, and for its chord. Whichever is furthest over its share gives one up, so a solo has a few notes at once, and one
 * that has its share takes its own. Within each, what was let go of goes first, the oldest. Then:
 *   the solo   the oldest of the note's own part and layer, or else of any
 *   the band   the drum struck last, and not the bass while it holds
 *   the chord  a note it has twice, its fifth, its root (the bass has that), and last what says which chord it is
 * who: whose the new note is (-1: there is none, the CPU guard wants one back). 0: BAND isn't there; and *skip: the new note
 * is itself the one to leave out. */
enum { SOLO, BAND, CHORD };
static int whose(const Voice *v) { return v->seq == SEQ_BAND ? BAND : v->from ? CHORD : SOLO; }
static APART SMALL Voice *share_voice(int who, int note, int part, int lay, int *skip)
{
    static const uint8_t LESS[12] = {6, 4, 4, 1, 1, 4, 4, 8, 4, 4, 2, 2};      /* (by how far over the root) */
    int n[3] = {0, 0, 0}, share[3], i, k, g, best = -1, low = 128;
    Voice *v = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && !voices[i].quick) {
            g = whose(&voices[i]);
            n[g]++;
            if (g == CHORD && voices[i].gate)
                low = imin(low, voices[i].note);
        }
    if (who >= 0)
        n[who]++;
    if (!n[BAND] && !n[CHORD])
        return 0;
    k = n[SOLO] + n[BAND] + n[CHORD] - 1;        /* (there is room for so many, of what these are) */
    share[SOLO] = k > 10 ? 4 : k > 7 ? 3 : k > 5 ? 2 : 1;
    share[BAND] = k > 11 ? 4 : k > 9 ? 3 : k > 3 ? 2 : 1;      /* (a drum and the bass, always: of one, the bass had it all) */
    share[CHORD] = k - share[SOLO] - share[BAND];
    g = who < 0 ? BAND : who;                    /* (as far over as another: its own) */
    for (i = 0; i < 3; i++)
        if (n[i] - share[i] > n[g] - share[g])
            g = i;
    for (k = 0; k < 2 && !v; k++)                /* (what a solo let go of goes before a chord that is held) */
        for (i = 0; i < NVOICE && (!k || g == CHORD); i++)
            if (voices[i].stage && !voices[i].gate && !voices[i].quick && whose(&voices[i]) == (k ? SOLO : g) && (!v || voices[i].stamp < v->stamp))
                v = &voices[i];
    if (v)
        return v;
    if (g == CHORD && who == CHORD)
        low = imin(low, note);
    if (band_root() >= 0)                        /* (a progression's chords are turned over: the bass knows) */
        low = band_root();
    for (i = 0; i < NVOICE; i++) {
        Voice *o = &voices[i];
        if (!o->stage || o->quick || whose(o) != g)
            continue;
        if (g == SOLO)
            k = o->part == part && o->lay == lay;
        else if (g == BAND)
            k = share[BAND] > 1 && insts[PART_INST(o->part)] == &inst_bonk;
        else {
            int j;
            k = LESS[(o->note - low + 120) % 12];
            for (j = 0; j < NVOICE; j++)
                if (voices[j].stage && voices[j].gate && whose(&voices[j]) == CHORD && voices[j].note < o->note && (o->note - voices[j].note) % 12 == 0)
                    k = 9;
        }
        if (k > best || (k == best && (g == BAND && share[BAND] > 1 ? o->stamp > v->stamp : o->stamp < v->stamp))) {
            best = k;
            v = o;
        }
    }
    if (g == CHORD && who == CHORD) {
        k = LESS[(note - low + 120) % 12];
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && voices[i].gate && whose(&voices[i]) == CHORD && voices[i].note < note && (note - voices[i].note) % 12 == 0)
                k = 9;
        *skip = k >= best;
    }
    return v;
}

/* over what may be spent (a dear note took over a light one, or the guard is in): one that is letting go is gone in a few
 * ms, and with held notes alone over it by a voice, one of those */
static SMALL void shed(void)
{
    while (spent(0) > COST * vcap) {
        int i, over = spent(1) >= COST * (vcap + 1);
        Voice *v = share_voice(-1, 0, 0, 0, &i), *q = 0;
        if (!v || (v->gate && !over))
            for (v = 0, i = 0; i < NVOICE; i++) {
                Voice *o = &voices[i];
                if (o->stage && !o->quick && !o->gate && (!v || o->stamp < v->stamp))
                    v = o;                       /* (the oldest) */
                if (o->stage && !o->quick && o->gate && (!q || o->env * o->vamp < q->env * q->vamp))
                    q = o;                       /* (the quietest) */
            }
        if (!v && over)
            v = q;
        if (!v)
            break;
        v->gate = 0;
        v->stage = 4;
        v->quick = 1;
    }
}

static void fade_out(Voice *v)
{
    v->gate = 0;
    v->stage = 4;
    v->quick = 1;
}
static f32 loudness(const Voice *v)              /* about: a drum dies away by itself, whatever its envelope says */
{
    return v->env * v->vamp / (insts[PART_INST(v->part)] == &inst_bonk ? 1.0f + 8.0f * v->age : 1.0f);
}

static void voice_on_part(int note, int part, int seq, int lay, int vel)
{
    int from = 0, flay = 0;
    Voice *v = 0;
    const Blk *b;
    f32 was;
    int i, j, drum, inst = PART_INST(part), skip = 0;
    Voice *to = 0;
    if (note < 0 || note > 127)
        return;
    if (inst == I_BAND) {                        /* (a chord of BAND's: played on its KEYS, as that instrument stands) */
        from = part;
        flay = lay;
        inst = band_keys(lay);
        part = PART(inst, st.ip[inst].algo);
        lay = 0;
    }
    drum = lay && seq && seq != SEQ_BAND && insts[inst] == &inst_bonk;
    for (i = 0; i < NVOICE && !v; i++)           /* (a piano's key strikes the string that still rings) */
        if (voices[i].stage && (voices[i].gate || drum || (PIANO(inst) && voices[i].lay == lay)) && voices[i].note == note && voices[i].part == part && voices[i].from == from
            && (!from || !voices[i].gate || !voices[i].seq == !seq)) {   /* (a loop's chord and one played have each their own: one ends, the other stays) */
            if (!drum)
                v = &voices[i];
            else if (voices[i].lay == lay && voices[i].seq)
                fade_out(&voices[i]);            /* (a drum struck again on its track: the last hit's ring gives way) */
        }
    if (!v) {                                    /* somewhere to go: a voice that is free, or the quietest of those on their way out */
        for (i = 0; i < NVOICE; i++)
            if (!voices[i].stage || (voices[i].quick && (!to || (to->stage && voices[i].env < to->env))))
                if (!to || to->stage)
                    to = &voices[i];
        if (spent(0) + eng_cost(part) <= COST * vcap)
            v = to;
    }
    if (!v)                                      /* (more than may be spent: one gives way) */
        v = share_voice(seq == SEQ_BAND ? BAND : from ? CHORD : SOLO, note, part, lay, &skip);
    if (skip)
        return;
    if (!v) {                                    /* (of what was let go of, the quietest) */
        f32 low = 1e9f;
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && !voices[i].gate && !voices[i].quick && loudness(&voices[i]) < low) {
                low = loudness(&voices[i]);
                v = &voices[i];
            }
    }
    if (!v) {                                    /* (all held: the oldest of this part and layer's own, so a new note
                                                  * doesn't cut a pad held on another; with none, the quietest) */
        uint32_t best = 0xFFFFFFFFu;
        f32 low = 1e9f;
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && voices[i].part == part && voices[i].lay == lay && voices[i].stamp < best) {
                best = voices[i].stamp;
                v = &voices[i];
            }
        if (!v) {
            for (i = 0; i < NVOICE; i++)
                if (voices[i].stage && voices[i].env * voices[i].vamp < low)
                    low = voices[i].env * voices[i].vamp;
            for (i = 0; i < NVOICE; i++)
                if (voices[i].stage && voices[i].env * voices[i].vamp <= low * 1.05f && voices[i].stamp < best) {
                    best = voices[i].stamp;
                    v = &voices[i];
                }
        }
    }
    /* The one that gives way fades in a few ms where it is, and the note starts in the place found for it: nothing jumps.
     * (One that is hardly there is taken over as it is, below: two at once cost twice.) */
    if (to && v != to && v->stage && loudness(v) > 0.2f) {
        fade_out(v);
        v = to;
    }
    /* Taken over while it still sounds: what it was last putting out is kept, and the new note starts from
     * there and lets go of the difference over a millisecond or two (the mix, in block()). Without that a
     * stolen voice jumps, and a fast run on eight voices crackles. */
    v = line_take(v, inst);
    was = v->stage ? v->last : 0.0f;
    if (v->part && PART_INST(v->part) != inst) {
        uint32_t serial = v->serial;
        uint8_t idx = v->idx, line = v->line, *p = (uint8_t *)v;
        was *= minf(ir[PART_INST(v->part)].ig / maxf(ir[inst].ig, 0.01f), 4.0f);     /* (it fades at this one's volume: as loud as at its own) */
        for (j = 0; j < (int)sizeof(Voice); j++)
            p[j] = 0;
        v->serial = serial;
        v->idx = idx;
        v->line = line;
    }
    v->last = was;
    v->declick = was != 0.0f;
    v->quick = 0;
    v->part = (uint8_t)part;
    v->seq = (uint8_t)seq;
    v->lay = (uint8_t)lay;
    v->from = (uint8_t)from;
    v->flay = (uint8_t)flay;
    v->vg = from ? from_gain(flay, inst) : 1.0f;
    vel_set(v, vel);
    v->target = (f32)note;
    if (inst == cur_i) {
        v->pitch = st.keys[2] ? last_pitch : (f32)note;
        last_pitch = (f32)note;
    } else                                       /* (a glide is from the instrument's own last note) */
        v->pitch = st.keys[2] && ir[inst].last_pitch > 0.0f ? ir[inst].last_pitch : (f32)note;
    ir[inst].last_pitch = (f32)note;
    v->note = (uint8_t)note;
    v->gate = 1;
    v->stage = 1;
    v->age = 0.0f;
    v->stamp = ++stamp_ctr;
    v->pan = clampf(((f32)note - 64.0f) * (1.0f / 40.0f), -0.45f, 0.45f);
    v->r1 = rng_f(&eng_rng);
    v->r2 = rng_f(&eng_rng);
    /* (a closed layer's note starts on the layer's own settings, as it then sounds: an instrument that reads
     * its knobs at the note, as TILT's BOUNCE does, would take the hand's otherwise, #52) */
    b = voice_key(v) >> 8 ? lay_set(part, lay) : part_set(part);
    lfo_key(v);
    insts[inst]->note(v, b);
    v->serial++;
    if (!from && seq != SEQ_BAND) {              /* (B-SIDE's are B-SIDE's, whatever plays them) */
        ir[inst].note_p = (f32)note;
        ir[inst].notes++;
        if (!seq) {
            ir[inst].hand_p = (f32)note;
            ir[inst].hand++;
        }
    }
}

static void voice_off_part(int note, int part, int lay)   /* the sequencer lets go of a note it started */
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].seq && voices[i].note == note && own_part(&voices[i]) == part &&
            own_lay(&voices[i]) == lay) {
            voices[i].gate = 0;
            voices[i].stage = 4;
        }
}

/* BAND's drums and bass (band.c): voices of their own (SEQ_BAND), heard as their instrument stands and as loud as its knobs say */
void eng_band_on(int part, int note, int vel, f32 gain)
{
    int i;
    voice_on_part(note, part, SEQ_BAND, 0, vel);
    for (i = 0; i < NVOICE; i++)
        if (voices[i].seq == SEQ_BAND && voices[i].stamp == stamp_ctr)
            voices[i].vamp *= gain;
}
void eng_band_off(int part, int note)            /* part 0: every drum */
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].seq == SEQ_BAND &&
            (part ? voices[i].part == part && voices[i].note == note : insts[PART_INST(voices[i].part)] == &inst_bonk)) {
            voices[i].gate = 0;
            voices[i].stage = 4;
        }
}

static void voice_on(int note, int vel) { voice_on_part(note, live_part(), 0, 0, vel); }

/* a note played by hand, or by the arpeggiator, ends: whatever algorithm it began on */
static void voice_off(int note)
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && !voices[i].seq && voices[i].note == note && PART_INST(own_part(&voices[i])) == cur_i) {
            voices[i].gate = 0;
            voices[i].stage = 4;
        }
}

static void voice_move(int from, int to)
{
    int i, moved = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && !voices[i].seq && voices[i].note == from && PART_INST(own_part(&voices[i])) == cur_i) {
            voices[i].note = (uint8_t)to;
            voices[i].target = (f32)to;
            moved = 1;
        }
    if (moved)
        last_pitch = ir[cur_i].last_pitch = ir[cur_i].note_p = (f32)to;
}

static void voices_release_all(void)
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage) {
            voices[i].gate = 0;
            voices[i].stage = 4;
        }
}

/* ---- arpeggiator ---------------------------------------------------------------------- */
static uint8_t held[16], held_vel[16];
static uint32_t direct[4];        /* notes sounding from a key without the ARP (route) */
static int nheld;
static int arp_i, arp_stepn;
static f32 arp_acc = 1e9f, arp_off;
static uint8_t arp_cur[16];
static int arp_ncur;
static int arp_was;
static const f32 RATE_TICKS[6] = {96.0f, 48.0f, 32.0f, 24.0f, 16.0f, 12.0f};

static void arp_take(int note, int on, int vel);  /* (the loop recorder, below) */

static void arp_release(void)
{
    int i;
    for (i = 0; i < arp_ncur; i++) {
        voice_off(arp_cur[i]);
        mout(0, arp_cur[i], 0);
        arp_take(arp_cur[i], 0, 0);
    }
    arp_ncur = 0;
}

static void arp_play(int note, int vel)
{
    voice_on(note, vel);
    mout(1, note, vel);
    arp_take(note, 1, vel);
    arp_cur[arp_ncur++] = (uint8_t)note;
}

static void arp_fire(const InstParams *ip, f32 len)
{
    uint8_t s[16], sv[16];
    int n = nheld, i, j, range = iclamp(ip->arp[2], 1, 4), total, idx = 0, mode = ip->arp[0];
    f32 gate = (f32)ip->arp[3] * 0.01f;
    arp_release();
    if (!n)
        return;
    for (i = 0; i < n; i++) {
        s[i] = held[i];
        sv[i] = held_vel[i];
    }
    if (mode != 5)
        for (i = 1; i < n; i++) {                /* sort ascending */
            uint8_t x = s[i], xv = sv[i];
            for (j = i; j > 0 && s[j - 1] > x; j--) {
                s[j] = s[j - 1];
                sv[j] = sv[j - 1];
            }
            s[j] = x;
            sv[j] = xv;
        }
    total = n * range;
    if (mode == 6) {                             /* CHORD: everything held, octave walking */
        int oct = arp_i % range;
        for (i = 0; i < n; i++) {
            int note = s[i] + 12 * oct;
            if (note <= 127)
                arp_play(note, sv[i]);
        }
        arp_i++;
    } else {
        int note;
        switch (mode) {
        case 2: idx = total - 1 - (arp_i % total); break;
        case 3: {
            int period = total > 1 ? 2 * total - 2 : 1, p = arp_i % period;
            idx = p < total ? p : period - p;
            break;
        }
        case 4: idx = (int)(rng_next(&eng_rng) % (uint32_t)total); break;
        default: idx = arp_i % total; break;
        }
        arp_i++;
        note = s[idx % n] + 12 * (idx / n);
        if (note <= 127)
            arp_play(note, sv[idx % n]);
    }
    arp_off = gate >= 0.995f ? 1e9f : len * maxf(0.06f, gate);
}

static void unlatch(void);
static void arp_tick(const InstParams *ip, f32 dticks)
{
    f32 step, sw, len;
    if (ip->arp[0] == 0) {
        if (arp_was) {
            arp_release();
            arp_was = 0;
            nheld = 0;
            if (st.keys[3] == 2)
                unlatch();                       /* (HOLD ARP: what it held goes with the ARP) */
        }
        return;
    }
    arp_was = 1;
    if (arp_ncur) {
        arp_off -= dticks;
        if (arp_off <= 0.0f)
            arp_release();
    }
    if (!nheld) {
        arp_acc = 1e9f;
        arp_i = 0;
        return;
    }
    step = RATE_TICKS[ip->arp[1] < 6 ? ip->arp[1] : 3];
    sw = (f32)st.glo[1] * 0.01f * 0.34f;
    len = ((arp_stepn - 1) & 1) ? step * (1.0f - sw) : step * (1.0f + sw);
    arp_acc += dticks;
    if (arp_acc >= len) {
        if (arp_acc > 1e8f) {
            arp_acc = 0.0f;
            arp_stepn = 0;
        } else
            arp_acc -= len;
        arp_fire(ip, (arp_stepn & 1) ? step * (1.0f - sw) : step * (1.0f + sw));
        arp_stepn++;
    }
}

/* a note after the latch and the loop: to the arpeggiator when it runs, else to a voice (and out, unless
 * it came in over MIDI) */
static void route(int note, int on, int vel, int from_midi)
{
    int i;
    uint32_t bit = 1u << (note & 31);
    /* A note started straight (ARP off) is ended straight, whatever ARP has become since: the ARP turned on
     * while the key was down took its release into the held list, and the voice rang on (#56). */
    if (!on && ((direct[note >> 5 & 3] & bit) || st.ip[cur_i].arp[0] == 0)) {
        direct[note >> 5 & 3] &= ~bit;
        voice_off(note);
        if (!from_midi)
            mout(0, note, 0);
        if (st.ip[cur_i].arp[0] == 0)
            return;
    }
    if (st.ip[cur_i].arp[0] == 0) {
        voice_on(note, vel);
        direct[note >> 5 & 3] |= bit;
        if (!from_midi)
            mout(1, note, vel);
        return;
    }
    if (on) {
        for (i = 0; i < nheld; i++)
            if (held[i] == note) {
                held_vel[i] = (uint8_t)vel;
                return;
            }
        if (nheld < 16) {
            held_vel[nheld] = (uint8_t)vel;
            held[nheld++] = (uint8_t)note;
        }
    } else {
        for (i = 0; i < nheld; i++)
            if (held[i] == note) {
                for (; i + 1 < nheld; i++) {
                    held[i] = held[i + 1];
                    held_vel[i] = held_vel[i + 1];
                }
                nheld--;
                break;
            }
    }
}

static void route_move(int from, int to, int vel)
{
    int i;
    uint32_t bit = 1u << (from & 31);
    if ((direct[from >> 5 & 3] & bit) || st.ip[cur_i].arp[0] == 0) {
        direct[from >> 5 & 3] &= ~bit;
        direct[to >> 5 & 3] |= 1u << (to & 31);
        voice_move(from, to);
        mout(1, to, vel);
        mout(0, from, 0);
        if (st.ip[cur_i].arp[0] == 0)
            return;
    }
    for (i = 0; i < nheld && held[i] != to; i++)
        ;
    if (i < nheld) {
        route(from, 0, 0, 0);
        return;
    }
    for (i = 0; i < nheld; i++)
        if (held[i] == from)
            held[i] = (uint8_t)to;
}

/* ---- the sequencer's clock: bars, meters, grids -------------------------------------------- */
static const uint16_t METER_TICKS[5] = {384, 288, 480, 288, 336};      /* 4/4 3/4 5/4 6/8 7/8 */
static const uint8_t GRID_TICKS[4] = {48, 24, 12, 96};                 /* 1/8 1/16 1/32, and 1/4 */

int seq_bar_ticks(void) { return METER_TICKS[st.seq[2] < 5 ? st.seq[2] : 0]; }
static int quarters(void) { return seq_bar_ticks() % 96 ? 48 : 96; }     /* (7/8 has no whole number of them: 1/8) */
int seq_grid_ticks(void) { return st.seq[4] == 3 ? quarters() : GRID_TICKS[st.seq[4] < 3 ? st.seq[4] : 1]; }

int seq_accent(int tick)
{
    if (tick == 0)
        return 2;
    switch (st.seq[2]) {
    case 3: return tick == 144;                              /* 6/8: two groups of three */
    case 4: return tick == 96 || tick == 192;                /* 7/8: 2 + 2 + 3 */
    default: return tick % 96 == 0;
    }
}

static int step_per_bar(void) { return seq_bar_ticks() / seq_grid_ticks(); }
static int loop_bars(void) { return 1 << imin(st.seq[1], 7); }   /* 1, 2, 4 ... 128; FREE: steps, as many as fit */
/* BARS in STEP is the length of the pattern in hand: with LAYERS on every step layer has its own (STEP_LAY), and the whole goes
 * round in the longest, the shorter ones repeating under it, or as TRACKS has them. */
static volatile int step_write;
int eng_step_most(void)
{
    int bars = 8;
    while (bars > 1 && bars * step_per_bar() > NSTEP)
        bars >>= 1;
    return bars;
}
static int own_bars(void) { return imin(eng_step_most(), 1 << imin(st.seq[0] == SEQ_STEP || !lay_place.bars ? st.seq[1] : lay_place.bars - 1, 6)); }
static int own_count(void) { return imin(NSTEP, own_bars() * step_per_bar()); }
int eng_step_len(int i) { return iclamp(lay_len[i], 1, eng_step_most()); }
static int step_bars(void)
{
    int i, b = 0;
    for (i = 0; i < NLAYER && layers(); i++)
        if (st.layer[i].part && STEP_LAY(i))
            b = imax(b, eng_step_len(i));
    return !b || step_write ? imax(b, own_bars()) : b;
}
static int step_count(void) { return imin(NSTEP, step_bars() * step_per_bar()); }

/* ---- loop recorder -------------------------------------------------------------------- */
/* on: bit 0 = on, bits 1..6 = its chord's cue (BAND), bit 7 = recorded this pass; part: what it was played on; lay: the layer (0 none); vel: 1..127 */
typedef struct LEv { uint16_t tick; uint8_t note; uint8_t on; uint8_t part, lay, vel, rsv; } LEv;
/* The events are kept in order of tick (a new one goes in after those of its tick), so a block finds the
 * ones it plays by halving instead of reading them all: with 2048 of them, reading every one in every
 * block would cost the sound more than the loop itself. */
static struct { uint8_t head[12]; LEv ev[NLEV]; } loop_mem;   /* the saved loop's own bytes (eng_loop_blob) */
#define lev loop_mem.ev
static int nlev;
typedef char loop_max_is_h1s[H1_LOOP_MAX == 12u + 8u * NLEV ? 1 : -1];
typedef char lev_is_8_bytes[sizeof(LEv) == 8 && sizeof loop_mem == 12 + 8 * NLEV ? 1 : -1];
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "the loop's events are saved as they lie in RAM: little-endian only"
#endif
static volatile uint32_t loop_gen;               /* changes with what is recorded: the loop is saved when it moves */
static volatile uint32_t loop_full;              /* counts the note-ons a full loop turned away (the UI says so) */
static uint8_t rec_part[128], rec_lay[128];      /* where each note held in a take went in, for its note-off */
static int8_t rec_shift[128];                    /* and how far SNAP moved it */
static uint32_t rec_open[4];                     /* notes whose note-on went in and whose note-off has room kept */
static int nopen;

static volatile f32 loop_pos, loop_len = 768.0f;
static f32 take_len, take_left;                 /* a short take (take_fit): its length, what is left of it */
static int free_take;                            /* a FREE first take whose length is still open */
static int free_dub;                             /* a FREE take over a loop: the loop repeated out as it passes the end */
static f32 free_base;                            /* that loop's length before it */
static f32 free_first, free_stop;                /* where its first note went (-1: none yet); where REC ends it (0: not yet) */
static uint32_t take_gen;                        /* loop_gen and the events as a take over the loop began: nothing played, */
static int take_nlev = -1;                       /* it is as it was, and there is nothing to save (-1: no such take) */
static f32 take_l0;
static f32 take_at;                              /* the bar line a take over the loop counts from */
static int take_n, take_n_at, take_n_len;        /* takes ended over a loop, and where the last went, in bars (the screen says) */
#define TAKE_TAG 1u                              /* LEv.rsv: a note of the take being made over the loop */
#define COPY_TAG 2u                              /* one of a layer's repeats, not as it was played (saved) */
#define KEEP_TAG 4u
#define MOVE_TAG 8u                              /* a movement made in this take (mv_close settles it) */
#define FROM_TAG 16u                             /* and where its knob stood before, put at the loop's start */
#define DEAD_TAG 32u                             /* to go, all together (mv_sweep: one by one is too long for a block) */
#define MV_NOTE 0x80u                            /* LEv.note from here on: a movement, its lane in the low bits, vel its value */
#define IS_MOVE(e) ((e)->note & MV_NOTE)
#define TAKE_WAIT 1.0e9f                         /* take_left: a take of a set length counts from its first note */
#define PICKUP 48.0f                             /* a note this close before a bar line is that bar's */
static void take_close(void);
uint8_t mv_now[NLAYER][NMV];
static void mv_close(void);
static void mv_claim(int lay);
LayPlaces lay_place;
/* where a layer's take is: its length and first bar, once (its repeats are for the TRACKS page to ask for) */
static void lay_put(int i, f32 len, f32 at)
{
    lay_len[i] = (uint16_t)len;
    lay_place.l[i].at = (uint8_t)(at / (f32)seq_bar_ticks() + 0.5f);
    lay_place.l[i].every = LAY_ONCE;
    lay_place.l[i].nudge = 0;
}
static void rec_forget(void)
{
    int i;
    rec_open[0] = rec_open[1] = rec_open[2] = rec_open[3] = 0;
    nopen = 0;
    free_take = 0;
    if (take_left > 0.0f || free_dub)                       /* (a short take given up: its notes stay, once, as recorded) */
        for (i = 0; i < nlev; i++) {
            if ((lev[i].rsv & TAKE_TAG) && lev[i].lay >= 1 && lev[i].lay <= NLAYER)
                lay_put(lev[i].lay - 1, loop_len, 0.0f);
            lev[i].rsv &= COPY_TAG | MOVE_TAG | FROM_TAG;
        }
    take_len = take_left = take_at = 0.0f;
    free_dub = 0;
    free_first = -1.0f;
    free_stop = 0.0f;
}

/* the first event at or after tick t */
static int lev_find(f32 t)
{
    int lo = 0, hi = nlev;
    while (lo < hi) {
        int mid = (lo + hi) >> 1;
        if ((f32)lev[mid].tick < t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* room for one more, in order: after every event of its tick or before (0: no room) */
static LEv *lev_insert(uint16_t tick)
{
    int i = nlev;
    if (nlev >= NLEV)
        return 0;
    while (i > 0 && lev[i - 1].tick > tick) {
        lev[i] = lev[i - 1];
        i--;
    }
    nlev++;
    return &lev[i];
}

/* ---- layers ----------------------------------------------------------------------------------
 * With LAYERS on, every take on a part is a layer of its own (st.layer): the part, and once the take is over
 * that part's knobs, ENV and LFO as they were. So a bass and a pad can both be COZY on the same algorithm,
 * each with its own envelope. Notes keep the layer they went in on (LEv.lay, st.step_lay). */
static APART void layer_snap(Layer *l)
{
    int inst = PART_INST(l->part), a = PART_ALGO(l->part), k;
    lay_send[l - st.layer][0] = (uint8_t)(st.ip[inst].fx[0] + 1);
    lay_send[l - st.layer][1] = (uint8_t)(st.ip[inst].fx[2] + 1);
    l->rsv[0] = (uint8_t)(100 - INST_VOL(inst)); /* (at the level and the place it was played at) */
    l->rsv[1] = (uint8_t)((l->rsv[1] & (LAY_MUTE | LAY_SOLO)) | LAY_PAN_BITS(LIVE_PAN));
    for (k = 0; k < 4; k++) {
        l->knob[k] = KNOBS(inst, a)[k];
        l->env[k] = st.ip[inst].env[k];
        l->lfo[k] = st.ip[inst].lfo[k];
    }
}

/* every open take ends: its layers keep the settings they have now */
static APART void layers_close(void)
{
    int i;
    mv_close();
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].open) {
            if (STEP_LAY(i))
                ;                                /* (steps: theirs is as it is) */
            else if (take_len > 0.0f)
                lay_put(i, take_len, take_at);
            else
                lay_put(i, loop_len, 0.0f);
            layer_snap(&st.layer[i]);
            st.layer[i].open = 0;
        }
}

/* the layers no recorded note is on (in the loop or the steps) let go, all of their settings with them: after
 * a clear, so the layer view shows only what is there and a mute or solo left behind hushes nothing (#55, #71) */
/* a layer gone: out of SONG's parts (its slot taken again later is a new layer to the song) */
static APART void song_drop(int i)
{
    int j;
    songp.known &= (uint16_t)~(1u << i);
    lay_zero(i);
    for (j = 0; j < NSONG; j++)
        songp.mask[j] &= (uint16_t)~(1u << i);
}

static APART void layers_tidy(void)
{
    uint8_t used[NLAYER];
    int i, j;
    for (i = 0; i < NLAYER; i++)
        used[i] = 0;
    for (i = 0; i < nlev; i++)
        if (lev[i].lay && !IS_MOVE(&lev[i]))
            used[(lev[i].lay - 1) & (NLAYER - 1)] = 1;
    for (i = 0; i < NSTEP; i++)
        for (j = 0; j < NSNOTE; j++)
            if (st.steps[i][j] && SLAY(st.step_lay[i][j]))
                used[(SLAY(st.step_lay[i][j]) - 1) & (NLAYER - 1)] = 1;
    for (i = 0; i < NLAYER; i++)
        if (!used[i] && !st.layer[i].open) {
            uint8_t *p = (uint8_t *)&st.layer[i];
            song_drop(i);
            for (j = 0; j < (int)sizeof(Layer); j++)
                p[j] = 0;
        }
    for (i = j = 0; i < nlev; i++)               /* (a movement goes with the last note of its layer) */
        if (!IS_MOVE(&lev[i]) || (lev[i].rsv & MOVE_TAG) || (lev[i].lay && lev[i].lay <= NLAYER && st.layer[lev[i].lay - 1].part))
            lev[j++] = lev[i];
    nlev = j;
}

/* the layer what is played now goes into: the open one of the part in hand, or a new one. 0 when there is no
 * room (then the notes follow their part as it is, as they did before layers had settings) */
static APART int layer_take(void)
{
    int part = live_part(), i;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part == part && st.layer[i].open)
            return i + 1;
    for (i = 0; i < NLAYER && st.layer[i].part; i++)
        ;
    if (i == NLAYER) {                           /* full: the layers no recorded note is on any more are let go */
        layers_tidy();
        for (i = 0; i < NLAYER && st.layer[i].part; i++)
            ;
        if (i == NLAYER)
            return 0;
    }
    st.layer[i].part = (uint8_t)part;
    st.layer[i].open = 1;
    st.layer[i].rsv[1] = 0;                      /* (a new layer: heard) */
    lay_born[i] = ++lay_births;
    lay_zero(i);
    layer_snap(&st.layer[i]);
    mv_claim(i + 1);
    return i + 1;
}

/* a recorded note's layer, if it is still the layer of that part */
static int layer_of(int lay, int part)
{
    return lay >= 1 && lay <= NLAYER && st.layer[lay - 1].part == part ? lay : 0;
}

/* The layer view (0.3.1): a layer muted, or another soloed, plays nothing (its notes are skipped, as a
 * muted track's are); its volume is a gain on its voices in the mix. Only with LAYERS on: off, every
 * note follows the hand, layers or not. */
static uint32_t lay_wait;                        /* bit l - 1: layer l was moved, and is heard again from the next bar */
static uint32_t lay_hushed;                      /* bit l - 1: layer l is not heard, as of this block */
SongParts songp;
static int song_cur;                             /* the part playing (not saved: a song starts at its first) */
int eng_song_part(void) { return songp.n ? song_cur % songp.n : 0; }
static void lay_hush_set(void);
static int band_cue;                             /* BAND: the last chord's, for the notes a take has of it (0: came without one) */
static void song_next(void)
{
    if (songp.on && songp.n) {
        song_cur = (song_cur + 1) % songp.n;
        lay_hush_set();
    }
}
static void lay_hush_set(void)
{
    uint32_t solo = 0, mute = 0;
    int i;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part) {
            if (st.layer[i].rsv[1] & LAY_SOLO) solo |= 1u << i;
            if (st.layer[i].rsv[1] & LAY_MUTE) mute |= 1u << i;
        }
    if (songp.on && songp.n && !solo)            /* SONG: the part says what is heard (a solo still wins) */
        mute = songp.known & ~songp.mask[song_cur % songp.n];
    lay_hushed = layers() ? (solo ? ~solo : mute) : 0u;
}
static f32 lay_knob(int lay, int k);
static int lay_hush(int lay) { return lay >= 1 && lay <= NLAYER && (lay_hushed >> (lay - 1) & 1u); }
int lay_fx(int lay, int inst, int space)
{
    int v = lay ? (int)lay_send[(lay - 1) & (NLAYER - 1)][space] - 1 : -1;
    return v >= 0 ? v : (int)st.ip[inst].fx[space ? 2 : 0];
}
static f32 send_echo(int v) { return (f32)v * (0.85f / 100.0f); }
static f32 send_space(int v) { f32 x = (f32)v * 0.01f; return x * (0.25f + 0.55f * x); }
static f32 lay_gain(int lay)
{
    f32 c = (f32)(100 - iclamp(st.layer[(lay - 1) & (NLAYER - 1)].rsv[0], 0, 100)) * 0.01f;
    int m = mv_now[(lay - 1) & (NLAYER - 1)][MV_VOL];
    if (m)
        c *= (f32)(m - 1) * 0.01f;
    return c * c;
}
static volatile int loop_state = LOOP_EMPTY;
static uint32_t loop_held[4];
static f32 click_env, click_ph, click_ph2, click_f, click_pe, click_lp, click_amp;
static f32 sub_l, sub_r;                         /* what is below hearing in the mix, to take off it */
#define SUB_K (H1_TAU * 18.0f * ISR)             /* 18 Hz */
static uint32_t click_rng = 0x7407C0DEu;
static int click_at = -1;
static f32 free_pos;                             /* the metronome's own bar, when nothing is running under it */
static int free_on;

/* ---- the metronome: a soft knock on the meter's beats, a little higher on the one ------------- */
static int click_mode(void) { return st.seq[5] < 3 ? st.seq[5] : CLICK_REC; }

static void click_run(f32 pos, int sound)
{
    int bt = seq_bar_ticks(), tick = (int)pos % bt, e = (int)pos / 24;
    if (pos < 0.0f)                              /* (a take begun a little before its bar) */
        return;
    if (e != click_at && sound && seq_accent(tick - tick % 24)) {
        click_env = 1.0f;
        click_pe = 1.0f;
        click_ph = click_ph2 = 0.0f;
        click_f = tick < 24 ? 392.0f : 294.0f;
        click_amp = tick < 24 ? 0.3f : 0.23f;
    }
    click_at = e;
}
static int loop_fresh;                           /* the take about to start replaces the loop */

static void loop_release(void)
{
    int n;
    for (n = 0; n < 128; n++)
        if (loop_held[n >> 5] & (1u << (n & 31)))
            route(n, 0, 0, 0);
    loop_held[0] = loop_held[1] = loop_held[2] = loop_held[3] = 0;
    for (n = 0; n < NVOICE; n++)                 /* and with LAYERS, the voices it started itself */
        if (voices[n].stage && voices[n].gate && voices[n].seq == 1) {
            voices[n].gate = 0;
            voices[n].stage = 4;
            mout(0, voices[n].note, 0);
        }
}

/* SONG: a part is as long as the longest layer it lets be heard, as each layer's take was long */
uint16_t lay_len[NLAYER];
uint8_t lay_send[NLAYER][2];
void lay_zero(int i)
{
    lay_len[i] = lay_send[i][0] = lay_send[i][1] = 0;
    lay_place.l[i].at = lay_place.l[i].every = 0;
    lay_place.l[i].nudge = 0;
    lay_place.rsv[i >> 3] &= (uint8_t)~(1u << (i & 7));
    for (int k = 0; k < NMV; k++)
        mv_now[i][k] = 0;
}
/* how often a layer comes round, in ticks: its own length, or every so many bars; the loop's if it is heard once */
static f32 lay_period(int i)
{
    int e = lay_place.l[i].every;
    f32 p = e == LAY_ONCE ? loop_len : e ? (f32)(e * seq_bar_ticks()) : (f32)lay_len[i];
    return p > 0.0f && p < loop_len && !STEP_LAY(i) ? p : loop_len;
}
static uint32_t have_gen = ~0u, lay_have;
static volatile f32 play_end = 768.0f;
static f32 part_end(void)
{
    uint32_t m = 0;
    int i;
    uint32_t len = (uint32_t)loop_len;
    if (!songp.on || !songp.n || loop_state != LOOP_PLAY || !layers() || !nlev)
        return loop_len;
    if (have_gen != loop_gen) {
        have_gen = loop_gen;
        lay_have = 0;
        for (i = 0; i < nlev; i++)
            lay_have |= 1u << (lev[i].lay <= NLAYER ? lev[i].lay : 0);
    }
    for (i = 0; i <= NLAYER; i++)
        if ((lay_have >> i & 1u) && !lay_hush(i)) {
            uint32_t l = i ? (uint32_t)lay_period(i - 1) : 0u;
            if (!l || l >= len)
                return loop_len;
            if (l > m)
                m = l;
        }
    return m ? (f32)m : loop_len;
}

static void mv_play(const LEv *e);
static void loop_play_range(f32 a, f32 b)
{
    int i;
    for (i = lev_find(a); i < nlev && (f32)lev[i].tick < b; i++) {
        if (IS_MOVE(&lev[i]))
            mv_play(&lev[i]);
        else if (!(lev[i].on & 0x80)) {
            int n = lev[i].note, vel = lev[i].vel ? lev[i].vel : 127;
            if (layers()) {                      /* each note on the part it was played on, past the arpeggiator */
                int part = lev[i].part ? lev[i].part : live_part(), lay = layer_of(lev[i].lay, part);
                if (lev[i].on & 1) {
                    if (lay_hush(lay) || (lay && (lay_wait >> (lay - 1) & 1u)))
                        continue;
                    voice_on_part(n, part, 1, lay, vel);
                    if (PART_INST(part) == I_BAND)
                        band_chord(lev[i].on >> 1 & 63, lay, 0.0f);
                    mout(1, n, vel);
                } else {
                    voice_off_part(n, part, lay);
                    mout(0, n, 0);
                }
            } else if (lev[i].on & 1) {
                if (cur_i == I_BAND)
                    band_chord(lev[i].on >> 1 & 63, 0, 0.0f);
                loop_held[n >> 5] |= 1u << (n & 31);
                route(n, 1, vel, 0);
            } else if (loop_held[n >> 5] & (1u << (n & 31))) {
                loop_held[n >> 5] &= ~(1u << (n & 31));
                route(n, 0, 0, 0);
            }
        }
    }
}

static void dub_extend(void);
static void dub_finish(void);
static f32 free_cap(void);
static void loop_tick(f32 dticks)
{
    f32 a, b, end;
    int i, s = loop_state;
    if (s != LOOP_REC && s != LOOP_PLAY && s != LOOP_DUB)
        return;
    a = loop_pos;
    b = a + dticks;
    if (s == LOOP_DUB && free_dub && free_stop > 0.0f && b >= free_stop) {
        f32 over = b - free_stop;
        loop_pos = free_stop;
        dub_finish();
        s = loop_state;
        a = loop_pos;
        b = a + over;
    }
    if (s == LOOP_DUB && free_dub && b >= loop_len && free_first >= 0.0f) {   /* (knobs alone: round the loop it is) */
        if (loop_len + free_base <= free_cap())
            dub_extend();
        else {                                   /* (as long as a loop can be: the take ends as it comes round) */
            free_dub = 0;
            take_len = loop_len;
            take_left = loop_len - a;
        }
    }
    end = part_end();
    if (lay_wait) {                              /* (from an eighth before the bar line: a note nudged early is in) */
        f32 bt = (f32)seq_bar_ticks();
        if (ifloor((a + PICKUP) / bt) != ifloor((b + PICKUP) / bt))
            lay_wait = 0;
    }
    if (s != LOOP_REC)
        loop_play_range(a, b < end ? b : end);
    if (s == LOOP_DUB && take_left > 0.0f && (take_left -= dticks) <= 0.0f) {
        loop_pos = b < loop_len ? b : b - loop_len;   /* (the take's end, where its held notes end) */
        take_close();
    }
    click_run(b, s == LOOP_PLAY ? click_mode() == CLICK_ON : click_mode() != CLICK_OFF);
    if (b >= end) {
        int cut = a >= end;                      /* (the part made shorter under it: on in the bar it is in) */
        b = cut ? b - (f32)ifloor(b / end) * end : b - end;
        loop_release();
        for (i = 0; i < nlev; i++)
            lev[i].on &= 0x7F;
        if (s == LOOP_REC) {
            loop_state = LOOP_PLAY;
            rec_forget();
            layers_close();
        }
        click_at = -1;
        if (cut)
            loop_play_range(b > dticks ? b - dticks : 0.0f, b);
        else {
            song_next();                         /* SONG: the next part, as it comes round */
            loop_play_range(0.0f, b);
        }
    }
    loop_pos = b;
    play_end = part_end();
}

static int arp_recorded(void);
/* CHORDS: a chord is recorded as one. Its first note snaps, and the others keep as far after it as they were struck */
enum { CH_NONE, CH_FIRST, CH_AFTER, CH_PROG };
static int chord_now;                            /* what the note being taken is */
static f32 chord_shift;                          /* ticks its first was moved */
static int chord_took, chord_lay, chord_step;    /* it is in the take; on this layer; or in this step */
static uint32_t chord_open[4];                   /* notes in the take from chords, whose ends are to come */

/* its note comes in at t: an end of the same note put down after that (it was let go of late) is the one before's */
static void chord_make_way(int note, int part, f32 t)
{
    int i;
    for (i = nlev - 1; i >= 0 && (f32)lev[i].tick > t; i--)
        if (lev[i].on == 0x80 && lev[i].note == note && lev[i].part == part && (f32)lev[i].tick <= loop_pos) {
            LEv e = lev[i], *d;
            for (nlev--; i < nlev; i++)
                lev[i] = lev[i + 1];
            e.tick = (uint16_t)t;
            d = lev_insert(e.tick);
            if (d)
                *d = e;
            return;
        }
}
static int lev_end(int i);
/* its note ends at t, and may have been moved to start later than that: then the end goes after it */
static int dub_grows(void) { return loop_state == LOOP_DUB && free_dub && loop_len + free_base <= free_cap(); }   /* (a FREE take: the
                                                  * loop's end is not the take's, and a note snapped onto it is the next bar's) */
static f32 chord_end(int note, int part, f32 t, f32 q)
{
    int i;
    for (i = 0; i < nlev; i++)
        if ((lev[i].on & 0x81) == 0x81 && lev[i].note == note && lev[i].part == part && lev_end(i) == i) {      /* (not one that has its end) */
            f32 d = (f32)lev[i].tick - t;
            if (d < 0.0f)
                d += loop_len;
            if (d <= q) {
                t += maxf(d + 6.0f, chord_shift);
                return t >= loop_len && !dub_grows() ? t - loop_len : t;
            }
        }
    return t;
}

/* a note's end at t, SNAP having put its start later than it was struck, past its end maybe: as long as it was, up to
 * a 1/16, and else where it was let go */
static f32 snap_end(int note, int part, f32 t)
{
    int i;
    for (i = nlev - 1; i >= 0; i--)
        if ((lev[i].on & 0x81) == 0x81 && lev[i].note == note && lev[i].part == part && lev_end(i) == i) {
            f32 at = (f32)lev[i].tick, by = (f32)rec_shift[note], held = t - at + by;
            while (held < 0.0f)
                held += loop_len;
            while (held >= loop_len)
                held -= loop_len;
            if (held - by >= minf(held, 24.0f))
                return t;
            t = at + maxf(6.0f, minf(held, 24.0f));
            return t >= loop_len && !dub_grows() ? t - loop_len : t;
        }
    return t;
}

static f32 bar_of(f32 t)                         /* the start of the bar a note at t is in */
{
    f32 bt = (f32)seq_bar_ticks();
    return (f32)ifloor((t + PICKUP) / bt) * bt;
}

static APART void loop_record(int note, int on, int vel)
{
    static const f32 Q[3] = {0.0f, 24.0f, 48.0f};
    f32 t = loop_pos, q = st.seq[3] == 3 ? (f32)quarters() : Q[st.seq[3] < 3 ? st.seq[3] : 0];
    if (q > 0.0f && arp_recorded())              /* the arpeggiator's notes to its own RATE, not to SNAP's 1/16: its */
        q = RATE_TICKS[st.ip[cur_i].arp[1] < 6 ? st.ip[cur_i].arp[1] : 3];   /* triplets and 1/32s kept (#49) */
    int part, lay, kept;
    LEv *e;
    note &= 127;
    kept = (rec_open[note >> 5] >> (note & 31)) & 1;
    if (on) {                                    /* a note-on keeps room for its note-off: none ever goes missing */
        if (kept || nlev + nopen + 2 > NLEV) {
            if (!kept)
                loop_full++;
            return;
        }
    } else if (!kept && nlev + nopen + 1 > NLEV)
        return;
    if (on && q > 0.0f) {
        if (chord_now != CH_AFTER)
            chord_shift = (f32)ifloor(t / q + 0.5f) * q - t;
        t += chord_shift;
    } else if (on && chord_now != CH_AFTER)
        chord_shift = 0.0f;
    if (on && chord_now) {
        if (chord_now == CH_FIRST)
            chord_took = 0;
        if (loop_state == LOOP_REC && !free_take && t >= loop_len)
            return;                              /* (it is the beat after the take) */
        if (loop_state == LOOP_PLAY && t >= 0.0f)
            return;                              /* (the take closed under it: only what still falls before its end) */
    }
    if (on && chord_now == CH_AFTER)
        t = (f32)ifloor(t + 0.5f);                /* (to the nearest tick: an even strum stays even) */
    if (t < 0.0f && loop_state == LOOP_REC) {    /* (before the take's first bar: on it, and the rest of a strum after it) */
        if (on && chord_now != CH_AFTER)
            chord_shift -= t;
        t = on ? 0.0f : 12.0f;
    }
    if (on && t >= loop_len && !dub_grows())
        t -= loop_len;
    if (on && t < 0.0f)
        t += loop_len;
    if (on && free_first < 0.0f) {
        free_first = maxf(loop_pos, 0.0f);
        if (take_left >= TAKE_WAIT) {            /* (a set length, counted from the bar its first note is in) */
            take_at = bar_of(loop_pos);
            take_left = take_at + take_len - loop_pos;
            if (take_at >= loop_len)
                take_at = 0.0f;
        }
    }
    if (on) {                                    /* (its note-off goes in where it did, whatever is in hand by then) */
        part = live_part();
        lay = !layers() ? 0 : chord_now == CH_AFTER ? chord_lay : layer_take();
        rec_part[note] = (uint8_t)part;
        rec_lay[note] = (uint8_t)lay;
        rec_shift[note] = (int8_t)(q > 0.0f ? chord_shift : 0.0f);
    } else {
        part = rec_part[note] ? rec_part[note] : live_part();
        lay = layer_of(rec_lay[note], part);     /* (a note-on from an earlier take: its layer may be another's now) */
    }
    if (on && chord_now) {
        chord_took = 1;
        chord_lay = lay;
        chord_make_way(note, part, t);
        chord_open[note >> 5] |= 1u << (note & 31);
    } else if (chord_open[note >> 5] >> (note & 31) & 1u) {
        chord_open[note >> 5] &= ~(1u << (note & 31));
        if (!on && q > 0.0f)
            t = chord_end(note, part, t, q);
    } else if (!on && rec_shift[note] > 0)
        t = snap_end(note, part, t);
    if (kept) {                                  /* (the room it kept is the room it takes) */
        rec_open[note >> 5] &= ~(1u << (note & 31));
        nopen--;
    }
    e = lev_insert((uint16_t)t);
    if (!e)
        return;
    e->tick = (uint16_t)t;
    e->note = (uint8_t)note;
    e->on = (uint8_t)((on ? 1 | (cur_i == I_BAND ? band_cue << 1 : 0) : 0) | 0x80);
    e->part = (uint8_t)part;
    e->lay = (uint8_t)lay;
    e->vel = (uint8_t)(on ? iclamp(vel, 1, 127) : 0);
    e->rsv = take_left > 0.0f || free_dub ? TAKE_TAG : 0u;
    if (on) {
        rec_open[note >> 5] |= 1u << (note & 31);
        nopen++;
    }
    loop_gen++;
}

/* ---- a take's own length (0.4.0, #69): with LAYERS on and a loop there, BARS is the next take's length.
 * Longer than the loop: the loop is repeated out to it first (each layer plays again, as it was) and the take
 * goes on over all of it. Shorter: the take closes itself once that long, counted from the bar of its first note.
 * Either way what was played stays where it was played, once: the layer's place (LayPlace) says where that is, and
 * the TRACKS page has it moved or repeated (lay_edit). Bars are powers of two, so one always divides the other;
 * a meter changed since (no whole number of takes in the loop) leaves the take as long as the loop. */

static void lay_len_keep(f32 was)                /* the loop made longer: what was once round it comes every time round it was */
{
    int i, n = (int)(was / (f32)seq_bar_ticks() + 0.5f);
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part && !st.layer[i].open && !STEP_LAY(i)) {
            if (!lay_len[i])
                lay_len[i] = (uint16_t)was;
            if (lay_place.l[i].every == LAY_ONCE)
                lay_place.l[i].every = (uint8_t)((f32)lay_len[i] >= was ? 0 : n);
        }
}
static void lay_len_fit(void)                    /* and back: every time round is once */
{
    int i;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part && !st.layer[i].open && lay_len[i] && !STEP_LAY(i) && lay_period(i) >= loop_len)
            lay_place.l[i].every = LAY_ONCE;
}
static void loop_extend(f32 want)               /* every event again, a loop's length on, out to want */
{
    int n0 = nlev, k, i, copies = (int)(want / loop_len + 0.5f);
    lay_len_keep(loop_len);
    for (k = 1; k < copies; k++)
        for (i = 0; i < n0; i++) {
            if (nlev + nopen + 1 > NLEV) {
                loop_full++;
                goto done;
            }
            lev[nlev] = lev[i];                  /* (each copy after the last, a loop later: still in order) */
            lev[nlev].tick = (uint16_t)(lev[i].tick + (f32)k * loop_len);
            lev[nlev].on &= 0x7F;
            lev[nlev].rsv = COPY_TAG;
            nlev++;
        }
done:
    loop_len = want;
    loop_gen++;
}

static f32 step_pos(void);
static f32 pat_ticks(void);
static volatile int step_playing;
/* A take over a loop the pattern is longer than, or does not come out even with: the loop is repeated out until they
 * do, or the take, longer than the loop, would start elsewhere in the pattern the next time PLAY is pressed. */
static void pat_fit(void)
{
    f32 p = pat_ticks(), l = loop_len, best = 1.0e9f, at = step_pos();
    int k, j, pick = 0;
    for (k = 1; k <= 4 && absf((f32)k * l - (f32)ifloor((f32)k * l / p + 0.5f) * p) > 0.5f; k++)
        ;
    if (k == 1 || k > 4 || (f32)k * l > free_cap() || nlev * k > NLEV)
        return;
    for (j = 0; j < k; j++) {
        f32 d = loop_pos + (f32)j * l - at;
        d = absf(d - (f32)ifloor(d / p + 0.5f) * p);
        if (d < best - 0.5f) {
            best = d;
            pick = j;
        }
    }
    loop_extend((f32)k * l);
    loop_pos += (f32)pick * l;
}

static APART void take_fit(void)                       /* at a take's start over a loop: BARS against the loop */
{
    f32 want = (f32)(loop_bars() * seq_bar_ticks()), r;
    int pat = layers() && step_playing;          /* (over the pattern, with nothing in the loop yet: its length is there) */
    take_gen = loop_gen;
    take_nlev = nlev;
    take_l0 = loop_len;
    take_len = take_left = take_at = 0.0f;
    free_first = -1.0f;
    if (pat && nlev && !songp.on)
        pat_fit();
    if (st.seq[1] == BARS_FREE) {
        free_dub = (nlev || pat) && !songp.on;
        free_base = loop_len;
        free_stop = 0.0f;
        return;
    }
    if (!layers() || (!nlev && !pat) || (want == loop_len && nlev))
        return;
    r = want > loop_len ? want / loop_len : loop_len / want;
    if (r != (f32)(int)r)
        return;
    if (want > loop_len) {
        loop_extend(want);
        if (nlev)
            return;
    }
    take_len = want;
    take_left = TAKE_WAIT;
}

static void take_same(void)                      /* a take ended: with nothing in it the loop is the one there was, so */
{                                                /* no save, which costs the sound time (app.c, ring_step) */
    if (take_nlev >= 0 && nlev == take_nlev && loop_len == take_l0 && free_first < 0.0f)
        loop_gen = take_gen;
    take_nlev = -1;
}
static void loop_record(int note, int on, int vel);
static APART void take_close(void)                     /* a take over the loop ends: it is where it was played */
{
    int i, some = 0;
    f32 bt = (f32)seq_bar_ticks();
    for (i = 0; i < 128; i++)                    /* (keys still down: their notes end here, in the take) */
        if (rec_open[i >> 5] >> (i & 31) & 1u)
            loop_record(i, 0, 0);
    for (i = 0; i < nlev; i++)
        if (lev[i].rsv & TAKE_TAG) {
            lev[i].rsv &= COPY_TAG;
            lev[i].on &= 0x7F;                   /* (heard from now on, as a closed take's notes are) */
            if (lev[i].lay)
                lay_put(lev[i].lay - 1, take_len, take_at);
            some = 1;
        }
    layers_close();
    if (some) {
        take_n_at = (int)(take_at / bt + 0.5f);
        take_n_len = (int)(take_len / bt + 0.5f);
        take_n++;
    }
    loop_state = nlev ? LOOP_PLAY : LOOP_EMPTY;  /* (nothing played over the pattern: no loop) */
    rec_forget();
    lay_len_fit();
    loop_gen++;
    take_same();
}

/* ---- a layer moved or repeated (the TRACKS page): START and NUDGE shift it, PLAYS says how often it comes round.
 * Its repeats are notes of the loop like any other, marked, so they can be taken off again. */
static int lev_end(int i)                        /* the end of the note that starts at event i, round the loop (i: none) */
{
    int j, k;
    for (j = 1; j < nlev; j++) {
        k = i + j < nlev ? i + j : i + j - nlev;
        if (lev[k].note == lev[i].note && lev[k].lay == lev[i].lay && lev[k].part == lev[i].part)
            return lev[k].on & 1 ? i : k;
    }
    return i;
}
static f32 round_in(f32 t, f32 l) { return t - (f32)ifloor(t / l) * l; }
static int lev_put(const LEv *e, f32 t)          /* another of it at t, at the end: lev_sort is to follow */
{
    if (nlev + nopen + 1 > NLEV) {
        loop_full++;
        return 0;
    }
    lev[nlev] = *e;
    lev[nlev].tick = (uint16_t)t;
    lev[nlev++].rsv = COPY_TAG;
    return 1;
}
static void lev_sort(void);
/* Main loop: with a long loop this takes about as long as a block of sound, too long to do inside one (it popped). The
 * sequencers and the events wait meanwhile (lev_busy, in block()), a few ms at most, and then catch up. */
static volatile int lev_busy;
static uint32_t edit_blk;                        /* when a layer was last moved, in blocks, and that one was */
static int edited;
static int mv_whole(int lay, f32 len);
static void mv_chase(void);
static APART void lay_edit(int lay, int what, int v)
{
    LayPlace *p = &lay_place.l[lay - 1];
    f32 bt = (f32)seq_bar_ticks(), l = loop_len, shift = 0.0f, per, start, len;
    int i, j, k, n, bars = (int)(l / bt + 0.5f), marked = 0, some = 0, even, whole = 0;
    if (loop_state == LOOP_REC || loop_state == LOOP_DUB || absf(l - (f32)bars * bt) > 0.5f)
        return;
    for (i = 0; i < nlev; i++)
        if (lev[i].lay == lay && !IS_MOVE(&lev[i])) {
            some = 1;
            marked |= lev[i].rsv & COPY_TAG;
        }
    if (!some)
        return;
    if (!lay_len[lay - 1])
        lay_len[lay - 1] = (uint16_t)l;
    len = minf((f32)lay_len[lay - 1], l);
    if (!marked && lay_period(lay - 1) < l)      /* (repeated out by a version that did not mark them) */
        for (i = 0; i < nlev; i++)
            if (lev[i].lay == lay && !IS_MOVE(&lev[i]) && (f32)lev[i].tick >= len)
                lev[i].rsv |= COPY_TAG;
    whole = mv_whole(lay, len);
    post((uint32_t)EV_PLACE << 8 | (uint32_t)lay);
    for (i = 0; i < nlev; i++)                   /* what was played, each note with its own end */
        if (lev[i].lay == lay && (lev[i].on & 1) && !(lev[i].rsv & COPY_TAG)) {
            lev[i].rsv |= KEEP_TAG;
            lev[lev_end(i)].rsv |= KEEP_TAG;
        } else if (lev[i].lay == lay && IS_MOVE(&lev[i]) && (!(lev[i].rsv & COPY_TAG) || (whole >> (lev[i].note & 7) & 1)))
            lev[i].rsv |= KEEP_TAG;
    if (what == PLACE_START) {
        k = iclamp(p->at + v, 0, bars - 1);
        shift = (f32)(k - p->at) * bt;
        p->at = (uint8_t)k;
    } else if (what == PLACE_NUDGE) {
        k = iclamp(p->nudge + v, -NUDGE_MAX, NUDGE_MAX);
        shift = (f32)(k - p->nudge) * 24.0f;
        p->nudge = (int8_t)k;
    } else
        p->every = (uint8_t)v;
    for (i = j = 0; i < nlev; i++) {
        LEv e = lev[i];
        if (e.lay == lay) {
            if (!(e.rsv & KEEP_TAG))
                continue;
            e.rsv = 0;
            e.on &= 0x7F;
            if (e.note != (MV_NOTE | MV_VOL))
                e.tick = (uint16_t)round_in((f32)e.tick + shift, l);
        }
        lev[j++] = e;
    }
    nlev = j;
    lev_sort();
    per = lay_period(lay - 1);
    start = (f32)p->at * bt + (f32)p->nudge * 24.0f;
    n = (int)(l / per + 0.5f);
    even = absf((f32)n * per - l) < 0.5f;        /* (else the last is cut short at the loop's end, and one before the first) */
    for (i = 0, j = nlev; per < l && i < j; i++)
        if (lev[i].lay == lay && IS_MOVE(&lev[i])) {     /* (its knobs come round with it) */
            LEv m = lev[i];
            f32 at = round_in((f32)m.tick - start, l), t;
            if (whole >> (m.note & 7) & 1)
                continue;
            for (k = even ? 1 : -(int)(start / per) - 1; even ? k < n : start + (f32)k * per < l; k++) {
                t = start + (f32)k * per + at;
                if (k && (even || (t >= 0.0f && t < l)) && !lev_put(&m, even ? round_in(t, l) : t))
                    goto full;
            }
        } else if (lev[i].lay == lay && (lev[i].on & 1)) {
            LEv on = lev[i], off;
            f32 at = round_in((f32)on.tick - start, l), d;
            k = lev_end(i);
            if (k == i)
                continue;
            off = lev[k];
            d = round_in((f32)off.tick - (f32)on.tick, l);
            if (at >= maxf(len, l - PICKUP))
                at -= l;
            for (k = even ? 1 : -(int)(start / per) - 1; even ? k < n : start + (f32)k * per < l; k++) {
                f32 t = start + (f32)k * per + at, e;
                if (!k)
                    continue;
                if (even) {
                    t = round_in(t, l);
                    e = round_in(t + d, l);
                } else {
                    if (t < maxf(0.0f, start + len - l) || t >= l - 1.0f)
                        continue;
                    e = minf(t + d, l - 1.0f);
                }
                if (nlev + nopen + 2 > NLEV) {
                    loop_full++;
                    goto full;
                }
                lev_put(&on, t);
                lev_put(&off, e);
            }
        }
full:
    lev_sort();
    lay_len_fit();
    mv_chase();
    loop_gen++;
}

/* With LAYERS a take is played back note for note, past the arpeggiator, so what goes into it is what
 * the arpeggiator played, not the keys that were held. */
static int arp_recorded(void) { return layers() && st.ip[cur_i].arp[0] != 0; }
static void arp_take(int note, int on, int vel)
{
    if (arp_recorded() && st.seq[0] != SEQ_STEP && (loop_state == LOOP_REC || loop_state == LOOP_DUB))
        loop_record(note, on, vel);
}

/* ---- a FREE take (BARS FREE): the first take of a loop runs on until REC, and the loop is the nearest
 * whole number of bars to it, one at least. Short of the bar line, the take goes on recording up to it. Past it,
 * what was played after the line is the loop's start (the notes moved there), and the take ends at once. With
 * no REC it ends at 128 bars, or as many as the ticks hold. */
static f32 free_cap(void)
{
    int bt = seq_bar_ticks();
    return (f32)(imin(128, 65535 / bt - 1) * bt);
}
static void lev_wrap(f32 len)                    /* the events at len and on, len earlier, each into its place */
{
    int i, j;
    for (j = 0; j < nlev && (f32)lev[j].tick < len; j++)
        ;
    for (; j < nlev; j++) {                      /* (a few notes: those played past the line) */
        LEv e = lev[j];
        e.tick = (uint16_t)((f32)e.tick - len);
        for (i = j; i > 0 && lev[i - 1].tick > e.tick; i--)
            lev[i] = lev[i - 1];
        lev[i] = e;
    }
}
/* a take of a progression closed a little after the bar line: the chord it had just gone on to is not the take's */
static volatile int late_close;
int eng_take_late(void) { int l = late_close; late_close = 0; return l; }
static SMALL void prog_late(f32 end)
{
    uint32_t gone[4] = {0, 0, 0, 0};
    int i, j;
    if (!chords_running() || !chords_live())
        return;
    late_close = 1;
    for (i = j = 0; i < nlev; i++) {
        LEv e = lev[i];
        uint32_t w = e.note >> 5 & 3u, b = 1u << (e.note & 31);
        if ((f32)e.tick >= end && !IS_MOVE(&e) && !(e.rsv & COPY_TAG)) {
            if (e.on & 1) {
                gone[w] |= b;
                if (rec_open[w] & b) {
                    rec_open[w] &= ~b;
                    nopen--;
                }
            }
            if (gone[w] & b)
                continue;
            e.tick = (uint16_t)(end - 1.0f);     /* (the end of one before it) */
        }
        lev[j++] = e;
    }
    nlev = j;
}
static void free_wrap(f32 len)
{
    int i;
    lev_wrap(len);
    loop_len = len;
    while (loop_pos >= len)
        loop_pos -= len;
    for (i = 0; i < 128; i++)                    /* (keys still down: their notes end here) */
        if (rec_open[i >> 5] >> (i & 31) & 1u)
            loop_record(i, 0, 0);
    for (i = 0; i < nlev; i++) {
        lev[i].on &= 0x7F;
        lev[i].rsv &= COPY_TAG | MOVE_TAG | FROM_TAG;
    }
    loop_state = LOOP_PLAY;
    rec_forget();
    layers_close();
    loop_gen++;
}
/* A FREE take ends with the last bar played in: is the one begun at from only the time it took to get to REC? Nothing struck
 * in it (a 1/16 before it is the bar before's), and once half of it has gone by nothing held or turned past its first
 * quarter, nor BAND playing on in the take. (A bar of rest at the end is what BARS is for.) */
static APART int bar_spare(f32 from)
{
    f32 bt = (f32)seq_bar_ticks();
    int i, half = loop_pos - from >= 0.5f * bt, in, band = half && band_running();
    if (half && nopen)
        return 0;
    for (i = nlev - 1; i >= 0 && (band || (f32)lev[i].tick > from - 24.0f); i--) {
        in = loop_state == LOOP_REC || (lev[i].rsv & (TAKE_TAG | MOVE_TAG));
        if (in && band && PART_INST(lev[i].part) == I_BAND)
            return 0;
        if (in && (f32)lev[i].tick > from - 24.0f && ((!IS_MOVE(&lev[i]) && (lev[i].on & 1)) || (half && (f32)lev[i].tick > from + 0.25f * bt)))
            return 0;
    }
    return 1;
}
static APART void free_end(void)
{
    f32 bt = (f32)seq_bar_ticks(), n = maxf(loop_pos, 0.0f) / bt, len = (f32)ifloor(n + 0.5f);
    while (len > 1.0f && bar_spare((len - 1.0f) * bt))
        len -= 1.0f;
    len = maxf(1.0f, len) * bt;
    free_take = 0;
    if (loop_pos < len) {
        lev_wrap(len);                           /* (SNAP put a note just short of the line onto it: the start's) */
        loop_len = len;
    } else {
        prog_late(len);
        free_wrap(len);
    }
}

/* FREE over a loop: as the take comes to the loop's end the loop is repeated out by its old length (the layers
 * under it, not the take), so the take goes on over it; REC ends it at the nearest of those ends. Ended before
 * the first, it is an overdub like any other. */
static void lev_sort(void);
static void dub_extend(void)
{
    int n0 = nlev, i, past = n0 && (f32)lev[n0 - 1].tick >= loop_len;    /* (a note of the take is there already) */
    f32 from = loop_len - free_base;
    if (from <= 0.0f)
        lay_len_keep(loop_len);
    for (i = 0; i < n0; i++)
        if (!(lev[i].rsv & (TAKE_TAG | MOVE_TAG)) && (f32)lev[i].tick >= from) {
            if (nlev + nopen + 1 > NLEV) {
                loop_full++;
                break;
            }
            lev[nlev] = lev[i];                  /* (after every event there: still in order) */
            lev[nlev].tick = (uint16_t)((f32)lev[i].tick + free_base);
            lev[nlev].on &= 0x7F;
            lev[nlev].rsv = COPY_TAG;
            nlev++;
        }
    loop_len += free_base;
    loop_gen++;
    if (past)
        lev_sort();
}
/* the events in order of tick, a note-off before a note-on of the same tick: after a take's notes were moved */
static void lev_sort(void)
{
    static const int G[] = {701, 301, 132, 57, 23, 10, 4, 1};
    int g, i, j;
    for (g = 0; g < 8; g++)
        for (i = G[g]; i < nlev; i++) {
            LEv e = lev[i];
            int k = e.tick * 2 + (e.on & 1);
            for (j = i; j >= G[g] && lev[j - G[g]].tick * 2 + (lev[j - G[g]].on & 1) > k; j -= G[g])
                lev[j] = lev[j - G[g]];
            lev[j] = e;
        }
}

/* ---- movements (MOVES): a knob turned in a take ------------------------------------------------
 * Each step of it is an event of the loop, among the notes: MV_NOTE | its lane, vel its value, never a note-on, so
 * what the loop does with its events (grown, saved, a layer cleared) it does with these. A sound knob's movement is
 * the take's own layer's; in a take with no note yet, that of the instrument's newest layer, until a note opens one
 * (mv_claim). Volume is a closed layer's, over its own level. As the take ends mv_close settles them: what was there
 * under the hand goes, the rest stays. A movement within the layer's own length moves and repeats with it; one that
 * goes on past it is the whole loop's (mv_whole), and only moves. Volume's is always the loop's. */
#define MV_STEP 6                                /* ticks between two steps of one (31 ms at 120) */
#define MV_HAND 48                               /* a turn holds off what was there for so long after it */
static uint8_t mv_hand[NLAYER][NMV];             /* sixths of that left, while the hand has it */
static uint8_t mv_pre[4], mv_pre_on;             /* where the live knobs stood before they were turned in this take, 1 up */
static int mv_pre_inst;
static f32 mv_acc;
static volatile int mv_any, mv_lay, mv_lane;     /* the take has some; the last one's */

static int mv_is(const LEv *e, int lay, int lane) { return e->note == (MV_NOTE | (uint32_t)lane) && e->lay == lay; }
static void mv_drop(int i)
{
    for (nlev--; i < nlev; i++)
        lev[i] = lev[i + 1];
}
static void mv_sweep(void)
{
    int i, j;
    for (i = j = 0; i < nlev; i++)
        if (!(lev[i].rsv & DEAD_TAG))
            lev[j++] = lev[i];
    nlev = j;
}
static LEv *mv_put(int lay, int lane, f32 tick, int v, uint32_t rsv)
{
    LEv *e = nlev + nopen + 1 > NLEV ? 0 : lev_insert((uint16_t)tick);
    if (!e) {
        loop_full++;
        return 0;
    }
    e->tick = (uint16_t)tick;
    e->note = (uint8_t)(MV_NOTE | (uint32_t)lane);
    e->on = 0;
    e->part = lay ? st.layer[lay - 1].part : live_part();
    e->lay = (uint8_t)lay;
    e->vel = (uint8_t)iclamp(v, 0, 100);
    e->rsv = (uint8_t)rsv;
    return e;
}
static void mv_play(const LEv *e)
{
    int l = e->lay - 1, k = e->note & 7;
    if (layers() && l >= 0 && l < NLAYER && k < NMV && !mv_hand[l][k] && !MOVES_OFF(l))
        mv_now[l][k] = (uint8_t)(e->vel + 1u);
}
/* where every movement stands at loop_pos (the last step before it, round the loop); with MOVES off, at its start */
static APART void mv_chase(void)
{
    uint16_t best[NLAYER][NMV];
    f32 l = loop_len, bt = (f32)seq_bar_ticks();
    int i, k;
    for (i = 0; i < NLAYER; i++)
        for (k = 0; k < NMV; k++) {
            best[i][k] = 0xFFFFu;
            if (!mv_hand[i][k])
                mv_now[i][k] = 0;
        }
    for (i = 0; i < nlev; i++) {
        int y = lev[i].lay - 1;
        f32 d = loop_pos;
        k = lev[i].note & 7;
        if (!IS_MOVE(&lev[i]) || y < 0 || y >= NLAYER || k >= NMV || mv_hand[y][k])
            continue;
        if (MOVES_OFF(y)) {
            f32 s = k == MV_VOL ? 0.0f : (f32)lay_place.l[y].at * bt + (f32)lay_place.l[y].nudge * 24.0f;
            d = round_in((f32)lev[i].tick - s, l);
        } else
            d = round_in(d - (f32)lev[i].tick, l);
        if ((uint16_t)d <= best[y][k]) {
            best[y][k] = (uint16_t)d;
            mv_now[y][k] = (uint8_t)(lev[i].vel + 1u);
        }
    }
}
/* the lanes with a step of their own outside the layer's own length: the loop's, not to be repeated with it */
static int mv_whole(int lay, f32 len)
{
    f32 s = (f32)lay_place.l[lay - 1].at * (f32)seq_bar_ticks() + (f32)lay_place.l[lay - 1].nudge * 24.0f;
    int i, m = 1 << MV_VOL;
    for (i = 0; i < nlev; i++)
        if (IS_MOVE(&lev[i]) && lev[i].lay == lay && !(lev[i].rsv & COPY_TAG) && round_in((f32)lev[i].tick - s, loop_len) >= len)
            m |= 1 << (lev[i].note & 7);
    return m;
}
/* the layer a sound knob is turned for: the take's own, or the newest there is of the instrument (0: none yet) */
static int mv_target(void)
{
    int i, best = 0, part = live_part();
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].open && st.layer[i].part == part)
            return i + 1;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part && !st.layer[i].open && PART_INST(st.layer[i].part) == cur_i && (!best || lay_born[i] >= lay_born[best - 1]))
            best = i + 1;
    return best;
}
static APART void mv_take(int lay, int lane, int v, int was)
{
    int i, t = imax(0, (int)loop_pos), have = 0, done = 0;
    if ((loop_state != LOOP_REC && loop_state != LOOP_DUB) || !layers() || lane >= NMV || lay > NLAYER || (lane == MV_VOL) != (lay > 0))
        return;
    if (lay && (!st.layer[lay - 1].part || st.layer[lay - 1].open))
        return;
    if (!lay) {
        if (mv_pre_inst != cur_i)
            mv_pre_on = 0;
        mv_pre_inst = cur_i;
        if (!(mv_pre_on >> lane & 1u))
            mv_pre[lane] = (uint8_t)was;
        mv_pre_on |= (uint8_t)(1u << lane);
        lay = mv_target();
    }
    mv_any = 1;
    mv_lay = lay;
    mv_lane = lane;
    if (t >= (int)loop_len)
        t = 0;
    for (i = 0; i < nlev && !have; i++)
        have = mv_is(&lev[i], lay, lane);
    if (!have && lay && !st.layer[lay - 1].open) {   /* its first: from where the layer has it, at the loop's start */
        Layer *l = &st.layer[lay - 1];
        int from = lane == MV_VOL ? 100 - iclamp(l->rsv[0], 0, 100) : l->knob[lane];
        if (!mv_put(lay, lane, 0.0f, from, MOVE_TAG | FROM_TAG))
            return;
        if (lane == MV_VOL)                      /* (its level is in the movement now: VOLUME is over the whole of it) */
            l->rsv[0] = 0;
    }
    for (i = lev_find((f32)(t - MV_STEP + 1)); i < nlev && lev[i].tick < t + MV_HAND; i++)
        if (mv_is(&lev[i], lay, lane) && (lev[i].rsv & MOVE_TAG) && !(lev[i].rsv & FROM_TAG && lev[i].tick <= t && t)) {
            if (lev[i].tick <= t && !done) {
                lev[i].vel = (uint8_t)iclamp(v, 0, 100);
                lev[i].rsv = MOVE_TAG;
                done = 1;
            } else if (lev[i].tick > t)          /* (a time round before this one's) */
                mv_drop(i--);
        }
    if (!done)
        mv_put(lay, lane, (f32)t, v, MOVE_TAG);
    if (lay) {
        mv_now[lay - 1][lane] = (uint8_t)(iclamp(v, 0, 100) + 1);
        mv_hand[lay - 1][lane] = MV_HAND / MV_STEP;
    }
    loop_gen++;
}
/* a note opened a layer: the sound knobs turned so far in the take were for it */
static APART void mv_claim(int lay)
{
    int i, j, own = 0;
    if (!mv_any)
        return;
    for (i = j = 0; i < nlev; i++) {
        LEv e = lev[i];
        if (IS_MOVE(&e) && (e.rsv & MOVE_TAG) && (e.note & 7) != MV_VOL && PART_INST(e.part) == PART_INST(st.layer[lay - 1].part)
            && !(e.lay && e.lay <= NLAYER && st.layer[e.lay - 1].open)) {
            if (e.lay && e.lay <= NLAYER)
                mv_hand[e.lay - 1][e.note & 7] = 0;
            if (e.rsv & FROM_TAG)
                continue;
            e.lay = (uint8_t)lay;
            e.part = st.layer[lay - 1].part;
            own = 1;
        }
        lev[j++] = e;
    }
    nlev = j;
    if (own) {
        if (mv_lane != MV_VOL)
            mv_lay = lay;
        mv_chase();
    }
}
/* the hand lets go of it: once round the block */
static void mv_tick(f32 dticks)
{
    int i, k;
    if (!mv_any || (mv_acc += dticks) < (f32)MV_STEP)
        return;
    mv_acc -= (f32)MV_STEP;
    for (i = 0; i < NLAYER; i++)
        for (k = 0; k < NMV; k++)
            if (mv_hand[i][k])
                mv_hand[i][k]--;
}
/* a layer made in this take: its movement from its own start on, and no further than it goes */
static APART void mv_settle_new(int lay, int lane, f32 s, f32 len)
{
    f32 l = loop_len, far = -1.0f;
    int i, v = lane < 4 && (mv_pre_on >> lane & 1u) && mv_pre_inst == PART_INST(st.layer[lay - 1].part) ? mv_pre[lane] : -1, first = 0;
    for (i = 0; i < nlev; i++)
        if (mv_is(&lev[i], lay, lane)) {
            f32 d = round_in((f32)lev[i].tick - s, l);
            if (d >= len) {                      /* (turned before its first bar: it starts from there) */
                if (d > (l + len) * 0.5f && d > far) {
                    far = d;
                    v = lev[i].vel;
                }
                lev[i].rsv = DEAD_TAG;
            } else {
                first |= d < 0.5f;
                lev[i].rsv = 0;
            }
        }
    mv_sweep();
    if (!first && v >= 0)
        mv_put(lay, lane, round_in(s, l), v, 0);
}
/* one there was before: what this take turned over what it had */
static APART void mv_settle_old(int lay, int lane)
{
    f32 l = loop_len, s, len;
    int i, j, k, v = -1, at_end = 0;
    for (i = 0; i < nlev; i++) {
        if (!mv_is(&lev[i], lay, lane))
            continue;
        if (!(lev[i].rsv & MOVE_TAG))            /* (back from it, round the loop, as far as the hand holds) */
            for (k = i, j = 0; j < nlev; j++) {
                k = k ? k - 1 : nlev - 1;
                if (round_in((f32)lev[i].tick - (f32)lev[k].tick, l) >= (f32)MV_HAND)
                    break;
                if (mv_is(&lev[k], lay, lane) && (lev[k].rsv & (MOVE_TAG | FROM_TAG)) == MOVE_TAG) {
                    lev[i].rsv |= DEAD_TAG;
                    break;
                }
            }
    }
    mv_sweep();
    len = lay_len[lay - 1] && !STEP_LAY(lay - 1) ? (f32)lay_len[lay - 1] : l;
    s = (f32)lay_place.l[lay - 1].at * (f32)seq_bar_ticks() + (f32)lay_place.l[lay - 1].nudge * 24.0f;
    s = round_in(s + len, l);
    for (i = 0; i < nlev; i++)
        if (mv_is(&lev[i], lay, lane)) {
            lev[i].rsv = 0;
            at_end |= absf((f32)lev[i].tick - s) < 0.5f;
            if ((f32)lev[i].tick <= s || v < 0)
                v = lev[i].vel;
        }
    if (lane != MV_VOL && !at_end && v >= 0 && lay_period(lay - 1) < l && len < l)
        mv_put(lay, lane, s, v, 0);              /* (a step past its own length: it is the loop's, as it was played) */
}
/* the take ends (layers_close, its layers still open) */
static APART void mv_close(void)
{
    uint8_t had[NLAYER];
    int i, k;
    if (!mv_any)
        return;
    mv_any = 0;
    for (i = 0; i < NLAYER; i++) {
        had[i] = 0;
        for (k = 0; k < NMV; k++)
            mv_hand[i][k] = 0;
    }
    for (i = 0; i < nlev; i++)
        if (IS_MOVE(&lev[i]) && (lev[i].rsv & MOVE_TAG)) {
            int y = lev[i].lay;
            if (y && y <= NLAYER && st.layer[y - 1].part)
                had[y - 1] |= (uint8_t)(1u << (lev[i].note & 7));
            else
                lev[i].rsv |= DEAD_TAG;          /* (no note came, and there is no layer of the instrument's) */
        }
    mv_sweep();
    for (i = 0; i < NLAYER; i++)
        for (k = 0; k < NMV; k++)
            if (had[i] >> k & 1u) {
                if (st.layer[i].open)
                    mv_settle_new(i + 1, k, take_len > 0.0f ? take_at : 0.0f, take_len > 0.0f ? take_len : loop_len);
                else
                    mv_settle_old(i + 1, k);
                take_nlev = -1;                  /* (something to save, notes or none) */
            }
    mv_pre_on = 0;
    if (!nlev && loop_state != LOOP_ARMED)
        loop_state = LOOP_EMPTY;
    mv_chase();
    loop_gen++;
}
/* a layer's movement in these lanes, gone */
/* and all of one up or down by d, as far as its highest or its lowest goes: its shape stays */
static APART void mv_shift(int lay, int lane, int d)
{
    int i;
    if (lay < 1 || lay > NLAYER || loop_state == LOOP_REC || loop_state == LOOP_DUB)
        return;
    for (i = 0; i < nlev; i++)
        if (mv_is(&lev[i], lay, lane))
            d = iclamp(d, -(int)lev[i].vel, 100 - (int)lev[i].vel);
    if (!d)
        return;
    for (i = 0; i < nlev; i++)
        if (mv_is(&lev[i], lay, lane))
            lev[i].vel = (uint8_t)(lev[i].vel + d);
    st.layer[lay - 1].knob[lane & 3] = (uint8_t)iclamp(st.layer[lay - 1].knob[lane & 3] + d, 0, 100);
    loop_gen++;
}
static APART void mv_clear(int lay, int lanes)
{
    int i, vol = 0;
    if (lay < 1 || lay > NLAYER || loop_state == LOOP_REC || loop_state == LOOP_DUB)
        return;
    for (i = 0; i < nlev; i++)
        if (IS_MOVE(&lev[i]) && lev[i].lay == lay && lanes >> (lev[i].note & 7) & 1) {
            if ((lev[i].note & 7) == MV_VOL && !vol) {   /* (its level went into the movement as it was made: back to it) */
                uint8_t *c = &st.layer[lay - 1].rsv[0];
                *c = (uint8_t)(100 - ((100 - iclamp(*c, 0, 100)) * lev[i].vel + 50) / 100);
                vol = 1;
            }
            lev[i].rsv |= DEAD_TAG;
        }
    mv_sweep();
    loop_gen++;
    if (!nlev && loop_state != LOOP_ARMED) {
        loop_pos = 0.0f;
        loop_state = LOOP_EMPTY;
    }
}
void eng_moves_clear(int lay, int lanes) { post((uint32_t)EV_MOVES << 8 | (uint32_t)lay | (uint32_t)lanes << 16); }
void eng_moves_shift(int lay, int lane, int d)
{
    post((uint32_t)EV_MOVES << 8 | (uint32_t)lay | (uint32_t)lane << 16 | (uint32_t)(iclamp(d, -100, 100) + 128) << 24);
}
void eng_post_turn(int lay, int lane, int v, int was)
{
    post((uint32_t)EV_TURN << 8 | (uint32_t)(lane | lay << 3) | (uint32_t)iclamp(v, 0, 100) << 16 | (uint32_t)iclamp(was, 0, 100) << 24);
}
SMALL int eng_move_next(int i, int lay, int lane, int *tick, int *v, int *fresh)
{
    int ne = nlev;
    for (; i < ne && i < NLEV; i++)
        if (mv_is(&lev[i], lay, lane)) {
            *tick = lev[i].tick;
            *v = lev[i].vel;
            *fresh = (lev[i].rsv & (MOVE_TAG | FROM_TAG)) == MOVE_TAG;
            return i + 1;
        }
    return 0;
}
SMALL int eng_moves(int lay)
{
    static uint8_t m[NLAYER];
    static uint32_t gen = ~0u;
    int i, ne = nlev;
    if (gen != loop_gen) {                       /* (read again only when the loop has changed) */
        gen = loop_gen;
        for (i = 0; i < NLAYER; i++)
            m[i] = 0;
        for (i = 0; i < ne && i < NLEV; i++)
            if (IS_MOVE(&lev[i]) && lev[i].lay && lev[i].lay <= NLAYER)
                m[lev[i].lay - 1] |= (uint8_t)(1u << (lev[i].note & 7));
    }
    return lay >= 1 && lay <= NLAYER ? m[lay - 1] : 0;
}
int eng_move_hand(int *lay, int *lane)
{
    *lay = mv_lay;
    *lane = mv_lane;
    return mv_any;
}

/* The take's length: from the bar its first note is in (an eighth before a bar line is that bar's), the whole
 * bars to REC (pressed up to a quarter of a bar late, those before it), less those at the end with nothing played in them (bar_spare). */
static f32 dub_len(f32 *start)
{
    f32 bt = (f32)seq_bar_ticks(), lb = free_base / bt, n;
    int r;
    *start = free_first < 0.0f ? 0.0f : bar_of(free_first);
    if (free_first < 0.0f)
        return free_base;
    n = maxf(0.0f, (loop_pos - *start) / bt);
    if (absf(lb - (f32)(int)(lb + 0.5f)) > 0.01f)    /* (a loop of another meter: whole ones of it) */
        return (f32)imax(1, ifloor(n / lb + 0.5f)) * free_base;
    r = imax(1, -ifloor(0.25f - n));
    while (r > 1 && bar_spare(*start + (f32)(r - 1) * bt))
        r--;
    return minf((f32)r * bt, maxf(free_base, free_cap()));
}

/* the end: the loop its old length, or as many of it as the take needs, the repeats begun past that dropped, the
 * take's notes where they were played (past the loop's end, round it) */
static APART void dub_finish(void)
{
    f32 start, t = dub_len(&start), len = (f32)imax(1, -ifloor(0.001f - t / free_base)) * free_base, e = loop_pos;
    int i, j;
    if (start + t < loop_pos)
        prog_late(start + t);
    for (i = j = 0; i < nlev; i++) {
        LEv v = lev[i];
        v.on &= 0x7F;                            /* (the loop came round under the take: the notes of a take just before it */
        if (v.rsv & (TAKE_TAG | MOVE_TAG)) {     /* are heard again, and end what of them is sounding) */
            f32 k = (f32)v.tick;
            while (k >= len)
                k -= len;
            v.tick = (uint16_t)k;
        } else if ((f32)v.tick >= len)
            continue;
        lev[j++] = v;
    }
    nlev = j;
    lev_sort();
    loop_len = len;
    while (e >= len)
        e -= len;
    loop_pos = e;
    free_stop = 0.0f;
    take_len = t;
    take_at = start >= len ? start - len : start;
    take_close();
}

/* REC (or a stop) in a FREE take over the loop: short of its end it records on up to it */
static void dub_end(int now)
{
    f32 start, t = dub_len(&start);
    if (!now && free_first >= 0.0f && loop_pos < start + t) {
        free_stop = start + t;
        return;
    }
    dub_finish();
}

static void loop_stop(void)
{
    if (free_take)
        free_end();
    if (free_dub)
        dub_end(1);
    rec_forget();
    loop_release();
    lay_wait = 0;
    loop_state = nlev ? LOOP_IDLE : LOOP_EMPTY;
    loop_pos = 0.0f;
    layers_close();
}

/* ---- step sequencer -------------------------------------------------------------------------
 * A row of steps, st.steps, up to four notes each. Stopped with WRITE on, a key (or a chord)
 * fills the step under the cursor and the cursor moves on when the hand lifts; running with
 * WRITE on, what is played lands on the nearest step. */
static volatile int step_playing, step_cursor, step_at;
static f32 step_acc;
#define NSND 32                                  /* (each of up to eight bars of steps can have some, and long ones ring on) */
const uint8_t STEP_LENS[NSLEN] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 24, 32, 48, 64};
static f32 step_left[NSND];                      /* the ticks each has still to sound */
static uint8_t step_snd[NSND], step_sp[NSND], step_sl[NSND];   /* the notes the step holds, the part of each (0:
                                                                         * through route) and its layer */
static int step_nsnd, step_gesture, step_tie;    /* step_tie: the length's code of what is being written */

static APART void step_let_go(int i)             /* one of them ends: the last takes its place in the list */
{
    int n = step_snd[i], part = step_sp[i], lay = step_sl[i], k = --step_nsnd;
    step_snd[i] = step_snd[k]; step_sp[i] = step_sp[k]; step_sl[i] = step_sl[k]; step_left[i] = step_left[k];
    if (part) {
        voice_off_part(n, part, lay);
        mout(0, n, 0);
    } else
        route(n, 0, 0, 0);
}
static void step_release(void)
{
    while (step_nsnd)
        step_let_go(step_nsnd - 1);
}

static int loop_running(void) { return loop_state >= LOOP_REC; }
/* the loop's bars if the pattern goes into it a whole number of times, else the pattern's */
int eng_step_span(void)
{
    int b = step_bars(), l = loop_state == LOOP_EMPTY ? 0 : (int)(loop_len / (f32)seq_bar_ticks() + 0.5f);
    return l > b && l % b == 0 ? l : b;
}
SMALL int eng_step_src(int i, int bar)
{
    int n = eng_step_span(), l = imin(eng_step_len(i), n), e = lay_place.l[i].every;
    int p = e == (int)LAY_ONCE ? n : e ? iclamp(e, l, n) : l, d = ((bar - lay_place.l[i].at) % p + p) % p;
    return d < l ? d : -1;
}
static void step_fire_at(int i, int own, int here, f32 late);
static f32 step_len(int i);
/* late: ticks into it already. own: only the notes of the instrument in hand (LAYERS), just that step, and briefly */
static APART void step_fire(int i, f32 late, int own)
{
    int pb = step_per_bar(), n = step_count(), bar = i / pb, k;
    if (own)
        step_release();
    if (own || !layers())
        step_fire_at(i, own, -1, late);
    else {
        if (loop_running() && eng_step_span() * pb > n)     /* (the loop is the longer: its bar) */
            bar = (int)((loop_pos - (f32)(i % pb * seq_grid_ticks())) / (f32)seq_bar_ticks() + 0.5f);
        for (k = i % pb; k < n; k += pb)         /* each bar of steps, for the layers that are in it now */
            step_fire_at(k, 0, k == i ? bar | 256 : bar, late);
    }
}
static void step_fire_at(int i, int own, int here, f32 late)       /* here: the bar it is, + 256: and the step itself; -1: just play it */
{
    int j, k, m;
    for (j = 0; j < NSNOTE; j++)
        if (st.steps[i][j]) {
            int n = st.steps[i][j] - 1, part = 0, lay = 0, vel = st.step_vel[i][j] ? st.step_vel[i][j] : 127;
            if (layers()) {
                part = part_ok(st.step_part[i][j]) ? st.step_part[i][j] : live_part();
                if (own && PART_INST(part) != cur_i)
                    continue;
                lay = layer_of(SLAY(st.step_lay[i][j]), part);
                if (lay_hush(lay) || (here >= 0 && (lay && STEP_LAY(lay - 1) ? eng_step_src(lay - 1, here & 255) != i / step_per_bar() : here < 256)))
                    continue;
            }
            for (k = 0; k < step_nsnd; k++)      /* (still sounding from before: that one ends, and this is a new one) */
                if (step_snd[k] == n && step_sp[k] == part && step_sl[k] == lay)
                    step_let_go(k--);
            if (step_nsnd == NSND)
                step_let_go(0);
            if (part) {
                voice_on_part(n, part, 3, lay, vel);    /* (3: the loop coming round does not let go of it) */
                if (PART_INST(part) == I_BAND)
                    band_chord(0, lay, 0.0f);
                mout(1, n, vel);
            } else {
                route(n, 1, vel, 0);
                if (cur_i == I_BAND)
                    band_chord(0, 0, 0.0f);
            }
            step_snd[step_nsnd] = (uint8_t)n;
            step_sl[step_nsnd] = (uint8_t)lay;
            if (own)
                step_left[step_nsnd] = 30.0f;
            else {                               /* its steps, and a little less for the last, so the next is struck anew */
                f32 t = -late;
                for (m = SLEN(st.step_lay[i][j]), k = 0; k < m; k++)
                    t += step_len(i + k) * (k == m - 1 ? 0.85f : 1.0f);
                step_left[step_nsnd] = t;
            }
            step_sp[step_nsnd++] = (uint8_t)part;
        }
}

/* everything the sequencer holds, however it started it */
static void seq_release_all(void)
{
    loop_release();
    step_release();
}

static f32 step_len(int i)
{
    f32 g = (f32)seq_grid_ticks(), sw = st.seq[4] < 2 ? (f32)st.glo[1] * 0.01f * 0.34f : 0.0f;
    return (i & 1) ? g * (1.0f - sw) : g * (1.0f + sw);
}

static int step_has(void)                        /* is there anything in the pattern */
{
    int i;
    for (i = 0; i < NSTEP; i++)
        if (st.steps[i][0])
            return 1;
    return 0;
}
static f32 pat_ticks(void) { return (f32)(step_count() * seq_grid_ticks()); }
static f32 step_pos(void)                        /* where the pattern is, in ticks (an odd step starts late, by the swing) */
{
    f32 g = (f32)seq_grid_ticks();
    return (f32)step_at * g + (step_at & 1 ? step_len(0) - g : 0.0f) + step_acc;
}
/* what is recorded as the pattern plays is as long as the key was down, in whole steps from the one it went in: where
 * each note held went (step + 1), its part, and which step that was, counted without end */
static uint8_t srec_i[128], srec_part[128];
static uint16_t srec_at[128], step_total;
static APART void step_long(int i, int note, int part, int code)     /* part 0: every note of the instrument in hand */
{
    int j;
    for (j = 0; j < NSNOTE && st.steps[i][j]; j++)
        if (note < 0 ? !layers() || PART_INST(st.step_part[i][j]) == cur_i : st.steps[i][j] == note + 1 && st.step_part[i][j] == part)
            st.step_lay[i][j] = (uint8_t)(SLAY(st.step_lay[i][j]) + (int)SLAY_N * code);
}
static APART void step_lift(int note)
{
    int c = 0, i = srec_i[note &= 127] - 1;
    f32 d;
    if (i < 0)
        return;
    srec_i[note] = 0;
    d = minf((f32)(int16_t)(uint16_t)(step_total - srec_at[note]) + step_acc / step_len(step_at), (f32)own_count());
    while (c < NSLEN - 1 && d >= 0.5f * (f32)(STEP_LENS[c] + STEP_LENS[c + 1]) && STEP_LENS[c + 1] <= own_count())
        c++;
    step_long(i, note, srec_part[note], c);
}
static void step_lift_all(void)
{
    int n;
    for (n = 0; n < 128; n++)
        step_lift(n);
}
static void step_stop(void)
{
    step_lift_all();
    step_release();
    step_playing = 0;
    step_at = 0;
    step_acc = 0.0f;
}

/* the pattern from t ticks on (CLOCK IN's continue; 0 from the top), the step there sounding only if it would be */
static APART void step_start_at(f32 t)
{
    f32 all = 0.0f;
    int n = step_count(), i = 0;
    for (; i < n; i++)
        all += step_len(i);
    i = (int)(t / all);
    t -= (f32)i * all;
    if (!loop_running())
        song_cur = songp.n ? i % songp.n : 0;
    for (i = 0; i < n - 1 && t >= step_len(i); i++)
        t -= step_len(i);
    step_release();
    step_playing = 1;
    step_at = i;
    step_acc = t;
    if (!loop_running()) {
        click_at = -1;
        arp_acc = 1e9f;
    }
    if (t < step_len(i) * 0.85f)
        step_fire(i, t, 0);
}
static void step_start(void) { step_start_at(0.0f); }

static void loop_start(void)
{
    int i;
    for (i = 0; i < nlev; i++)
        lev[i].on &= 0x7F;
    loop_pos = 0.0f;
    click_at = -1;
    arp_acc = 1e9f;
    song_cur = 0;
    mv_chase();
    loop_state = LOOP_PLAY;
}

/* The pattern and the loop play together (LAYERS on): each goes round in its own whole bars, so where they are in the
 * bar is the same, and what little the pattern has strayed from the loop is made up as it goes. */
static f32 step_stray(void)
{
    f32 bt = (f32)seq_bar_ticks(), d;
    if (!step_playing || !loop_running())
        return 0.0f;
    d = loop_pos - step_pos();
    d -= (f32)ifloor(d / bt + 0.5f) * bt;
    return absf(d) < 20.0f ? d : 0.0f;         /* (SWING turned as they play moves an odd step by up to 16) */
}
static void step_tick(f32 dticks)
{
    int n = step_count(), i;
    for (i = step_nsnd - 1; i >= 0; i--)
        if ((step_left[i] -= dticks) <= 0.0f)
            step_let_go(i);
    if (step_cursor >= own_count())
        step_cursor = 0;
    if (!step_playing)
        return;
    step_acc += dticks;
    if (step_at >= n)
        step_at %= n;
    if (step_acc >= step_len(step_at)) {
        int at = step_at;
        step_acc = maxf(0.0f, step_acc - step_len(at));     /* (made shorter as it goes: at the same place in its bar) */
        at = (at + 1) % n;
        if (at == 0) {
            if (!loop_running()) {
                click_at = -1;
                song_next();                     /* SONG: the next part, as the pattern comes round */
            }
        }
        step_at = at;
        step_total++;
        step_fire(at, 0.0f, 0);
    }
    if (!loop_running() && loop_state != LOOP_ARMED)
        click_run((f32)(step_at * seq_grid_ticks()) + step_acc, click_mode() == CLICK_ON);
}

/* with nothing playing, the metronome keeps its own bar: while a take is armed, or always if it is ON */
/* what keeps a bar of its own: the 808's beat, or BAND */
static int own_on(void) { return beat_on() || band_running(); }
static f32 own_bar(void) { return beat_on() ? beat_bar() : band_bar(); }
static void free_tick(f32 dticks)
{
    int cm = click_mode(), s = loop_state, run;
    if (s == LOOP_ARMED)
        run = cm != CLICK_OFF || own_on();
    else
        run = !step_playing && !loop_running() && cm == CLICK_ON;
    if (!run) {
        free_on = 0;
        return;
    }
    if (step_playing) {                          /* (armed over the pattern: its bar) */
        f32 bt = (f32)seq_bar_ticks();
        free_pos = step_pos();
        free_pos -= (f32)ifloor(free_pos / bt) * bt;
        if (!free_on)
            click_at = (int)free_pos / 24;
        free_on = 1;
    } else if (!free_on) {
        free_on = 1;
        free_pos = own_on() ? own_bar() : 0.0f;
        click_at = -1;
    } else if (own_on())
        free_pos = own_bar();
    else {
        free_pos += dticks;
        if (free_pos >= (f32)seq_bar_ticks()) {
            free_pos -= (f32)seq_bar_ticks();
            click_at = -1;
        }
    }
    click_run(free_pos, cm != CLICK_OFF);
}

static APART void step_put(int i, int note, int vel)
{
    int j, part = live_part();
    for (j = 0; j < NSNOTE; j++)
        if (st.steps[i][j] == note + 1 && (!layers() || st.step_part[i][j] == part)) {
            st.step_vel[i][j] = (uint8_t)iclamp(vel, 1, 127);
            st.step_lay[i][j] = (uint8_t)SLAY(st.step_lay[i][j]);    /* (a step long, until it is held for more) */
            return;
        }
    for (j = 0; j < NSNOTE - 1 && st.steps[i][j]; j++)
        ;
    st.steps[i][j] = (uint8_t)(note + 1);
    st.step_part[i][j] = (uint8_t)part;
    st.step_vel[i][j] = (uint8_t)iclamp(vel, 1, 127);
    st.step_lay[i][j] = (uint8_t)(layers() ? layer_take() : 0);
    j = SLAY(st.step_lay[i][j]) - 1;
    if (j >= 0 && !STEP_LAY(j)) {                /* a new layer: as long as BARS says, over and over */
        lay_len[j] = (uint16_t)(1 << imin(st.seq[1], 6));
        lay_place.l[j].at = lay_place.l[j].every = 0;
        lay_place.l[j].nudge = 0;
    }
}

static void step_clear(int i)
{
    int j;
    for (j = 0; j < NSNOTE; j++)
        st.steps[i][j] = st.step_part[i][j] = st.step_vel[i][j] = st.step_lay[i][j] = 0;
}

/* a note's instrument: the one it was played on, or with none kept, the one in hand */
static int tag_inst(int part) { return part_ok((uint32_t)part) ? PART_INST(part) : cur_i; }

/* only the notes of one instrument out of a step: the others close up */
static APART void step_clear_inst(int i, int inst)
{
    int j, k = 0;
    for (j = 0; j < NSNOTE; j++)
        if (st.steps[i][j] && tag_inst(st.step_part[i][j]) != inst) {
            st.steps[i][k] = st.steps[i][j];
            st.step_part[i][k] = st.step_part[i][j];
            st.step_vel[i][k] = st.step_vel[i][j];
            st.step_lay[i][k] = st.step_lay[i][j];
            k++;
        }
    for (; k < NSNOTE; k++)
        st.steps[i][k] = st.step_part[i][k] = st.step_vel[i][k] = st.step_lay[i][k] = 0;
}

/* a new chord on a step: with LAYERS only the instrument in hand gives up its place there */
static void step_empty(int i)
{
    if (layers())
        step_clear_inst(i, cur_i);
    else
        step_clear(i);
}

static void layers_tidy(void);
static void step_blank(int i)                    /* EDIT: a rest, of the instrument in hand; the others keep theirs */
{
    step_empty(i);
    if (layers())
        layers_tidy();                           /* (a layer with no note left is gone) */
}

static APART void step_record(int note, int on, int vel)
{
    int n = own_count();
    if (!on)
        step_lift(note);
    if (step_playing) {
        if (on) {
            int i = step_at % n, d;
            if (step_acc > step_len(i) * 0.5f)
                i = i + 1 >= n ? 0 : i + 1;
            if (chord_now == CH_AFTER && chord_step < n)
                i = chord_step;                  /* (a chord goes in one step) */
            chord_step = i;
            step_put(i, note, vel);
            d = (i - step_at % n + n) % n;       /* (the step it went in: this one, the next, or a chord's a little before) */
            srec_at[note & 127] = (uint16_t)(step_total + (d > 1 ? d - n : d));
            srec_part[note & 127] = (uint8_t)live_part();
            srec_i[note & 127] = (uint8_t)(i + 1);
        }
        return;
    }
    if (on) {
        if (step_gesture++ == 0) {
            step_empty(step_cursor);
            step_tie = 0;
        }
        step_put(step_cursor, note, vel);
        if (step_tie)
            step_long(step_cursor, -1, 0, step_tie);
    } else if (step_gesture > 0 && --step_gesture == 0)
        step_cursor = step_cursor + STEP_LENS[step_tie] >= n ? 0 : step_cursor + STEP_LENS[step_tie];
}

/* ---- live notes: the latch, then the recorder, then route -------------------------------- */
static uint32_t latched[4];
static int phys_down;

/* REC armed: the take starts, on the first note or on PLAY */
static APART void take_go(void)
{
    int pat = layers() && (step_playing || step_has());
    if (loop_state != LOOP_ARMED)
        return;
    if (loop_fresh && nlev && layers()) {
        int i;                                   /* LAYERS: a take over a stopped loop joins it from the top, */
        for (i = 0; i < nlev; i++)               /* and nothing is erased (holding REC is what clears) */
            lev[i].on &= 0x7F;
        loop_pos = step_playing ? round_in(step_pos(), loop_len) : 0.0f;
        click_at = -1;
        loop_state = LOOP_DUB;
        arp_acc = 1e9f;
        song_cur = 0;
        if (pat && !step_playing)
            step_start_at(0.0f);
        take_fit();
        return;
    }
    if (pat) {                                   /* nothing in the loop, but a pattern: the take goes over that, from where */
        nlev = 0;                                /* it is, so it is there again the next time PLAY starts them both */
        rec_forget();
        loop_len = pat_ticks();
        loop_pos = step_playing ? step_pos() : free_on ? free_pos : 0.0f;
        click_at = free_on || step_playing ? (int)loop_pos / 24 : -1;
        loop_state = LOOP_DUB;
        if (!step_playing)
            step_start_at(loop_pos);
        take_fit();
        loop_gen++;
        return;
    }
    if (loop_fresh) {
        nlev = 0;
        rec_forget();
        loop_gen++;
    }
    loop_len = st.seq[1] == BARS_FREE ? free_cap() : (f32)(loop_bars() * seq_bar_ticks());
    loop_pos = 0.0f;
    click_at = -1;
    if (free_on) {                               /* the click was counting: the take starts on its bar, not on your first note */
        f32 bt = (f32)seq_bar_ticks();
        int own = beat_on() || (band_running() && !band_fresh());
        if (free_pos >= bt - PICKUP) {           /* (a first note a little early is the next bar's: over a beat or BAND, which */
            if (own)                             /* go on as they are, the take waits for that) */
                loop_pos = free_pos - bt;
        } else if (own || cur_i != I_BAND) {     /* (and BAND starts with its first chord: that is where its bar is) */
            loop_pos = free_pos;
            click_at = (int)free_pos / 24;
        }
    }
    loop_state = LOOP_REC;
    free_take = st.seq[1] == BARS_FREE;
    arp_acc = 1e9f;
}

static void eff_note(int note, int on, int vel, int from_midi)
{
    if (st.seq[0] == SEQ_STEP) {
        if (step_write)
            step_record(note, on, vel);
        route(note, on, vel, from_midi);
        return;
    }
    if (on)
        take_go();
    if ((loop_state == LOOP_REC || loop_state == LOOP_DUB) && !arp_recorded()) {
        if (!on || chord_now != CH_AFTER || chord_took)
            loop_record(note, on, vel);
    } else if (on && chord_now == CH_AFTER && chord_took && loop_state == LOOP_PLAY && !arp_recorded()) {
        loop_record(note, 1, vel);               /* (the take closed in the middle of it) */
        if (rec_open[note >> 5] >> (note & 31) & 1u) {
            rec_open[note >> 5] &= ~(1u << (note & 31));
            nopen--;
        }
    } else if (on && chord_now == CH_FIRST)
        chord_took = 0;
    route(note, on, vel, from_midi);
}

/* (the take hears a moved note as one ending and the next beginning: it plays back with a new attack) */
static void eff_move(int from, int to, int vel)
{
    if (st.seq[0] != SEQ_STEP && (loop_state == LOOP_REC || loop_state == LOOP_DUB) && !arp_recorded()) {
        loop_record(from, 0, 0);
        loop_record(to, 1, vel);
    }
    route_move(from, to, vel);
}

static uint32_t latched_midi[4];                 /* (which latched notes came in over MIDI: their note-off is not sent) */
static void unlatch(void)
{
    int n;
    for (n = 0; n < 128; n++)
        if (latched[n >> 5] & (1u << (n & 31)))
            eff_note(n, 0, 0, (int)(latched_midi[n >> 5] >> (n & 31) & 1u));
    latched[0] = latched[1] = latched[2] = latched[3] = 0;
    latched_midi[0] = latched_midi[1] = latched_midi[2] = latched_midi[3] = 0;
}

/* MIDI's sustain pedal (MIDI page, PEDAL): while it is down a key let go of goes on sounding, as if it
 * were still held; the pedal up lets them all go. (Before HOLD and the sequencer: a take records what
 * was heard.) */
static uint32_t sus_keep[4];
static int sus_on;
static void live_note(int note, int on, int vel, int from_midi);
static void sustain(int down)
{
    int n;
    sus_on = down;
    if (down)
        return;
    for (n = 0; n < 128; n++)
        if (sus_keep[n >> 5] & (1u << (n & 31))) {
            sus_keep[n >> 5] &= ~(1u << (n & 31));
            live_note(n, 0, 0, 0);
        }
}

/* KEYS HOLD: OFF, ON (what is played stays until the next), ARP (the same, only while the ARP runs) */
static int hold_on(void) { return st.keys[3] == 1 || (st.keys[3] == 2 && st.ip[cur_i].arp[0]); }

static APART void live_note(int note, int on, int vel, int from_midi)
{
    uint32_t bit = 1u << (note & 31);
    if (on)
        sus_keep[note >> 5 & 3] &= ~bit;
    else if (sus_on) {
        sus_keep[note >> 5 & 3] |= bit;
        return;
    }
    if (!hold_on()) {
        eff_note(note, on, vel, from_midi);
        return;
    }
    if (on) {
        if (phys_down == 0)
            unlatch();                           /* a new gesture replaces what was held */
        phys_down++;
        if (!(latched[note >> 5] & (1u << (note & 31)))) {
            latched[note >> 5] |= 1u << (note & 31);
            if (from_midi)
                latched_midi[note >> 5] |= 1u << (note & 31);
            eff_note(note, 1, vel, from_midi);
        }
    } else if (phys_down > 0)
        phys_down--;
}

static void live_move(int from, int to, int vel)
{
    uint32_t fb = 1u << (from & 31), tb = 1u << (to & 31);
    if (from == to)
        return;
    if (hold_on()) {
        if (!(latched[from >> 5] & fb))
            return;
        latched[from >> 5] &= ~fb;
        latched_midi[from >> 5] &= ~fb;
        if (latched[to >> 5] & tb) {
            eff_note(from, 0, 0, 0);
            return;
        }
        latched[to >> 5] |= tb;
    }
    eff_move(from, to, vel);
}

/* what a chord has still to do: its notes, struck one after another, and the last one's ends when it is to
 * change on a beat that is still a moment off (eng_post_chord, eng_post_off) */
#define NLATE 16
static struct { uint8_t note, vel, kind; f32 s; } late[NLATE];           /* kind CH_NONE: a note off */
static int nlate;
static void prog_note(int note, int vel)         /* a chord BAND plays by itself, under another instrument: not the hand's, so no take has it */
{
    int i;
    if (vel)
        voice_on_part(note, PART(I_BAND, st.ip[I_BAND & (NSLOT - 1)].algo), SEQ_PROG, 0, vel);
    else
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && voices[i].gate && voices[i].seq == SEQ_PROG && voices[i].note == note) {
                voices[i].gate = 0;
                voices[i].stage = 4;
            }
}
static void chord_note(int note, int vel, int kind)
{
    if (kind == CH_PROG) {
        prog_note(note, vel);
        return;
    }
    chord_now = kind;
    live_note(note, kind != CH_NONE, vel, 0);
    chord_now = CH_NONE;
}
static void late_take(int i, int play)
{
    int note = late[i].note, vel = late[i].vel, kind = late[i].kind;
    for (nlate--; i < nlate; i++)
        late[i] = late[i + 1];
    if (play)
        chord_note(note, vel, kind);
}
static void late_add(int note, int vel, int kind, f32 s)
{
    if (nlate == NLATE)
        late_take(0, 1);
    late[nlate].note = (uint8_t)note;
    late[nlate].vel = (uint8_t)vel;
    late[nlate].kind = (uint8_t)kind;
    late[nlate++].s = s;
}
static void late_ends(void)                      /* the last chord's ends, now */
{
    int i;
    for (i = 0; i < nlate;)
        if (late[i].kind == CH_NONE)
            late_take(i, 1);
        else
            i++;
}
static int late_off(int note)                    /* let go of before it came: with HOLD the whole chord stays, else it never comes */
{
    int i;
    if (hold_on())
        while (nlate)
            late_take(0, 1);
    late_ends();
    for (i = 0; i < nlate; i++)
        if (late[i].note == note && late[i].kind != CH_PROG) {   /* (not BAND's own chord, under the hand) */
            late_take(i, 0);
            return 1;
        }
    return 0;
}
static void late_tick(f32 dt)
{
    int i;
    for (i = 0; i < nlate; i++)
        late[i].s -= dt;
    for (i = 0; i < nlate;)
        if (late[i].s <= 0.0f)
            late_take(i, 1);
        else
            i++;
}

static uint32_t hush_at;                        /* the block of the last panic: nothing rings on after one */
static APART void panic(int from_midi)
{
    int i;
    hush_at = blkno;
    nlate = 0;
    band_stop();
    if (eng_midi_fn && !from_midi)               /* (all notes off, out too; not back to where a CC 123 came from:
                                                  * a computer that passes MIDI through would send it back, and
                                                  * the two would trade it for ever) */
        eng_mout3(0xB0u, 123u, 0u);
    unlatch();
    loop_release();
    step_release();
    step_gesture = 0;
    nheld = 0;
    direct[0] = direct[1] = direct[2] = direct[3] = 0;
    sus_keep[0] = sus_keep[1] = sus_keep[2] = sus_keep[3] = 0;
    sus_on = 0;
    arp_release();
    phys_down = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage) {
            voices[i].gate = 0;
            voices[i].stage = 4;
        }
}

/* one layer: its notes, in the loop and in the steps, and the layer itself (the layer view: a key and REC) */
static APART void clear_layer(int lay)
{
    int i, j, k;
    if (lay < 1 || lay > NLAYER)
        return;
    seq_release_all();
    for (i = k = 0; i < nlev; i++)
        if (lev[i].lay != lay)
            lev[k++] = lev[i];
    nlev = k;
    for (i = 0; i < NSTEP; i++) {
        for (j = k = 0; j < NSNOTE; j++)
            if (st.steps[i][j] && SLAY(st.step_lay[i][j]) != lay) {
                st.steps[i][k] = st.steps[i][j];
                st.step_part[i][k] = st.step_part[i][j];
                st.step_vel[i][k] = st.step_vel[i][j];
                st.step_lay[i][k] = st.step_lay[i][j];
                k++;
            }
        for (; k < NSNOTE; k++)
            st.steps[i][k] = st.step_part[i][k] = st.step_vel[i][k] = st.step_lay[i][k] = 0;
    }
    {
        uint8_t *p = (uint8_t *)&st.layer[lay - 1];
        for (i = 0; i < (int)sizeof(Layer); i++)
            p[i] = 0;
    }
    song_drop(lay - 1);
    rec_forget();
    loop_gen++;
    if (!nlev && loop_state != LOOP_ARMED) {
        loop_pos = 0.0f;
        loop_state = LOOP_EMPTY;
    }
}

static int seq_running(void)
{
    return step_playing || loop_running();
}
/* PLAY: the loop and the pattern, both from the top (LAYERS off, the one that is in hand) */
static void seq_start(void)
{
    if (st.seq[0] == SEQ_STEP || (layers() && step_has()))
        step_start();
    if ((st.seq[0] != SEQ_STEP || layers()) && loop_state == LOOP_IDLE)
        loop_start();
}
static void take_end(int now)                    /* REC pressed in a take, or the other sequencer taken in hand */
{
    if (free_take)
        free_end();
    else if (free_dub) {
        if (free_stop > 0.0f || now)
            dub_finish();                        /* (REC again while it records on: there and then) */
        else
            dub_end(0);
    } else if (take_left > 0.0f)
        take_close();                            /* (closed early: what it has) */
    else {
        loop_state = LOOP_PLAY;
        rec_forget();
        layers_close();
    }
}
/* a take of a set length closes at the next bar line */
int eng_take_ends(void)
{
    f32 left = loop_state == LOOP_REC && !free_take ? loop_len - loop_pos : loop_state != LOOP_DUB ? 1.0e9f : take_left > 0.0f ? take_left : free_dub && free_stop > 0.0f ? free_stop - loop_pos : 1.0e9f;
    return left < 0.5f * (f32)seq_bar_ticks();
}
static int any_running(void) { return own_on() || seq_running(); }

#ifdef H1_808
/* a drum of the 808: its own voice struck again, or a new one, whatever is in hand. seq 2: the sequencer's, but the
 * loop coming round does not let go of it */
void eng_hit(int drum, int vel, int pitch)
{
    int i, n = eight_note_of(drum);
    eight_pitch = (f32)pitch;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].seq == 2 && voices[i].note == n && PART_INST(voices[i].part) == INST_808)
            voices[i].part = PART(INST_808, st.ip[INST_808].algo);
    voice_on_part(n, PART(INST_808, st.ip[INST_808].algo), 2, 0, vel);
    eight_pitch = 0.0f;
    mout(1, n, vel);
    mout(0, n, 0);
}
#endif

/* ---- MIDI clock ------------------------------------------------------------------------------
 * CLOCK IN: the main loop stamps each pulse with the port's clock and keeps a period; the engine works out
 * where the pulses say the sequencer is at the time a block will be heard, and moves it there. A pulse
 * reaches the engine only once the main loop has read it, a frame or more after it came, so between pulses
 * the position runs on at the period for up to CI_AHEAD. CLOCK OUT: a pulse every 4 ticks, start and stop
 * with the sequencer, each with the frame of the render it belongs to, for the port to send on time. */
#define CI_AHEAD 0.15f                           /* s */
#define CI_LOST 0.3f                             /* s without a pulse: the tempo is h1's own again */
static uint32_t (*clk_now)(void);
static f32 clk_hz = 1.0f;
static volatile struct { uint32_t gen, n, last; f32 per; uint8_t any; } ci;   /* (gen odd: the main loop is writing) */
static uint32_t ci_n, ci_last, ci_base;
static f32 ci_per, ci_pos;
static int ci_on, co_run;
static uint32_t ci_wait;                         /* control blocks a start still waits for the tempo of its pulses */
static volatile uint32_t ci_cont;                /* where a continue starts, in pulses: F2's, or where it stopped */
static uint8_t ci_run;
static f32 co_acc;

void eng_clock_source(uint32_t (*now)(void), uint32_t hz)
{
    clk_now = now;
    clk_hz = (f32)(hz ? hz : 1u);
}
void eng_clock_out(void (*fn)(uint8_t status, uint8_t d1, uint8_t d2, uint32_t frame)) { clk_out = fn; }
void eng_clock_pos(uint32_t sixteenths) { ci_cont = sixteenths * 6u; }
/* seconds on the port's clock since *mark, and *mark now: -1 without one */
f32 eng_clock_since(uint32_t *mark)
{
    uint32_t t;
    f32 d;
    if (!clk_now)
        return -1.0f;
    t = clk_now();
    d = (f32)(t - *mark) / clk_hz;
    *mark = t;
    return d;
}

void eng_clock_in(uint8_t status, uint32_t t)
{
    if (opt[OPT_CLOCK] != CLOCK_IN)
        return;
    if (status == 0xF8u) {
        f32 d = (f32)(t - ci.last) / clk_hz, p = ci.per;
        ci.gen++;
        ci.per = !ci.any || d >= CI_LOST ? 0.0f : p > 0.0f ? p + (clampf(d, p * 0.5f, p * 2.0f) - p) * 0.1f : d;
        ci.any = 1;
        ci.last = t;
        ci.n++;
        ci.gen++;
    } else if (status == 0xFAu || status == 0xFBu) {
        ci.gen++;
        ci.n = 0;
        ci.gen++;
        if (status == 0xFAu)
            ci_cont = 0;
        ci_run = 1;
        eng_post(EV_CLOCK, status == 0xFAu ? 1 : 2);
    } else if (status == 0xFCu) {
        if (ci_run)
            ci_cont += ci.n;
        ci_run = 0;
        eng_post(EV_CLOCK, 0);
    }
}

static APART f32 clock_follow(f32 dticks, f32 *bpm)
{
    uint32_t t;
    f32 since, p, d;
    if (opt[OPT_CLOCK] != CLOCK_IN || !clk_now) {
        ci_on = 0;
        return dticks;
    }
    if (!(ci.gen & 1u)) {
        ci_n = ci.n;
        ci_last = ci.last;
        ci_per = ci.per;
    }
    t = clk_t0 + (uint32_t)((f32)(clk_at + CTRL) * clk_hz * ISR);
    since = maxf(0.0f, (f32)(int32_t)(t - ci_last) / clk_hz);
    if (ci_per <= 0.0f && ci_wait) {
        ci_wait--;
        return 0.0f;
    }
    if (ci_per <= 0.0f || since > CI_LOST) {
        ci_on = 0;
        return dticks;
    }
    ci_wait = 0;
    *bpm = clampf(60.0f / (24.0f * ci_per), 20.0f, 300.0f);
    if (!ci_n)                                   /* started, and the first pulse not here yet */
        return 0.0f;
    p = 4.0f * ((f32)(int32_t)(ci_n - ci_base) - 1.0f + minf(since, CI_AHEAD) / ci_per);
    d = p - ci_pos;
    if (!ci_on || d > 96.0f || d < -96.0f) {     /* (just found, or a beat out: taken where it is) */
        ci_on = 1;
        ci_base = ci_n - 1u;
        ci_pos = 4.0f * minf(since, CI_AHEAD) / ci_per;
        return 0.0f;
    }
    d = maxf(d, 0.0f);
    ci_pos += d;
    while (ci_pos >= 4.0f) {
        ci_pos -= 4.0f;
        ci_base++;
    }
    return d;
}

static void clock_send(f32 dticks)
{
    uint32_t fr = clk_at + CTRL;
    int run = seq_running();
    if (opt[OPT_CLOCK] != CLOCK_OUT || !clk_out) {
        co_run = 0;
        return;
    }
    if (run && !co_run) {
        clk_out(0xFAu, 0, 0, fr);
        clk_out(0xF8u, 0, 0, fr);
        co_acc = 0.0f;
    } else if (!run && co_run)
        clk_out(0xFCu, 0, 0, fr);
    co_run = run;
    co_acc += dticks;
    while (co_acc >= 4.0f) {
        co_acc -= 4.0f;
        clk_out(0xF8u, 0, 0, fr);
    }
}

const void *volatile eng_load_p;
volatile uint32_t eng_load_n, eng_loaded;

/* the instrument in hand is put down. keep: BAND, in the middle of a progression: the chord that sounds is BAND's own from
 * here on, and so is what of it is still to come */
static APART void inst_leave(int keep)
{
    int i, n = 0;
    for (i = 0; i < NVOICE && keep; i++)
        if (voices[i].stage && voices[i].gate && !voices[i].seq && voices[i].from) {
            voices[i].seq = SEQ_PROG;
            live_note(voices[i].note, 0, 0, 0);  /* (the hand's, and a take's, ends) */
        }
    for (i = 0; i < nlate; i++)
        if (keep || late[i].kind == CH_PROG) {
            late[n] = late[i];
            late[n++].kind = CH_PROG;
        }
    nlate = n;
}

static APART void handle(uint32_t e)
{
    int type = (int)(e >> 8 & 255u), a = (int)(e & 255u), vel = (int)(e >> 16 & 127u), midi = (int)(e >> 23 & 1u);
    switch (type) {
    case EV_NOTE_ON:
        if (cur_i == I_BAND) {                   /* (over MIDI: the panel's keys come as chords) */
            band_cue = 0;
            band_chord(0, 0, 2.0f);
        }
        live_note(a & 127, 1, vel ? vel : 127, midi);
        break;
    case EV_CHORD: {
        int kind = a & 128 ? CH_AFTER : CH_FIRST;
        if (e >> 24)
            late_add(a & 127, vel, kind, (f32)(e >> 24) * 0.002f);
        else {
            if (kind == CH_FIRST)
                late_ends();
            chord_note(a & 127, vel, kind);
        }
        break;
    }
    case EV_NOTE_OFF:
        if (!midi && e >> 24)
            late_add(a & 127, 0, CH_NONE, (f32)(e >> 24) * 0.002f);
        else if (midi || !nlate || !late_off(a & 127))       /* (else it never sounded) */
            live_note(a & 127, 0, 0, midi);
        break;
    case EV_NOTE_MOVE:
        {
            int i, hit = 0;
            for (i = 0; i < nlate; i++)
                if (late[i].kind && late[i].kind != CH_PROG && late[i].note == (a & 127) && !hit) {
                    late[i].note = (uint8_t)(e >> 16 & 127u);
                    hit = 1;
                }
            if (hit)
                break;
        }
        live_move(a & 127, (int)(e >> 16 & 127u), (int)(e >> 24 & 127u)); break;
    case EV_PANIC: panic(a & 1); break;
    case EV_SUSTAIN: sustain(a & 1); break;
    case EV_CLEAR_LAY: clear_layer(a); break;
    case EV_PLACE: {                             /* a layer has moved: what of it the loop had sounding lets go, and it is */
        int i;                                   /* back at the next bar (started over at every click, it took the voices) */
        if (loop_state == LOOP_PLAY && a)
            lay_wait |= 1u << ((a - 1) & (NLAYER - 1));
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && voices[i].gate && voices[i].seq == 1 && own_lay(&voices[i]) == a) {
                voices[i].gate = 0;
                voices[i].stage = 4;
                mout(0, voices[i].note, 0);
            }
        break;
    }
    case EV_TURN:
        mv_take(a >> 3, a & 7, (int)(e >> 16 & 127u), (int)(e >> 24 & 127u));
        break;
    case EV_MOVES:
        if (a && e >> 24)
            mv_shift(a, (int)(e >> 16 & 3u), (int)(e >> 24) - 128);
        else if (a)
            mv_clear(a, (int)(e >> 16 & 31u));
        mv_chase();
        break;
    case EV_TAP:                                 /* stopped, the beat starts at the tap */
        if (!any_running())
            lfo_clock = 0.0f;
        break;
    case EV_LOAD: {
        int run = seq_running(), beats = beat_on();
        beat_stop();
        band_stop();
        step_stop();
        loop_release();
        slot_take(eng_load_p, eng_load_n);
        eng_loaded++;
        if (run)
            seq_start();
        if ((run || beats) && !beat_empty())
            beat_start(0.0f);
        break;
    }
    case EV_BAND:                                /* its next chord, struck now or a moment from now */
        band_cue = a;
        band_chord(a, 0, (f32)(e >> 24) * 0.002f * (f32)iclamp(st.glo[0], 40, 240) * 1.6f);
        break;
    case EV_PROG:
        if (e >> 24)
            late_add(a, vel, CH_PROG, (f32)(e >> 24) * 0.002f);
        else {
            int i;
            for (i = 0; i < nlate && !vel; i++)
                if (late[i].kind == CH_PROG && late[i].note == a && late[i].vel) {
                    late_take(i, 0);             /* (let go of before it came) */
                    break;
                }
            prog_note(a, vel);
        }
        break;
    case EV_UNLATCH: unlatch(); phys_down = 0; break;
    case EV_INST:
        if ((a & 127) < NINST && (a & 127) != cur_i) {
            inst_leave(a >> 7);
            a &= 127;
            unlatch();
            nheld = 0;
            arp_release();
            layers_close();                      /* (what is played on the next instrument is a layer of its own) */
            if (layers() || band_running()) {    /* at once: what sounds keeps its own instrument, and a take goes on */
                int i;
                for (i = 0; i < NVOICE; i++)
                    if (voices[i].stage && voices[i].gate && (!voices[i].seq || (!layers() && voices[i].seq < SEQ_BAND))) {
                        voices[i].gate = 0;
                        voices[i].stage = 4;
                    }
                cur_i = a;
                cur = insts[a];
                break;
            }
            pending_i = a;
            fade_blocks = 0;
            voices_release_all();
        }
        break;
    case EV_SEQ_MODE:                            /* which of them REC is for: what plays, plays on */
        if (layers()) {
            if (loop_state == LOOP_ARMED)
                loop_state = nlev ? LOOP_IDLE : LOOP_EMPTY;
            else if (loop_state == LOOP_REC || loop_state == LOOP_DUB)
                take_end(1);
            if (st.seq[0] == SEQ_STEP && loop_running() && !step_playing)
                step_start_at(loop_pos);
            else if (st.seq[0] != SEQ_STEP && step_playing && !step_has())
                step_stop();
        } else {
            loop_stop();
            step_stop();
        }
        step_write = 0;
        step_gesture = 0;
        layers_close();
        break;
    case EV_STEP_MOVE: {
        int n = own_count(), c = ((step_cursor + a - 128) % n + n) % n;
        step_cursor = c;
        step_gesture = 0;
        if (!step_playing)
            step_fire(c, 30.0f, 1);              /* hear what is there */
        break;
    }
    case EV_STEP_REST:
        if (step_playing)
            step_blank(step_at % own_count());
        else if (step_gesture > 0 && (!hold_on() || phys_down > 0)) {        /* with a key down: its notes a step longer */
            if (step_tie < NSLEN - 1 && STEP_LENS[step_tie + 1] <= own_count())
                step_long(step_cursor, -1, 0, ++step_tie);
        } else {
            int n = own_count();
            step_blank(step_cursor);
            step_cursor = step_cursor + 1 >= n ? 0 : step_cursor + 1;
        }
        break;
    case EV_REC:
        if (st.seq[0] == SEQ_STEP) {
            step_write = !step_write;
            step_gesture = 0;
            step_lift_all();
            if (!step_write)
                layers_close();
            break;
        }
        switch (loop_state) {
        case LOOP_EMPTY:
        case LOOP_IDLE:
            loop_fresh = 1;                      /* a new take; REC while it plays adds to it instead */
            loop_state = LOOP_ARMED;
            break;
        case LOOP_ARMED: loop_state = nlev ? LOOP_IDLE : LOOP_EMPTY; break;
        case LOOP_PLAY: loop_state = LOOP_DUB; take_fit(); break;
        default: take_end(0); break;
        }
        break;
#ifdef H1_808
    case EV_DRUM: eng_hit((a & 15) % NDRUM, a & 128 ? 112 : 80, 0); break;
#endif
    case EV_PLAY:
        /* the beat goes with whatever the sequencer has: PLAY starts both, or stops both */
        if (any_running() && !(st.seq[0] != SEQ_STEP && loop_state == LOOP_ARMED && layers())) {
            beat_stop();
            band_stop();
            step_stop();
            if (loop_state >= LOOP_ARMED)
                loop_stop();
            break;
        }
        if (!beat_on() && (!beat_empty() || cur_i == INST_808))
            beat_start(0.0f);
        if (cur_i == I_BAND || a)                /* (a: it was stopped with PLAY) */
            band_start();
        switch (st.seq[0] == SEQ_STEP ? LOOP_IDLE : loop_state) {
        case LOOP_EMPTY:
        case LOOP_IDLE: seq_start(); break;
        case LOOP_ARMED:
            if (layers())
                take_go();
            else
                loop_state = nlev ? LOOP_IDLE : LOOP_EMPTY;
            break;
        default: loop_stop(); break;
        }
        break;
    case EV_CLOCK:
        if (a) {
            f32 at = a == 2 ? 4.0f * (f32)ci_cont : 0.0f;   /* (a pulse is 4 ticks) */
            ci_base = 0;
            ci_pos = 0.0f;
            ci_on = 1;
            ci_wait = (uint32_t)(CI_LOST * SR) / CTRL;
            if (!beat_empty() || cur_i == INST_808)
                beat_start(at);
            band_stop();
            if (cur_i == I_BAND)
                band_start();
            if (st.seq[0] == SEQ_STEP || (layers() && step_has()))
                step_start_at(at);
            if ((st.seq[0] != SEQ_STEP || layers()) && (loop_state == LOOP_IDLE || loop_state == LOOP_PLAY)) {
                f32 pe;
                loop_release();
                loop_start();
                lay_hush_set();
                while (at >= (pe = part_end())) {
                    at -= pe;
                    if (songp.n) {
                        song_cur = (song_cur + 1) % songp.n;
                        lay_hush_set();
                    }
                }
                loop_pos = at;
                play_end = pe;
            }
        } else {
            beat_stop();
            band_stop();
            step_stop();
            if (loop_running())
                loop_stop();
        }
        break;
    case EV_CLEAR:
        if (a > 0 && a <= NINST) {               /* only what was played on one instrument */
            int i, k = 0, inst = a - 1;
            seq_release_all();
            if (st.seq[0] == SEQ_STEP || layers())
                for (i = 0; i < NSTEP; i++)
                    step_clear_inst(i, inst);
            if (st.seq[0] == SEQ_STEP && !layers()) {
                layers_tidy();
                break;
            }
            for (i = 0; i < nlev; i++)
                if (tag_inst(lev[i].part) != inst)
                    lev[k++] = lev[i];
            nlev = k;
            rec_forget();
            loop_gen++;
            if (!nlev) {
                loop_pos = 0.0f;
                loop_state = LOOP_EMPTY;
            }
            layers_tidy();
            break;
        }
        if (st.seq[0] == SEQ_STEP || layers()) {
            int i;
            step_stop();
            for (i = 0; i < NSTEP; i++)
                step_clear(i);
            step_cursor = 0;
            if (!layers()) {
                layers_tidy();
                break;
            }
        }
        loop_release();
        nlev = 0;
        rec_forget();
        loop_gen++;
        loop_pos = 0.0f;
        loop_state = LOOP_EMPTY;
        songp.on = songp.n = 0;
        songp.known = 0;
        song_cur = 0;
        layers_tidy();
        break;
    default: break;
    }
}

SMALL void eng_seq_info(SeqInfo *si)
{
    si->mode = st.seq[0] == SEQ_STEP ? SEQ_STEP : SEQ_LOOP;
    si->loop_state = loop_state;
    {
        f32 end = loop_state == LOOP_PLAY ? play_end : loop_len;
        si->loop_pos = end > 0.0f ? maxf(loop_pos, 0.0f) / end : 0.0f;
    }
    si->free_bars = 0;
    if (free_dub && loop_state == LOOP_DUB)
        si->free_bars = (int)(loop_pos / (f32)seq_bar_ticks()) + 1;
    if (free_take && loop_state == LOOP_REC) {
        f32 bt = (f32)seq_bar_ticks(), p = maxf(loop_pos, 0.0f);
        si->free_bars = (int)(p / bt) + 1;
        si->loop_pos = (p - (f32)(si->free_bars - 1) * bt) / bt;
    }
    {
        f32 bt = (f32)seq_bar_ticks(), len = loop_len, at = maxf(loop_pos, 0.0f);
        si->from = -1.0f;
        if ((loop_state == LOOP_DUB || loop_state == LOOP_REC) && free_first >= 0.0f)
            si->from = bar_of(free_first) / bt;
        if (free_dub && loop_state == LOOP_DUB && at - maxf(si->from, 0.0f) * bt <= free_base) {
            len = free_base;                     /* (over the end of the loop it is on, but no longer than it) */
            at = round_in(at, len);
        }
        si->lbars = len / bt;
        si->lat = at / bt;
        si->pbars = pat_ticks() / bt;
        si->pat = step_playing ? step_pos() / bt : -1.0f;
        si->take_n = take_n;
        si->take_at = take_n_at;
        si->take_len = take_n_len;
    }
    si->playing = step_playing;
    si->write = step_write;
    si->per_bar = step_per_bar();
    si->bars = own_bars();
    si->nsteps = own_count();
    si->cursor = imin(step_cursor, si->nsteps - 1);
    si->at = step_at % si->nsteps;
    si->tie = step_write && !step_playing && step_gesture > 0 ? STEP_LENS[step_tie] : 0;
}

/* The sequencer on the keys, as the stock firmware shows it: the sixteen white keys are the pattern from
 * left to right. One key a step up to sixteen steps, two steps a key up to thirty-two, and so on up. A key
 * is lit where its steps hold notes, and the one being played is turned over (a lit one goes dark, a dark
 * one lights), so the place runs across the keyboard. The loop is shown the same way, in sixteenths.
 * Returns 0 when the keys are not the sequencer's (then they show what is sounding). */
/* has step i a note of the sequence in hand, and how many steps long (the longest, 0 none): with LAYERS on each instrument has its own, and the SEQ page, the keys'
 * lights, SELECT and EDIT are for the one in hand's (they all play; TRACKS shows them all) */
SMALL int eng_step_own(int i)
{
    int j, n = 0;
    for (j = 0; j < NSNOTE && st.steps[i][j]; j++)
        if (!layers() || tag_inst(st.step_part[i][j]) == st.inst)
            n = imax(n, SLEN(st.step_lay[i][j]));
    return n;
}
SMALL int eng_seq_leds(uint32_t *out, int page_open, int blink)
{
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    uint32_t m = 0;
    int n, per, at = -1, wr = -1, i;
    if (st.seq[0] == SEQ_STEP) {
        if (!step_playing && !step_write && !page_open)
            return 0;
        n = own_count();
        per = (n + 15) / 16;
        for (i = 0; i < n; i++)
            if (eng_step_own(i))
                m |= 1u << WHITE[i / per];
        if (step_playing)
            at = step_at % n / per;
        else if (step_write)
            wr = imin(step_cursor, n - 1) / per;
    } else {
        int s = loop_state, ne = nlev;
        if (s != LOOP_REC && s != LOOP_PLAY && s != LOOP_DUB && !(page_open && s == LOOP_IDLE))
            return 0;
        n = imax(1, (int)(free_take ? (f32)seq_bar_ticks() : s == LOOP_PLAY ? play_end : loop_len) / 24);
        per = (n + 15) / 16;
        for (i = 0; i < ne; i++)
            if ((lev[i].on & 1) && lev[i].tick / 24 < n)
                m |= 1u << WHITE[imin(lev[i].tick / 24, n - 1) / per];
        if (free_take) {                         /* (a FREE take: the bar it is in, and where in it) */
            int bt = seq_bar_ticks();
            m = 0;
            for (i = 0; i < ne; i++)
                if ((lev[i].on & 1) && lev[i].tick / bt == (int)loop_pos / bt)
                    m |= 1u << WHITE[imin(lev[i].tick % bt / 24, n - 1) / per];
            at = imin(imax((int)loop_pos, 0) % bt / 24, n - 1) / per;
        } else if (s != LOOP_IDLE)
            at = imin(imax((int)loop_pos, 0) / 24, n - 1) / per;
    }
    if (at >= 0)
        m ^= 1u << WHITE[at];
    if (wr >= 0)                                            /* the step being written blinks */
        m = blink ? m | 1u << WHITE[wr] : m & ~(1u << WHITE[wr]);
    *out = m;
    return 1;
}

/* ---- the block ------------------------------------------------------------------------- */
/* An instrument's own volume as a gain: a square, as MASTER's is. */
static f32 inst_gain(int i)
{
    f32 v = (f32)INST_VOL(i) * 0.01f;
    return v * v;
}

/* The mixer: what is played live is at its instrument's volume, a layer at its own, and one does not turn down the
 * other. An instrument's post is over all of its parts at once and some have a sound of their own, so the loudest of the
 * parts is taken after it, the same sound but quieter, and the rest are turned down to it before. */
/* how BAND stands: as it is in hand, or as the layer its chord came from was left. 0: that layer is gone, or not heard */
int eng_band_as(int lay, int *algo, f32 k[4], f32 *gain)
{
    int i, on = lay && PART_INST(st.layer[lay - 1].part) == I_BAND && !st.layer[lay - 1].open;
    if (lay && (lay_hush(lay) || !st.layer[lay - 1].part))
        return 0;
    *algo = on ? PART_ALGO(st.layer[lay - 1].part) : st.ip[I_BAND & (NSLOT - 1)].algo;
    for (i = 0; i < 4; i++)
        k[i] = on ? lay_knob(lay, i) : (f32)KNOBS(I_BAND & (NSLOT - 1), *algo)[i] * 0.01f;
    *gain = on ? lay_gain(lay) : inst_gain(I_BAND & (NSLOT - 1));
    return 1;
}
int eng_band_heard(int lay)
{
    int i, low = 128, fifth = 7, third = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && PART_INST(voices[i].from) == I_BAND && voices[i].from && voices[i].flay == lay)
            low = imin(low, voices[i].note);
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && PART_INST(voices[i].from) == I_BAND && voices[i].from && voices[i].flay == lay) {
            int d = (voices[i].note - low) % 12;
            if (d == 3 || d == 4) third = d;
            if (d == 6 || d == 8) fifth = d;
        }
    for (i = 0; i < NVOICE; i++)                 /* (a fifth of its own: the other is something over it) */
        if (voices[i].stage && voices[i].gate && PART_INST(voices[i].from) == I_BAND && voices[i].from && voices[i].flay == lay && (voices[i].note - low) % 12 == 7)
            fifth = 7;
    return low < 128 ? (int)CUE(low, fifth, third) : 0;
}

static f32 mix_pg[NINST], mix_pan;
static f32 mix_of(f32 g, f32 ig) { return g >= ig || ig < 1.0e-5f ? 1.0f : g / ig; }
static f32 mix_to(f32 g, f32 t, f32 k)
{
    g += (t - g) * k;
    return absf(t - g) < 0.0004f ? t : g;
}
static APART void mix_set(void)
{
    uint32_t live = 1u << cur_i, have = 0;
    int i;
    if (layers())
        for (i = 0; i < NLAYER; i++)
            if (st.layer[i].part && !st.layer[i].open)
                have |= 1u << PART_INST(st.layer[i].part);
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && !(voice_key(&voices[i]) >> 8))
            live |= 1u << PART_INST(voices[i].part);
    for (i = 0; i < NINST; i++)
        mix_pg[i] = (live | ~have) >> i & 1u ? inst_gain(i) : 0.0f;
    if (have)
        for (i = 0; i < NLAYER; i++)
            if (st.layer[i].part && !st.layer[i].open) {
                f32 *g = &mix_pg[PART_INST(st.layer[i].part)];
                *g = maxf(*g, lay_gain(i + 1));
            }
    mix_pan = mix_to(mix_pan, (f32)LIVE_PAN * (1.0f / (f32)PAN_MAX), 0.07f);
}

static void switch_instrument(int i)
{
    int v, j;
    cur_i = i;
    cur = insts[i];
    for (v = 0; v < NVOICE; v++) {
        uint32_t serial = voices[v].serial;
        uint8_t *p = (uint8_t *)&voices[v];
        for (j = 0; j < (int)sizeof(Voice); j++)
            p[j] = 0;
        voices[v].serial = serial;
        voices[v].idx = (uint8_t)v;
    }
    for (v = 0; v < NSTRING; v++)
        for (line_of[v] = 0, j = 0; j < KS_LEN; j++)
            ks_line[v][0][j] = ks_line[v][1][j] = 0;
    ir[i].at = blkno - 2u;                       /* (its knobs are taken as they stand, not eased from where they were) */
    for (j = 0; j < NINST; j++)
        ir[j].linger = 0;                        /* (every voice is gone: nothing of another instrument rings on) */
}

/* An instrument's numbers for this control block: the knobs of the algorithm it is on eased (~12 ms), its
 * LFO moved on and put on its target, its envelope rates. Once a block for each instrument that sounds.
 * (Every algorithm has its own four knobs. The eased ones are those of the algorithm in hand, the only
 * ones a hand can turn, and they ease across a change of algorithm too. A part that goes on sounding on
 * another algorithm takes its knobs as they stand: part_knobs.) */
static f32 blk_time;

/* An LFO moved on a control block and put on its target, and the envelope's rates: from an LFO page and an
 * ENV page (an instrument's, or a layer's as it was left) */
static void mod_run(Mod *m, const uint8_t *lfo_p, const uint8_t *env_p, Lfo *lf, uint32_t *rng, int live)
{
    f32 dt = (f32)CTRL * ISR, brate = SR / (f32)CTRL, lfo, depth, f;
    int target;
    if (LFO_IS_SYNC(lfo_p[1])) {                 /* (the step where its cycle starts again, as free) */
        f32 per = (f32)lfo_div_ticks(lfo_p[1] - (int)LFO_SYNC), ph = fractf(lfo_clock / per);
        if (ph < lf->ph)
            lf->sh = rng_s(rng);
        lf->ph = ph;
        lf->drift += (lf->sh - lf->drift) * minf(1.0f, lfo_dticks / per * 3.0f);
    } else {
        f = 0.05f * exp2fx((f32)(lfo_p[1] >= LFO_KEY ? lfo_p[1] - LFO_KEY : lfo_p[1]) * 0.09f);
        lf->ph += f * dt;
        if (lf->ph >= 1.0f) {
            lf->ph -= (f32)ifloor(lf->ph);
            lf->sh = rng_s(rng);
        }
        lf->drift += (lf->sh - lf->drift) * minf(1.0f, f * dt * 3.0f);
    }
    switch (lfo_p[0]) {
    case 1: lfo = 4.0f * absf(lf->ph - 0.5f) - 1.0f; break;
    case 2: lfo = 1.0f - 2.0f * lf->ph; break;
    case 3: lfo = lf->ph < 0.5f ? 1.0f : -1.0f; break;
    case 4: lfo = lf->sh; break;
    case 5: lfo = clampf(lf->drift * 1.6f, -1.0f, 1.0f); break;
    default: lfo = tsin(lf->ph); break;
    }
    depth = (f32)lfo_p[2] * 0.01f;
    if (live)                                    /* MIDI's mod wheel: more of the LFO (on PITCH, a vibrato) */
        depth = minf(1.0f, depth + eng_wheel * 0.35f);
    target = lfo_p[3];
    if (live) {
        lfo_out = lfo * depth;
        lfo_raw = lfo;
    }
    m->vol = 1.0f;
    m->panmod = 0.0f;
    m->kmod_k = -1;
    m->kmod = 0.0f;
    m->lfo = lfo;
    m->bend = ((f32)st.glo[2] - 50.0f) * 0.01f + (live ? eng_bend : 0.0f);
    if (target == 0)
        m->bend += lfo * depth * depth * 12.0f;
    else if (target <= 4) {
        m->kmod_k = target - 1;
        m->kmod = lfo * depth * 0.5f;
    }
    else if (target == 5)
        m->vol = 1.0f - depth * (0.5f + 0.5f * lfo);
    else
        m->panmod = lfo * depth;
    m->att = dt / (0.0015f * exp2fx((f32)env_p[0] * 0.114f));
    m->kd = onepole_k(0.02f * exp2fx((f32)env_p[1] * 0.08f), brate);
    m->sus = (f32)env_p[2] * 0.01f;
    m->kr = onepole_k(0.015f * exp2fx((f32)env_p[3] * 0.084f), brate);
}

/* A piano's ENV page. SUSTAIN is the pedal: how long a note rings once its key is let go, from RELEASE's own time
 * at 0 to left alone, dying as the string does, at 100. A held note only dies as the string does, and DECAY under its
 * middle makes that quicker. */
static APART void piano_env(Mod *m, Blk *b, const uint8_t *env_p)
{
    f32 brate = SR / (f32)CTRL, p = (f32)env_p[2] * 0.01f, d = maxf(1.0f - (f32)env_p[1] * 0.02f, 0.0f);
    f32 lr = -6.0589f + (f32)env_p[3] * 0.084f;                      /* RELEASE's seconds, in octaves */
    m->sus = 0.0f;
    m->kd = d * d * 14.0f / brate;
    m->kr = onepole_k(exp2fx(lerpf(lr, maxf(lr, 3.585f), p)), brate);         /* (3.585: 12 s) */
    b->pedal = p;
}

static void inst_touch(int i)
{
    IRun *r = &ir[i];
    const InstParams *ip = &st.ip[i];
    const uint8_t *kn = KNOBS_NOW(i);
    int k;
    if (r->at == blkno)
        return;
    if (r->at != blkno - 1u)                     /* it was silent: the knobs where they stand */
        for (k = 0; k < 4; k++)
            r->knob_s[k] = (f32)kn[k] * 0.01f;
    r->at = blkno;
    mod_run(&r->m, ip->lfo, ip->env, i == cur_i ? &lfo_live : &r->lf, i == cur_i ? &eng_rng : &lfo_rng, i == cur_i);
    for (k = 0; k < 4; k++)
        r->knob_s[k] += ((f32)kn[k] * 0.01f - r->knob_s[k]) * 0.06f;
    if (PIANO(i))
        piano_env(&r->m, &r->b, ip->env);
    r->b.bend = r->m.bend;
    r->b.sr = SR;
    r->b.isr = ISR;
    r->b.lfo = r->m.lfo;
    r->b.time = blk_time;
    r->b.bpm = (f32)iclamp(st.glo[0], 40, 240);
}

/* The instrument's block() for a part, if what the instrument holds is another part's numbers or its
 * own clocks have not moved in this control block. They move once a block, whoever asks first. */
static const Blk *part_set(int part)
{
    int i = PART_INST(part), k;
    IRun *r = &ir[i];
    inst_touch(i);
    if (r->owner == part && r->adv == blkno)
        return &r->b;
    r->b.algo = PART_ALGO(part);
    /* the part's own four knobs: the eased ones on the algorithm the instrument is on, and as they
     * stand on any other */
    if (PART_ALGO(part) == (st.ip[i].algo < NALGOS(i) ? st.ip[i].algo : 0))
        for (k = 0; k < 4; k++)
            r->b.k[k] = r->knob_s[k];
    else
        for (k = 0; k < 4; k++)
            r->b.k[k] = (f32)KNOBS(i, PART_ALGO(part))[k] * 0.01f;
    if (r->m.kmod_k >= 0)
        r->b.k[r->m.kmod_k] = sat(r->b.k[r->m.kmod_k] + r->m.kmod);
    r->b.step = r->adv == blkno ? 0.0f : (f32)CTRL * ISR;
    r->adv = blkno;
    r->owner = (uint8_t)part;
    insts[i]->block(&r->b);
    return &r->b;
}

/* The instrument's block() for a closed layer: the layer's own knobs, LFO and envelope, as it was left */
static f32 lay_knob(int lay, int k)
{
    int m = mv_now[(lay - 1) & (NLAYER - 1)][k];
    return (f32)(m ? m - 1 : st.layer[(lay - 1) & (NLAYER - 1)].knob[k]) * 0.01f;
}
static const Blk *lay_set(int part, int lay)
{
    int i = PART_INST(part), k;
    IRun *r = &ir[i];
    LRun *l = &lrun[(lay - 1) & (NLAYER - 1)];
    const Layer *ly = &st.layer[(lay - 1) & (NLAYER - 1)];
    if (l->at != blkno) {
        if (l->at != blkno - 1u) {               /* (it was silent: its LFO starts where the instrument's stands) */
            l->lf = i == cur_i ? lfo_live : r->lf;
            l->g = lay_gain(lay);
            l->pan = (f32)LAY_PAN(ly) * (1.0f / (f32)PAN_MAX);
            l->es = send_echo(lay_fx(lay, i, 0));
            l->ss = send_space(lay_fx(lay, i, 1));
            for (k = 0; k < 4; k++)
                l->kn[k] = lay_knob(lay, k);
        }
        for (k = 0; k < 4; k++)                  /* (a movement eased as a hand's is) */
            l->kn[k] += (lay_knob(lay, k) - l->kn[k]) * 0.06f;
        l->at = blkno;
        mod_run(&l->m, ly->lfo, ly->env, &l->lf, &lfo_rng, 0);
        if (PIANO(i))
            piano_env(&l->m, &l->b, ly->env);
    }
    l->b.algo = PART_ALGO(part);
    for (k = 0; k < 4; k++)
        l->b.k[k] = l->kn[k];
    if (l->m.kmod_k >= 0)
        l->b.k[l->m.kmod_k] = sat(l->b.k[l->m.kmod_k] + l->m.kmod);
    l->b.bend = l->m.bend;
    l->b.sr = SR;
    l->b.isr = ISR;
    l->b.lfo = l->m.lfo;
    l->b.time = blk_time;
    l->b.bpm = (f32)iclamp(st.glo[0], 40, 240);
    l->b.step = r->adv == blkno ? 0.0f : (f32)CTRL * ISR;
    r->adv = blkno;
    r->owner = 0;                                /* (what the instrument holds is no part's now) */
    insts[i]->block(&l->b);
    return &l->b;
}


/* ---- a part's voices, on one core or two ------------------------------------------------------
 * A voice's control block (its envelope, its glide, the instrument's render) touches the voice and
 * its own buffer and nothing else, so the voices of a part can be made in any order, or half of them
 * on a second core at the same time. They are mixed afterwards, in voice order, so the sound is the
 * same to the bit whichever core made which. */
static f32 vt[NVOICE][CTRL];                     /* each voice's block before it is mixed */
typedef struct VJob {                            /* what a voice's block needs: set before any job is handed over */
    const InstDef *def;
    const Blk *b;
    f32 att, kd, sus, kr, kg, dt;
} VJob;
static VJob vj[2];                               /* one for each instrument in flight */
static int (*c2_run)(void (*fn)(uint32_t), uint32_t arg);
static int (*c2_wait)(void);

void eng_two_cores(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void))
{
    c2_run = run;
    c2_wait = wait;
}

static void voice_block(int i, const VJob *j)
{
    Voice *v = &voices[i];
    f32 e0 = v->env;
    switch (v->stage) {
    case 1:
        v->env += j->att;
        if (v->env >= 1.0f) {
            v->env = 1.0f;
            v->stage = 2;
        }
        break;
    case 2:
    case 3:
        v->env += (j->sus - v->env) * j->kd;
        break;
    default:
        v->env -= v->env * (v->quick ? maxf(j->kr, 0.45f) : j->kr) + 0.00002f;
        if (v->env <= (v->quick ? 0.005f : 0.0003f))
            v->env = 0.0f;
        break;
    }
    v->env_prev = e0;
    v->pitch += (v->target - v->pitch) * j->kg;
    j->def->render(v, j->b, vt[i], CTRL);
    v->age += j->dt;
}

static void voices_job(uint32_t arg)             /* (this is what the second core is handed): the voices, and the job above them */
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (arg >> i & 1u)
            voice_block(i, &vj[arg >> 16 & 1u]);
}

/* the group a voice sounds in: its part, and above it its layer while that is closed (a layer still being
 * recorded sounds as the instrument does) */
static int voice_key(const Voice *v)
{
    int l = v->lay;
    if (l && l <= NLAYER && !st.layer[l - 1].open && st.layer[l - 1].part == v->part)
        return v->part | l << 8;
    return v->part;
}

/* ---- stems (USB audio's channels 3..10) --------------------------------------------------------
 * Four stereo stems beside the master, each an instrument after its post, its own volume and its TONE, before
 * what runs over the whole mix (the rumble filter, ECHO, SPACE, the metronome): 3-4, 5-6 and 7-8 are the
 * instruments of the recorded layers in the layer view's order, then the instrument in hand, one pair each; 9-10
 * everything else. Two layers on one instrument share its pair (an instrument's post runs over all its voices at
 * once). A layer no note is on any more (the loop cleared, the layers kept) takes none; a muted one keeps its
 * own. The limiter's gain goes on them as on the master, so they add up to the master without its effects. Only
 * while a computer records (the port's get gives a frame, h1_stems); otherwise none of it runs. */
#define NSTEM 4
static f32 stem_b[2][NSTEM][2][CTRL];           /* two blocks: the one heard (the limiter looks a block ahead) and the next */
static uint8_t stem_ok[2], stem_w, stem_of[NINST];
static int stem_on;
static int16_t *(*stem_get)(uint32_t off, uint32_t *run);
static uint32_t stem_stride;
static volatile uint32_t lay_used = ~0u;         /* bit l - 1: layer l has notes (eng_layer_count, the main loop) */

void eng_stems(int16_t *(*get)(uint32_t off, uint32_t *run), uint32_t stride)
{
    stem_get = get;
    stem_stride = stride;
}

static APART void stem_map(void)
{
    int i, k = 0, in;
    for (i = 0; i < NINST; i++)
        stem_of[i] = 255;
    for (i = 0; i <= NLAYER; i++) {
        in = i < NLAYER ? (layers() && st.layer[i].part && (lay_used >> i & 1u) ? PART_INST(st.layer[i].part) : -1)
                        : cur_i;                 /* (a muted layer keeps its stem: a take in a DAW keeps its tracks) */
        if (in >= 0 && stem_of[in] == 255 && k < NSTEM - 1)
            stem_of[in] = (uint8_t)k++;
    }
    for (i = 0; i < NINST; i++)
        if (stem_of[i] == 255)
            stem_of[i] = NSTEM - 1;
}

/* A part's voices, made, into the instrument's pair: in voice order, whichever core made which. */
static void part_mix(uint32_t mask, int inst, int part, const Mod *m, f32 lg, f32 lp, f32 *bl, f32 *br)
{
    int i;
    for (i = 0; i < NVOICE; i++) {
        Voice *v = &voices[i];
        const f32 *tmp = vt[i];
        f32 e0, e1, g, gl, gr, de, pan, pl, pr, s = 0.0f, tail, vk, y;
        int n;
        if (!(mask >> i & 1u))
            continue;
        e0 = v->env_prev;
        e1 = v->env;
        g = insts[inst]->gain * m->vol * algo_gain[inst][PART_ALGO(part)] * v->vamp * lg;
        pan = clampf(v->pan + m->panmod + lp, -1.0f, 1.0f);
        pl = 1.0f - maxf(0.0f, pan) * 0.8f;
        pr = 1.0f + minf(0.0f, pan) * 0.8f;
        gl = g * pl;
        gr = g * pr;
        if (v->from) {                           /* (BAND's volume, or its layer's, over the instrument's) */
            f32 to = from_gain(v->flay, inst);
            e0 *= v->vg;
            v->vg = mix_to(v->vg, to, 0.07f);
            e1 *= v->vg;
        }
        de = (e1 - e0) * (1.0f / (f32)CTRL);
        vk = v->vk;
        if (v->declick) {                        /* taken over: the new note starts where the old one was */
            f32 s0 = tmp[0] * e0;
            if (vk < 1.0f) {
                f32 q = v->vlp[0] + (s0 - v->vlp[0]) * vk;
                s0 = v->vlp[1] + (q - v->vlp[1]) * vk;
            }
            v->tail = v->last - s0 * g;
            v->declick = 0;
        }
        tail = v->tail;
        if (vk >= 1.0f && tail == 0.0f)
            for (n = 0; n < CTRL; n++) {
                s = tmp[n] * e0;
                e0 += de;
                bl[n] += s * gl;
                br[n] += s * gr;
            }
        else {
            f32 lp = v->vlp[0], lp2 = v->vlp[1];
            for (n = 0; n < CTRL; n++) {
                s = tmp[n] * e0;
                e0 += de;
                if (vk < 1.0f) {
                    lp += (s - lp) * vk;
                    lp2 += (lp - lp2) * vk;
                    s = lp2;
                }
                y = tail;
                tail *= 0.985f;                  /* (about 1.5 ms) */
                bl[n] += s * gl + y * pl;
                br[n] += s * gr + y * pr;
            }
            v->vlp[0] = lp;
            v->vlp[1] = lp2;
            if (absf(tail) < 1.0e-6f)
                tail = 0.0f;
            v->tail = tail;
        }
        v->last = s * g + tail;
        if (v->stage == 4 && v->env <= 0.0f) {
            v->stage = 0;
            v->last = v->tail = v->vlp[0] = v->vlp[1] = 0.0f;
        }
    }
}

static f32 fx_es[CTRL], fx_ss[CTRL];
static f32 fly_l[2][CTRL], fly_r[2][CTRL];       /* each instrument's pair, before its post */
static f32 mfx_s, mfx_z[2][2];                   /* MASTER FX: REVERB's send, eased; FILTER's poles */

/* The sends of an instrument's parts. Its post runs over all of them at once, so what goes to the echo and the reverb is
 * taken after it at the least any of its parts sends, and what a part sends over that is taken from the part itself: all
 * of it to the sample where there is no post, and through a low-pass like the post's own where that ends in one. While
 * they all send the same, or there is only one, none of the second runs. */
typedef struct SendRamp { int on; f32 e, de, s, ds; } SendRamp;
static f32 fly_x[2][2][CTRL];
f32 post_k = 1.0f;
static APART void sends_set(IRun *r, int inst, const uint16_t *parts, int np)
{
    f32 te = 0.0f, ts = 0.0f;
    int p, l, differ = 0;
    if (np)
        r->from = (uint8_t)(parts[np - 1] >> 8);
    else if (r->from && PART_INST(st.layer[(r->from - 1) & (NLAYER - 1)].part) != inst)
        r->from = 0;                             /* (what still rings in the post is sent as the last part was) */
    for (p = 0; p < imax(np, 1); p++) {
        f32 e, s;
        l = np ? parts[p] >> 8 : r->from;
        e = send_echo(lay_fx(l, inst, 0));
        s = send_space(lay_fx(l, inst, 1));
        if (p && (e != te || s != ts))
            differ = 1;
        te = p ? minf(te, e) : e;
        ts = p ? minf(ts, s) : s;
    }
    r->es0 = r->es;
    r->ss0 = r->ss;
    r->es += (te - r->es) * 0.276f;
    r->ss += (ts - r->ss) * 0.276f;
    if (differ && !r->split)
        r->xt[0][0] = r->xt[0][1] = r->xt[1][0] = r->xt[1][1] = r->xl[0][0] = r->xl[0][1] = r->xl[1][0] = r->xl[1][1] = 0.0f;
    if (differ)
        r->split = 200;                          /* (and on until what was apart has eased together) */
    else if (r->split)
        r->split--;
}
/* one part's: its own, eased, less the instrument's */
static SendRamp send_ramp(const IRun *r, int lay, int inst, f32 *es, f32 *ss)
{
    SendRamp x;
    f32 e0 = *es, s0 = *ss;
    *es += (send_echo(lay_fx(lay, inst, 0)) - e0) * 0.276f;
    *ss += (send_space(lay_fx(lay, inst, 1)) - s0) * 0.276f;
    x.on = r->split != 0;
    x.e = e0 - r->es0;
    x.s = s0 - r->ss0;
    x.de = (*es - r->es - x.e) * (1.0f / (f32)CTRL);
    x.ds = (*ss - r->ss - x.s) * (1.0f / (f32)CTRL);
    return x;
}
static void part_out(uint32_t mask, int inst, int part, const Mod *m, f32 lg, f32 lp, const SendRamp *x, int slot)
{
    f32 l[CTRL], r[CTRL], e = x->e, s = x->s;
    int n;
    if (!x->on) {
        part_mix(mask, inst, part, m, lg, lp, fly_l[slot], fly_r[slot]);
        return;
    }
    for (n = 0; n < CTRL; n++)
        l[n] = r[n] = 0.0f;
    part_mix(mask, inst, part, m, lg, lp, l, r);
    for (n = 0; n < CTRL; n++) {
        f32 o = l[n] + r[n];
        e += x->de;
        s += x->ds;
        fly_l[slot][n] += l[n];
        fly_r[slot][n] += r[n];
        fly_x[slot][0][n] += o * e;
        fly_x[slot][1][n] += o * s;
    }
}
/* what the parts send over the instrument's, on to the echo and the reverb */
static APART void sends_out(IRun *r, int inst, f32 g, f32 dg, f32 (*x)[CTRL])
{
    int n, j;
    for (j = 0; j < 2; j++) {
        f32 q = g, a = r->xl[j][0], b = r->xl[j][1];
        for (n = 0; n < CTRL; n++) {
            a += (x[j][n] - a) * post_k;
            b += (a - b) * post_k;
            x[j][n] = b * q;
            q += dg;
        }
        r->xl[j][0] = absf(a) < 1.0e-12f ? 0.0f : a;
        r->xl[j][1] = absf(b) < 1.0e-12f ? 0.0f : b;
    }
    fx_tone(r->xt, st.ip[inst].fx[3], x[0], x[1]);
    for (n = 0; n < CTRL; n++) {
        fx_es[n] += x[0][n];
        fx_ss[n] += x[1][n];
    }
}

/* An instrument's post over its pair, and the pair into the mix (and its stem). */
static void inst_out(int inst, const Blk *b, f32 fade, int slot, f32 *L, f32 *R)
{
    f32 *bl = fly_l[slot], *br = fly_r[slot];
    IRun *r = &ir[inst];
    f32 tg, g0, g1;
    int n;
    post_k = 1.0f;
    if (insts[inst]->post)
        insts[inst]->post(b, bl, br, CTRL);
    /* Into the mix at the instrument's own volume, after its post: turned down it is the same sound, quieter.
     * The gain eases (about 10 ms) and ramps across the block, so a turn of the knob does not zip. At full, and
     * that is how every instrument comes, the samples go in untouched. */
    tg = mix_pg[inst];
    g0 = r->ig;
    g1 = g0 + (tg - g0) * 0.07f;
    if (absf(tg - g1) < 0.0004f)
        g1 = tg;
    r->ig = g1;
    if (fade < 1.0f || g0 != 1.0f || g1 != 1.0f) {
        f32 g = g0 * fade, dg = (g1 - g0) * fade * (1.0f / (f32)CTRL);
        for (n = 0; n < CTRL; n++) {
            bl[n] *= g;
            br[n] *= g;
            g += dg;
        }
    }
    if (inst == cur_i) {                         /* what its picture sees and sways to: itself, not the mix */
        uint32_t w = scope_w;
        for (n = 0; n < CTRL; n++) {
            f32 m = hand_lent ? 0.0f : (bl[n] + br[n]) * 0.5f;
            scope[w++ & (SCOPE_N - 1)] = m;
            hand_peak = maxf(hand_peak, absf(m));
        }
        scope_w = w;
    }
    if (r->split)
        sends_out(r, inst, g0 * fade, (g1 - g0) * fade * (1.0f / (f32)CTRL), fly_x[slot]);
    fx_tone(r->tone, st.ip[inst].fx[3], bl, br);
    {
        /* Four samples at a time, loads before stores: one at a time, each waits out the last one's add. */
        f32 e0 = r->es0, s0 = r->ss0, de, ds;
        de = (r->es - e0) * (1.0f / (f32)CTRL);
        ds = (r->ss - s0) * (1.0f / (f32)CTRL);
        for (n = 0; n < CTRL; n += 4) {
            f32 a0 = bl[n], a1 = bl[n + 1], a2 = bl[n + 2], a3 = bl[n + 3];
            f32 b0 = br[n], b1 = br[n + 1], b2 = br[n + 2], b3 = br[n + 3];
            f32 e1 = e0 + de, e2 = e1 + de, e3 = e2 + de, e4 = e3 + de;
            f32 s1 = s0 + ds, s2 = s1 + ds, s3 = s2 + ds, s4 = s3 + ds;
            f32 m0 = a0 + b0, m1 = a1 + b1, m2 = a2 + b2, m3 = a3 + b3;
            f32 l0 = L[n] + a0, l1 = L[n + 1] + a1, l2 = L[n + 2] + a2, l3 = L[n + 3] + a3;
            f32 r0 = R[n] + b0, r1 = R[n + 1] + b1, r2 = R[n + 2] + b2, r3 = R[n + 3] + b3;
            f32 x0 = fx_es[n] + m0 * e1, x1 = fx_es[n + 1] + m1 * e2, x2 = fx_es[n + 2] + m2 * e3, x3 = fx_es[n + 3] + m3 * e4;
            f32 y0 = fx_ss[n] + m0 * s1, y1 = fx_ss[n + 1] + m1 * s2, y2 = fx_ss[n + 2] + m2 * s3, y3 = fx_ss[n + 3] + m3 * s4;
            L[n] = l0; L[n + 1] = l1; L[n + 2] = l2; L[n + 3] = l3;
            R[n] = r0; R[n + 1] = r1; R[n + 2] = r2; R[n + 3] = r3;
            fx_es[n] = x0; fx_es[n + 1] = x1; fx_es[n + 2] = x2; fx_es[n + 3] = x3;
            fx_ss[n] = y0; fx_ss[n + 1] = y1; fx_ss[n + 2] = y2; fx_ss[n + 3] = y3;
            e0 = e4;
            s0 = s4;
        }
    }
    if (stem_on) {                               /* and into its stem (USB audio) */
        f32 *sl = stem_b[stem_w][stem_of[inst]][0], *sr = stem_b[stem_w][stem_of[inst]][1];
        for (n = 0; n < CTRL; n++) {
            sl[n] += bl[n];
            sr[n] += br[n];
        }
    }
}

/* An instrument in flight: its last part's voices handed whole to the second core, while this core goes on
 * to the next instrument. It is mixed, and its post run, before the next goes into the mix, so the sound is
 * the same to the bit. */
static struct {
    int on, inst, part, slot;
    uint32_t mask;
    const Mod *m;
    const Blk *b;
    f32 lg, lp, fade;
    SendRamp x;
} fly;

#define FX_HOLD 2756                             /* control blocks (2 s): an echo between a drum layer's hits keeps its repeats */

static void fly_end(f32 *L, f32 *R)
{
    uint32_t arg = fly.mask | (uint32_t)fly.slot << 16;
    fly.on = 0;
    if (c2_wait() != 0)                          /* it dropped them: here, then */
        voices_job(arg);
    part_out(fly.mask, fly.inst, fly.part, fly.m, fly.lg, fly.lp, &fly.x, fly.slot);
    inst_out(fly.inst, fly.b, fly.fade, fly.slot, L, R);
}

static f32 owed;                                 /* ticks the sequencers have waited (lev_busy) */
static void block(f32 *L, f32 *R)
{
    const InstParams *ip;
    const Blk *b;
    f32 dt = (f32)CTRL * ISR, bpm, dticks, kg;
    uint32_t imask = 0;
    int i, n, inst, lay = layers(), live;

    blkno++;
    if (lay != lay_was) {                        /* LAYERS switched: what the sequencer holds, it held the other way */
        lay_was = lay;
        seq_release_all();
        layers_close();
    }
    if (pending_i >= 0) {                        /* an instrument change: fade, then swap */
        int any = 0;
        for (i = 0; i < NVOICE; i++)
            any |= voices[i].stage;
        if (!any || ++fade_blocks > 24) {
            switch_instrument(pending_i);
            pending_i = -1;
        }
    }
    ip = &st.ip[cur_i];
    live = live_part();
    if (!lay)                                    /* without LAYERS a sounding note follows the algorithm in hand */
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && PART_INST(voices[i].part) == cur_i && voices[i].seq != SEQ_BAND) {
                voices[i].part = (uint8_t)live;
                voices[i].lay = 0;
            }
    bpm = (f32)iclamp(st.glo[0], 40, 240);
    dticks = bpm * (96.0f / 60.0f) * dt;

    blk_time = run_time;
    run_time += dt;
    blk = *part_set(live);                       /* the instrument in hand: its LFO, its knobs, its block() */

    /* the panel's events and the sequencers, after the instrument has its numbers for this block:
     * a note that starts in an instrument's very first block finds them set */
    n = lev_busy;                                /* (the main loop is at the loop's notes: all this in a block or two) */
    while (!n && pending_i < 0 && ev_r != ev_w) {
        uint32_t e = evq[ev_r];
        ev_r = (ev_r + 1u) & 63u;
        handle(e);
    }
    if (nlate && pending_i < 0 && !n)
        late_tick(dt);
    ip = &st.ip[cur_i];                          /* (LAYERS: an event may have changed the instrument in hand) */
    live = live_part();
    dticks = clock_follow(dticks, &bpm);
    if (n)
        owed += dticks;
    else if (pending_i < 0) {
        f32 stray = step_stray(), on = dticks;
        dticks += owed;
        owed = 0.0f;
        if (!layers() && step_playing && loop_running()) {   /* (LAYERS turned off under them: the one in hand) */
            if (st.seq[0] == SEQ_STEP)
                loop_stop();
            else
                step_stop();
        }
        mv_tick(dticks);
        loop_tick(dticks);
        step_tick(maxf(0.0f, dticks + stray));
        beat_tick(dticks);
        band_tick(dticks, loop_running() ? loop_pos : step_playing ? step_pos() : -1.0f);
        free_tick(dticks);
        arp_tick(ip, dticks);
        dticks = on;
    }
    clock_send(dticks);
    if (any_running() && !lfo_run_was)          /* LFO SYNC: from the top as the sequencer starts */
        lfo_clock = !loop_running() ? (f32)(step_at * seq_grid_ticks()) + step_acc : loop_pos;
    else {
        f32 wrap = (f32)(72 * seq_bar_ticks());  /* (a whole number of every note length's cycles) */
        lfo_clock += dticks;
        if (lfo_clock >= wrap)
            lfo_clock -= wrap;
    }
    lfo_run_was = any_running();
    lfo_dticks = dticks;
    beat_out = fractf(lfo_clock * (1.0f / 96.0f));
    {
        f32 bt = (f32)seq_bar_ticks(), at = !loop_running() ? (f32)(step_at * seq_grid_ticks()) + step_acc : loop_pos;
        if (own_on() && !seq_running())
            at = own_bar();
        bar_out = any_running() ? (at - (f32)ifloor(at / bt) * bt) * (1.0f / 96.0f) : -1.0f;
    }

    kg = st.keys[2] ? onepole_k(0.004f * exp2fx((f32)st.keys[2] * 0.08f), SR / (f32)CTRL) : 1.0f;
    lay_hush_set();
    if (lay_hushed)                              /* a layer just muted: what it was sounding lets go */
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage && voices[i].gate && voices[i].seq && lay_hush(own_lay(&voices[i]))) {
                voices[i].gate = 0;
                voices[i].stage = 4;
                mout(0, voices[i].note, 0);
            }
    shed();

    for (n = 0; n < CTRL; n++)
        L[n] = R[n] = fx_es[n] = fx_ss[n] = 0.0f;
    hand_lent = 0;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage) {
            inst = PART_INST(voices[i].part);
            imask |= 1u << inst;
            if (inst == cur_i)
                hand_lent |= voices[i].from || voices[i].seq == SEQ_BAND ? 1 : 2;
        }
    hand_lent = hand_lent == 1;
    stem_ok[stem_w] = (uint8_t)stem_on;
    if (stem_on) {
        stem_map();
        f32 *z = &stem_b[stem_w][0][0][0];
        for (n = 0; n < NSTEM * 2 * CTRL; n++)
            z[n] = 0.0f;
    }

    /* Instrument by instrument: each part's voices into the instrument's own pair of buffers, then the
     * instrument's post over the lot. An instrument holds one part's numbers at a time, so its block()
     * runs again before each part, and the part in hand goes last: its numbers are what the post and
     * the next note find. A closed layer is a group of its own (key: the part, and the layer above it),
     * on its own settings. */
    mix_set();
    for (inst = 0; inst < NINST; inst++) {
        IRun *r = &ir[inst];
        const InstDef *def = insts[inst];
        uint16_t parts[NVOICE + 1];
        f32 fade = 1.0f, kr, *bl, *br;
        SendRamp xl;
        int np = 0, p, j, in_hand = inst == cur_i, has_live = 0, slot = fly.on ? !fly.slot : 0, flown = 0;
        if (imask >> inst & 1u)
            r->linger = LINGER;
        else if (!in_hand) {
            if (!r->linger) {
                r->ig = mix_pg[inst];            /* (silent: its volume is where it stands when it next sounds) */
                r->lv = inst_gain(inst);
                r->le = send_echo(lay_fx(0, inst, 0));
                r->ls = send_space(lay_fx(0, inst, 1));
                continue;
            }
            fade = (f32)r->linger * (1.0f / (f32)LINGER);     /* its post rings out, then it is left alone */
            r->linger--;
        }
        for (i = 0; i < NVOICE; i++) {
            int pt = voices[i].part, key;
            if (!voices[i].stage || PART_INST(pt) != inst)
                continue;
            key = voice_key(&voices[i]);
            if (in_hand && key == live) {
                has_live = 1;
                continue;
            }
            for (j = 0; j < np && parts[j] != key; j++)
                ;
            if (j == np)
                parts[np++] = (uint16_t)key;
        }
        if (has_live)
            parts[np++] = (uint16_t)live;
        bl = fly_l[slot];
        br = fly_r[slot];
        for (n = 0; n < CTRL; n++)
            bl[n] = br[n] = 0.0f;
        sends_set(r, inst, parts, np);
        if (r->split)
            for (n = 0; n < CTRL; n++)
                fly_x[slot][0][n] = fly_x[slot][1][n] = 0.0f;
        xl = send_ramp(r, 0, inst, &r->le, &r->ls);
        b = &r->b;
        for (p = 0; p < np; p++) {
            uint32_t mine = 0, other = 0;
            int nv = 0, gl_lay = parts[p] >> 8;
            const Mod *m = gl_lay ? &lrun[(gl_lay - 1) & (NLAYER - 1)].m : &r->m;
            f32 lg = r->lv, lp = mix_pan;
            SendRamp x = xl;
            b = gl_lay ? lay_set(parts[p] & 255, gl_lay) : part_set(parts[p]);
            if (gl_lay) {                        /* the layer's own volume, eased (~5 ms) */
                LRun *lr = &lrun[(gl_lay - 1) & (NLAYER - 1)];
                f32 t = lay_gain(gl_lay);
                lr->g += (t - lr->g) * 0.15f;
                if (absf(t - lr->g) < 0.0005f)
                    lr->g = t;
                lg = lr->g;
                lp = lr->pan = mix_to(lr->pan, (f32)LAY_PAN(&st.layer[(gl_lay - 1) & (NLAYER - 1)]) * (1.0f / (f32)PAN_MAX), 0.07f);
                x = send_ramp(r, gl_lay, inst, &lr->es, &lr->ss);
            }
            lg = mix_of(lg, r->ig);
            kr = pending_i >= 0 || (PIANO(inst) && blkno - hush_at < 64u && blkno > 64u) ? 0.3f : m->kr;
            for (i = 0; i < NVOICE; i++)         /* every other voice of the part to the second core, if it is free */
                if (voices[i].stage && voice_key(&voices[i]) == parts[p]) {
                    if (c2_run && !fly.on && (nv & 1))
                        other |= 1u << i;
                    else
                        mine |= 1u << i;
                    nv++;
                }
            vj[slot].def = def;
            vj[slot].b = b;
            vj[slot].att = m->att;
            vj[slot].kd = m->kd;
            vj[slot].sus = m->sus;
            vj[slot].kr = kr;
            vj[slot].kg = kg;
            vj[slot].dt = dt;
            /* The last part, one voice (more are shared between the cores as they are), with another
             * instrument still to come: to the second core, and on to that one. (Not the instrument in hand
             * when none of its voices is live: its block() runs again after them.) */
            if (c2_run && !fly.on && nv == 1 && p == np - 1 && (has_live || !in_hand) && (imask >> inst >> 1) != 0 &&
                c2_run(voices_job, (mine | other) | (uint32_t)slot << 16)) {
                fly.on = 1;
                fly.inst = inst;
                fly.part = parts[p];
                fly.slot = slot;
                fly.mask = mine | other;
                fly.m = m;
                fly.b = b;
                fly.lg = lg;
                fly.lp = lp;
                fly.x = x;
                flown = 1;
                break;
            }
            if (other) {
                int on2 = c2_run(voices_job, other | (uint32_t)slot << 16);
                voices_job(mine | (uint32_t)slot << 16);
                if (!on2 || c2_wait() != 0)      /* it did not take them, or it dropped them: here, then */
                    voices_job(other | (uint32_t)slot << 16);
            } else
                voices_job(mine | (uint32_t)slot << 16);
            part_out(mine | other, inst, parts[p], m, lg, lp, &x, slot);
        }
        r->lv = mix_to(r->lv, inst_gain(inst), 0.07f);
        if (flown) {
            fly.fade = fade;
            continue;
        }
        if (in_hand && !has_live)
            b = part_set(live);
        if (fly.on)                              /* the one before it, if the second core has it, goes in first */
            fly_end(L, R);
        inst_out(inst, b, fade, slot, L, R);
    }

    if (fly.on)
        fly_end(L, R);

    /* Nothing below hearing goes on from here: an offset or a rumble is not a sound, but it is level, and it
     * would lean on the limiter at the end. */
    for (n = 0; n < CTRL; n++) {
        f32 x = L[n], y = R[n];
        sub_l += SUB_K * (x - sub_l);
        sub_r += SUB_K * (y - sub_r);
        if (absf(sub_l) < 1.0e-12f) sub_l = 0.0f;
        if (absf(sub_r) < 1.0e-12f) sub_r = 0.0f;
        L[n] = x - sub_l;
        R[n] = y - sub_r;
    }

    {
        f32 lv = level_out;
        lv += (hand_peak - lv) * (hand_peak > lv ? 0.5f : 0.02f);
        level_out = lv;
        hand_peak = 0.0f;
    }

    {
        uint32_t heard = 0, lh = 0;              /* the instruments played live, and the layers */
        f32 e = 0.0f, sp = 0.0f;
        if (seq_running())
            for (i = 0; i < NLAYER; i++)
                if (st.layer[i].part && (lay_used >> i & 1u) && !lay_hush(i + 1))
                    lh |= 1u << i;
        for (i = 0; i < NVOICE; i++)
            if (voices[i].stage) {
                int k = voice_key(&voices[i]);
                if (k >> 8)
                    lh |= 1u << ((k >> 8) - 1);
                else
                    heard |= 1u << PART_INST(k);
            }
        for (i = 0; i < NLAYER; i++) {
            LRun *l = &lrun[i];
            if (!st.layer[i].part)
                l->fx_hold = 0;
            else if (lh >> i & 1u)
                l->fx_hold = FX_HOLD;
            else if (l->fx_hold)
                l->fx_hold--;
            if (l->fx_hold) {
                e = maxf(e, (f32)lay_fx(i + 1, PART_INST(st.layer[i].part), 0) * 0.01f);
                sp = maxf(sp, (f32)lay_fx(i + 1, PART_INST(st.layer[i].part), 1) * 0.01f);
            }
        }
        for (i = 0; i < NINST; i++) {
            IRun *r = &ir[i];
            if (heard >> i & 1u)
                r->fx_hold = FX_HOLD;
            else if (r->fx_hold)
                r->fx_hold--;
            if (r->fx_hold || i == cur_i) {
                e = maxf(e, (f32)st.ip[i].fx[0] * 0.01f);
                sp = maxf(sp, (f32)st.ip[i].fx[2] * 0.01f);
            }
        }
        {                                        /* MASTER FX: all of it to the reverb, over what each instrument sends */
            f32 x = (f32)mfx[MFX_REVERB] * 0.01f, t = x * (0.25f + 0.55f * x), s = mfx_s, d;
            sp = maxf(sp, x);
            mfx_s += (t - s) * 0.07f;
            if (absf(t - mfx_s) < 0.0002f)
                mfx_s = t;
            d = (mfx_s - s) * (1.0f / (f32)CTRL);
            if (s > 0.0f || t > 0.0f)
                for (n = 0; n < CTRL; n++) {
                    s += d;
                    fx_ss[n] += (L[n] + R[n]) * s;
                }
        }
        fx_block(L, R, fx_es, fx_ss, fx_time(), e, sp, mfx[MFX_SIZE], mfx[MFX_DAMP], bpm, c2_run, c2_wait);
        fx_tone(mfx_z, mfx[MFX_FILTER], L, R);
    }

    if (click_env > 0.001f) {
        for (n = 0; n < CTRL; n++) {
            f32 c;                               /* wood, not a beep: the pitch drops as it lands, and it is gone in a twentieth of a second */
            click_lp += (noise_s(&click_rng) - click_lp) * 0.2f;
            c = (tsin(click_ph) + 0.22f * click_pe * tsin(click_ph2) + 0.5f * click_pe * click_lp) * click_env * click_amp;
            click_ph += click_f * (1.0f + 1.3f * click_pe) * ISR;
            if (click_ph >= 1.0f) click_ph -= 1.0f;
            click_ph2 += click_f * 2.76f * ISR;
            if (click_ph2 >= 1.0f) click_ph2 -= 1.0f;
            click_pe *= 0.9972f;
            click_env *= 0.99925f;
            L[n] += c;
            R[n] += c;
        }
    }
}

#ifdef H1_FUZZ
uint32_t h1_fuzz_nan;
#endif

/* The last thing before the converter. Up to half of full scale it does nothing at all, so a note or a
 * chord at an ordinary level goes out as it was made; above that it bends over into full scale and never
 * passes it. */
static inline f32 limit(f32 x)
{
    f32 a = absf(x);
    if (!(a > 0.5f))                             /* (and what is not a number is not above it: softclip makes it 0) */
        return a <= 0.5f ? x : 0.0f;
    a = 0.5f + 0.5f * softclip((a - 0.5f) * 2.0f);
    return x < 0.0f ? -a : a;
}

/* The limiter. Eight voices of most instruments, a chord with the echo up, come to two or three times full
 * scale, and the soft clip at the end then bends every peak: the crackle and the fuzz on loud chords. So the
 * mix is turned down for as long as it is too loud, and the soft clip only ever sees what is under LIM_T.
 * It looks one control block (0.7 ms) ahead: the gain that block needs is reached by the time it is heard,
 * in a straight line across the block before it, so no sample passes LIM_T and the gain never jumps. It
 * comes back up in about 100 ms. Under LIM_T (a note or two at an ordinary level) it does nothing at all. */
#define LIM_T 0.7f
#define LIM_REL 0.0072f                          /* a control block's step back towards 1 (about 100 ms) */
static f32 lim_g = 1.0f, lim_need = 1.0f;

static f32 lim_peak(const f32 *l, const f32 *r)
{
    f32 p = 0.0f;
    int i;
    for (i = 0; i < CTRL; i++) {
        f32 a = absf(l[i]), b = absf(r[i]);
        if (a > p) p = a;
        if (b > p) p = b;
    }
    return p > LIM_T ? LIM_T / p : 1.0f;         /* (not a number: 1, and limit() makes it silence) */
}

static void lim_block(f32 *L, f32 *R)
{
    static f32 NL[CTRL], NR[CTRL];               /* the next block: the one the gain looks at */
    f32 need_now = lim_need, g0 = lim_g, g1, dg;
    int i;
    for (i = 0; i < CTRL; i++) {
        L[i] = NL[i];
        R[i] = NR[i];
    }
    stem_w ^= 1u;                                /* (the stems: the block heard is the other one) */
    block(NL, NR);
    lim_need = lim_peak(NL, NR);
    g1 = g0 + (1.0f - g0) * LIM_REL;
    if (g1 > need_now) g1 = need_now;            /* this block's own peaks, and the next's */
    if (g1 > lim_need) g1 = lim_need;
    if (g1 > 0.99999f && g0 > 0.99999f) {
        lim_g = 1.0f;
        return;
    }
    dg = (g1 - g0) * (1.0f / (f32)CTRL);
    if (stem_ok[stem_w ^ 1u]) {                  /* the stems heard with this block: the same gain */
        int k;
        for (k = 0; k < 2 * NSTEM; k++) {
            f32 *x = stem_b[stem_w ^ 1u][k >> 1][k & 1], g = g0;
            for (i = 0; i < CTRL; i++) {
                g += dg;
                x[i] *= g;
            }
        }
    }
    for (i = 0; i < CTRL; i++) {
        g0 += dg;
        L[i] *= g0;
        R[i] *= g0;
    }
    lim_g = g1;
}

/* Silence, for what stalls the sound (a flash erase, ~17 ms): no voice, and the output under hearing for half a
 * second, or no voice for six (COZY's crackle never stops, and a long echo at the top of ECHO hangs on faintly:
 * by then a stall in it is lost in it). */
static volatile uint32_t quiet_n, novoice_n;     /* control blocks in a row: the output silent, no voice sounding */
int eng_silent(void)
{
    return !eng_voices() && (quiet_n > (uint32_t)(SR * 0.5f) / CTRL || novoice_n > (uint32_t)(SR * 6.0f) / CTRL);
}

/* the stems of frames pos.. of the block heard, take of them, into the port's channels from frame at of this render */
static APART void stems_out(uint32_t at, uint32_t pos, uint32_t take)
{
    const f32 (*b)[2][CTRL] = stem_b[stem_w ^ 1u];
    uint32_t run = 0, i;
    int16_t *u = 0;
    if (!stem_ok[stem_w ^ 1u])
        return;                                  /* (the channels start at 0: silence) */
    for (i = 0; i < take; i++, run--, u += stem_stride) {
        int k;
        if (!run && !(u = stem_get(at + i, &run)))
            return;
        for (k = 0; k < 2 * NSTEM; k++) {
            f32 x = b[k >> 1][k & 1][pos + i] * 29491.0f;   /* 0.9 of full scale, as the master */
            int32_t v = (int32_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
            u[k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
}

void eng_render(int32_t *lr, uint32_t n)
{
    static f32 L[CTRL], R[CTRL];
    static uint32_t have, pos;                   /* frames of a block not yet handed out */
    uint32_t at = 0, run;
    stem_on = stem_get && stem_get(0, &run) != 0;   /* a computer records */
    clk_t0 = clk_now ? clk_now() : 0u;
    while (n) {
        uint32_t take, i;
        if (!have) {
            f32 pk = 0.0f;
            clk_at = at;
            lim_block(L, R);
            have = CTRL;
            pos = 0;
            for (i = 0; i < CTRL; i++)
                pk = maxf(pk, maxf(absf(L[i]), absf(R[i])));
            quiet_n = pk < 1.5e-4f ? quiet_n + 1u : 0u;     /* (about -76 dB: an echo's tail is gone to the ear) */
            novoice_n = eng_voices() ? 0u : novoice_n + 1u;
        }
        take = have < n ? have : n;
        if (stem_on)
            stems_out(at, pos, take);
        at += take;
        for (i = 0; i < take; i++) {
#ifdef H1_FUZZ
            if (L[pos + i] != L[pos + i] || R[pos + i] != R[pos + i])
                h1_fuzz_nan++;                   /* (tests/fuzz.c: a sound that stopped being numbers) */
#endif
            lr[0] = (int32_t)(limit(L[pos + i]) * 7549747.0f);        /* 0.9 of 24-bit full scale */
            lr[1] = (int32_t)(limit(R[pos + i]) * 7549747.0f);
            lr += 2;
        }
        pos += take;
        have -= take;
        n -= take;
    }
}

SMALL void eng_init(uint32_t sample_rate)
{
    int i;
    if (sample_rate) {                           /* 0: keep the rate (a state load) */
        SR = (f32)sample_rate;
        ISR = 1.0f / SR;
    }
    dsp_init();
    fx_init(SR);
    {
        uint8_t *p = (uint8_t *)ir;
        uint32_t k;
        for (k = 0; k < sizeof ir; k++)
            p[k] = 0;
    }
    for (i = 0; i < NINST; i++)
        ir[i].ig = ir[i].lv = inst_gain(i);
    {
        uint8_t *p = (uint8_t *)lrun;
        uint32_t k;
        for (k = 0; k < sizeof lrun; k++)
            p[k] = 0;
    }
    for (i = 0; i < 128; i++)
        rec_part[i] = rec_lay[i] = 0;
    for (i = 0; i < NLAYER; i++)
        lay_born[i] = 0;
    for (i = 0; i < NLAYER; i++)                 /* (no take is going on) */
        if (st.layer[i].open) {
            layer_snap(&st.layer[i]);
            st.layer[i].open = 0;
        }
    lim_g = lim_need = 1.0f;
    lay_was = layers();
    switch_instrument(st.inst < NINST ? st.inst : 0);
    for (i = 0; i < NVOICE; i++) {               /* nothing sounds and nothing runs: as the power coming on leaves it */
        voices[i].serial = 0;
        voices[i].stage = 0;
        voices[i].gate = 0;
        voices[i].seq = 0;
    }
    loop_state = LOOP_EMPTY;
    nlev = 0;
    mv_any = 0;
    for (i = 0; i < NLAYER * NMV; i++)
        mv_hand[i / NMV][i % NMV] = mv_now[i / NMV][i % NMV] = 0;
    rec_forget();
    loop_pos = 0.0f;
    loop_held[0] = loop_held[1] = loop_held[2] = loop_held[3] = 0;
    latched[0] = latched[1] = latched[2] = latched[3] = 0;
    latched_midi[0] = latched_midi[1] = latched_midi[2] = latched_midi[3] = 0;
    phys_down = nheld = arp_ncur = 0;
    arp_acc = 1e9f;
    step_playing = step_write = step_cursor = step_at = 0;
    step_nsnd = step_gesture = 0;
    step_acc = 0.0f;
    for (i = 0; i < 128; i++)
        srec_i[i] = 0;
    free_on = 0;
    click_at = -1;
    ev_r = ev_w;                                 /* (and whatever the panel had asked for is not done) */
    pending_i = -1;
    fade_blocks = 0;
}

/* ---- for the main loop ------------------------------------------------------------------ */
static int lay_heard_as(int part, int lay, int seq)
{
    int i;
    if (lay || seq)
        return lay >= 1 && lay <= NLAYER && st.layer[lay - 1].part == part ? lay : 0;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].open && st.layer[i].part == part)
            return i + 1;
    return 0;
}

void eng_layer_act(f32 *act)
{
    int i, l;
    for (i = 0; i <= NLAYER; i++)
        act[i] = 0.0f;
    for (i = 0; i < NVOICE; i++) {
        const Voice *v = &voices[i];
        f32 e;
        if (!v->stage)
            continue;
        l = lay_heard_as(own_part(v), own_lay(v), v->seq);
        if (!l || (!v->seq && !own_lay(v)))
            l = NLAYER + 1;                      /* (the hand's) */
        e = v->env * (f32)v->vel * (1.0f / 127.0f);
        act[l - 1] = maxf(act[l - 1], maxf(exp2fx(-10.0f * v->age), 0.5f * e * e));
    }
}

/* The picture is the instrument in hand, and only its own notes, sound and knobs move it: not a loop's or a band's on another.
 * (st.inst, not cur_i: the engine changes over a little after the picture does, and would show it the last one's till then.) */
void eng_snapshot(Vis *vis)
{
    const IRun *r = &ir[st.inst];
    int i, mine = cur_i == st.inst;
    for (i = 0; i < NVOICE; i++) {
        const Voice *v = &voices[i];
        VVoice *o = &vis->v[i];
        o->on = 0;
        if (v->seq == SEQ_BAND || PART_INST(own_part(v)) != st.inst)
            continue;                            /* (and its serial stays: no note of this instrument's) */
        o->on = v->stage != 0;
        o->gate = v->gate;
        o->note = v->note;
        o->vel = v->vel;
        o->seq = v->seq;
        o->serial = v->serial;
        o->pitch = v->pitch;
        o->env = v->env;
        o->age = v->age;
    }
    for (i = 0; i < 4; i++)
        vis->k[i] = mine ? blk.k[i] : (f32)KNOBS_NOW(st.inst)[i] * 0.01f;
    vis->level = mine ? level_out : 0.0f;
    vis->lfo = lfo_out;
    vis->lfo_ph = lfo_live.ph;
    vis->lfo_raw = lfo_raw;
    vis->beat = beat_out;
    vis->notes = r->notes;
    vis->last_pitch = r->note_p > 0.0f ? r->note_p : 60.0f;
    vis->hand = r->hand;
    vis->hand_pitch = r->hand_p;
    vis->scope = scope;
    vis->scope_pos = (int)(scope_w & (SCOPE_N - 1));
}

SMALL uint32_t eng_sounding_lo(void)
{
    uint32_t m = 0;
    int i, base = 53 + 12 * st.octave + opt[OPT_TRANS] - TRANS_MID;   /* (TRANSPOSE: still on the key played) */
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].seq != 2 && voices[i].seq < SEQ_BAND) {
            int k = (int)voices[i].note - base;
            if (k >= 0 && k < H1_NKEYS)
                m |= 1u << k;
        }
    return m;
}

void eng_post_place(int lay, int what, int v)    /* main loop (v: how far + 128, or PLACE_EVERY's every) */
{
    if (lay < 1 || lay > NLAYER)
        return;
    lev_busy = 1;
    __asm__ volatile("" ::: "memory");
    lay_edit(lay, what, what == PLACE_EVERY ? v & 255 : (v & 255) - 128);
    __asm__ volatile("" ::: "memory");
    lev_busy = 0;
    edit_blk = blkno;
    edited = 1;
}
SMALL void eng_step_place(int i, int what, int v)
{
    if (what == STEP_START)
        lay_place.l[i].at = (uint8_t)v;
    else if (what == STEP_LENGTH)
        lay_len[i] = (uint16_t)v;
    else
        lay_place.l[i].every = (uint8_t)v;
    edit_blk = blkno;
    edited = 1;
}
static int step_hand(int i) { return STEP_LAY(i) && st.layer[i].part && PART_INST(st.layer[i].part) == st.inst; }
void eng_step_bars(int bars)
{
    int i;
    for (i = 0; i < NLAYER; i++)
        if (step_hand(i))
            eng_step_place(i, STEP_LENGTH, bars);
}
SMALL void eng_step_sync(uint32_t lays)
{
    int i, b = 0, v = st.seq[0] == SEQ_STEP || !lay_place.bars ? st.seq[1] : lay_place.bars - 1;
    for (i = 0; i < NLAYER && layers(); i++) {
        if ((lays >> i & 1u) && !STEP_LAY(i)) {  /* (saved when there was one length for them all: that) */
            lay_place.l[i].at = lay_place.l[i].every = 0;
            lay_place.l[i].nudge = 0;
            lay_len[i] = (uint16_t)(1 << imin(v, 6));
        }
        if (step_hand(i))
            b = imax(b, lay_len[i]);
    }
    if (!b || b == 1 << imin(v, 6))
        return;
    for (v = 0; 1 << (v + 1) <= b; v++)
        ;
    if (st.seq[0] == SEQ_STEP)
        st.seq[1] = (uint8_t)v;
    else
        lay_place.bars = (uint8_t)(v + 1);
}
/* a layer moved within the last second and a half: more may come, so no save yet (each is a record in the flash) */
int eng_loop_moving(void)
{
    if (edited && blkno - edit_blk > (uint32_t)(SR * 1.5f) / CTRL)
        edited = 0;
    return edited;
}

/* main loop: the layers the pattern has notes on (bit l - 1) */
SMALL uint32_t eng_step_layers(void)
{
    uint32_t m = 0;
    int i, j;
    for (i = 0; i < NSTEP; i++)
        for (j = 0; j < NSNOTE && st.steps[i][j]; j++)
            if (SLAY(st.step_lay[i][j]))
                m |= 1u << ((SLAY(st.step_lay[i][j]) - 1) & (NLAYER - 1));
    return m;
}

/* main loop: the newest layer of this instrument with notes in the loop (or the steps), 1..NLAYER, else 0 */
SMALL int eng_last_layer(int inst)
{
    int i, j, best = 0, ne = nlev;
    uint32_t used = 0;
    (void)j;
    if (st.seq[0] == SEQ_STEP || layers())
        used = eng_step_layers();
    if (st.seq[0] != SEQ_STEP || layers())
        for (i = 0; i < ne && i < NLEV; i++)
            if (lev[i].lay)
                used |= 1u << ((lev[i].lay - 1) & (NLAYER - 1));
    for (i = 0; i < NLAYER; i++)
        if ((used >> i & 1u) && st.layer[i].part && PART_INST(st.layer[i].part) == inst
            && (!best || lay_born[i] >= lay_born[best - 1]))
            best = i + 1;
    return best;
}

/* main loop: is anything recorded that was played on this instrument (LAYERS: what holding REC would clear) */
SMALL int eng_seq_has(int inst)
{
    int i, j, ne = nlev;
    if (st.seq[0] == SEQ_STEP || layers()) {
        for (i = 0; i < NSTEP; i++)
            for (j = 0; j < NSNOTE; j++)
                if (st.steps[i][j] && tag_inst(st.step_part[i][j]) == inst)
                    return 1;
        if (!layers())
            return 0;
    }
    for (i = 0; i < ne && i < NLEV; i++)
        if (tag_inst(lev[i].part) == inst)
            return 1;
    return 0;
}

uint32_t eng_voices(void)
{
    uint32_t n = 0;
    int i;
    for (i = 0; i < NVOICE; i++)
        n += voices[i].stage != 0;
    return n;
}

/* ---- the loop, kept across a power-off (h1_loop) ----------------------------------------------
 * "H1LP", a version byte, the loop's length in ticks and its events, eight bytes each, written and read a
 * byte at a time (the blob may sit at any address). The layers the events name are in the state. */
#define LOOP_MAGIC 0x504C3148u                   /* "H1LP" */
#define LOOP_HEAD 12u

static void put16(uint8_t *d, uint32_t v) { d[0] = (uint8_t)v; d[1] = (uint8_t)(v >> 8); }
static uint32_t get16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }

/* The loop as it is saved: the header, then the events as they lie in RAM, so no copy of 16 KB is kept for
 * it. An event's bytes are tick (little-endian), note, on, part, layer, velocity, 0; bit 7 of on (played
 * this pass) is left as it is, since eng_loop_load masks it.
 * Main loop only. The events change only while a take records; bit 7 of on may still drop at the next
 * round after one, which a load ignores. */
SMALL const uint8_t *eng_loop_blob(uint32_t *size)
{
    int ne = nlev, i;
    uint8_t *h = loop_mem.head;
    for (i = 0; i < ne; i++)                     /* a layer let go since is no layer (as it plays already) */
        lev[i].lay = (uint8_t)layer_of(lev[i].lay, lev[i].part);
    put16(h, LOOP_MAGIC & 0xFFFFu);
    put16(h + 2, LOOP_MAGIC >> 16);
    h[4] = LOOP_VERSION;
    h[5] = 0;
    put16(h + 6, (uint32_t)ne);
    put16(h + 8, (uint32_t)loop_len);
    put16(h + 10, 0);
    *size = LOOP_HEAD + (uint32_t)ne * 8u;
    return h;
}

/* After the state (h1_state_load), before the audio starts. Anything that does not read as a loop is refused
 * and the loop stays empty; every value is brought into range. */
SMALL int eng_loop_load(const uint8_t *b, uint32_t n)
{
    uint32_t ne, len, i, k = 0;
    if (!b || n < LOOP_HEAD || get16(b) != (LOOP_MAGIC & 0xFFFFu) || get16(b + 2) != (LOOP_MAGIC >> 16) || b[4] != LOOP_VERSION)
        return -1;
    ne = get16(b + 6);
    len = get16(b + 8);
    if (ne > NLEV || n < LOOP_HEAD + ne * 8u || len < 24u || len > 128u * 480u)
        return -1;
    loop_release();                              /* (what the loop it replaces held: let go) */
    for (i = 0; i < NLAYER; i++)
        lay_born[i] = 0;
    for (i = 0; i < ne; i++) {
        const uint8_t *e = b + LOOP_HEAD + i * 8u;
        uint32_t tick = get16(e);
        if (tick >= len)
            continue;
        {                                        /* in order of tick, whatever order they are in */
            LEv *d;
            nlev = (int)k;
            d = lev_insert((uint16_t)tick);
            d->tick = (uint16_t)tick;
            d->note = e[2] < MV_NOTE + NMV ? e[2] : 0u;
            d->on = IS_MOVE(d) ? 0u : e[3] & 1u ? e[3] & 127u : 0u;
            d->part = part_as(e[4]);
            if (d->part && e[5] >= 1 && e[5] <= NLAYER && !st.layer[e[5] - 1].part) {
                st.layer[e[5] - 1].part = d->part;  /* a layer the state lost: back, at */
                layer_snap(&st.layer[e[5] - 1]);    /* heard, on the part's settings as they are now */
            }
            d->lay = (uint8_t)layer_of(e[5], d->part);
            d->vel = IS_MOVE(d) ? (uint8_t)imin(e[6], 100) : e[6] & 127u;
            d->rsv = e[7] & COPY_TAG;
        }
        k++;
    }
    nlev = (int)k;
    rec_forget();
    loop_len = (f32)len;
    loop_pos = 0.0f;
    layers_tidy();                               /* (layers a state kept that this loop has no note on) */
    loop_state = nlev ? LOOP_IDLE : LOOP_EMPTY;
    mv_chase();
    loop_gen++;
    return 0;
}

uint32_t eng_loop_gen(void) { return loop_gen; }

int eng_loop_taking(void)
{
    int s = loop_state;
    return s == LOOP_REC || s == LOOP_DUB;
}

int eng_loop_quiet(void)
{
    int s = loop_state;
    return (s == LOOP_EMPTY || s == LOOP_IDLE) && !own_on();
}

/* main loop: the layers notes are on (in the loop or the steps, whichever is showing) */
int eng_layer_count(void)
{
    uint32_t mask = 0, m;
    int i, n = 0, ne = nlev;
    if (st.seq[0] == SEQ_STEP || layers())
        mask = eng_step_layers();
    if (st.seq[0] != SEQ_STEP || layers())
        for (i = 0; i < ne && i < NLEV; i++)
            if (lev[i].lay && lev[i].lay <= NLAYER)
                mask |= 1u << (lev[i].lay - 1);
    for (m = mask; m; m &= m - 1u)
        n++;
    lay_used = mask;                             /* (the stems: only a layer with notes takes one) */
    return n;
}

/* main loop: is a take going into a layer now (1..NLAYER), 0 if not */
int eng_layer_rec(void)
{
    int i;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].open)
            return i + 1;
    return 0;
}
int eng_loop_used(void) { return nlev; }
uint32_t eng_loop_full(void) { return loop_full; }
