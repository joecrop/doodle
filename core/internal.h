/* h1 - what the core's files share. Not for ports. */
#pragma once
#include <stddef.h>
#include "h1.h"
#include "mathx.h"
#include "gfx.h"

#define NVOICE 12                /* at most; how many at once is what they cost (eng_cost, synth.c) */
#define NSTRING 8                  /* strings at once: each needs a delay line */
#define NSTEP 64                 /* the step sequencer's pattern, at most */
#define NSNOTE 8                 /* notes a step holds, at most */
#ifdef H1_808
#define NINST 16                 /* (the 808 and its grid: beat.h) */
#else
#define NINST 16
#endif
#ifdef H1_808
#define I_BAND (-1)              /* (the 808 has its place) */
#else
#define I_BAND 15
#endif
#ifndef I_FIRST
#define I_FIRST 14              /* MOCHI: first on PRESETS, and what a new Doodle starts on (ui.c, inst_turn) */
#endif
#define PIANO(i) ((i) == 14)         /* MOCHI: its SUSTAIN is a pedal (piano_env) */
#define NALGO 9                  /* algorithms an instrument may have: eight each, and LAVA (HOOVER) a ninth */
#define NLAYER 16                /* recorded layers, each with its own settings */
#define NLEV 2048                /* the loop's events, a note-on and a note-off a note, across every layer */
#define CTRL 32                  /* frames per control block: envelopes, LFO, coefficients */
#define KS_LEN 1024              /* a string's delay line: down to 43 Hz at 44.1 kHz */
#define SCOPE_N 512

/* big zeroed buffers: the device puts them in its .pool RAM (fm1-base PLAT_POOL) */
#ifdef H1_DEVICE
#define H1_POOL __attribute__((section(".pool")))
#else
#define H1_POOL
#endif

/* ---- voices --------------------------------------------------------------------------- */
typedef struct SmpR {            /* where a voice is in a recording (smp.h) */
    uint32_t frac;               /* how far between two stored samples, in 1/65536 */
    uint32_t idx;                /* the next stored sample to take up */
    f32 w[4];                    /* the last four taken up */
} SmpR;

typedef struct Voice {
    uint8_t stage;               /* 0 off, 1 attack, 2 decay, 3 sustain, 4 release */
    uint8_t gate;
    uint8_t note;
    uint8_t idx;
    uint8_t part;                /* the instrument and algorithm it sounds with (PART), 0 = never used */
    uint8_t seq;                 /* 1: the sequencer started it (LAYERS), and the sequencer lets it go */
    uint8_t lay;                 /* the recorded layer it sounds as (1..NLAYER, with its own settings), 0 = none */
    uint8_t vel;                 /* the note's velocity, 1..127 (the panel's keys: 127) */
    uint8_t from, flay;          /* a chord of BAND's, which another instrument plays (part, lay 0): the part it is
                                  * recorded as and its layer. 0: any other note */
    uint8_t quick;               /* letting go in a few ms: there is no room for it (shed) */
    uint8_t line;                /* a string (TWANG, BARD): which ks_line is its own */
    uint8_t declick;             /* 1: it was taken over while it still sounded (voice_on_part) */
    uint32_t serial;             /* counts note-ons: the picture sees a new note when it changes */
    uint32_t stamp;              /* allocation order */
    f32 pitch;                   /* MIDI note, gliding, before bends */
    f32 target;
    f32 env, env_prev;
    f32 age;                     /* seconds since the note began */
    f32 pan;                     /* -1..1 */
    f32 r1, r2;                  /* two random numbers per note */
    f32 ph[6];                   /* oscillator phases, in turns */
    f32 s[14];                   /* the instrument's own state */
    uint32_t u[3];
    uint32_t q[4];
    SmpR r[2];
    f32 vg;                      /* from: BAND's volume, eased (else 1) */
    f32 vamp, vk, vlp[2];        /* velocity: the gain, the low-pass's coefficient (1: open) and its two poles */
    f32 last, tail;              /* the last sample it put in the mix (gain in, before the pan), and what is
                                  * left of a jump when it was taken over, dying away */
} Voice;

/* ---- saved parameters ----------------------------------------------------------------- */
typedef struct InstParams {
    uint8_t knob0[4];            /* 0..100. In an InstDef: where the four home knobs start, on every algorithm.
                                  * In a saved state nothing reads them: H1State.knob holds the knobs. */
    uint8_t algo;
    uint8_t env[4];              /* attack, decay, sustain, release: 0..100 */
    uint8_t lfo[4];              /* shape, rate, depth, target */
    uint8_t fx[4];               /* echo, time, space, tone */
    uint8_t arp[4];              /* mode, rate, range, gate */
    uint8_t mix[3];              /* [IP_CUT] 0..100: how far the instrument is turned down. Its volume is 100 less
                                  * that, kept this way round so a state saved before there was one (a zero here)
                                  * is at full. The other two: spare, zero, but for the first five instruments':
                                  * CHORDS' four knobs (chords_pack), LIVE's pan, MASTER FX (mfx_pack). */
} InstParams;
#define IP_CUT 0

#define H1_MAGIC 0x31483148u     /* "H1H1" */
#define H1_VERSION 10u
/* A state has room for NSLOT instruments of NALGO algorithms, and says in ninst how many it was saved with:
 * the slots from there on are taken as new when it is loaded, so instruments can be added after the last
 * without a new version. Version 10 is 9's layout with other instruments in it (ORBIT and HAUNT are gone, and
 * those after them have moved down). A state of any other version is refused, and h1 starts as new. */
#define LOOP_VERSION 3u           /* a saved loop's: its parts name the instruments as they are counted now */
#define NSLOT 16                 /* instruments the saved state has room for */
/* A recorded layer: what was played in one take on one part (an instrument and its algorithm), and that
 * part's settings as they stood when the take ended: its four knobs, ENV and LFO. While the take is
 * open it follows the instrument as it is played; once it is closed it sounds as it was left, whatever
 * is done to the instrument after. part 0: the slot is free. */
typedef struct Layer {
    uint8_t part;
    uint8_t open;                /* 1 while its take goes on (never 1 in a saved state that is loaded) */
    uint8_t knob[4];
    uint8_t env[4];
    uint8_t lfo[4];
    uint8_t rsv[2];              /* [0] how far it is turned down, 0..100 (0: full); [1] LAY_MUTE, LAY_SOLO (0.3.1),
                                  * and its place left to right above them (LAY_PAN) */
} Layer;
/* An FM index by the note's velocity: the full index at 127 (every key of the panel), 0.3 of it at the softest */
#define VEL_FM(v) (0.3f + 0.7f * (f32)(v)->vel * (1.0f / 127.0f))
#define LAY_MUTE 1u
#define LAY_SOLO 2u
/* A place left to right, -31..31 of 31: a layer's in the six bits over its mute and solo (0: the middle, as in a layer
 * saved before there was one), and that of what is played live in a spare byte of the state's (0: the middle). */
#define PAN_MAX 31
#define LAY_PAN(l) (((int)((l)->rsv[1] >> 2) ^ 32) - 32 < -PAN_MAX ? 0 : ((int)((l)->rsv[1] >> 2) ^ 32) - 32)
#define LAY_PAN_BITS(p) ((uint8_t)(((uint32_t)(p) & 63u) << 2))
#define LIVE_PAN_AT st.ip[2].mix[1]
#define LIVE_PAN (LIVE_PAN_AT >= 1 && LIVE_PAN_AT <= 2 * PAN_MAX + 1 ? (int)LIVE_PAN_AT - PAN_MAX - 1 : 0)

/* SONG (0.4.0): parts made of the layers. Each part is the layers it lets be heard; with the song on, the
 * parts play one after another, each as long as its longest layer (lay_len), the last back to the first. A layer
 * that was not there when any part was made (known) plays through all of them. Saved with the loop. */
#define NSONG 16
typedef struct SongParts {
    uint8_t on, n;
    uint16_t known;              /* the layers there were when parts were made */
    uint16_t mask[NSONG];        /* bit l - 1: layer l is heard in that part */
} SongParts;
extern SongParts songp;
/* each layer's own ECHO and SPACE, 0..100 and 1 up; 0: its instrument's, as they are now (a layer from before it had its
 * own, until it is turned). Saved with the loop too. */
extern uint8_t lay_send[NLAYER][2];
int lay_fx(int lay, int inst, int space);        /* what is sent: by layer lay (from 1), or 0 what is played live */
extern f32 post_k;                               /* the low-pass an instrument's post ends in, its coefficient (1: none) */
/* Where each layer's take is in the loop (0.7.0): its first bar, how far it was nudged off it (sixteenths), and how
 * often it comes round: every so many bars, LAY_ONCE once a loop, 0 as often as it is long (all a layer from before
 * this did). bars: BARS of the sequencer not in hand, 1 up (0: the same as the one in hand). Saved with the loop. */
#define LAY_ONCE 255u
#define NUDGE_MAX 8
typedef struct { uint8_t at, every; int8_t nudge; } LayPlace;
typedef struct { LayPlace l[NLAYER]; uint8_t bars, rsv[3]; } LayPlaces;
extern LayPlaces lay_place;
enum { PLACE_START, PLACE_NUDGE, PLACE_EVERY };   /* eng_post_place: what */
void lay_zero(int i);
uint32_t eng_step_layers(void);
/* A step layer has a length of its own, in bars: it is in lay_len, where a take's ticks are never so few. at and every are
 * as a take's: the bar it comes in on, and every so many bars, LAY_ONCE once in all of it, 0 over and over. */
#define STEP_LAY(i) (lay_len[i] && lay_len[i] < 128u)
enum { STEP_START, STEP_LENGTH, STEP_EVERY };
int eng_step_len(int i);                         /* its bars, no more than there are steps for */
int eng_step_most(void);                         /* the most bars there are steps for */
int eng_step_span(void);                         /* the bars it all goes round in: the longest layer's, or the loop's */
int eng_step_src(int i, int bar);                /* which of its own bars it plays in that one, -1 none */
void eng_step_place(int i, int what, int v);     /* main loop */
void eng_step_bars(int bars);                    /* main loop: BARS turned, for the instrument in hand's */
void eng_step_sync(uint32_t lays);               /* main loop: BARS is the one in hand's; layers from before this get a length */
/* A step note's length is in the byte with its layer, so what is saved is no bigger and an older pattern's notes are a
 * step each: step_len_of(code) steps. SLAY: the layer alone. */
#define SLAY_N (NLAYER + 1u)
#define NSLEN 15
#define SLAY(b) ((int)((b) % SLAY_N))
extern const uint8_t STEP_LENS[NSLEN];           /* 1 to 8, 10, 12, 16, 24, 32, 48, 64 */
#define SLEN(b) ((int)STEP_LENS[(b) / SLAY_N < NSLEN ? (b) / SLAY_N : 0])
int eng_step_own(int i);
void eng_post_place(int lay, int what, int v);
int eng_loop_moving(void);
/* MOVES: a knob turned in a take is kept with the layer, an event a step of it (synth.c, "movements"). A lane is one of
 * the four sound knobs, or the layer's volume. */
#define MV_VOL 4
#define NMV 5
#define MOVES_OFF(i) (lay_place.rsv[(i) >> 3] >> ((i) & 7) & 1u)     /* (a layer's own switch; saved, 0: on) */
extern uint8_t mv_now[NLAYER][NMV];              /* where each stands, 0..100 and 1 up; 0: no movement, as the layer is set */
void eng_post_turn(int lay, int lane, int v, int was);
void eng_moves_clear(int lay, int lanes);        /* those lanes' movement goes (a bit each); its volume stays where it began */
void eng_moves_shift(int lay, int lane, int d);  /* a sound knob's whole movement up or down, as far as there is room */
int eng_moves(int lay);                          /* main loop: its lanes with movement, a bit each */
int eng_move_next(int i, int lay, int lane, int *tick, int *v, int *fresh);   /* its next step from event i on: the event after it, 0 none */
int eng_move_hand(int *lay, int *lane);          /* a take has movement in it: the last knob turned */
extern uint16_t lay_len[NLAYER];   /* each layer's take, in ticks; 0 the whole loop's (a record from before them) */

typedef struct H1State {
    uint32_t magic;
    uint8_t version;
    uint8_t inst;
    int8_t octave;               /* -3..3 */
    uint8_t hud;                 /* the knob strip pinned on the home screen */
    uint8_t keys[4];             /* root, scale, glide, hold */
    uint8_t glo[4];              /* tempo, swing, tune, bright */
    uint8_t seq[8];              /* mode (loop, step), bars, meter, loop snap, step grid, click, layers, the echo's
                                  * TIME + 1 (0: saved when each instrument had its own) */
    InstParams ip[NSLOT];        /* (NSLOT: room for instruments to come, see H1_VERSION) */
    uint8_t ink[NSLOT][3];
    uint8_t ninst;               /* the instruments it was saved with */
    uint8_t rsv[4];
    uint8_t steps[NSTEP][NSNOTE];       /* the step pattern: up to eight notes a step, note + 1, 0 = none */
    uint8_t step_part[NSTEP][NSNOTE];   /* the part each of those notes was played on (PART), 0 = none kept */
    uint8_t knob[NSLOT][NALGO][4];      /* 0..100: the four live modulations of the home screen, each algorithm its own */
    uint8_t step_vel[NSTEP][NSNOTE];    /* each step note's velocity, 0 = 127 (version 8) */
    uint8_t step_lay[NSTEP][NSNOTE];    /* each step note's layer, 0 = none (it follows its part as it is now), + SLAY_N times its length's code */
    Layer layer[NLAYER];
} H1State;

#define fx_time() (st.seq[7] - 1u < 8u ? (int)st.seq[7] - 1 : 3)

/* the four home knobs of an instrument's algorithm, and of the algorithm it is on */
#define KNOBS(inst, algo) (st.knob[inst][(uint32_t)(algo) < NALGO && (inst) != I_BAND ? (uint32_t)(algo) : 0u])       /* (BAND's styles share one set) */
#define KNOBS_NOW(inst) KNOBS(inst, st.ip[inst].algo)
void knobs_default(int inst, int algo);          /* h1.c: one algorithm's knobs as new; algo < 0: all of the instrument's */

/* an instrument's own volume, 0..100 (EDIT held, and SELECT): what the mix takes of it, beside MASTER */
#define INST_VOL(inst) (100 - (st.ip[inst].mix[IP_CUT] <= 100 ? st.ip[inst].mix[IP_CUT] : 0))

/* A part: an instrument and one of its algorithms, in a byte. What a recorded note remembers, so that
 * with LAYERS on it goes on sounding as it was played when another instrument is in hand. Counted from
 * 1 (0 is none): 1 + inst * NALGO + algo, so sixteen instruments of nine fit. BAND, the last, has room for more. */
#define NSTYLE 13                /* BAND's styles */
#define PART_N (NINST * NALGO + (I_BAND >= 0 ? NSTYLE - NALGO : 0))
#define PART(inst, algo) ((uint8_t)(1u + (uint32_t)(inst) * NALGO + ((uint32_t)(algo) < ((inst) == I_BAND ? NSTYLE : NALGO) ? (uint32_t)(algo) : 0u)))
#define PART_SOME(p) ((uint32_t)(p) - 1u < (uint32_t)PART_N)
/* (functions: written out in each of the places that ask they came to a kilobyte) */
#define PART_INST(p) part_inst((int)(p))
#define PART_ALGO(p) part_algo((int)(p))
int part_inst(int p), part_algo(int p);

extern H1State st;

#ifdef __clang__
#define SMALL __attribute__((minsize))           /* a picture's own code built small: its time goes in the primitives */
#define APART __attribute__((minsize, noinline)) /* and kept out of a caller that is built for speed */
#else
#define SMALL
#define APART
#endif

/* The renders run from RAM (copied at boot, fm1-base docs/SECOND-CORE.md): from the flash, instruments played
 * together evicted each other's code from the cache, and stacking six cost half again what they cost alone.
 * Everything they call is inlined into them (flatten): a call between RAM and the flash is out of range. */
#if defined(H1_DEVICE) && !defined(PLAT_HOST)
#define H1_RAM __attribute__((section(".c1_text"), flatten))
#else
#define H1_RAM
#endif

/* ---- what an instrument's DSP gets every control block -------------------------------- */
typedef struct Blk {
    f32 k[4];                    /* the four knobs, 0..1: smoothed, with the LFO on its target */
    int algo;
    f32 sr, isr;
    f32 lfo;                     /* -1..1 */
    f32 bend;                    /* semitones added to every voice (tune, LFO on pitch) */
    f32 time;                    /* seconds since boot */
    f32 bpm;
    f32 step;                    /* seconds the instrument's own clocks move on in this call: a control block's, or
                                  * 0 when its block() is called again in the same block for another part */
    f32 pedal;                   /* ENV SUSTAIN, 0..1, for an instrument that has a pedal (PIANO) */
} Blk;

/* ---- what an instrument's picture gets every frame ------------------------------------ */
typedef struct VVoice {
    uint8_t on, gate, note;
    uint8_t vel;                 /* 1..127 */
    uint8_t seq;                 /* the sequencer played it, not a hand */
    uint32_t serial;
    f32 pitch, env, age;
} VVoice;

typedef struct Vis {
    f32 t, dt;                   /* seconds; dt is clamped */
    f32 k[4];                    /* the knobs as heard (with the LFO), eased for the eye */
    int algo, algo_prev;
    f32 algo_t;                  /* 0..1 across an algorithm change */
    f32 enter;                   /* seconds since this instrument came up */
    int fresh;                   /* 1 on the first frame after it came up */
    VVoice v[NVOICE];
    f32 level;                   /* output level, 0..1 */
    f32 lfo;
    f32 lfo_ph, lfo_raw;         /* the LFO in hand: 0..1 through its cycle, and its shape there, -1..1 before DEPTH */
    f32 beat;                    /* 0..1 within the beat */
    uint32_t notes;              /* note-ons so far, all voices */
    f32 last_pitch;              /* of the newest note */
    uint32_t hand;               /* the note-ons of those that were played: the keys, MIDI in, the arpeggiator */
    f32 hand_pitch;              /* (what is hidden in a picture answers to these, not to a loop going round) */
    const f32 *scope;            /* the last SCOPE_N mono samples, scope_pos = the oldest */
    int scope_pos;
    uint32_t *rng;
} Vis;

typedef struct InstDef {
    const char *name;
    uint8_t ink[3];
    const char *knob[4];
    const char *algo[NALGO];
    InstParams def;
    f32 gain;
    void (*block)(const Blk *b);
    void (*note)(Voice *v, const Blk *b);
    void (*render)(Voice *v, const Blk *b, f32 *out, int n);
    void (*post)(const Blk *b, f32 *l, f32 *r, int n);
    void (*draw)(const Vis *vis);
} InstDef;

extern const InstDef inst_pip, inst_bonk, inst_urchin, inst_twang, inst_lava, inst_knot, inst_ink, inst_tide,
                     inst_bard, inst_turbo, inst_cozy, inst_koi, inst_tilt, inst_plunk, inst_mochi, inst_band, inst_eight;
extern const InstDef *const insts[NINST];
/* how many algorithms an instrument has: eight, or nine where it names a ninth */
#define NALGOS(i) ((i) == I_BAND ? NSTYLE : insts[i]->algo[NALGO - 1] ? NALGO : NALGO - 1)
const char *algo_name(int inst, int a);          /* (band.c: BAND's do not fit in its InstDef) */
/* a part that names an instrument and one of the algorithms it has */
int part_ok(uint32_t p);
uint8_t part_as(uint32_t p);

/* ---- settings pages ------------------------------------------------------------------- */
enum { PG_HOME, PG_FX, PG_KEYS, PG_ENV, PG_LFO, PG_GLO, PG_ARP, PG_SEQ, PG_MIDI, PG_SETUP, PG_PLAY, PG_MASTER, NPAGE };
#define PG_BUTTONS PG_MIDI       /* the pages from here on have no button of their own: SELECT goes on to them from SEQ
                                  * (and FX, pressed on its page, to MASTER FX) */

/* The MIDI and SETUP pages' settings (0.3.1): each 0 as it was before them. Saved packed in H1State.rsv, so
 * the state stays version 9 and a 0.3.0 reads it (and leaves them off). */
enum { OPT_CHAN, OPT_BEND, OPT_WHEEL, OPT_PEDAL, OPT_ANIM, OPT_EGGS, OPT_SCREEN, OPT_LEDS,
       OPT_CLOCK, OPT_MAXVOL, OPT_KEYVEL, OPT_TRANS, NOPT };   /* (0.4.0: the PLAY page, from OPT_CLOCK; LEDS 2 = SCALE) */
#define TRANS_MID 12             /* OPT_TRANS: semitones + 12 (12: none) */
extern const uint8_t KEYVEL[];   /* OPT_KEYVEL - 1: the velocity the panel's keys play at (OPT_KEYVEL 0, TOUCH: as pressed) */
enum { CLOCK_OFF, CLOCK_IN, CLOCK_OUT };
extern uint8_t opt[NOPT];
void opt_unpack(void);
void opt_pack(void);
/* MASTER FX: over the whole mix. Saved in the fourth and fifth instruments' spare bytes, each 1 up (0: as new). */
enum { MFX_REVERB, MFX_SIZE, MFX_DAMP, MFX_FILTER, NMFX };   /* (SIZE 0, AUTO: the room follows the largest SPACE) */
extern uint8_t mfx[NMFX];
void mfx_unpack(void);
void mfx_pack(void);
#define EGGS_ON (!opt[OPT_EGGS])
enum { PK_PCT, PK_ENUM, PK_INT };

typedef struct ParamDef {
    const char *name;
    uint8_t kind;
    uint8_t max;                 /* PCT: 100. ENUM: options - 1. INT: max */
    uint8_t min;
    int8_t show_off;             /* INT: added to the stored value when shown */
    const char *const *opts;
} ParamDef;

typedef struct PageDef {
    const char *title;
    ParamDef p[4];
} PageDef;

extern const PageDef pages[NPAGE];
/* guide.c: what is what, where you are */
int guide_on(void);
void guide_close(void);
void guide_inst(void);
void guide_basics(int n);                        /* what every instrument shares: 0 holds, 1 recording, 2 volume, 3 around, 4 saving */
void guide_mixer(int n);                         /* 0 how to open it, 1 the mixer, 2 TRACKS, 3 MOVES, 4 SONG */
void guide_chords(void);
void guide_page(int pg);
int guide_knobs(void);
void guide_turn(int d);
void guide_draw(void);
const ParamDef *page_param(int page, int i);     /* (the SEQ page's last column depends on its mode) */
uint8_t *page_value(int page, int i);

/* ---- engine (synth.c): everything below runs in the audio interrupt, except where noted - */
enum { EV_NOTE_ON = 1, EV_NOTE_OFF, EV_PANIC, EV_INST, EV_UNLATCH, EV_REC, EV_PLAY,
       EV_CLEAR,                 /* a = 0: everything recorded; a = 1 + an instrument: only what was played on it */
       EV_STEP_MOVE,             /* the step cursor: a = detents + 128 */
       EV_STEP_REST,             /* empty the step under the cursor and move on */
       EV_SEQ_MODE,              /* loop <-> step: stop whichever was running */
       EV_SUSTAIN,               /* MIDI's sustain pedal: a = 1 down, 0 up */
       EV_CLEAR_LAY,             /* a = 1..NLAYER: what that layer holds, and the layer */
       EV_NOTE_MOVE,             /* a key held through an octave change: a = from, bits 16..22 to, 24..30 velocity */
       EV_CLOCK,                 /* CLOCK IN's transport: a = 1 start, 2 continue (from ci_cont), 0 stop */
       EV_LOAD,                  /* a slot's record in place of what is there (eng_load_p, slot_take; none: as new),
                                  * on playing if it played */
       EV_CHORD,                 /* a chord's note: bit 7 one after its first, 16..22 velocity, 24..31 when, in 2 ms */
       EV_PLACE,                 /* a layer has been moved or repeated: a = 1..NLAYER */
       EV_DRUM,                  /* a drum of the 808 struck by hand: a = which, bit 7 hard */
       EV_TURN,                  /* a knob turned as a take goes on: a = its lane | layer << 3 (0: the instrument in hand),
                                  * bits 16..22 where it is, 24..30 where it was */
       EV_MOVES,                 /* a layer's MOVES switched: what its movements stand at, again; with a = the layer,
                                  * bits 16..20: these lanes' movement cleared */
       EV_BAND,                  /* a chord on BAND: a its cue, bits 24..31 when, in 2 ms */
       EV_PROG,                  /* a note of a progression BAND goes on with under another instrument: as EV_CHORD, velocity 0 its end */
       EV_TAP };                 /* a tap of tap tempo (EDIT held, the first key) */
extern const void *volatile eng_load_p;
extern volatile uint32_t eng_load_n;
extern volatile uint32_t eng_loaded;     /* counts the EV_LOADs done: the UI takes the state in hand after one */
void slot_take(const void *blob, uint32_t size);
enum { LOOP_EMPTY, LOOP_IDLE, LOOP_ARMED, LOOP_REC, LOOP_PLAY, LOOP_DUB };
enum { SEQ_LOOP, SEQ_STEP };
enum { CLICK_REC, CLICK_ON, CLICK_OFF };       /* the metronome: while recording, always, never */

/* what the screen needs to know about the sequencer */
typedef struct SeqInfo {
    int mode;                    /* SEQ_LOOP or SEQ_STEP */
    int loop_state;
    f32 loop_pos;                /* 0..1 */
    int playing, write;          /* step mode */
    int nsteps, per_bar, bars;
    int cursor, at;              /* the step being edited, the step sounding */
    int tie;                     /* written with the keys still down: the steps its notes are long, else 0 */
    int free_bars;               /* a FREE take not yet closed: its bars so far (loop_pos: in the last), else 0 */
    f32 lbars, lat;              /* the loop's length and where it is, in bars */
    f32 pbars, pat;              /* the pattern's; -1 not playing */
    f32 from;                    /* a take over the loop: the bar its first note was in, -1 none yet */
    int take_n, take_at, take_len;   /* takes ended over a loop; the last one's first bar and its bars */
} SeqInfo;
void eng_seq_info(SeqInfo *si);
/* LFO SYNC: the LFO's RATE byte from LFO_SYNC up is a note length (lfo_div_ticks), its phase the tempo's */
#define LFO_SYNC 128u
#define LFO_NDIV 15
/* LFO KEY: LFO_KEY up is RATE 0..100 as free, the phase back to the start as a note starts with none held */
#define LFO_KEY 150u
#define LFO_IS_SYNC(r) ((r) >= LFO_SYNC && (r) < LFO_KEY)
int lfo_div_ticks(int div);
#define BARS_FREE 8                              /* SEQ's BARS past 128: a take as long as it is played */
int seq_bar_ticks(void);                         /* 96 ticks to the quarter note */
int seq_grid_ticks(void);
int seq_accent(int tick_in_bar);                 /* 2 the bar's first beat, 1 another beat, 0 between */

/* What is hidden in the pictures, and what brings it out. Pictures only: none of it makes a sound.
 *   TILT   hammer the table until it tilts
 *   PIP    a run of eight notes, each higher than the last       one up
 *   TURBO  play fast enough for long enough                      what is in the mirror
 *   COZY   the same note over and over walks the pot off the sill
 *   KOI    five notes down at once: a stone in the pond          the frog
 * Only what is played counts (the keys, MIDI in, the arpeggiator): a loop or a pattern going round sets
 * nothing off. And each goes off once, and is ready again when the playing has stopped for a moment or
 * the keys are let go, so the arpeggiator does not set it off every time round either. */
extern uint32_t eggs_out;                        /* how many have come out so far (tests/eggs.c) */

void eng_init(uint32_t sample_rate);
void eng_post(int type, int a);                  /* main loop -> audio, lock-free */
void eng_post_note(int on, int note, int vel, int from_midi);   /* a note, with its velocity (1..127) and whether it
                                                  * came in over MIDI (then it is not sent out again) */
void eng_post_prog(int note, int vel, int ms);   /* the same for EV_PROG */
void eng_post_chord(int note, int vel, int ms, int after);   /* a chord's note, so many ms from now (0..510), `after` its first:
                                                  * recorded where the first snaps to, as far after it. Let go of before, never */
void eng_post_off(int note, int ms);
void eng_post_move(int from, int to, int vel);   /* a held key's note goes on sounding at another pitch, legato */
/* MIDI out (h1_midi_out): the engine calls it from inside the render, the UI from the main loop */
extern void (*eng_midi_fn)(uint8_t status, uint8_t d1, uint8_t d2);
/* the loop, saved apart from the state (h1_loop): main loop */
const uint8_t *eng_loop_blob(uint32_t *size);    /* the loop as saved, in place (h1_loop) */
int eng_loop_load(const uint8_t *b, uint32_t n);
int eng_song_part(void);                          /* the part playing now, 0.. (SONG) */
uint32_t eng_loop_gen(void);                     /* changes whenever what is recorded in the loop changes */
int eng_loop_taking(void);                       /* 1: a take is going into the loop (it is changing) */
int eng_loop_quiet(void);                        /* 1: nothing is recording or playing (the loop may be written) */
int eng_layer_count(void);                       /* main loop: layers the recorded notes are on (LAYERS) */
int eng_layer_rec(void);                         /* main loop: the layer a take is going into, 0: none */
int eng_loop_used(void);                         /* main loop: the loop's events (a note is two), of NLEV */
uint32_t eng_loop_full(void);                    /* main loop: moves each time a full loop turns a note away */
void eng_render(int32_t *lr, uint32_t n);
void eng_stems(int16_t *(*get)(uint32_t off, uint32_t *run), uint32_t stride);
void eng_layer_act(f32 *act);                    /* NLAYER + 1 of them: the last is what is played live */
void eng_snapshot(Vis *vis);                     /* main loop: copy what the picture needs */
uint32_t eng_sounding_lo(void);                  /* notes sounding, as key bits for the LEDs */
int eng_seq_leds(uint32_t *out, int page_open, int blink);   /* the pattern on the white keys; 0: not showing */
uint32_t eng_voices(void);
void eng_mout3(uint8_t status, uint8_t d1, uint8_t d2);   /* MIDI out, on MIDI's CHAN */
int eng_silent(void);
f32 eng_beat(void);                              /* main loop: where in the beat the sound is, 0..1 */
int eng_take_late(void);                         /* once: it closed after the line, and left out the chord just struck */
int eng_take_ends(void);                         /* main loop: the take closes at the next bar line */
f32 eng_bar(void);                               /* main loop: beats into the sequencer's bar, -1 while it is stopped */
void eng_load(int pct);
int eng_vcap(void);                              /* the CPU guard: what may sound, in the dearest voices, 3..8 */
int eng_cost(int part);                          /* a voice of it, in quarters of the dearest */
extern volatile f32 eng_bend, eng_wheel;         /* MIDI in: the pitch bend in semitones, the mod wheel 0..1 */
void eng_two_cores(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void));
void eng_clock_in(uint8_t status, uint32_t t);   /* main loop: a clock, start, continue or stop, and when it came */
void eng_clock_source(uint32_t (*now)(void), uint32_t hz);
void eng_clock_out(void (*fn)(uint8_t status, uint8_t d1, uint8_t d2, uint32_t frame));
void eng_clock_pos(uint32_t sixteenths);
f32 eng_clock_since(uint32_t *mark);
int eng_seq_has(int inst);                       /* main loop: something recorded was played on this instrument */
int eng_last_layer(int inst);
extern Voice voices[NVOICE];
extern int16_t ks_line[NSTRING][2][KS_LEN];
extern uint32_t eng_rng;

/* chords.c: CHORDS (hold ARP), main loop */
void chords_init(void);
int chords_kept(void);                           /* another instrument is about to be in hand: 1, BAND's progression goes on */
int chords_running(void);                        /* a progression plays by itself */
int chords_hold(int home);                       /* ARP held: CHORDS on or off, or BAND's river; 0 BAND, 1 done, 2 a kit has none */
int chords_play(int idle, int stops);            /* PLAY: 1, that was all it had to do (idle: 1 nothing goes, 2 nor is anything there to
                                                  * play; stops: what goes stops now, and the next PLAY brings it back) */
void chords_forget(void);                        /* no, it does not */
void ui_say(const char *s);                      /* a word at the bottom of the screen */
void chords_taken(void);                         /* the loop has just closed on what it plays */
uint8_t *chords_strum(void);                     /* STRUM, where the ARP page has it in GATE's place; else 0 */
int ui_told(void);                               /* a word is up at the bottom of the screen */
int chords_row(void);                            /* a progression's chords along the bottom, four bars of it; 0: there is none */
int chords_toggle(void);
int chords_on(void);
int chords_live(void);                           /* on, and the instrument in hand is not a drum kit */
int chords_view(void);                           /* and the river is what the home screen shows */
void chords_flip(void);                          /* the river, or the instrument's own picture */
void chords_key(int key, int down, int vel);
void chords_move(void);                          /* the octave changed: the chord held goes with it */
void chords_stop(void);
void chords_pack(void);                          /* COLOR, SPREAD, PROG and SET, and STRUM, into the state */
void chords_reset(void);                         /* and back to how they came */
void chords_loaded(void);                        /* another state is in place of the last */
const char *chords_knob(int i, int *v, int *max, const char **text);   /* text: 0, the number says it */
void chords_beat(f32 beat);
void chords_turn(int i, int v);
uint32_t chords_leds(int lit);
void chords_ink(uint8_t rgb[3]);
void chords_frame(uint32_t ms);
void chords_draw(f32 dt, f32 dim, int still);
#define H1_SCRATCH_N 1681                        /* one frame's working numbers (inst_lava.c) */
extern f32 h1_scratch[H1_SCRATCH_N];

void chords_name(int cue, f32 x, f32 y, f32 size, f32 w);         /* a chord's name, x its middle, no wider than w */

/* band.c: BAND, the instrument (I_BAND in insts[]): a key plays a chord (CHORDS' own keys, always on there), and the drums
 * and a bass come along on two record players. A chord is told to them as a cue, in six bits: chords.c makes it, a
 * recorded note carries it (LEv.on), and notes that come without one are listened to. */
int band_playing(int deck);                      /* 0 the drums' record, 1 the bass's: it is turning (at 0 it is off) */
f32 band_trim(int inst);
int band_fresh(void);                            /* it has only just started, on no bar yet */
int band_root(void);                             /* the pitch class its bass takes for the root, or -1 */
int band_inst(int knob);                         /* the instrument KEYS has at 0..100 */
int band_keys(int lay);                          /* the instrument its chords are played on: KEYS, or its layer's */
int sound_inst(void);                            /* whose ENV, LFO and FX the pages turn: the instrument in hand, or BAND's KEYS */
extern int page_own;                             /* (but BAND's own, while a state is read) */
void band_init(void);
/* the engine's: */
int band_running(void);
f32 band_bar(void);                              /* ticks into the bar */
void band_start(void);
void band_stop(void);
int band_lay(void);                              /* the layer its chord came from, 0: played */
#define CUE(pc, fifth, third) (1u + (uint32_t)(pc) % 12u + 12u * ((fifth) == 6 ? 0u : (fifth) == 8 ? 1u : (third) ? (uint32_t)(third) - 1u : 4u))   /* 1..60. third: 3, 4, or 0 for none */
void band_chord(int cue, int lay, f32 ticks);    /* cue 0: whatever is heard on it by then */
void band_tick(f32 dticks, f32 where);
#define SEQ_PROG 5                               /* and of a chord it plays by itself, another instrument in hand */
#define SEQ_BAND 4                               /* Voice.seq of what it plays (1 the loop's, 2 the 808's, 3 a pattern's) */
void eng_band_on(int part, int note, int vel, f32 gain);
void eng_band_off(int part, int note);
int eng_band_heard(int lay);                     /* the cue for the notes held on BAND now */
int eng_band_as(int lay, int *algo, f32 k[4], f32 *gain);        /* how it stands, in hand (0) or as a layer; 0: not heard */
void eng_post_band(int cue, int ms);
/* inst_mochi.c: a key of it, which BAND's chords are played on */
void mochi_note(Voice *v, const Blk *b);
void mochi_render(Voice *v, const Blk *b, f32 *out, int n);

/* ui.c: a word or a number into a line; the end of it is given */
char *put_s(char *d, const char *s);
char *put_i(char *d, int v);

/* scale helper shared by UI and engine */
int scale_snap(int note);

/* ui.c */
void ui_init(void);
void ui_frame(uint32_t now_ms);
int ui_page(void);
