/* h1 - the panel and the screen around the instruments: what every knob and button does, the
 * home overlays (the name flash, the knob strip, toasts) and the settings pages, which are one
 * layout for every page and every instrument: four columns, one per knob, left to right.
 *
 *   PRESETS    the instrument               ALGORITHM   its algorithm (8 each)
 *   KNOB 1-4   home: the instrument's four live modulations. A page: its four columns.
 *   SELECT     home: tempo (the step cursor while writing steps). A page: the next or previous page.
 *   FX SEL ENV LFO GLO ARP SEQ   open that page; again, or HOME, goes back
 *   SEQ held   swaps the sequencer between LOOP and STEP
 *   ARP held   CHORDS: a white key plays a chord, over the river (chords.c). HOME: the river, or the instrument's picture
 *   GLO held   the metronome: while recording, always, or off
 *              (a hold never does the tap as well: SEL, ENV, LFO, GLO, ARP, SEQ, HOME, SAVE, REC and EDIT tap on release)
 *   EDIT       pins the knob strip on the home screen (writing steps: a rest)
 *   EDIT held  with SELECT or MASTER: the volume of the instrument in hand, beside MASTER alone, which
 *              is everything's. Either one shows as a ring in the middle of the screen, GLOBAL or
 *              INSTRUMENT. After MASTER has been the instrument's, everything's volume stays where it
 *              was until the knob is turned back through it.
 *              With the first key: tap tempo, the tempo the toast while EDIT is held, on the beat.
 *   SAVE       saves now (everything saves by itself too, once nothing sounds)
 *   SAVE SEL   held, the slots: with a white key, store everything there (the loop, its song and every setting;
 *              stopped), or load it (an empty slot: everything as new). SAVE and REC with a key clear that slot.
 *   ENV held   resets the four knobs of the algorithm in hand; held on, this instrument (every
 *              algorithm's knobs and its pages); held four seconds, every instrument and the KEYS
 *              and GLOBAL pages (the sequencer and what it holds are left alone)
 *   HOME held  HUSH, and the battery on the white keys, filling in from the left (on USB power, a
 *              sweep with a tail, over and over), until HOME is let go; once at boot too. The last bar: BATTERY LOW, every five minutes
 *   PLAY REC   the sequencer. Loop: REC arms a take, or overdubs while it plays. Step: REC is
 *              step-write. REC held clears.
 *   OCT- OCT+  octave, three each way, keys held moving with it; both, back to the middle
 */
#include "internal.h"
#include "beat.h"

/* ---- pages ------------------------------------------------------------------------------ */
static const char *const O_ARPMODE[] = {"OFF", "UP", "DOWN", "UPDN", "RAND", "ORDER", "CHORD"};
static const char *const O_RATE[] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const O_SHAPE[] = {"SINE", "TRI", "RAMP", "SQR", "STEP", "DRIFT"};
static const char *const O_TARGET[] = {"PITCH", "K1", "K2", "K3", "K4", "LEVEL", "PAN"};
static const char *const O_LDIV[LFO_NDIV] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4.", "1/2T", "1/4",
                                             "1/8.", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const ParamDef P_LDIV = {"RATE", PK_INT, LFO_SYNC + LFO_NDIV - 1, LFO_SYNC, 0, 0};
static const ParamDef P_LKEY = {"RATE", PK_PCT, LFO_KEY + 100, LFO_KEY, 0, 0};
static const char *const O_TIME[] = {"", "1/32", "1/16", "1/8T", "1/8", "3/16", "1/4", "3/8", "1/2"};
static const char *const O_ROOT[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const O_SCALE[] = {"CHROM", "MAJOR", "MINOR", "PENTA", "MPENT", "BLUES", "DORIAN", "WHOLE"};
static const char *const O_ONOFF[] = {"OFF", "ON"};
static const char *const O_BARS[] = {"1", "2", "4", "8", "16", "32", "64", "128", "FREE"};
static const char *const O_QUANT[] = {"FREE", "1/16", "1/8", "1/4"};
static const char *const O_SEQMODE[] = {"LOOP", "STEP"};
static const char *const O_METER[] = {"4/4", "3/4", "5/4", "6/8", "7/8"};
static const char *const O_GRID[] = {"1/8", "1/16", "1/32", "1/4"};
static const char *const O_CLICK[] = {"CLICK REC", "CLICK ON", "CLICK OFF"};
static const char *const O_HOLD[] = {"OFF", "ON", "ARP"};
static const char *const O_CHAN[] = {"ALL", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static const char *const O_BEND[] = {"OFF", "2", "12"};
static const char *const O_ONOFF_R[] = {"ON", "OFF"};
static const char *const O_SCREEN[] = {"AUTO", "FAST", "SAFE"};
static const char *const O_LEDS[] = {"PLAYED", "SEQ", "SCALE"};
static const char *const O_CLOCK[] = {"OFF", "IN", "OUT"};
static const char *const O_MAXVOL[] = {"100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%"};
static const char *const O_KEYVEL[] = {"TOUCH", "127", "112", "96", "80", "64", "48", "32"};

/* in the order of the buttons that open them, reading the panel's two rows left to right */
const PageDef pages[NPAGE] = {
    {"HOME", {{0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}}},
    {"FX", {{"ECHO", PK_PCT, 100, 0, 0, 0}, {"TIME", PK_ENUM, 8, 1, 0, O_TIME},
            {"SPACE", PK_PCT, 100, 0, 0, 0}, {"TONE", PK_PCT, 100, 0, -50, 0}}},
    {"KEYS", {{"ROOT", PK_ENUM, 11, 0, 0, O_ROOT}, {"SCALE", PK_ENUM, 7, 0, 0, O_SCALE},
              {"GLIDE", PK_PCT, 100, 0, 0, 0}, {"HOLD", PK_ENUM, 2, 0, 0, O_HOLD}}},
    {"ENV", {{"ATTACK", PK_PCT, 100, 0, 0, 0}, {"DECAY", PK_PCT, 100, 0, 0, 0},
             {"SUSTAIN", PK_PCT, 100, 0, 0, 0}, {"RELEASE", PK_PCT, 100, 0, 0, 0}}},
    {"LFO", {{"SHAPE", PK_ENUM, 5, 0, 0, O_SHAPE}, {"RATE", PK_PCT, 100, 0, 0, 0},
             {"DEPTH", PK_PCT, 100, 0, 0, 0}, {"TO", PK_ENUM, 6, 0, 0, O_TARGET}}},
    {"GLOBAL", {{"TEMPO", PK_INT, 240, 40, 0, 0}, {"SWING", PK_PCT, 100, 0, 0, 0},
                {"TUNE", PK_PCT, 100, 0, -50, 0}, {"BRIGHT", PK_PCT, 100, 20, 0, 0}}},
    {"ARP", {{"MODE", PK_ENUM, 6, 0, 0, O_ARPMODE}, {"RATE", PK_ENUM, 5, 0, 0, O_RATE},
             {"RANGE", PK_INT, 4, 1, 0, 0}, {"GATE", PK_PCT, 100, 5, 0, 0}}},
    {"SEQ", {{"MODE", PK_ENUM, 1, 0, 0, O_SEQMODE}, {"BARS", PK_ENUM, BARS_FREE, 0, 0, O_BARS},
             {"METER", PK_ENUM, 4, 0, 0, O_METER}, {"SNAP", PK_ENUM, 3, 0, 0, O_QUANT}}},
    /* no buttons: SELECT turns on to them from SEQ (0.3.1). Every one is off, or as before, until set. */
    {"MIDI", {{"CHAN", PK_ENUM, 16, 0, 0, O_CHAN}, {"BEND", PK_ENUM, 2, 0, 0, O_BEND},
              {"WHEEL", PK_ENUM, 1, 0, 0, O_ONOFF}, {"PEDAL", PK_ENUM, 1, 0, 0, O_ONOFF}}},
    {"SETUP", {{"ANIM", PK_ENUM, 1, 0, 0, O_ONOFF_R}, {"EGGS", PK_ENUM, 1, 0, 0, O_ONOFF_R},
               {"SCREEN", PK_ENUM, 2, 0, 0, O_SCREEN}, {"LEDS", PK_ENUM, 2, 0, 0, O_LEDS}}},
    /* 0.4.0: FX for every instrument at once, a cap on the volume, the panel keys' velocity, a transpose */
    {"PLAY", {{"CLOCK", PK_ENUM, 2, 0, 0, O_CLOCK}, {"MAX VOL", PK_ENUM, 8, 0, 0, O_MAXVOL},
              {"KEY VEL", PK_ENUM, 7, 0, 0, O_KEYVEL}, {"TRANSP", PK_INT, 24, 0, -TRANS_MID, 0}}},
    /* FX pressed on its page: over the whole mix, everyone's */
    {"MASTER", {{"REVERB", PK_PCT, 100, 0, 0, 0}, {"SIZE", PK_PCT, 100, 0, 0, 0},
                {"DAMP", PK_PCT, 100, 0, 0, 0}, {"FILTER", PK_PCT, 100, 0, -50, 0}}},
};
static const ParamDef P_STRUM = {"STRUM", PK_PCT, 100, 0, 0, 0};
static const ParamDef P_GRID = {"GRID", PK_ENUM, 3, 0, 0, O_GRID};

/* where each page's button sits on the panel: column 0..5, row 0..1 */
static const uint8_t PAGE_AT[PG_BUTTONS][2] = {{0, 1}, {0, 0}, {1, 0}, {2, 0}, {3, 0}, {5, 0}, {2, 1}, {3, 1}};

SMALL const ParamDef *page_param(int pg, int i)
{
    if (pg == PG_ARP && i == 3 && chords_strum())
        return &P_STRUM;
    if (pg == PG_SEQ && i == 3 && st.seq[0] == SEQ_STEP)
        return &P_GRID;
    if (pg == PG_LFO && i == 1 && st.ip[sound_inst()].lfo[1] >= LFO_SYNC)
        return st.ip[sound_inst()].lfo[1] >= LFO_KEY ? &P_LKEY : &P_LDIV;
    return &pages[pg].p[i];
}

int page_own;
int sound_inst(void) { return st.inst == I_BAND && !page_own ? band_keys(0) : st.inst; }
SMALL uint8_t *page_value(int pg, int i)
{
    InstParams *ip = &st.ip[pg == PG_ARP ? st.inst : sound_inst()];
    switch (pg) {
    case PG_ARP: return i == 3 && chords_strum() ? chords_strum() : &ip->arp[i];
    case PG_LFO: return &ip->lfo[i];
    case PG_ENV: return &ip->env[i];
    case PG_FX: return i == 1 ? &st.seq[7] : &ip->fx[i];
    case PG_KEYS: return &st.keys[i];
    case PG_GLO: return &st.glo[i];
    case PG_SEQ: return &st.seq[i == 3 && st.seq[0] == SEQ_STEP ? 4 : i];
    case PG_MIDI: return &opt[i];
    case PG_SETUP: return &opt[4 + i];
    case PG_PLAY: return &opt[8 + i];
    case PG_MASTER: return &mfx[i];
    default: return &KNOBS_NOW(st.inst)[i];
    }
}

/* ---- state ------------------------------------------------------------------------------ */
static int page = PG_HOME;
static uint32_t now, last_ms, frame_n;
static f32 tsec;
static Vis vis;
static f32 vk[4], vkv[4];
static uint32_t vrng = 0x9E3779B9u;

static f32 soft_pulse(f32 hz)                    /* 0..1, a rounded square */
{
    return smooth01(1.6f * (0.5f + 0.5f * cos_turns(tsec * hz)) - 0.3f);
}
static f32 slot_pulse(void) { return soft_pulse(1.0f); }   /* the slot last loaded, the soloed layer */
static f32 beat_pulse(void)                      /* soft_pulse's shape, brightest on the beat */
{
    return smooth01(1.6f * (0.5f + 0.5f * cos_turns(vis.beat)) - 0.3f);
}

static f32 name_t = 0.0f;                        /* seconds since the instrument came up */
static f32 page_t = 9.0f;                        /* seconds since the page opened */
static f32 knob_touch[4] = {9.0f, 9.0f, 9.0f, 9.0f};
static int active_col = 0;
static f32 col_v[4], col_vv[4];                  /* the gauges, eased */
static char toast_s[24];
static uint32_t loop_full_was;
static int batt = -1, batt_low, batt_shown, batt_boot;      /* plat_battery's 0..3 bars, 4 USB power, -1 not read yet */
static uint32_t batt_from, batt_low_ms;
#define BATT_STEP 15u                            /* ms a key, filling in */
#define BATT_SWEEP 35u                           /* ms a key, USB power's sweep */
#define BATT_TAIL 5
#define BATT_SHOW 2000u
static f32 toast_t = 9.0f;
static f32 vol_t = 9.0f;                         /* seconds since MASTER last moved */
static int vol_seen = -1;
/* MASTER is a knob with end stops: it says where it stands and nothing else. Turned with EDIT held it
 * sets the volume of the instrument in hand, and then it no longer stands where the volume of
 * everything was left. So that volume is held (0..1000 here, -1 while it follows the knob) until the
 * knob, turned without EDIT, comes back through it and picks it up again. */
static int glob_held = -1;
static int master_raw = -1;                      /* the knob at the last reading */
static int edit_at = -1;                         /* the knob when EDIT went down: everything stays there while EDIT is
                                                  * held, so a turn too small to count yet does not move it (#38) */
/* The volume ring: MASTER's (GLOBAL) or that of the instrument in hand (INSTRUMENT), whichever moved last. */
enum { RING_GLOBAL = 1, RING_INST };
static int ring_kind;
uint32_t eggs_out;
static f32 ring_t = 9.0f, ring_x, ring_v;        /* seconds since it was last touched, and where it shows */
static f32 ring_up = 9.0f;                       /* seconds since it came up */
#define RING_STAYS 0.9f                          /* seconds it stays after the last touch, then 0.4 s to go */
static int toast_pips = -1;
static f32 strip_t = 9.0f;                       /* since a take over the loop ended: the strip says where it went */
static int take_was;
static uint32_t clear_all_ms;                    /* REC held three seconds: when it asked to be pressed again */
static int clear_all;

static SeqInfo seq;                              /* the sequencer, as of this frame */
static int seq_write_was, tie_was;
static int layer_rec_was, layers_n;              /* a take going into a layer, and how many layers there are */
static uint32_t enc_ms[H1_NENC];
static uint8_t key_note[H1_NKEYS];
static uint8_t key_down[H1_NKEYS];
static uint8_t key_vel[H1_NKEYS];
static uint32_t btn_held;
static uint32_t btn_ms[H1_NBTN];
static uint8_t btn_fired[H1_NBTN];

static uint16_t pal[256];
static uint8_t pal_key[5];
static uint32_t prev_w[FB_W * FB_H / 4] H1_POOL;   /* what the panel shows now; words, as the framebuffer is */
#define prev_fb ((uint8_t *)prev_w)
static int force_full = 1;
#define RQ_MAX 512
static uint8_t rq[RQ_MAX][4];                    /* what is queued for the panel: x, y, w, h (h1_present_begin) */
static int rq_n, rq_i;
static uint32_t rq_bytes;
static int dirty, save_asked;                    /* save_asked: SAVE tapped, saved even while a tail rings */
static uint32_t dirty_ms;

int ui_page(void) { return page; }

SMALL static void mark_dirty(void)
{
    dirty = 1;
    dirty_ms = now;
}

/* ---- little text helpers ---------------------------------------------------------------- */
SMALL char *put_s(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
SMALL char *put_i(char *d, int v)
{
    char b[8];
    int n = 0;
    if (v < 0) {
        *d++ = '-';
        v = -v;
    }
    do {
        b[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 7);
    while (n)
        *d++ = b[--n];
    *d = 0;
    return d;
}

SMALL static void toast(const char *a, int num, int has_num, const char *b, int pips)
{
    char *d = toast_s;
    if (a) d = put_s(d, a);
    if (has_num) d = put_i(d, num);
    if (b) put_s(d, b);
    toast_t = 0.0f;
    toast_pips = pips;
}

/* text no wider than max_w, no taller than size */
SMALL static void fit_text(f32 cx, f32 y, const char *s, f32 size, f32 max_w, f32 a)
{
    f32 w = g_text_w(s, size);
    if (w > max_w) {
        f32 ns = size * max_w / w;
        y += (size - ns) * 0.5f;
        size = ns;
    }
    g_text(cx, y, s, size, maxf(1.3f, size * 0.13f), a, 1);
}

/* BARS turns with FREE below 1, where it is kept past 128, and GRID with 1/4 before 1/8, kept after 1/32 */
#define IS_GRID(pg, i) ((pg) == PG_SEQ && (i) == 3 && st.seq[0] == SEQ_STEP)
SMALL static int param_pos(int pg, int i)
{
    int v = *page_value(pg, i);
    return pg == PG_SEQ && i == 1 ? (v + 1) % (BARS_FREE + 1) : IS_GRID(pg, i) ? (v + 1) & 3 : v;
}

SMALL static int pos_value(int pg, int i, int pos)
{
    return pg == PG_SEQ && i == 1 ? (pos + BARS_FREE) % (BARS_FREE + 1) : IS_GRID(pg, i) ? (pos + 3) & 3 : pos;
}

SMALL static APART void value_text(int pg, int i, char *out)
{
    const ParamDef *p = page_param(pg, i);
    int v = *page_value(pg, i);
    if (pg == PG_SEQ && i == 3 && v == 3 && seq_bar_ticks() % 96)
        v = IS_GRID(pg, i) ? 0 : 2;              /* (7/8: 1/4 is 1/8) */
    if (pg == PG_SEQ && i == 1 && st.seq[0] == SEQ_STEP) {
        SeqInfo si;                              /* a pattern holds 64 steps: long bars of small steps get fewer bars */
        eng_seq_info(&si);
        put_i(out, si.bars);
        return;
    }
    if (pg == PG_MASTER && i == MFX_SIZE && !v) {
        put_s(out, "AUTO");
        return;
    }
    if (pg == PG_LFO && i == 1 && v >= (int)LFO_KEY) {
        put_i(out, v - (int)LFO_KEY);
        return;
    }
    if (pg == PG_LFO && i == 1 && v >= (int)LFO_SYNC) {
        put_s(out, O_LDIV[imin(v - (int)LFO_SYNC, LFO_NDIV - 1)]);
        return;
    }
    if (p->kind == PK_ENUM) {
        if (pg == PG_LFO && i == 3 && v >= 1 && v <= 4)
            put_s(out, insts[st.inst]->knob[v - 1]);
        else
            put_s(out, p->opts[v <= p->max ? v : 0]);
    } else {
        int shown = v + p->show_off;
        char *d = out;
        if (p->show_off < 0 && shown > 0)
            *d++ = '+';
        put_i(d, shown);
    }
}

/* ---- input ------------------------------------------------------------------------------ */
SMALL static int accel(int enc, int d)
{
    uint32_t gap = now - enc_ms[enc];
    int m = 1, ad = d < 0 ? -d : d;
    /* a slow click is one unit, for fine work; a spin covers the whole range in about a turn */
    if (gap < 22u) m = 6;
    else if (ad >= 3 || gap < 45u) m = 4;
    else if (ad == 2 || gap < 90u) m = 2;
    enc_ms[enc] = now;
    return d * m;
}

/* PRESETS goes through them with MOCHI first. insts[]'s own order never changes: it is in every saved state, loop and slot */
static int inst_turn(int i) { return i == I_FIRST ? 0 : i < I_FIRST ? i + 1 : i; }        /* an instrument's place on PRESETS */
static int inst_at(int n) { return n == 0 ? I_FIRST : n <= I_FIRST ? n - 1 : n; }          /* and the one at a place */
SMALL static APART void set_instrument(int i)
{
    int hint = seq.mode == SEQ_LOOP && (seq.loop_state == LOOP_PLAY || seq.loop_state == LOOP_IDLE);
    if (i == st.inst)
        chords_stop();
    else if (chords_kept())
        i |= 128;
    eng_post(EV_INST, i);
    i &= 127;
    st.inst = (uint8_t)i;
    name_t = 0.0f;
    page = PG_HOME;
    vis.fresh = 1;
    vis.enter = 0.0f;
    vis.algo = vis.algo_prev = st.ip[i].algo;
    vis.algo_t = 1.0f;
    toast_t = 9.0f;
    if (ring_kind == RING_INST)
        ring_t = 9.0f;                           /* (that was the last instrument's volume: the name first) */
    /* a loop is there: say how to play this instrument over it (under the name, where the toasts go) */
    if (hint)
        toast(st.seq[6] ? "REC: NEW LAYER" : "SEQ + REC: LAYERS", 0, 0, 0, -1);
    mark_dirty();
}

static int band_view(void) { return page == PG_HOME && st.inst == I_BAND && !chords_view(); }

SMALL static APART void open_page(int pg)
{
    int i;
    if (page == PG_MASTER && pg == PG_FX)        /* FX: its page, MASTER FX, home */
        pg = PG_HOME;
    else if (page == pg)
        pg = pg == PG_FX ? PG_MASTER : PG_HOME;
    page = pg;
    page_t = 0.0f;
    if (pg != PG_HOME)
        for (i = 0; i < 4; i++) {
            const ParamDef *p = page_param(pg, i);
            col_v[i] = p->max > p->min ? (f32)(param_pos(pg, i) - p->min) / (f32)(p->max - p->min) : 0.0f;
            col_vv[i] = 0.0f;
        }
}

SMALL static APART void set_seq_mode(int m)
{
    if (m == st.seq[0])
        return;
    {                                            /* BARS is each one's own. In this order: the pattern plays on, and its */
        volatile uint8_t *sq = st.seq, *other = &lay_place.bars;   /* length is read from one or the other meanwhile */
        uint8_t mine = sq[1], its = *other ? (uint8_t)(*other - 1) : mine;
        if (m == SEQ_LOOP) {
            *other = (uint8_t)(mine + 1);
            sq[0] = (uint8_t)m;
            sq[1] = its;
        } else {
            sq[1] = its;
            sq[0] = (uint8_t)m;
            *other = (uint8_t)(mine + 1);
        }
    }
    eng_post(EV_SEQ_MODE, 0);
    if (page == PG_SEQ) {                        /* the last column is a different setting now */
        const ParamDef *p = page_param(PG_SEQ, 3);
        col_v[0] = (f32)m;
        col_v[3] = (f32)(param_pos(PG_SEQ, 3) - p->min) / (f32)(p->max - p->min);
    }
    mark_dirty();
}

/* ---- the layer view (0.3.1, #55 #63): PLAY held with LAYERS on ---------------------------------
 * The sixteen white keys are the sixteen layers. A tap mutes or unmutes one; tapped twice, it is the
 * only one heard (solo), and again, all are. Held, it is the one the knobs are on, and nothing else happens however long:
 * with SELECT or KNOB 1 turned, its volume, with KNOB 2 its place left
 * to right; with no key held the knobs are those of what is played live. Held with REC, it is cleared. While the sequencer runs, PLAY stops it only on a quick tap with nothing else touched.
 * Held long with nothing touched, the view stays when PLAY is let go (pinned), so the device can be held
 * in both hands: a tap of PLAY still stops and starts, a long hold again closes it, any other button too. */
static const uint8_t WHITE_KEY[NLAYER] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
#define LV_TAP_MS 400u                           /* held longer than this it was no tap */
#define LV_TWICE_MS 350u                         /* a second tap this soon after the first */
#define LV_PIN_MS 600u
static int lv_play, lv_pin, lv_used, lv_defer, lv_key = -1, lv_key_fired;
static uint32_t lv_key_ms, lv_tap_ms;
static int lv_tap = -1, lv_twice;                /* the layer last tapped, and this is its second tap */
enum { LV_MIX, LV_TRACKS, LV_MOVES };
static int lv_tracks;                            /* SELECT: the mixer, TRACKS, where each layer is in the loop, or MOVES,
                                                  * one layer's recorded knobs */
static int mvs_lay, mvs_pick, mvs_ask;           /* MOVES: its layer, the lane picked or last turned (NMV: all), and EDIT has asked */
static int mvs_was;                              /* where that one stood before it was turned, */
static uint32_t mvs_ms;                          /* and when it last was (0: not) */
#define MVS_WAS_MS 1500u
static uint32_t lv_steps;                        /* the layers that are the pattern's */

static int mix_lay(void)                         /* the channel the knobs are on: a layer, or -1 what is played live (the
                                                  * take being made is that too). On MOVES the one last tapped, or
                                                  * else the first with movement, or the first there is */
{
    if (lv_tracks == LV_MOVES) {
        int i, k = -1;
        if (st.layer[mvs_lay].part)
            return mvs_lay;
        for (i = NLAYER - 1; i >= 0; i--)
            if (st.layer[i].part && (k < 0 || eng_moves(i + 1) || !eng_moves(k + 1)))
                k = i;
        return k;
    }
    return lv_key >= 0 && !(st.layer[lv_key].part && st.layer[lv_key].open) ? lv_key : -1;
}

static int layview_on(void) { return lv_play && (lv_pin || lv_used || now - btn_ms[H1_BTN_PLAY] > 250u); }

/* a take is going on: what a knob does goes in it (MOVES) */
static int taking(void) { return st.seq[6] && (seq.loop_state == LOOP_REC || seq.loop_state == LOOP_DUB); }
static void knob_taken(int i, int was)
{
    if (taking() && KNOBS_NOW(st.inst)[i] != was)
        eng_post_turn(0, i, KNOBS_NOW(st.inst)[i], was);
}
/* a layer's level: as it is set, or as heard, its movement over that */
static int lay_vol(int k, int heard)
{
    int v = 100 - imin(st.layer[k].rsv[0], 100), m = mv_now[k][MV_VOL];
    return heard && m ? (v * (m - 1) + 50) / 100 : v;
}

SMALL static int seq_running(void)
{
    if (beat_on() || band_running())
        return 1;
    if (seq.playing)
        return 1;
    return seq.loop_state == LOOP_PLAY || seq.loop_state == LOOP_DUB || seq.loop_state == LOOP_REC;
}

static uint32_t lay_heard(void)                  /* bit k: layer k + 1 is there and heard */
{
    uint32_t solo = 0, mute = 0, have = 0;
    int i;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part) {
            have |= 1u << i;
            if (st.layer[i].rsv[1] & LAY_SOLO) solo |= 1u << i;
            if (st.layer[i].rsv[1] & LAY_MUTE) mute |= 1u << i;
        }
    if (songp.on && songp.n && !solo)            /* SONG: the part playing says (as the engine has it) */
        mute = songp.known & ~songp.mask[eng_song_part()];
    return solo ? solo : have & ~mute;
}

/* level 2: lit, 1: mid, 0: dim */
SMALL static uint32_t layview_keys(int level)
{
    uint32_t have = 0, solo = 0, busy = 0, heard = lay_heard(), at[3], m = 0;
    f32 a = slot_pulse(), act[NLAYER + 1];
    int i;
    if (lv_tracks == LV_MOVES) {                 /* the one shown, those with movement, the others */
        for (i = 0; i < NLAYER; i++)
            if (st.layer[i].part && level == (i == mix_lay() ? 2 : eng_moves(i + 1) ? 1 : 0))
                m |= 1u << WHITE_KEY[i];
        return m;
    }
    eng_layer_act(act);
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part) {
            have |= 1u << i;
            if (st.layer[i].rsv[1] & LAY_SOLO) solo |= 1u << i;
            if (act[i] > 0.25f) busy |= 1u << i;
        }
    at[2] = heard & busy;
    at[1] = heard & ~busy & ~solo;
    at[0] = have & ~heard;
    at[a > 0.7f ? 2 : a > 0.25f ? 1 : 0] |= solo & ~busy;
    for (i = 0; i < NLAYER; i++)
        if (at[level] >> i & 1u)
            m |= 1u << WHITE_KEY[i];
    return m;
}

SMALL static APART void lv_toast(int k, const char *what)
{
    toast("LAYER ", k + 1, 1, what, -1);
}

SMALL static APART void lv_key_up(int k)
{
    Layer *l = &st.layer[k];
    if (!l->part) {
        lv_toast(k, " EMPTY");
        return;
    }
    l->rsv[1] ^= LAY_MUTE;                       /* (at once: a second tap takes it back) */
    if (lv_twice) {
        int i, on = !(l->rsv[1] & LAY_SOLO);
        for (i = 0; i < NLAYER; i++)             /* one at a time */
            st.layer[i].rsv[1] &= ~LAY_SOLO;
        if (on)
            l->rsv[1] = (uint8_t)((l->rsv[1] | LAY_SOLO) & ~LAY_MUTE);
        lv_toast(k, on ? " SOLO" : " SOLO OFF");
    } else
        lv_toast(k, l->rsv[1] & LAY_MUTE ? " MUTED" : " ON");
    lv_tap = lv_twice ? -1 : k;
    lv_tap_ms = now;
    mark_dirty();
}

/* SONG (0.4.0), with PLAY held and no layer key: OCT+ makes a part of the layers heard now, OCT- takes the
 * last part off, EDIT turns the song on and off */
SMALL static APART int song_button(int btn)
{
    uint32_t have = 0;
    int i;
    if (btn != H1_BTN_OCTUP && btn != H1_BTN_OCTDN && btn != H1_BTN_EDIT)
        return 0;
    lv_used = 1;
    btn_fired[btn] = 3;
    for (i = 0; i < NLAYER; i++)
        if (st.layer[i].part)
            have |= 1u << i;
    if (btn == H1_BTN_OCTUP) {
        if (!have)
            toast("NO LAYERS", 0, 0, 0, -1);
        else if (songp.n >= NSONG)
            toast("SONG FULL", 0, 0, 0, -1);
        else {
            songp.mask[songp.n] = (uint16_t)lay_heard();
            songp.known |= (uint16_t)have;
            songp.n++;
            toast("PART ", songp.n, 1, " ADDED", -1);
        }
    } else if (btn == H1_BTN_OCTDN) {
        if (!songp.n)
            toast("NO PARTS", 0, 0, 0, -1);
        else {
            songp.n--;
            toast("PART ", songp.n + 1, 1, " REMOVED", -1);
            if (!songp.n)
                songp.on = 0;
        }
    } else if (!songp.n)
        toast("NO PARTS: OCT+ ADDS", 0, 0, 0, -1);
    else {
        songp.on ^= 1;
        if (songp.on)
            toast("SONG ON: ", songp.n, 1, " PARTS", -1);
        else
            toast("SONG OFF", 0, 0, 0, -1);
    }
    return 1;
}

/* a button pressed while PLAY is held: REC on a layer key clears that layer */
static int mvs_edit(void);
SMALL static APART int layview_button(int btn)
{
    if (lv_play && lv_tracks == LV_MOVES && btn == H1_BTN_EDIT)
        return mvs_edit();
    mvs_ask = 0;
    if (lv_play && lv_key < 0)
        return song_button(btn);
    if (!lv_play || btn != H1_BTN_REC || lv_key < 0)
        return 0;
    lv_used = lv_key_fired = 1;
    btn_fired[btn] = 3;
    if (st.layer[lv_key].part) {
        eng_post(EV_CLEAR_LAY, lv_key + 1);
        lv_toast(lv_key, " CLEARED");
        mark_dirty();
    } else
        lv_toast(lv_key, " EMPTY");
    return 1;
}

/* ---- slots: SAVE + a white key stores the loop, its song and the state there, SEL + one loads (h1_slots) ---- */
static uint32_t (*slot_used)(void);
static const void *(*slot_get)(int slot, uint32_t *size, int load);
static int (*slot_put)(int slot, const void *loop, uint32_t n, const void *song, uint32_t sn, const void *state,
                       uint32_t stn);
static int (*slot_clear)(int slot);
static int slot_down = -1;
static int slot_cur = -1;                        /* the slot last loaded or stored */
static int slot_fresh;                           /* slot_lay read since SAVE or SEL went down */
static uint16_t slot_lay[H1_NSLOT], slot_mute[H1_NSLOT];
static uint32_t slot_loaded;                     /* eng_loaded as the UI last took a load in hand */
#define SLOT_HOLD_MS 400u
SMALL void h1_slots(uint32_t (*used)(void), const void *(*get)(int slot, uint32_t *size, int load),
              int (*put)(int slot, const void *loop, uint32_t n, const void *song, uint32_t sn, const void *state,
                         uint32_t stn),
              int (*clear)(int slot))
{
    slot_used = used;
    slot_get = get;
    slot_put = put;
    slot_clear = clear;
}
static int slot_hand(void) { return slot_used && (btn_held & (1u << H1_BTN_SAVE | 1u << H1_BTN_SEL)) && !lv_play; }
static int slot_btn(void) { return btn_held >> H1_BTN_SAVE & 1u ? H1_BTN_SAVE : H1_BTN_SEL; }
static int slot_view(void) { return slot_hand() && btn_fired[slot_btn()]; }
static int slot_clearing(void) { return slot_btn() == H1_BTN_SAVE && (btn_held >> H1_BTN_REC & 1u); }
static int slot_stopped(void) { return !chords_running() && !beat_on() && !band_running() && !seq.playing && seq.loop_state < LOOP_REC; }
SMALL static void slot_read(int i)
{
    uint32_t n = 0;
    const void *p = slot_used() >> i & 1u ? slot_get(i, &n, 0) : 0;
    slot_lay[i] = p ? h1_song_layers(p, n, &slot_mute[i]) : 0;
}
static uint32_t slot_keys(uint32_t of)           /* slots (bit i) as their white keys */
{
    uint32_t m = 0;
    int i;
    for (i = 0; i < H1_NSLOT; i++)
        if (of >> i & 1u)
            m |= 1u << WHITE_KEY[i];
    return m;
}

/* a key while SAVE or SEL is held: 1 when it was taken (a white key one of the slots, the rest kept quiet) */
SMALL static APART int slot_key(int key, int down)
{
    int k, save = slot_btn() == H1_BTN_SAVE;
    if (!slot_hand())
        return 0;
    for (k = 0; k < H1_NSLOT && WHITE_KEY[k] != key; k++)
        ;
    if (!down) {
        if (k == slot_down)
            slot_down = -1;
        return 1;
    }
    if (k == H1_NSLOT)
        return 1;
    slot_down = k;
    btn_fired[slot_btn()] = 3;
    if (slot_clearing()) {
        btn_fired[H1_BTN_REC] = 3;
        if (!(slot_used() >> k & 1u))
            toast("SLOT ", k + 1, 1, " EMPTY", -1);
        else if (!slot_stopped())
            toast("STOP TO CLEAR", 0, 0, 0, -1);
        else {
            toast(slot_clear(k) ? "CLEAR FAILED " : "CLEARED ", k + 1, 1, 0, -1);
            if (k == slot_cur)
                slot_cur = -1;
            slot_read(k);
        }
    } else if (save) {
        uint32_t n, sn, stn;
        const void *lp, *sp, *tp;
        if (!slot_stopped()) {
            toast("STOP TO SAVE", 0, 0, 0, -1);
            return 1;
        }
        lp = h1_loop(&n);
        sp = h1_song(&sn);
        tp = h1_state(&stn);
        if (slot_put(k, lp, n, sp, sn, tp, stn))
            toast("SAVE FAILED ", k + 1, 1, 0, -1);
        else {
            toast("SAVED ", k + 1, 1, 0, -1);
            slot_cur = k;
        }
        slot_read(k);
    } else {
        uint32_t n = 0;
        int had = slot_used() >> k & 1u;
        const void *p = had ? slot_get(k, &n, 1) : 0;
        if (had && !p) {
            toast("LOAD FAILED ", k + 1, 1, 0, -1);
            return 1;
        }
        eng_load_p = p;
        eng_load_n = n;
        eng_post(EV_LOAD, 0);
        toast(p ? "LOADED " : "INIT ", k + 1, 1, 0, -1);
        slot_cur = k;
    }
    return 1;
}

/* every frame: once the engine has taken a slot (its state in st), the picture follows it, and the state is saved */
SMALL static void slot_took(void)
{
    if (eng_loaded == slot_loaded)
        return;
    slot_loaded = eng_loaded;
    page = PG_HOME;
    vis.fresh = 1;
    vis.enter = 0.0f;
    vis.algo = vis.algo_prev = st.ip[st.inst].algo;
    vis.algo_t = 1.0f;
    chords_loaded();
    mark_dirty();
}

/* the view while SAVE or SEL is held: a card for each slot, two rows of four, the white keys' order */
SMALL static APART void draw_slotview(void)
{
    uint32_t u = slot_used();
    int i, j, d, n, save = slot_btn() == H1_BTN_SAVE, clr = slot_clearing();
    char b[4];
    g_mode(G_PAINT);
    g_rect(4.0f, 30.0f, 232.0f, 166.0f, 0.0f);
    g_mode(G_MAX);
    g_text(120.0f, 34.0f, clr ? "CLEAR" : save ? "SAVE" : "LOAD", 12.0f, 1.6f, 1.0f, 1);
    for (i = 0; i < H1_NSLOT; i++) {
        f32 x = 10.0f + (f32)(i & 3) * 56.0f, y = 64.0f + (f32)(i >> 2) * 54.0f;
        int on = (int)(u >> i & 1u);
        f32 a = on ? 1.0f : 0.25f;
        g_line(x, y, x + 50.0f, y, i == slot_down ? 3.0f : 1.4f, a);
        put_i(b, i + 1);
        g_text(x + 25.0f, y + 10.0f, b, 18.0f, 2.0f, i == slot_cur ? 0.3f + 0.7f * slot_pulse() : a, 1);
        if (!on) {
            g_text(x + 25.0f, y + 33.0f, "EMPTY", 8.0f, 1.2f, a, 1);
            continue;
        }
        for (j = 0, n = 0; j < 16; j++)
            n += (int)(slot_lay[i] >> j & 1u);
        for (j = 0, d = 0; j < 16; j++)          /* a dot a layer, eight a row, the muted ones dim */
            if (slot_lay[i] >> j & 1u) {
                int row = d >> 3, in_row = row ? n - 8 : (n < 8 ? n : 8);
                g_disc(x + 25.0f + ((f32)(d & 7) - 0.5f * (f32)(in_row - 1)) * 6.0f, y + 37.0f + (f32)row * 7.0f,
                       2.2f, slot_mute[i] >> j & 1u ? 0.3f : 0.8f);
                d++;
            }
    }
    if ((save || clr) && !slot_stopped())
        g_text(120.0f, 176.0f, clr ? "STOP TO CLEAR" : "STOP TO SAVE", 9.0f, 1.2f, 0.7f, 1);
    else if (save && !clr)
        g_text(120.0f, 176.0f, "+ REC + KEY: EMPTY IT", 9.0f, 1.4f, 0.9f, 1);
}

/* ---- tap tempo: EDIT held, the first key. TEMPO from the second tap: the last four gaps' mean, a gap over two
 * seconds starting again. Timed on the port's clock (the frames' are 17 ms apart), else the frames'. ---- */
static int tempo_on;                             /* EDIT held: the tempo is the toast, flashing on the beat */
static uint32_t tap_clk, tap_ms;
static f32 tap_gap[4];
static int tap_n = -1;                           /* the gaps counted; -1: no tap yet this hold of EDIT */
static int tempo_hand(void) { return (btn_held >> H1_BTN_EDIT & 1u) && !lv_play; }
SMALL static APART void tap_tempo(void)
{
    f32 d = eng_clock_since(&tap_clk), sum = 0.0f;
    int i;
    if (d < 0.0f)
        d = (f32)(now - tap_ms) * 0.001f;
    tap_ms = now;
    btn_fired[H1_BTN_EDIT] = 1;
    if (opt[OPT_CLOCK] == CLOCK_IN)              /* (the outside clock has the tempo) */
        return;
    eng_post(EV_TAP, 0);
    if (tap_n < 0 || d > 2.0f || d <= 0.0f) {
        tap_n = 0;
        return;
    }
    for (i = 3; i > 0; i--)
        tap_gap[i] = tap_gap[i - 1];
    tap_gap[0] = d;
    tap_n = imin(tap_n + 1, 4);
    for (i = 0; i < tap_n; i++)
        sum += tap_gap[i];
    st.glo[0] = (uint8_t)iclamp((int)(60.0f * (f32)tap_n / sum + 0.5f), 40, 240);
    mark_dirty();
}

/* a key while PLAY is held: 1 when the layer view took it */
SMALL static APART int layview_key(int key, int down)
{
    int k;
    if (!lv_play)
        return 0;
    for (k = 0; k < NLAYER && WHITE_KEY[k] != key; k++)
        ;
    lv_used = 1;
    if (down) {
        if (k < NLAYER) {
            lv_key = k;
            lv_key_ms = now;
            lv_key_fired = 0;
            lv_twice = k == lv_tap && now - lv_tap_ms < LV_TWICE_MS;
            mvs_ask = 0;
            if (lv_tracks == LV_MOVES) {         /* (there a tap only shows it) */
                lv_key_fired = 1;
                if (st.layer[k].part) {
                    if (k != mvs_lay)
                        mvs_ms = 0;
                    mvs_lay = k;
                }
                else
                    lv_toast(k, " EMPTY");
            }
        }
    } else if (k < NLAYER && k == lv_key) {
        if (!lv_key_fired && now - lv_key_ms <= LV_TAP_MS)
            lv_key_up(k);
        lv_key = -1;
    }
    return 1;
}

SMALL static void layview_pin(void)
{
    if (!lv_play || lv_used || btn_fired[H1_BTN_PLAY] || now - btn_ms[H1_BTN_PLAY] < LV_PIN_MS)
        return;
    btn_fired[H1_BTN_PLAY] = 1;
    if (!lv_pin) {
        lv_pin = 1;
        return;
    }
    lv_pin = lv_play = 0;
    lv_used = 1;
    lv_key = -1;
}

SMALL static void mix_text(int pan, char *b)     /* "L 40", "C", "R 100" */
{
    int v = pan < 0 ? -pan : pan;
    if (!v)
        put_s(b, "C");
    else
        put_i(put_s(b, pan < 0 ? "L " : "R "), (v * 100 + PAN_MAX / 2) / PAN_MAX);
}
/* TRACKS: START, the bar a layer's take is at; NUDGE, sixteenths off it; PLAYS, how often it comes round: once a loop,
 * every so many bars (the loop halved, and again, while the take fits), or over and over */
static int trk_bars(void) { return imax(1, (int)(seq.lbars + 0.5f)); }
static int trk_len(int k) { return lv_steps >> k & 1u ? eng_step_len(k) : imax(1, imin(trk_bars(), (lay_len[k] + seq_bar_ticks() / 2) / seq_bar_ticks())); }
SMALL static int trk_every(int k, int i, int *n)  /* the i-th of its PLAYS (n: how many there are), and with i < 0 which it is on */
{
    int l = lv_steps >> k & 1u ? eng_step_span() : trk_bars(), len = trk_len(k), e = lay_place.l[k].every, c = 0, at = 0, b;
    if (e == 0 && len >= l)
        e = (int)LAY_ONCE;
    for (b = l; b > len; b = b & 1 ? 0 : b / 2) {
        int v = b == l ? (int)LAY_ONCE : b;
        if (i == c)
            return v;
        if (e == v)
            at = c;
        c++;
    }
    if (len < l) {
        if (i == c)
            return 0;
        if (e == 0 || e == len)
            at = c;
        c++;
    }
    *n = imax(1, c);
    return i < 0 ? at : (int)LAY_ONCE;
}
static int trk_can(void)                         /* a layer is held */
{
    int k = mix_lay();
    return k >= 0 && st.layer[k].part;
}
SMALL static APART const char *trk_knob(int i, int *v, int *max, const char **t)
{
    static char b[12];
    int k = mix_lay(), n = 1, e, step = k >= 0 && (lv_steps >> k & 1u);
    if (!trk_can() || (i > 2 && !eng_moves(k + 1)))
        return "";
    if (i > 2) {
        *v = !MOVES_OFF(k);
        *max = 1;
        *t = *v ? "ON" : "OFF";
        return "MOVES";
    }
    *t = b;
    if (!i) {
        *v = lay_place.l[k].at;
        *max = (step ? eng_step_span() : trk_bars()) - 1;
        *v = imin(*v, *max);
        put_i(put_s(b, "BAR "), *v + 1);
    } else if (i == 1 && step) {
        e = trk_len(k);
        for (*v = 0; 2 << *v <= e; ++*v)
            ;
        for (*max = 0; 2 << *max <= eng_step_most(); ++*max)
            ;
        put_s(put_i(b, e), e == 1 ? " BAR" : " BARS");
        return "LENGTH";
    } else if (i == 1) {
        *v = lay_place.l[k].nudge + NUDGE_MAX;
        *max = 2 * NUDGE_MAX;
        put_i(put_s(b, lay_place.l[k].nudge > 0 ? "+" : lay_place.l[k].nudge < 0 ? "-" : ""), lay_place.l[k].nudge < 0 ? -lay_place.l[k].nudge : lay_place.l[k].nudge);
    } else {
        *v = trk_every(k, -1, &n);
        *max = n - 1;
        e = trk_every(k, *v, &n);
        if (e == (int)LAY_ONCE && !(step && n == 1))
            put_s(b, "ONCE");
        else if (!e || (step && n == 1))
            put_s(b, "REPEAT");
        else
            put_i(put_s(b, "EVERY "), e);
    }
    return !i ? "START" : i == 1 ? "NUDGE" : "PLAYS";
}
static const char *mix_knob(int i, int *v, int *max, const char **t);
SMALL static APART void trk_turn(int i, int v)
{
    int k = mix_lay(), was, max, d = 0;
    const char *t;
    if ((lv_tracks != LV_MOVES && !trk_can()) || !mix_knob(i, &was, &max, &t)[0])
        return;
    if (seq.loop_state == LOOP_REC || seq.loop_state == LOOP_DUB) {
        toast("STILL RECORDING", 0, 0, 0, -1);
        return;
    }
    v = iclamp(v, 0, max);
    if (v == was)
        return;
    if (i > 2) {
        lay_place.rsv[k >> 3] ^= (uint8_t)(1u << (k & 7));
        eng_post(EV_MOVES, 0);
        mark_dirty();
        return;
    }
    d = i == 2 ? trk_every(k, v, &max) : v - was + 128;
    if (lv_steps >> k & 1u)
        eng_step_place(k, i, i == 2 ? d : i ? 1 << v : v);
    else
        eng_post_place(k + 1, i, d);
    mark_dirty();
}

/* MOVES: PICK goes over the lanes of the layer that move, and all of them after the last */
static const char *mvs_name(int k, int lane) { return lane == NMV ? "ALL" : lane == MV_VOL ? "VOLUME" : insts[PART_INST(st.layer[k].part)]->knob[lane]; }
SMALL static int mvs_lane(int k, int at, int *n) /* the at-th of them, and with at < 0 the place of the one picked */
{
    int i, c = 0, has = eng_moves(k + 1), first = 0, all = (has & (has - 1)) != 0;
    for (i = 0; i <= NMV; i++)
        if (i < NMV ? has >> i & 1 : all) {
            if (at < 0 && i == mvs_pick)
                first = c;
            if (c++ == at)
                first = i;
        }
    *n = c;
    return first;
}
/* No key held, the four knobs are the layer's own sound: a still one is set, one that moves goes up or down whole. (A layer
 * whose take is not over sounds as its instrument stands.) */
static uint8_t *mvs_own(int k, int i)
{
    Layer *l = &st.layer[k];
    return l->open ? &KNOBS(PART_INST(l->part), PART_ALGO(l->part))[i] : &l->knob[i];
}
static int mvs_band(int k, int i) { return i == 2 && PART_INST(st.layer[k].part) == I_BAND; }      /* (B-SIDE's KEYS: an instrument a click) */
SMALL static int mvs_value(int k, int i)         /* 0..100: one that moves, where it begins */
{
    int t, v, f;
    return eng_move_next(0, k + 1, i, &t, &v, &f) ? v : *mvs_own(k, i);
}
SMALL static APART void mvs_turn(int k, int i, int v)
{
    int was;
    if (k < 0)
        return;
    was = mvs_value(k, i);
    if (taking()) {
        toast("STILL RECORDING", 0, 0, 0, -1);
        return;
    }
    v = mvs_band(k, i) ? (iclamp(v, 0, 11) * 100 + 11) / 12 : iclamp(v, 0, 100);
    if (i != mvs_pick || !mvs_ms || now - mvs_ms > MVS_WAS_MS)
        mvs_was = was;
    mvs_pick = i;
    mvs_ms = now ? now : 1u;
    if (eng_moves(k + 1) >> i & 1)
        eng_moves_shift(k + 1, i, v - was);
    else
        *mvs_own(k, i) = (uint8_t)v;
    mark_dirty();
}
SMALL static APART const char *mvs_knob(int i, int *v, int *max, const char **t)
{
    int k = mix_lay(), n;
    if (k >= 0 && lv_key < 0) {
        *v = mvs_value(k, i);
        *max = 100;
        *t = 0;
        if (mvs_band(k, i)) {
            *t = insts[band_inst(*v)]->name;
            *v = imin(*v * 12 / 100, 11);
            *max = 11;
        }
        return mvs_name(k, i);
    }
    if (k < 0 || !eng_moves(k + 1) || (i && i != 3))
        return "";
    if (i) {
        *v = !MOVES_OFF(k);
        *max = 1;
        *t = *v ? "ON" : "OFF";
        return "MOVES";
    }
    *v = mvs_lane(k, -1, &n);
    *max = n - 1;
    *t = mvs_name(k, mvs_lane(k, *v, &n));
    return "PICK";
}
SMALL static APART int mvs_edit(void)            /* EDIT asks, and EDIT again clears */
{
    int k = mix_lay(), n, lane;
    lv_used = lv_key_fired = 1;
    btn_fired[H1_BTN_EDIT] = 3;
    if (k < 0 || !eng_moves(k + 1) || (lv_key < 0 && mvs_ms && mvs_pick < NMV && !(eng_moves(k + 1) >> mvs_pick & 1)))
        toast("NO MOVES", 0, 0, 0, -1);
    else if (taking())
        toast("STILL RECORDING", 0, 0, 0, -1);
    else if (!mvs_ask) {
        mvs_ask = 1;
        return 1;
    } else {
        lane = mvs_lane(k, mvs_lane(k, -1, &n), &n);
        eng_moves_clear(k + 1, lane == NMV ? (1 << NMV) - 1 : 1 << lane);
        mark_dirty();
    }
    mvs_ask = 0;
    return 1;
}

SMALL static APART const char *mix_knob(int i, int *v, int *max, const char **t)
{
    static char b[8];
    int k = mix_lay();
    *t = "";
    *v = 0;
    *max = 0;
    if (lv_tracks)
        return lv_tracks == LV_MOVES ? mvs_knob(i, v, max, t) : trk_knob(i, v, max, t);
    if (k >= 0 && !st.layer[k].part)
        return "";
    *t = 0;
    *max = i == 1 ? 2 * PAN_MAX : 100;
    if (i > 1)                                   /* (LIVE's are the FX page's SPACE and ECHO) */
        *v = lay_fx(k + 1, k >= 0 ? (int)PART_INST(st.layer[k].part) : st.inst, i == 2);
    else if (!i)
        *v = k < 0 ? INST_VOL(st.inst) : !taking() ? lay_vol(k, 0) : mv_now[k][MV_VOL] ? mv_now[k][MV_VOL] - 1 : lay_vol(k, 0);
    else {
        *v = (k >= 0 ? LAY_PAN(&st.layer[k]) : LIVE_PAN) + PAN_MAX;
        mix_text(*v - PAN_MAX, b);
        *t = b;
    }
    return i == 0 ? "VOLUME" : i == 1 ? "PAN" : i == 2 ? "REVERB" : "ECHO";
}
SMALL static APART void mix_turn(int i, int v)
{
    int k = mix_lay();
    lv_used = lv_key_fired = 1;
    mvs_ask = 0;
    if (lv_tracks == LV_MOVES && lv_key < 0) {
        mvs_turn(k, i, v);
        return;
    }
    if (lv_tracks == LV_MOVES && !i) {
        if (k >= 0) {
            int n;
            mvs_lane(k, -1, &n);
            mvs_pick = mvs_lane(k, iclamp(v, 0, imax(0, n - 1)), &n);
        }
        return;
    }
    if (lv_tracks) {
        trk_turn(i, v);
        return;
    }
    if (k >= 0 && !st.layer[k].part) {
        lv_toast(k, " EMPTY");
        return;
    }
    v = iclamp(v, 0, i == 1 ? 2 * PAN_MAX : 100);
    if (i > 1) {
        if (k >= 0)
            lay_send[k][i == 2] = (uint8_t)(v + 1);
        else
            st.ip[sound_inst()].fx[i == 2 ? 2 : 0] = (uint8_t)v;
    } else if (!i) {
        if (k >= 0 && taking()) {                /* (a movement of the layer's, over what it is set to) */
            int was, max;
            const char *t;
            mix_knob(0, &was, &max, &t);
            if (v != was)
                eng_post_turn(k + 1, MV_VOL, v, was);
            return;
        }
        if (k >= 0)
            st.layer[k].rsv[0] = (uint8_t)(100 - v);
        else
            st.ip[st.inst].mix[IP_CUT] = (uint8_t)(100 - v);
    } else if (k >= 0)
        st.layer[k].rsv[1] = (uint8_t)((st.layer[k].rsv[1] & (LAY_MUTE | LAY_SOLO)) | LAY_PAN_BITS(v - PAN_MAX));
    else
        LIVE_PAN_AT = (uint8_t)(v + 1);
    mark_dirty();
}

/* the view: a mixer. A channel for each layer, eight across as the white keys are, a second row when there are more; and
 * at the right what is played live. Each its level (the cap), what it is sounding (the bar), its place (the dot). */
SMALL static void mix_channel(f32 x, f32 y, f32 h, f32 w, const char *top, const char *name, int vol, int pan, f32 act, f32 a, int sel)
{
    f32 c = x + w * 0.5f, y0 = y + 14.0f, y1 = y + h - 22.0f, cap = y1 - (y1 - y0) * (f32)vol * 0.01f, p;
    if (sel) {
        g_rect(x + 1.0f, y - 2.0f, w - 2.0f, 13.0f, 1.0f);
        g_mode(G_PAINT);
    }
    g_text(c, y, top, top[0] == 'L' ? 8.0f : 9.0f, 1.4f, sel ? 0.0f : a, 1);
    g_mode(G_MAX);
    g_rect(c - 3.0f, y0, 6.0f, y1 - y0, 0.14f);
    p = (y1 - cap) * sat(act);
    if (p > 0.5f)
        g_rect(c - 3.0f, y1 - p, 6.0f, p, 0.7f * a);
    g_rect(c - 8.0f, cap - 1.5f, 16.0f, 3.0f, a);
    g_line(c - 8.0f, y1 + 6.0f, c + 8.0f, y1 + 6.0f, 1.0f, 0.3f * a);
    g_disc(c + 8.0f * (f32)pan * (1.0f / (f32)PAN_MAX), y1 + 6.0f, 2.2f, a);
    fit_text(c, y1 + 12.0f, name, 8.0f, w - 3.0f, a);
}
static int trk_len(int i);
static int trk_here(int i, f32 bar, f32 l)       /* the layer plays in that bar */
{
    f32 len = (f32)trk_len(i), at = (f32)lay_place.l[i].at + (f32)lay_place.l[i].nudge * 24.0f / (f32)seq_bar_ticks(), d;
    int e = lay_place.l[i].every;
    f32 per = e == (int)LAY_ONCE || (f32)e > l ? l : e ? (f32)e : len;
    if (lv_steps >> i & 1u)
        return 1;
    d = bar + 0.01f - at;
    return d - (f32)ifloor(d / per) * per < len;
}
/* TRACKS: a row a layer, along the loop: what was played solid, its repeats in outline, a pattern as its steps. The first
 * free row is where REC puts the next take. */
#define TRK_X 62.0f
#define TRK_W 172.0f
SMALL static void trk_block(f32 y, f32 px, f32 from, f32 len, f32 view, f32 a, int own)
{
    f32 x0 = TRK_X + px * maxf(0.0f, from), x1 = TRK_X + px * minf(view, from + len) - 1.0f;
    if (x1 - x0 < 1.0f)
        x1 = x0 + 1.0f;
    if (own || x1 - x0 < 5.0f) {
        g_rect(x0 + 1.0f, y, x1 - x0 - (x1 - x0 > 3.0f ? 1.0f : 0.0f), 12.0f, own ? a : 0.4f * a);
        return;
    }
    g_rect(x0 + 1.0f, y, x1 - x0 - 1.0f, 12.0f, 0.55f * a);
    g_mode(G_PAINT);
    g_rect(x0 + 2.0f, y + 1.0f, x1 - x0 - 3.0f, 10.0f, 0.0f);
    g_mode(G_MAX);
    g_rect(x0 + 2.0f, y + 1.0f, x1 - x0 - 3.0f, 10.0f, 0.16f * a);
}
/* a movement as it stands along the loop: steps read in order, x from left to right */
typedef struct { int lay, lane, i, t, v, now, fresh, hand; } Walk;
SMALL static APART void walk_from(Walk *w, int lay, int lane, int hand)
{
    int i = 0, t, v, f;
    w->lay = lay;
    w->lane = lane;
    w->hand = hand;
    w->now = -1;
    if (!hand)                                   /* (before its first step it stands where its last left it) */
        while ((i = eng_move_next(i, lay, lane, &t, &v, &f)) != 0)
            w->now = v;
    w->i = eng_move_next(0, lay, lane, &w->t, &w->v, &w->fresh);
}
static int walk_to(Walk *w, int tick)            /* 0..100, -1 none yet */
{
    while (w->i && w->t <= tick) {
        if (!w->hand || w->fresh)
            w->now = w->v;
        w->i = eng_move_next(w->i, w->lay, w->lane, &w->t, &w->v, &w->fresh);
    }
    return w->now;
}
/* over a layer's blocks: its volume cuts them down from the top, its sound knob (the first that moves) is a line */
SMALL static APART void trk_moves(int i, int lanes, f32 y, f32 px, f32 l, f32 a)
{
    int k = 0, x, n = (int)(px * l), v;
    f32 bt = (f32)seq_bar_ticks(), was = -1.0f, h;
    Walk vol, w;
    if (MOVES_OFF(i))
        return;
    if (lanes >> MV_VOL & 1) {
        walk_from(&vol, i + 1, MV_VOL, 0);
        g_mode(G_PAINT);
        for (x = 0; x < n; x += 2)
            if ((v = walk_to(&vol, (int)((f32)x / px * bt))) >= 0 && v < 100)
                g_rect(TRK_X + (f32)x + 1.0f, y, 2.0f, 12.0f - 0.12f * (f32)v, 0.0f);
        g_mode(G_MAX);
    }
    if (!(lanes & 15))
        return;
    while (!(lanes >> k & 1))
        k++;
    walk_from(&w, i + 1, k, 0);
    for (x = 0; x < n; x += 2) {
        if ((v = walk_to(&w, (int)((f32)x / px * bt))) < 0 || !trk_here(i, (f32)x / px, l) || !trk_here(i, (f32)(x + 3) / px, l)) {
            was = -1.0f;
            continue;
        }
        h = y + 10.5f - 0.09f * (f32)v;
        g_line(TRK_X + (f32)x + 1.0f, was < 0.0f ? h : was, TRK_X + (f32)x + 3.0f, h, 1.6f, a);
        was = h;
    }
}
SMALL static APART void trk_row(int i, f32 y, f32 px, f32 view, f32 a)
{
    f32 l = maxf(1.0f, seq.lbars), len, per, at, r;
    int k, rec = st.layer[i].open;
    if (lv_steps >> i & 1u) {
        int n = seq.per_bar, j, b, s, own;
        f32 w = px / (f32)n;
        for (k = 0; k < (int)(view + 0.5f); k++) {
            s = eng_step_src(i, k);
            own = (k + 128 * eng_step_span() - lay_place.l[i].at) % eng_step_span() < eng_step_len(i);      /* (else it is a repeat) */
            for (j = s * n; s >= 0 && j < imin(s * n + n, NSTEP); j++)
                for (b = 0; b < NSNOTE && st.steps[j][b]; b++)
                    if (SLAY(st.step_lay[j][b]) == i + 1) {
                        int m = SLEN(st.step_lay[j][b]);
                        g_rect(TRK_X + px * (f32)k + w * (f32)(j - s * n) + 1.0f, y + 2.0f, m > 1 ? minf(w * (f32)m - 2.0f, px * (view - (f32)k) - w * (f32)(j - s * n) - 2.0f) : maxf(1.0f, minf(w - 1.0f, 6.0f)), 8.0f, own ? a : 0.5f * a);
                    }
        }
        return;
    }
    if (rec) {                                   /* the take being made, as far as it has got */
        if (seq.from >= 0.0f) {
            at = seq.from - (f32)ifloor(seq.from / l) * l;
            len = seq.lat - at;
            if (len < 0.0f)
                len += l;
            trk_block(y, px, at, len, l, a, 1);
            if (at + len > l)
                trk_block(y, px, 0.0f, at + len - l, l, a, 1);
        }
        return;
    }
    len = (f32)trk_len(i);
    k = lay_place.l[i].every;
    per = k == (int)LAY_ONCE || (f32)k > l ? l : k ? (f32)k : len;
    at = (f32)lay_place.l[i].at + (f32)lay_place.l[i].nudge * 24.0f / (f32)seq_bar_ticks();
    k = eng_moves(i + 1);
    for (r = at - (f32)ifloor(at / per + 1.0f) * per; r < l; r += per)
        if (r + len > 0.01f)
            trk_block(y, px, r, len, l, k & 15 ? 0.35f * a : a, absf(r - at) < 0.01f || (r < 0.0f && absf(r + l - at) < 0.01f));
    if (k)
        trk_moves(i, k, y, px, l, a);
}
/* the title, and the loop's n bars, numbered, with their lines h down */
SMALL static APART void trk_grid(const char *title, int n, f32 px, f32 h)
{
    int i, gap;
    char b[8];
    g_mode(G_PAINT);
    g_rect(0.0f, 0.0f, 240.0f, 240.0f, 0.0f);
    g_mode(G_MAX);
    g_text(6.0f, 5.0f, title, 10.0f, 1.5f, 1.0f, 0);
    for (gap = 1; n / gap > 8; gap *= 2)
        ;
    for (i = 0; i <= n; i += gap) {
        g_rect(TRK_X + px * (f32)i, 33.0f, 1.0f, h, i % (4 * gap) ? 0.14f : 0.3f);
        if (i < n) {
            put_i(b, i + 1);
            g_text(TRK_X + px * ((f32)i + (n > 8 ? 0.0f : 0.5f)), 23.0f, b, 8.0f, 1.2f, i % (4 * gap) ? 0.45f : 0.8f, n > 8 ? 0 : 1);
        }
    }
}
SMALL static APART void draw_tracks(void)
{
    uint32_t heard = lay_heard();
    int i, n, k = mix_lay(), top = lv_key >= 8 ? 8 : 0, v, max, freed = -1;
    f32 view = maxf(1.0f, maxf(seq.loop_state == LOOP_EMPTY ? 0.0f : seq.lbars, lv_steps ? seq.pbars : 0.0f)), px, at;
    char b[20];
    const char *t;
    n = (int)(view + 0.99f);
    px = TRK_W / view;
    for (i = NLAYER - 1; i >= 0; i--)
        if (!st.layer[i].part)
            freed = i;
    if (lv_key < 0 && (freed >= 8 || layer_rec_was > 8))   /* (the row the next take goes to) */
        top = 8;
    trk_grid("TRACKS", n, px, 126.0f);
    if (top)
        g_text(234.0f, 6.0f, "9-16", 8.5f, 1.3f, 0.7f, 2);
    for (i = top; i < top + 8; i++) {
        const Layer *l = &st.layer[i];
        f32 y = 34.0f + 15.6f * (f32)(i - top), a = !(heard >> i & 1u) ? 0.3f : lv_key >= 0 && i != lv_key ? 0.45f : 0.85f;
        int sel = i == k && l->part;
        if (l->open)
            a = 0.5f + 0.5f * beat_pulse();
        put_i(b, i + 1);
        if (sel) {
            g_rect(1.0f, y - 1.0f, 58.0f, 14.0f, 1.0f);
            g_mode(G_PAINT);
        }
        g_text(i > 8 ? 9.5f : 8.0f, y + 2.0f, b, 8.5f, 1.4f, sel ? 0.0f : l->part ? a : 0.25f, 1);
        if (l->part)
        {
            const char *nm = l->open ? "REC" : insts[PART_INST(l->part)]->name;
            g_text(17.0f, y + 2.0f, nm, minf(8.5f, 8.5f * 41.0f / g_text_w(nm, 8.5f)), 1.4f, sel ? 0.0f : a, 0);
        }
        g_mode(G_MAX);
        if (l->part)
            trk_row(i, y, px, view, a);
        else if (i == freed && lv_key < 0)
            g_text(TRK_X + TRK_W * 0.5f, y + 2.0f, seq.mode == SEQ_STEP ? "REC: NEW STEPS" : "REC: NEW TRACK", 8.5f, 1.3f, 0.5f, 1);
    }
    at = seq.loop_state >= LOOP_REC && (seq.pat < 0.0f || seq.lbars >= seq.pbars) ? seq.lat : seq.pat;
    if (at >= 0.0f)
        g_rect(TRK_X + px * minf(at, view) - 1.0f, 31.0f, 2.0f, 129.0f, 1.0f);
    g_line(0.0f, 165.0f, 240.0f, 165.0f, 1.0f, 0.3f);
    if (lv_key < 0) {
        g_text(120.0f, 181.0f, "HOLD A WHITE KEY", 10.0f, 1.5f, 0.9f, 1);
        g_text(120.0f, 198.0f, "TO MOVE ITS LAYER", 10.0f, 1.5f, 0.9f, 1);
    } else {
        int on = k >= 0 && st.layer[k].part;
        put_s(put_s(put_i(b, lv_key + 1), " "), on ? insts[PART_INST(st.layer[k].part)]->name : k < 0 ? "REC" : "EMPTY");
        g_text(6.0f, 171.0f, "LAYER", 9.0f, 1.3f, 0.6f, 0);
        g_text(16.0f + g_text_w("LAYER", 9.0f), 171.0f, b, 9.0f, 1.5f, 1.0f, 0);
        if (on) {
            i = trk_len(k);
            put_s(put_i(b, i), i == 1 ? " BAR" : " BARS");
            g_text(234.0f, 171.0f, b, 9.0f, 1.3f, 0.6f, 2);
        }
        n = on && eng_moves(k + 1);
        for (i = 0; i < 3 + n; i++) {
            const char *kn = trk_knob(i, &v, &max, &t);
            f32 x = n ? 30.0f + 60.0f * (f32)i : 42.0f + 78.0f * (f32)i;
            if (!kn[0])
                break;
            g_text(x, 190.0f, kn, 8.0f, 1.2f, 0.6f, 1);
            fit_text(x, 203.0f, t, n ? 11.0f : 12.0f, n ? 56.0f : 76.0f, 1.0f);
        }
    }
}

/* MOVES: a row for each knob of the layer's, and its volume, along the loop. One that moves is its line, with a dot where
 * it stands; one that does not, a dashed line at what it is set to */
#define MVS_Y(i, v) (59.0f + 30.0f * (f32)(i) - 0.22f * (f32)(v))
SMALL static APART void draw_moves(void)
{
    f32 l = maxf(1.0f, seq.lbars), px = TRK_W / l, bt = (f32)seq_bar_ticks(), a, was, h;
    int i, k = mix_lay(), x, v, max, n, has, off, pick, vol, keys = lv_key >= 0, ghost = mvs_ms && now - mvs_ms < MVS_WAS_MS && !keys;
    char b[24];
    const char *t, *nm;
    Walk w;
    trk_grid("MOVES", (int)(l + 0.99f), px, 150.0f);
    if (k < 0) {
        g_text(120.0f, 203.0f, "NO LAYERS YET", 10.0f, 1.5f, 0.9f, 1);
        return;
    }
    has = eng_moves(k + 1);
    off = MOVES_OFF(k);
    vol = lay_vol(k, 0);
    pick = !keys && !mvs_ask && mvs_ms ? mvs_pick : mvs_lane(k, mvs_lane(k, -1, &n), &n);
    put_s(put_s(put_i(b, k + 1), " "), insts[PART_INST(st.layer[k].part)]->name);
    g_text(234.0f, 5.0f, b, 10.0f, 1.5f, 1.0f, 2);
    for (i = 0; i < NMV; i++) {
        int sel = keys || mvs_ask ? has >> i & 1 && (pick == i || pick == NMV) : pick == i && mvs_ms, gh = ghost && i == mvs_pick && i < 4 ? mvs_was - mvs_value(k, i) : 0;
        a = !(has >> i & 1) ? (keys || i == MV_VOL ? 0.35f : 0.9f) : off && keys ? 0.4f : 1.0f;
        g_rect(TRK_X, 63.0f + 30.0f * (f32)i, TRK_W, 1.0f, 0.14f);
        if (sel) {
            g_rect(1.0f, 41.0f + 30.0f * (f32)i, 57.0f, 15.0f, 1.0f);
            g_mode(G_PAINT);
        }
        fit_text(29.5f, 44.0f + 30.0f * (f32)i, mvs_name(k, i), 9.0f, 52.0f, sel ? 0.0f : a);
        g_mode(G_MAX);
        if (!(has >> i & 1)) {
            h = MVS_Y(i, i == MV_VOL ? vol : st.layer[k].knob[i]);
            if (i < 4)
                h = MVS_Y(i, mvs_value(k, i));
            for (x = 0; x < (int)TRK_W; x += 8) {
                g_rect(TRK_X + (f32)x + 2.0f, h, sel ? 5.0f : 3.0f, sel ? 2.0f : 1.0f, sel ? 1.0f : 0.4f);
                if (gh)
                    g_rect(TRK_X + (f32)x + 2.0f, h - 0.22f * (f32)gh, 3.0f, 1.0f, 0.18f);
            }
            continue;
        }
        walk_from(&w, k + 1, i, 0);
        for (was = -1.0f, x = 0; x < (int)TRK_W; x += 2) {
            v = walk_to(&w, (int)((f32)x / px * bt));
            if (v < 0 || (i != MV_VOL && !trk_here(k, (f32)x / px, l))) {
                was = -1.0f;
                continue;
            }
            h = MVS_Y(i, i == MV_VOL ? v * vol / 100 : v);
            g_line(TRK_X + (f32)x, was < 0.0f ? h : was, TRK_X + (f32)x + 2.0f, h, sel ? 2.4f : 1.7f, off ? 0.4f : a);
            if (gh)                              /* (where it was, for a moment) */
                g_line(TRK_X + (f32)x, (was < 0.0f ? h : was) - 0.22f * (f32)gh, TRK_X + (f32)x + 2.0f, h - 0.22f * (f32)gh, 1.0f, 0.2f);
            was = h;
        }
    }
    if (seq.loop_state >= LOOP_REC && seq.lat >= 0.0f) {
        f32 at = TRK_X + px * minf(seq.lat, l);
        g_rect(at - 1.0f, 31.0f, 2.0f, 152.0f, 1.0f);
        for (i = 0; i < NMV && !off; i++)
            if (has >> i & 1 && mv_now[k][i] && (i == MV_VOL || trk_here(k, seq.lat, l)))
                g_disc(at, MVS_Y(i, i == MV_VOL ? lay_vol(k, 1) : mv_now[k][i] - 1), 3.4f, 1.0f);
    }
    if (!keys && !mvs_ask) {                     /* its sound */
        for (i = 0; i < 4; i++) {
            nm = mvs_knob(i, &v, &max, &t);
            if (!t)
                put_i(b, v);
            g_text(30.0f + 60.0f * (f32)i, 190.0f, nm, 8.0f, 1.2f, i == pick && mvs_ms ? 1.0f : 0.6f, 1);
            fit_text(30.0f + 60.0f * (f32)i, 203.0f, t ? t : b, 13.0f, 56.0f, 1.0f);
        }
        g_text(120.0f, 226.0f, has ? "HOLD ITS KEY: CLEAR MOVES" : "REC AND TURN A KNOB: MOVES", 8.0f, 1.1f, 0.5f, 1);
        return;
    }
    if (!has || mvs_ask) {
        if (has)
            put_s(put_s(b, "CLEAR "), mvs_name(k, pick));
        g_text(120.0f, 196.0f, has ? b : "NO MOVES YET", 10.0f, 1.5f, 1.0f, 1);
        g_text(120.0f, 213.0f, has ? "EDIT AGAIN: YES" : "REC AND TURN A KNOB", 9.0f, 1.4f, 0.7f, 1);
        return;
    }
    for (i = 0; i < 3; i++) {
        nm = i == 1 ? (t = "CLEAR", "EDIT") : mvs_knob(i ? 3 : 0, &v, &max, &t);
        g_text(42.0f + 78.0f * (f32)i, 193.0f, nm, 8.0f, 1.2f, 0.6f, 1);
        fit_text(42.0f + 78.0f * (f32)i, 206.0f, t, 12.0f, 74.0f, 1.0f);
    }
}

SMALL static void lv_corners(void)               /* pinned: it stays when PLAY is let go */
{
    int i;
    if (lv_pin)
        for (i = 0; i < 4; i++) {
            f32 x = i & 1 ? 239.0f : 0.5f, y = i & 2 ? 239.0f : 0.5f;
            f32 dx = i & 1 ? -8.0f : 8.0f, dy = i & 2 ? -8.0f : 8.0f;
            g_line(x, y, x + dx, y, 1.6f, 0.8f);
            g_line(x, y, x, y + dy, 1.6f, 0.8f);
        }
}

SMALL static APART void draw_layview(void)
{
    static f32 lev[NLAYER + 1];
    uint32_t heard = lay_heard();
    int i, k = mix_lay(), rows = 1, v, max;
    char b[16];
    const char *t, *nm;
    f32 act[NLAYER + 1], h;
    eng_layer_act(act);
    for (i = 0; i <= NLAYER; i++)
        lev[i] = maxf(act[i], lev[i] * exp2fx(-7.0f * vis.dt));
    for (i = 8; i < NLAYER; i++)
        if (st.layer[i].part || i == lv_key)
            rows = 2;
    h = rows == 1 ? 136.0f : 70.0f;
    g_mode(G_PAINT);
    g_rect(0.0f, 0.0f, 240.0f, 240.0f, 0.0f);
    g_mode(G_MAX);
    g_text(6.0f, 5.0f, "MIXER", 10.0f, 1.5f, 1.0f, 0);
    if (songp.n) {                               /* SONG: "SONG 2/4" playing, "SONG 4 PARTS" off */
        char *d = put_s(b, "SONG ");
        if (songp.on)
            d = put_s(put_i(d, eng_song_part() + 1), "/");
        put_s(put_i(d, songp.n), songp.on ? "" : " PARTS");
        g_text(196.0f, 6.0f, b, 8.5f, 1.3f, 0.7f, 2);
    }
    for (i = 0; i < 8 * rows; i++) {
        const Layer *l = &st.layer[i];
        f32 x = 3.0f + (f32)(i & 7) * 24.6f, y = 24.0f + (f32)(i >> 3) * h;
        int on = (int)(heard >> i & 1u);
        put_i(b, i + 1);
        if (!l->part) {                          /* (nothing on it: its number, and where it would be) */
            g_text(x + 12.3f, y, b, 9.0f, 1.2f, i == lv_key ? 0.6f : 0.2f, 1);
            g_rect(x + 11.3f, y + 14.0f, 2.0f, h - 36.0f, 0.1f);
            continue;
        }
        if (l->open)                             /* the take being made: what is played, as LIVE has it */
            mix_channel(x, y, h, 24.6f, b, "REC", INST_VOL(PART_INST(l->part)), LIVE_PAN, lev[i], 0.5f + 0.5f * beat_pulse(), 0);
        else
            mix_channel(x, y, h, 24.6f, b, l->rsv[1] & LAY_SOLO ? "SOLO" : l->rsv[1] & LAY_MUTE ? "MUTE" : insts[PART_INST(l->part)]->name,
                        lay_vol(i, 1), LAY_PAN(l), on ? lev[i] : 0.0f,
                        on ? 0.9f : 0.35f, i == k);
    }
    g_line(202.0f, 22.0f, 202.0f, 160.0f, 1.0f, 0.3f);
    mix_channel(204.0f, 24.0f, 136.0f, 34.0f, "LIVE", insts[st.inst]->name, INST_VOL(st.inst), LIVE_PAN, lev[NLAYER], 1.0f, k < 0 && lv_key < 0);
    /* what the knobs are on */
    g_line(0.0f, 165.0f, 240.0f, 165.0f, 1.0f, 0.3f);
    if (k >= 0) {
        char *d = put_s(put_i(b, k + 1), " ");
        put_s(d, st.layer[k].part ? insts[PART_INST(st.layer[k].part)]->name : "EMPTY");
        nm = b;
    } else
        nm = insts[st.inst]->name;
    t = k >= 0 ? "LAYER " : "LIVE ";
    g_text(6.0f, 171.0f, t, 9.0f, 1.3f, 0.6f, 0);
    g_text(10.0f + g_text_w(t, 9.0f), 171.0f, nm, 9.0f, 1.5f, 1.0f, 0);
    for (i = 0; i < 4; i++) {
        const char *kn = mix_knob(i, &v, &max, &t);
        f32 x = 30.0f + 60.0f * (f32)i;
        char n[8];
        if (!kn[0])
            continue;
        if (!t)
            put_i(n, v);
        g_text(x, 188.0f, kn, 8.0f, 1.2f, 0.6f, 1);
        g_text(x, 200.0f, t ? t : n, 12.0f, 1.7f, 1.0f, 1);
    }
    lv_corners();
}

#define KEY_BEAT 254u                            /* and of one that is the 808's grid's */
#define KEY_CHORD 255u                           /* key_note of a key that went down on a chord */
SMALL static int key_pitch(int key)
{
    return iclamp(scale_snap(53 + key + 12 * st.octave) + opt[OPT_TRANS] - TRANS_MID, 0, 127);
}

int h1_key_touch(void) { return opt[OPT_KEYVEL] == 0; }

static void clamp_vel(int key, int vel)
{
    key_vel[key] = (uint8_t)(opt[OPT_KEYVEL] ? KEYVEL[opt[OPT_KEYVEL] - 1] : vel > 0 ? imin(vel, 127) : 127);
}

SMALL void h1_key_vel(int key, int down, int vel)
{
    if (key < 0 || key >= H1_NKEYS)
        return;
    if ((down || !key_down[key]) && (layview_key(key, down) || slot_key(key, down)))
        return;
    if (key == 0 && !key_down[0] && tempo_hand()) {
        if (down)
            tap_tempo();
        return;
    }
    if (down) {
        int note = key_pitch(key);
        if (key_down[key])
            return;
        guide_close();                           /* (and it plays) */
        key_down[key] = 1;
        key_note[key] = (uint8_t)note;
        clamp_vel(key, vel);
        if (beat_live()) {                       /* the 808: a drum, or a step of it */
            key_note[key] = KEY_BEAT;
            if (beat_key(key, 1, key_vel[key], btn_held))
                btn_fired[btn_held >> H1_BTN_HOME & 1u ? H1_BTN_HOME : H1_BTN_ENV] = 3;
            mark_dirty();
        } else if (chords_live()) {
            key_note[key] = KEY_CHORD;
            chords_key(key, 1, key_vel[key]);
        } else
            eng_post_note(1, note, key_vel[key], 0);
    } else if (key_down[key]) {
        key_down[key] = 0;
        if (key_note[key] == KEY_BEAT)
            beat_key(key, 0, 0, 0);
        else if (key_note[key] == KEY_CHORD)
            chords_key(key, 0, 0);
        else
            eng_post(EV_NOTE_OFF, key_note[key]);
    }
}

void h1_key(int key, int down) { h1_key_vel(key, down, 0); }

SMALL void h1_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t type = status & 0xF0u;
    if (opt[OPT_CHAN] && type >= 0x80u && type < 0xF0u && (status & 15u) != opt[OPT_CHAN] - 1u)
        return;                                              /* MIDI page CHAN: one channel only */
    if (type == 0xE0u) {                                     /* pitch bend, by BEND's range */
        if (opt[OPT_BEND])
            eng_bend = (f32)((int)((d2 & 127u) << 7 | (d1 & 127u)) - 8192) * (opt[OPT_BEND] == 1 ? 2.0f : 12.0f) * (1.0f / 8192.0f);
        return;
    }
    if (type == 0xB0u && d1 == 1) {                          /* the mod wheel */
        if (opt[OPT_WHEEL])
            eng_wheel = (f32)(d2 & 127u) * (1.0f / 127.0f);
        return;
    }
    if (type == 0xB0u && d1 == 64) {                         /* the sustain pedal */
        if (opt[OPT_PEDAL])
            eng_post(EV_SUSTAIN, d2 >= 64u);
        return;
    }
    if (type == 0x90u && d2)
        eng_post_note(1, d1 & 127, d2 & 127, 1);             /* with its velocity */
    else if (type == 0x80u || type == 0x90u)
        eng_post_note(0, d1 & 127, 0, 1);
    else if (type == 0xB0u && d1 == 123) {
        chords_stop();
        chords_forget();
        eng_post(EV_PANIC, 1);                               /* (1: it came in over MIDI, and is not sent back) */
    } else if (type == 0xB0u && d1 >= 20 && d1 <= 23) {      /* CC 20-23: the four knobs */
        int was = KNOBS_NOW(st.inst)[d1 - 20];
        KNOBS_NOW(st.inst)[d1 - 20] = (uint8_t)(((d2 & 127) * 100 + 63) / 127);
        knob_taken((int)d1 - 20, was);
        knob_touch[d1 - 20] = 0.0f;
    }
}

SMALL static f32 ring_value(int kind)
{
    int g = glob_held >= 0 ? glob_held : vol_seen;
    return kind == RING_INST ? (f32)INST_VOL(st.inst) * 0.01f : (f32)(g < 0 ? 0 : g) * 0.001f;
}

SMALL static void ring_show(int kind)
{
    if (kind != ring_kind || ring_t >= RING_STAYS + 0.4f) {   /* coming up, or the other volume: at its value, not swept there */
        if (ring_t >= RING_STAYS + 0.4f)
            ring_up = 0.0f;
        ring_x = ring_value(kind);
        ring_v = 0.0f;
    }
    ring_kind = kind;
    ring_t = 0.0f;
    name_t = maxf(name_t, 1.05f);                /* (the instrument's name, if it is still up, makes way) */
}

int h1_volume_ring(void) { return ring_t < RING_STAYS + 0.4f ? ring_kind : 0; }

static void set_inst_vol(int v);

SMALL int h1_global_volume(void)
{
    int g = glob_held, e = edit_at;
    if (g < 0 && e >= 0 && (btn_held & (1u << H1_BTN_EDIT)))
        g = e;
    return g;
}

/* MASTER, as the port reads it. The knob is an analog reading and never quite still: the ring comes up
 * for a real move (over 1.2 % of the travel) and then follows the small ones for a moment after.
 * With EDIT held a real move is the instrument's volume: the knob's travel, less a little at each end
 * so that both ends are reached, is its 0 to 100. */
SMALL void h1_master(int level)
{
    int d, was = master_raw, from;
    level = iclamp(level, 0, 1000);
    master_raw = level;
    if (vol_seen < 0) {                          /* the first reading: where it stands, nothing to show */
        vol_seen = level;
        return;
    }
    d = level > vol_seen ? level - vol_seen : vol_seen - level;
    if (d < (vol_t < 1.2f ? 3 : 12))
        return;
    from = vol_seen;
    vol_seen = level;
    vol_t = 0.0f;
    if (btn_held & (1u << H1_BTN_EDIT)) {
        if (glob_held < 0)
            glob_held = edit_at >= 0 ? edit_at : was;   /* everything stays as loud as it was when EDIT went down */
        btn_fired[H1_BTN_EDIT] = 1;
        set_inst_vol(((level - 15) * 100 + 485) / 970);
        return;
    }
    if (glob_held >= 0) {
        int near = level > glob_held ? level - glob_held : glob_held - level;
        if (near <= 12 || (from <= glob_held && level >= glob_held) || (from >= glob_held && level <= glob_held))
            glob_held = -1;
    edit_at = -1;                      /* the knob has come back through it: it follows again */
    }
    ring_show(RING_GLOBAL);
}

/* the volume of the instrument in hand: saved with it, and back at full when the instrument is reset */
SMALL static void set_inst_vol(int v)
{
    v = iclamp(v, 0, 100);
    if (v != INST_VOL(st.inst)) {
        st.ip[st.inst].mix[IP_CUT] = (uint8_t)(100 - v);
        mark_dirty();
    }
    ring_show(RING_INST);
}

SMALL static APART void octave(int d)
{
    int was = st.octave, k, n, step;
    if (beat_live()) {                           /* the 808: the beat's length, a step at a time; both, sixteen */
        beat_length(d);
        toast("", beat_steps(), 1, " STEPS", -1);
        mark_dirty();
        return;
    }
    if (d == 0) st.octave = 0;
    else st.octave = (int8_t)iclamp(st.octave + d, -3, 3);
    /* the highest key first going up, the lowest going down: none lands on a note another still holds */
    step = st.octave > was ? -1 : 1;
    for (k = step < 0 ? H1_NKEYS - 1 : 0; k >= 0 && k < H1_NKEYS; k += step)
        if (key_down[k] && key_note[k] < KEY_BEAT && (n = key_pitch(k)) != key_note[k]) {
            eng_post_move(key_note[k], n, key_vel[k]);
            key_note[k] = (uint8_t)n;
        }
    if (st.octave != was)
        chords_move();
    toast("OCT ", st.octave, 1, 0, -1);
    if (st.octave > 0) {
        toast_s[4] = '+';
        put_i(toast_s + 5, st.octave);
    }
    mark_dirty();
}

/* writing steps, on the home screen or, stopped, on the SEQ page: SELECT is the cursor and EDIT a rest */
static int step_cursor_live(void)
{
    return seq.mode == SEQ_STEP && seq.write && (page == PG_HOME || (page == PG_SEQ && !seq.playing));
}

static void play(void)
{
    int idle = seq_running() || seq.loop_state == LOOP_ARMED ? 0 : 1, i;
    if (idle && seq.loop_state == LOOP_EMPTY && st.seq[0] != SEQ_STEP)
        for (idle = 2, i = 0; i < NSTEP; i++)
            if (st.steps[i][0])
                idle = 1;
    if (!chords_play(idle, (seq_running() || chords_running()) && !(seq.loop_state == LOOP_ARMED && st.seq[6] && st.seq[0] != SEQ_STEP)))
        eng_post(EV_PLAY, 0);
}
/* ---- the guide (guide.c) ----------------------------------------------------------------
 * HOME says HOME AGAIN: GUIDE, and HOME again while it does opens it on what was there before the first: a page, the mixer,
 * the chords, the instrument. In it a button shows what it is for instead (its page comes up under it, so its knobs
 * work); what holding one does it does as ever, and the guide is gone. So it is with a key, which plays. */
#define ASK_MS 1500u
static uint32_t ask_ms;
static uint8_t ask, ask_pg, ask_flip, ask_lv;    /* HOME was tapped: on this page; it turned the chords' picture over; the layer view + 1 */
SMALL static APART void guide_ask(void)
{
    if (!ask) {
        ask = !beat_live();
        ask_ms = now;
        ask_pg = (uint8_t)page;
        ask_flip = page == PG_HOME && chords_live();
        if (ask)
            toast("HOME AGAIN: GUIDE", 0, 0, 0, -1);
        return;
    }
    ask = 0;
    toast_t = 9.0f;
    page = ask_pg;
    if (ask_flip)
        chords_flip();
    if (ask_lv)
        guide_mixer(ask_lv);
    else if (page != PG_HOME)
        guide_page(page);
    else if (chords_view())
        guide_chords();
    else
        guide_inst();
}
/* a tap of btn with the guide up: 1, it is dealt with. FX and PLAY do theirs going down, the others coming up. */
SMALL static APART int guide_tap(int btn, int down)
{
    static const int8_t PG[H1_NBTN] = {PG_FX, PG_KEYS, PG_ENV, PG_LFO, -3, PG_GLO, 0, -5, PG_ARP, PG_SEQ, 0, -2, 0, 0};
    int pg = PG[btn];
    if (!guide_on() || btn == H1_BTN_OCTDN || btn == H1_BTN_OCTUP || down != (btn == H1_BTN_FX || btn == H1_BTN_PLAY))
        return 0;
    if (btn == H1_BTN_HOME) {
        guide_close();
        return 1;
    }
    if ((btn == H1_BTN_PLAY || btn == H1_BTN_REC) &&
        (seq.write || seq.loop_state == LOOP_ARMED || seq.loop_state == LOOP_REC || seq.loop_state == LOOP_DUB)) {
        guide_close();                           /* (a take is waiting or on: these are its buttons) */
        return 0;
    }
    if (btn == H1_BTN_PLAY)
        guide_mixer(0);
    else if (pg < 0) {
        page = PG_HOME;
        guide_basics(-pg - 1);
    } else {
        if (page != pg || pg == PG_FX)           /* (FX again: MASTER FX, and round) */
            open_page(pg);
        if (page == PG_HOME)
            open_page(pg);
        guide_page(page);
    }
    return 1;
}
/* what is held has done its own: out of its way. PLAY held: the layer view, as ever */
SMALL static APART void guide_held(void)
{
    int i;
    if (ask && now - ask_ms > ASK_MS)
        ask = 0;
    for (i = 0; i < H1_NBTN && guide_on(); i++)
        if (btn_held >> i & 1u) {
            if (i == H1_BTN_PLAY && st.seq[6] && now - btn_ms[i] > 550u) {
                lv_play = lv_used = 1;
                lv_defer = 0;
                lv_key = -1;
                guide_close();
            } else if (i != H1_BTN_PLAY && btn_fired[i])
                guide_close();
        }
}
SMALL void h1_button(int btn, int down)
{
    if (btn < 0 || btn >= H1_NBTN)
        return;
    if (!down) {
        btn_held &= ~(1u << btn);
        if (btn == H1_BTN_PLAY) {
            layview_pin();
            if (lv_defer && !lv_used && !btn_fired[btn])
                play();
            if (!lv_pin)
                lv_play = 0;
            lv_defer = 0;
            lv_key = -1;
        }
        /* a button with a hold does its tap on the way up, and only if the hold never fired */
        if (btn_fired[btn] || guide_tap(btn, 0))
            return;
        if (btn == H1_BTN_REC && beat_live()) {  /* the 808: what is struck goes on the grid */
            beat_rec();
            toast(beat_recording() ? "BEAT REC" : "REC OFF", 0, 0, 0, -1);
        } else if (btn == H1_BTN_REC)
            eng_post(EV_REC, 0);
        if (btn == H1_BTN_GLO)
            open_page(PG_GLO);
        if (btn == H1_BTN_LFO)
            open_page(PG_LFO);
        if (btn == H1_BTN_ARP)
            open_page(PG_ARP);
        if (btn == H1_BTN_SEQ)
            open_page(PG_SEQ);
        if (btn == H1_BTN_HOME) {
            guide_ask();
            if (guide_on())
                return;
            if (page == PG_HOME && chords_live()) {
                chords_flip();                   /* CHORDS: the river, or the instrument's picture (and its knobs) */
                vis.fresh = 1;
            }
            if (page == PG_HOME && !chords_view())
                name_t = 0.0f;
            page = PG_HOME;
        }
        if (btn == H1_BTN_SAVE) {
            dirty = save_asked = 1;
            dirty_ms = now - 5000u;
            toast("SAVED", 0, 0, 0, -1);
        }
        if (btn == H1_BTN_SEL)
            open_page(PG_KEYS);
        if (btn == H1_BTN_ENV)
            open_page(PG_ENV);
        if (btn == H1_BTN_EDIT) {
            if (step_cursor_live())
                eng_post(EV_STEP_REST, 0);       /* writing steps: a rest */
            else if (page != PG_HOME) {          /* on a page: home, with the knob strip up (#49) */
                page = PG_HOME;
                st.hud = !beat_live() || st.hud;
                mark_dirty();
            } else if (beat_live()) {
                beat_page();
            } else {
                st.hud ^= 1;
                mark_dirty();
            }
        }
        return;
    }
    if (btn == H1_BTN_EDIT) {
        edit_at = master_raw;
        tap_n = -1;
    }
    btn_held |= 1u << btn;
    btn_ms[btn] = now;
    btn_fired[btn] = 0;
    if (clear_all) {                             /* asked "TAP REC: CLEAR ALL": REC clears, anything else is a no */
        clear_all = 0;
        if (btn == H1_BTN_REC) {
            btn_fired[btn] = 3;
            if (beat_live())
                beat_clear(1), mark_dirty();
            else
                eng_post(EV_CLEAR, 0);
            toast(beat_live() ? "BEAT CLEARED" : "ALL CLEARED", 0, 0, 0, -1);
            return;
        }
    }
    if (btn != H1_BTN_HOME)
        ask = 0;
    else if (!ask)
        ask_lv = (uint8_t)(lv_pin ? lv_tracks + 1 : 0);
    if (guide_tap(btn, 1))
        return;
    if (layview_button(btn))
        return;
    if (lv_pin && btn != H1_BTN_PLAY) {
        lv_pin = lv_play = 0;
        lv_used = 1;
        lv_key = -1;
    }
    if (slot_used && !lv_play && (btn == H1_BTN_REC || btn == H1_BTN_SAVE) &&
        (btn_held & (1u << H1_BTN_REC | 1u << H1_BTN_SAVE)) == (1u << H1_BTN_REC | 1u << H1_BTN_SAVE)) {
        btn_fired[H1_BTN_REC] = btn_fired[H1_BTN_SAVE] = 3;
        return;
    }
    /* SEQ and REC together: LAYERS. Whichever lands second makes the pair, and neither then does what
     * it does alone (a pair made after one of them has already done its hold does nothing). */
    if (btn == H1_BTN_SEQ || btn == H1_BTN_REC) {
        int other = btn == H1_BTN_SEQ ? H1_BTN_REC : H1_BTN_SEQ;
        if (btn_held & (1u << other)) {
            if (!btn_fired[other]) {
                st.seq[6] ^= 1;
                toast(st.seq[6] ? "LAYERS ON" : "LAYERS OFF", 0, 0, 0, -1);
                mark_dirty();
            }
            btn_fired[btn] = btn_fired[other] = 3;
            return;
        }
    }
    switch (btn) {
    case H1_BTN_FX: open_page(PG_FX); break;
    case H1_BTN_PLAY:
        lv_used = 0;
        lv_key = -1;
        lv_pin &= st.seq[6];
        lv_play = st.seq[6];                     /* LAYERS: held, the layer view */
        lv_defer = lv_play && seq_running();     /* (running: it stops on the way up, if PLAY was only tapped) */
        if (!lv_defer)
            play();
        break;
    case H1_BTN_OCTDN:
        octave((btn_held & (1u << H1_BTN_OCTUP)) ? 0 : -1);
        break;
    case H1_BTN_OCTUP:
        octave((btn_held & (1u << H1_BTN_OCTDN)) ? 0 : 1);
        break;
    default: break;
    }
}

/* how long ENV is held for each reset, in milliseconds */
#define HOLD_RESET_ALGO 900u
#define HOLD_RESET_INST 2200u
#define HOLD_RESET_ALL 4000u
#define HOLD_EDIT 350u                           /* EDIT held this long shows the instrument's volume, and is not a tap */
#define HOLD_USB 1000u                           /* OCT- and OCT+ held this long: USB host, or back to the computer */

static void (*usb_fn)(int on);
static int usb_host;
void h1_usb_host_fn(void (*fn)(int on)) { usb_fn = fn; }
int h1_usb_host(void) { return usb_host; }

/* a word from the port, shown as a toast: upper case, what the font has, at most 16 characters */
const char *h1_toast_now(void) { return toast_t < 1.25f ? toast_s : ""; }

SMALL void h1_toast(const char *text)
{
    int i = 0;
    for (; text && *text && i < 16; text++) {
        char c = *text;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.'))
            c = ' ';
        if (c == ' ' && (i == 0 || toast_s[i - 1] == ' '))
            continue;
        toast_s[i++] = c;
    }
    while (i > 0 && toast_s[i - 1] == ' ')
        i--;
    toast_s[i] = 0;
    toast_t = 0.0f;
    toast_pips = -1;
}

/* hold LFO: FREE, SYNC, KEY and round, RATE to what is nearest in speed at the tempo, so the sound goes on as it was */
static f32 ratio(f32 a, f32 b) { return a > b ? a / b : b / a; }
SMALL static APART void lfo_sync_flip(void)
{
    uint8_t *r = &st.ip[sound_inst()].lfo[1];
    f32 tick_hz = (f32)st.glo[0] * (96.0f / 60.0f), hz, best = 1e9f;
    int i, pick = 0;
    if (*r >= LFO_KEY)
        pick = *r - (int)LFO_KEY;
    else if (*r >= LFO_SYNC) {
        hz = tick_hz / (f32)lfo_div_ticks(*r - (int)LFO_SYNC);
        for (i = 0; i <= 100; i++)
            if (ratio(0.05f * exp2fx((f32)i * 0.09f), hz) < best) {
                best = ratio(0.05f * exp2fx((f32)i * 0.09f), hz);
                pick = i + (int)LFO_KEY;
            }
    } else {
        hz = 0.05f * exp2fx((f32)*r * 0.09f);
        for (i = 0; i < LFO_NDIV; i++)
            if (ratio(tick_hz / (f32)lfo_div_ticks(i), hz) < best) {
                best = ratio(tick_hz / (f32)lfo_div_ticks(i), hz);
                pick = i + (int)LFO_SYNC;
            }
    }
    *r = (uint8_t)pick;
    toast(pick >= (int)LFO_KEY ? "LFO KEY" : pick >= (int)LFO_SYNC ? "LFO SYNC" : "LFO FREE", 0, 0, 0, -1);
    mark_dirty();
}

SMALL static APART void holds(void)
{
    if (btn_held >> H1_BTN_PLAY & 1u)
        layview_pin();
    if (slot_hand() && !btn_fired[slot_btn()] && now - btn_ms[slot_btn()] > SLOT_HOLD_MS)
        btn_fired[slot_btn()] = 1;
    if (slot_view() && !slot_fresh) {
        int i;
        for (i = 0; i < H1_NSLOT; i++)
            slot_read(i);
        slot_fresh = 1;
    }
    if (!slot_hand())
        slot_down = -1, slot_fresh = 0;
    /* hold EDIT: the ring comes up with the volume of the instrument in hand, for SELECT to turn. (A
     * turn of SELECT before that does the same at once: h1_encoder.) */
    if ((btn_held & (1u << H1_BTN_EDIT)) && !btn_fired[H1_BTN_EDIT] && now - btn_ms[H1_BTN_EDIT] > HOLD_EDIT) {
        btn_fired[H1_BTN_EDIT] = 1;
        ring_show(RING_INST);
    }
    /* hold REC: clear. With LAYERS on, the newest layer of the instrument in hand (once it has none, what is
     * left of it), and held on to three seconds, the lot (as ENV resets a step further the longer it is held). */
    if ((btn_held & (1u << H1_BTN_REC)) && !btn_fired[H1_BTN_REC] && now - btn_ms[H1_BTN_REC] > 700u) {
        int lay = st.seq[6] ? eng_last_layer(st.inst) : 0;
        btn_fired[H1_BTN_REC] = 1;
        if (beat_live()) {                       /* the 808: the drum in hand's steps, and on, the whole beat */
            beat_clear(0);
            toast(beat_drum(), 0, 0, " CLEARED", -1);
            mark_dirty();
            btn_fired[H1_BTN_REC] = 2;
        } else if (lay) {
            eng_post(EV_CLEAR_LAY, lay);
            lv_toast(lay - 1, " CLEARED");
            btn_fired[H1_BTN_REC] = 2;
        } else if (st.seq[6] && eng_seq_has(st.inst)) {
            eng_post(EV_CLEAR, 1 + st.inst);
            toast(insts[st.inst]->name, 0, 0, " CLEARED", -1);
            btn_fired[H1_BTN_REC] = 2;           /* (and the lot, if it stays down) */
        } else if (st.seq[6]) {
            toast(insts[st.inst]->name, 0, 0, " EMPTY", -1);   /* nothing of this instrument's to clear */
            btn_fired[H1_BTN_REC] = 2;
        } else {
            eng_post(EV_CLEAR, 0);
            toast(st.seq[0] == SEQ_STEP ? "STEPS CLEARED" : "LOOP CLEARED", 0, 0, 0, -1);
        }
    }
    if ((btn_held & (1u << H1_BTN_REC)) && btn_fired[H1_BTN_REC] == 2 && now - btn_ms[H1_BTN_REC] > 3000u) {
        btn_fired[H1_BTN_REC] = 1;               /* the lot only once REC is pressed again: no clearing it all by
                                                  * holding a moment too long (#49) */
        clear_all_ms = now;
        clear_all = 1;
        toast(beat_live() ? "TAP REC: CLEAR BEAT" : "TAP REC: CLEAR ALL", 0, 0, 0, -1);
    }
    if (clear_all && now - clear_all_ms > 3000u)
        clear_all = 0;
    if ((btn_held & (1u << H1_BTN_SEQ)) && !btn_fired[H1_BTN_SEQ] && now - btn_ms[H1_BTN_SEQ] > 550u) {
        btn_fired[H1_BTN_SEQ] = 1;
        set_seq_mode(st.seq[0] == SEQ_STEP ? SEQ_LOOP : SEQ_STEP);
        toast(O_SEQMODE[st.seq[0]], 0, 0, 0, -1);
    }
    if ((btn_held & (1u << H1_BTN_LFO)) && !btn_fired[H1_BTN_LFO] && now - btn_ms[H1_BTN_LFO] > 550u) {
        btn_fired[H1_BTN_LFO] = 1;
        if (page != PG_LFO)
            open_page(PG_LFO);
        lfo_sync_flip();
    }
    if ((btn_held & (1u << H1_BTN_GLO)) && !btn_fired[H1_BTN_GLO] && now - btn_ms[H1_BTN_GLO] > 550u) {
        btn_fired[H1_BTN_GLO] = 1;
        st.seq[5] = (uint8_t)((st.seq[5] + 1u) % 3u);
        toast(O_CLICK[st.seq[5]], 0, 0, 0, -1);
        mark_dirty();
    }
    if ((btn_held & (1u << H1_BTN_ARP)) && !btn_fired[H1_BTN_ARP] && now - btn_ms[H1_BTN_ARP] > 550u) {
        int i;
        btn_fired[H1_BTN_ARP] = 1;
        i = chords_hold(page == PG_HOME);
        if (i == 2)
            toast("DRUMS: NO CHORDS", 0, 0, 0, -1);
        else {
            if (i)
                toast(chords_on() ? "CHORDS ON" : "CHORDS OFF", 0, 0, 0, -1);
            page = PG_HOME;
            vis.fresh = 1;
        }
    }
    /* hold ENV: back to how it came, a step further the longer it stays down. First the algorithm in
     * hand (its four knobs), then the instrument (every algorithm's knobs and its pages), then the lot. */
    if ((btn_held & (1u << H1_BTN_ENV)) && !btn_fired[H1_BTN_ENV] && now - btn_ms[H1_BTN_ENV] > HOLD_RESET_ALGO) {
        int i;
        btn_fired[H1_BTN_ENV] = 1;
        knobs_default(st.inst, st.ip[st.inst].algo);
        if (beat_live())
            beat_sounds(beat_hand());
        for (i = 0; i < 4; i++)
            knob_touch[i] = 0.0f;                /* (the strip shows where they went) */
        toast(beat_live() ? beat_drum() : algo_name(st.inst, st.ip[st.inst].algo), 0, 0, " RESET", -1);
        mark_dirty();
    }
    if ((btn_held & (1u << H1_BTN_ENV)) && btn_fired[H1_BTN_ENV] == 1 && now - btn_ms[H1_BTN_ENV] > HOLD_RESET_INST) {
        int alg = st.ip[st.inst].algo, i;
        btn_fired[H1_BTN_ENV] = 2;
        {
            uint8_t m1 = st.ip[st.inst].mix[1], m2 = st.ip[st.inst].mix[2];
            st.ip[st.inst] = insts[st.inst]->def;
            st.ip[st.inst].mix[1] = m1;          /* (CHORDS' knobs, LIVE's pan and MASTER FX are kept in there: not */
            st.ip[st.inst].mix[2] = m2;          /* the instrument's) */
        }
        if (beat_live())
            beat_sounds(-1);
        knobs_default(st.inst, -1);
        vis.algo_prev = alg;
        vis.algo = st.ip[st.inst].algo;
        vis.algo_t = 0.0f;
        for (i = 0; i < 4; i++)
            knob_touch[i] = 0.0f;
        toast(insts[st.inst]->name, 0, 0, " RESET", -1);
        mark_dirty();
    }
    if ((btn_held & (1u << H1_BTN_ENV)) && btn_fired[H1_BTN_ENV] == 2 && now - btn_ms[H1_BTN_ENV] > HOLD_RESET_ALL) {
        int i;                                   /* still held: everything, as it was the first time it was switched on */
        btn_fired[H1_BTN_ENV] = 3;
        for (i = 0; i < NINST; i++) {
            st.ip[i] = insts[i]->def;
            knobs_default(i, -1);
        }
        beat_sounds(-1);
        st.keys[0] = st.keys[1] = st.keys[2] = st.keys[3] = 0;
        st.glo[0] = 112;
        st.glo[1] = 0;
        st.glo[2] = 50;
        st.glo[3] = 100;
        st.octave = 0;
        st.hud = 0;
        chords_reset();
        mfx_unpack();                            /* (the instruments' defaults have zeros there: as new) */
        eng_post(EV_UNLATCH, 0);
        toast("ALL RESET", 0, 0, 0, -1);
        mark_dirty();
    }
    if ((btn_held & (1u << H1_BTN_HOME)) && !btn_fired[H1_BTN_HOME] && now - btn_ms[H1_BTN_HOME] > 700u) {
        btn_fired[H1_BTN_HOME] = 1;
        chords_stop();
        chords_forget();
        eng_post(EV_PANIC, 0);
        toast("HUSH", 0, 0, 0, -1);
        batt_shown = 1;
        batt_boot = 0;
        batt_from = now;
    }
    /* OCT- and OCT+ held together for a second: the USB port plays host to a keyboard, or goes back to the
     * computer. (A tap of both is the middle octave, as it was.) Never saved: every start is a USB device. */
    if ((btn_held & (1u << H1_BTN_OCTDN)) && (btn_held & (1u << H1_BTN_OCTUP)) &&
        !btn_fired[H1_BTN_OCTDN] && !btn_fired[H1_BTN_OCTUP] &&
        now - btn_ms[H1_BTN_OCTDN] > HOLD_USB && now - btn_ms[H1_BTN_OCTUP] > HOLD_USB) {
        btn_fired[H1_BTN_OCTDN] = btn_fired[H1_BTN_OCTUP] = 1;
        if (usb_fn) {
            usb_host = !usb_host;
            usb_fn(usb_host);
            toast(usb_host ? "USB HOST" : "USB COMPUTER", 0, 0, 0, -1);
        } else
            toast("NO USB HOST", 0, 0, 0, -1);
    }
}

SMALL static void set_algo(int a)
{
    InstParams *ip = &st.ip[st.inst];
    a = (a % NALGOS(st.inst) + NALGOS(st.inst)) % NALGOS(st.inst);
    if (a == ip->algo)
        return;
    if (beat_live() && (btn_held & (1u << H1_BTN_HOME))) {     /* HOME held: a copy of the beat goes along */
        a = beat_copy(a == ((ip->algo + 7) & 7) ? -1 : 1);
        btn_fired[H1_BTN_HOME] = 3;
        ip->algo = (uint8_t)a;
        beat_let_go();
        toast("COPIED TO ", a + 1, 1, 0, -1);
        mark_dirty();
        return;
    }
    beat_let_go();
    vis.algo_prev = ip->algo;
    ip->algo = (uint8_t)a;
    vis.algo = a;
    vis.algo_t = 0.0f;
    if (!band_view())                            /* (its picture says it) */
        toast(algo_name(st.inst, a), 0, 0, 0, a);
    mark_dirty();
}

SMALL static void set_tempo(int bpm)
{
    st.glo[0] = (uint8_t)iclamp(bpm, 40, 240);
    toast(0, st.glo[0], 1, " BPM", -1);
    mark_dirty();
}

SMALL static void goto_page(int pg)
{
    pg = ((pg - 1) % (NPAGE - 1) + (NPAGE - 1)) % (NPAGE - 1) + 1;
    if (pg == page)
        return;
    page = PG_HOME;                              /* (so open_page does not read it as a toggle) */
    open_page(pg);
}

SMALL static void set_knob(int i, int v)
{
    uint8_t *k = &KNOBS_NOW(st.inst)[i], was = *k;
    *k = (uint8_t)iclamp(v, 0, 100);
    knob_taken(i, was);
    knob_touch[i] = 0.0f;
    mark_dirty();
    if (*k != was && eng_midi_fn)                /* out as CC 20-23, as they come in */
        eng_mout3(0xB0u, (uint8_t)(20 + i), (uint8_t)((*k * 127 + 50) / 100));
}

static int beat_view(void) { return page == PG_HOME && beat_live(); }
static int chord_knobs(void) { return layview_on() || (page == PG_HOME && (chords_view() || beat_live())); }
/* the home knobs when they are not the instrument's: CHORDS', the 808's drum in hand's, or
 * the mixer's (on any page) */
static const char *over_knob(int i, int *v, int *max, const char **t)
{
    return layview_on() ? mix_knob(i, v, max, t) : beat_live() ? beat_knob(i, v, max, t) : chords_knob(i, v, max, t);
}
SMALL static APART void set_chord(int i, int v)
{
    const char *was, *is;
    int x, max;
    if (layview_on()) {
        mix_turn(i, v);
        return;
    }
    over_knob(i, &x, &max, &was);
    if (beat_live())
        beat_turn(i, v);
    else
        chords_turn(i, v);
    over_knob(i, &x, &max, &is);
    knob_touch[i] = 0.0f;
    mark_dirty();
    if (is && is != was && !beat_live())
        toast(is, 0, 0, 0, -1);
}

SMALL static APART void set_param(int i, int v)
{
    const ParamDef *p = page_param(page, i);
    uint8_t *q = page_value(page, i);
    v = pos_value(page, i, iclamp(v, p->min, p->max));
    active_col = i;
    if (v == *q)
        return;
    if (page == PG_SEQ && i == 0) {
        set_seq_mode(v);
        return;
    }
    if (page == PG_MIDI && i == OPT_CHAN)
        eng_mout3(0xB0u, 123u, 0u);              /* (what was sent on the old channel is let go there) */
    *q = (uint8_t)v;
    if (page == PG_SEQ && i == 1 && st.seq[0] == SEQ_STEP && st.seq[6])
        eng_step_bars(1 << imin(v, 6));          /* (the one in hand's: the others keep their length) */
    if (page == PG_KEYS && i == 3 && v != 1)
        eng_post(EV_UNLATCH, 0);
    if (page == PG_MIDI || page == PG_SETUP || page == PG_PLAY) {
        opt_pack();
        if (page == PG_MIDI && i == OPT_PEDAL && !v)
            eng_post(EV_SUSTAIN, 0);             /* (a pedal down when it was switched off lets go) */
        if (page == PG_MIDI && i == OPT_BEND && !v)
            eng_bend = 0.0f;
        if (page == PG_MIDI && i == OPT_WHEEL && !v)
            eng_wheel = 0.0f;
    }
    if (page == PG_MASTER)
        mfx_pack();
    if (page == PG_ARP)
        chords_pack();                           /* (STRUM is there) */
    mark_dirty();
}

SMALL void h1_encoder(int enc, int d)
{
    if (!d || enc < 0 || enc >= H1_NENC)
        return;
    mvs_ask = 0;
    switch (enc) {
    case H1_ENC_PRESET:
        set_instrument(inst_at(((inst_turn(st.inst) + d) % NINST + NINST) % NINST));
        if (guide_on())
            guide_inst();
        break;
    case H1_ENC_ALGO:
        set_algo(st.ip[st.inst].algo + d);
        break;
    case H1_ENC_SELECT:
        if (lv_play) {                           /* the layer view: the mixer, or TRACKS */
            lv_used = lv_key_fired = 1;
            if (lv_key >= 0)                     /* (a key held: MOVES opens on its layer) */
                mvs_lay = lv_key, mvs_ms = 0;
            mvs_ask = 0;
            lv_tracks = iclamp(lv_tracks + (d > 0 ? 1 : -1), LV_MIX, LV_MOVES);
        }
        else if (btn_held & (1u << H1_BTN_EDIT)) {    /* EDIT held: the instrument's volume, on any page */
            btn_fired[H1_BTN_EDIT] = 1;
            set_inst_vol(INST_VOL(st.inst) + accel(enc, d));
        } else if (guide_on())
            guide_turn(d > 0 ? 1 : -1);
        else if (step_cursor_live())
            eng_post(EV_STEP_MOVE, iclamp(d, -100, 100) + 128);
        else if (page == PG_HOME)
            set_tempo(st.glo[0] + accel(enc, d));
        else
            goto_page(page + (d > 0 ? 1 : -1));
        break;
    default: {
        int i = enc - H1_ENC_K1;
        if (guide_on() && !guide_knobs())
            break;
        if (chord_knobs()) {
            const char *t;
            int x, max;
            over_knob(i, &x, &max, &t);
            set_chord(i, x + (max < 50 ? d : accel(enc, d)));
        } else if (page == PG_HOME && st.inst == I_BAND && i == 2)     /* (BAND's KEYS: a click is an instrument, round and round) */
            set_knob(i, (((imin(KNOBS_NOW(I_BAND)[2] * 12 / 100, 11) + d) % 12 + 12) % 12 * 100 + 11) / 12);
        else if (page == PG_HOME)
            set_knob(i, KNOBS_NOW(st.inst)[i] + accel(enc, d));
        else {
            const ParamDef *p = page_param(page, i);
            int step = p->kind == PK_ENUM || (p->kind == PK_INT && p->max - p->min < 16) ? d : accel(enc, d);
            set_param(i, param_pos(page, i) + step);
        }
        break;
    }
    }
}

/* ---- every knob as a number: what it is tied to right now, and setting it outright. The
 * simulator's sliders use this; the device only ever turns encoders. -------------------------- */
SMALL int h1_control(int enc, int *lo, int *hi, const char **name, const char **text)
{
    static char buf[H1_NENC][20];
    int v = 0, a = 0, b = 0;
    const char *nm = "", *tx = "";
    char *d;
    if (enc < 0 || enc >= H1_NENC)
        return 0;
    d = buf[enc];
    d[0] = 0;
    tx = d;
    switch (enc) {
    case H1_ENC_PRESET:
        v = inst_turn(st.inst); b = NINST - 1; nm = "PRESETS"; tx = insts[st.inst]->name;
        break;
    case H1_ENC_ALGO:
        v = st.ip[st.inst].algo; b = NALGOS(st.inst) - 1; nm = "ALGORITHM"; tx = algo_name(st.inst, v);
        break;
    case H1_ENC_SELECT:
        if ((btn_held & (1u << H1_BTN_EDIT)) && btn_fired[H1_BTN_EDIT]) {     /* (held, not on its way to a tap) */
            v = INST_VOL(st.inst); b = 100; nm = "VOLUME";
            put_i(d, v);
        } else if (step_cursor_live()) {
            v = seq.cursor + 1; a = 1; b = seq.nsteps; nm = "STEP";
            put_i(d, v);
        } else if (page == PG_HOME) {
            v = st.glo[0]; a = 40; b = 240; nm = "TEMPO";
            put_s(put_i(d, v), " BPM");
        } else {
            v = page; a = 1; b = NPAGE - 1; nm = "PAGE"; tx = pages[page].title;
        }
        break;
    default: {
        int i = enc - H1_ENC_K1;
        if (chord_knobs()) {
            const char *t;
            nm = over_knob(i, &v, &b, &t);
            if (t) tx = t;
            else put_i(d, v);
        } else if (page == PG_HOME) {
            v = KNOBS_NOW(st.inst)[i]; b = 100; nm = insts[st.inst]->knob[i];
            put_i(d, v);
        } else {
            const ParamDef *p = page_param(page, i);
            v = param_pos(page, i); a = p->min; b = p->max; nm = p->name;
            value_text(page, i, d);
        }
        break;
    }
    }
    if (lo) *lo = a;
    if (hi) *hi = b;
    if (name) *name = nm;
    if (text) *text = tx;
    return v;
}

SMALL void h1_control_set(int enc, int v)
{
    if (enc < 0 || enc >= H1_NENC)
        return;
    switch (enc) {
    case H1_ENC_PRESET:
        v = inst_at(iclamp(v, 0, NINST - 1));
        if (v != st.inst)
            set_instrument(v);
        break;
    case H1_ENC_ALGO: set_algo(iclamp(v, 0, NALGOS(st.inst) - 1)); break;
    case H1_ENC_SELECT:
        if (btn_held & (1u << H1_BTN_EDIT)) {
            btn_fired[H1_BTN_EDIT] = 1;
            if (iclamp(v, 0, 100) != INST_VOL(st.inst))
                set_inst_vol(v);
        } else if (step_cursor_live()) {
            int dlt = iclamp(v, 1, seq.nsteps) - 1 - seq.cursor;
            if (dlt) {
                eng_post(EV_STEP_MOVE, dlt + 128);
                seq.cursor += dlt;               /* (until the engine says so itself) */
            }
        } else if (page == PG_HOME) {
            if (iclamp(v, 40, 240) != st.glo[0])
                set_tempo(v);
        } else
            goto_page(iclamp(v, 1, NPAGE - 1));
        break;
    default:
        if (chord_knobs())
            set_chord(enc - H1_ENC_K1, v);
        else if (page == PG_HOME) {
            if (iclamp(v, 0, 100) != KNOBS_NOW(st.inst)[enc - H1_ENC_K1])
                set_knob(enc - H1_ENC_K1, v);
        } else
            set_param(enc - H1_ENC_K1, v);
        break;
    }
}

/* ---- palette ---------------------------------------------------------------------------- */
SMALL static APART void build_palette(void)
{
    uint8_t ink[3] = {st.ink[st.inst][0], st.ink[st.inst][1], st.ink[st.inst][2]};
    f32 bright = (f32)st.glo[3] * 0.01f;
    int i;
    if (page == PG_HOME && chords_view())
        chords_ink(ink);                         /* CHORDS: the chord's colour */
    if (pal_key[0] == ink[0] && pal_key[1] == ink[1] && pal_key[2] == ink[2] && pal_key[3] == st.glo[3] && pal_key[4])
        return;
    pal_key[0] = ink[0]; pal_key[1] = ink[1]; pal_key[2] = ink[2]; pal_key[3] = st.glo[3]; pal_key[4] = 1;
    for (i = 0; i < 256; i++) {
        f32 x = (f32)i * (1.0f / 255.0f);
        f32 v = lerpf(x, sqrtfx(x), 0.3f) * bright;          /* a little lift so thin strokes hold up */
        uint32_t r = (uint32_t)((f32)ink[0] * v * (31.0f / 255.0f) + 0.5f);
        uint32_t g = (uint32_t)((f32)ink[1] * v * (63.0f / 255.0f) + 0.5f);
        uint32_t b = (uint32_t)((f32)ink[2] * v * (31.0f / 255.0f) + 0.5f);
        pal[i] = (uint16_t)((r << 11) | (g << 5) | b);
    }
    force_full = 1;
}

/* ---- drawing ---------------------------------------------------------------------------- */
SMALL static void draw_name(void)
{
    const char *name = insts[st.inst]->name;
    f32 t = name_t, size, w, a, y, scale;
    if (t > 1.05f)
        return;
    size = 78.0f;
    w = g_text_w(name, size);
    if (w > 204.0f)
        size *= 204.0f / w;
    scale = 1.0f + 0.14f * (1.0f - ease_out(t / 0.14f));
    a = t < 0.6f ? 1.0f : 1.0f - smooth01((t - 0.6f) / 0.45f);
    size *= scale;
    y = 120.0f - size * 0.5f;
    if (t < 0.075f) {                            /* the flash: a white band, the name cut out of it */
        g_mode(G_PAINT);
        g_rect(0.0f, y - 16.0f, 240.0f, size + 32.0f, 1.0f);
        g_text(120.0f, y, name, size, maxf(3.0f, size * 0.13f), 0.0f, 1);
        g_mode(G_MAX);
        return;
    }
    g_mode(G_PAINT);                             /* a soft black halo keeps the letters clear of the art */
    g_text(120.0f, y, name, size, maxf(3.0f, size * 0.13f) + 7.0f, 0.0f, 1);
    g_mode(G_MAX);
    g_dim(a);
    g_text(120.0f, y, name, size, maxf(3.0f, size * 0.13f), 1.0f, 1);
    g_dim(1.0f);
}

SMALL static APART void draw_still(void)
{
    fit_text(120.0f, 92.0f, insts[st.inst]->name, 40.0f, 200.0f, 0.9f);
    fit_text(120.0f, 146.0f, algo_name(st.inst, st.ip[st.inst].algo), 14.0f, 200.0f, 0.5f);
}

SMALL static void draw_hud(void)
{
    const InstDef *in = insts[st.inst];
    int i, lay = 0;
    if (st.seq[6] && seq.loop_state == LOOP_PLAY && !chords_view())   /* the knobs its newest layer moves: a dot each */
        lay = eng_last_layer(st.inst);
    if (lay && MOVES_OFF(lay - 1))
        lay = 0;
    for (i = 0; i < 4 && lay; i++)
        if ((eng_moves(lay) >> i & 1) && mv_now[lay - 1][i] && !st.hud && knob_touch[i] > 1.4f) {
            f32 x = 8.0f + (f32)i * 58.0f;
            g_mode(G_PAINT);
            g_rect(x - 4.0f, 0.0f, 58.0f, 13.0f, 0.0f);
            g_mode(G_MAX);
            g_line(x, 7.0f, x + 50.0f, 7.0f, 2.0f, 0.3f);
            g_disc(x + 0.5f * (f32)(mv_now[lay - 1][i] - 1), 7.0f, 3.6f, 1.0f);
        }
    for (i = 0; i < 4; i++) {
        f32 a = st.hud ? 0.9f : 1.0f - smooth01((knob_touch[i] - 0.9f) / 0.5f);
        f32 x0 = 8.0f + (f32)i * 58.0f, w = 50.0f, v = vk[i];
        const char *nm = in->knob[i];
        if (chords_view()) {
            const char *t;
            int x, max;
            nm = chords_knob(i, &x, &max, &t);
            v = (f32)x / (f32)max;
        }
        if (a <= 0.01f)
            continue;
        g_mode(G_PAINT);
        g_rect(x0 - 4.0f, 0.0f, w + 8.0f, 30.0f, 0.0f);
        g_mode(G_MAX);
        g_dim(a);
        g_line(x0, 7.0f, x0 + w, 7.0f, 2.0f, 0.3f);
        g_line(x0, 7.0f, x0 + w * v, 7.0f, 4.0f, 1.0f);
        fit_text(x0 + w * 0.5f, 15.0f, nm, 10.0f, w, 1.0f);
        g_dim(1.0f);
    }
}

void ui_say(const char *s) { toast(s, 0, 0, 0, -1); }
int ui_told(void) { return toast_s[0] && toast_t < 1.24f; }
SMALL static void draw_toast(void)
{
    f32 a = 1.0f - smooth01((toast_t - 0.9f) / 0.35f), y = 206.0f, w;
    int i;
    if (a <= 0.01f || !toast_s[0])
        return;
    w = g_text_w(toast_s, 15.0f);
    if (tempo_on && vis.beat < 0.075f * (f32)st.glo[0] / 60.0f) {   /* the beat: as a name comes up, 75 ms */
        g_mode(G_PAINT);
        g_rect(120.0f - w * 0.5f - 10.0f, y - 8.0f, w + 20.0f, 31.0f, 1.0f);
        g_text(120.0f, y, toast_s, 15.0f, 2.0f, 0.0f, 1);
        g_mode(G_MAX);
        return;
    }
    g_mode(G_PAINT);
    g_rect(120.0f - w * 0.5f - 10.0f, y - 8.0f, w + 20.0f, toast_pips >= 0 ? 42.0f : 31.0f, 0.0f);
    g_mode(G_MAX);
    g_dim(a);
    g_text(120.0f, y, toast_s, 15.0f, 2.0f, 1.0f, 1);
    if (toast_pips >= 0)
        for (i = 0; i < NALGOS(st.inst); i++) {
            f32 x = 120.0f + ((f32)i - 0.5f * (f32)(NALGOS(st.inst) - 1)) * 11.0f;
            if (i == toast_pips) g_disc(x, y + 26.0f, 3.2f, 1.0f);
            else g_disc(x, y + 26.0f, 1.4f, 0.55f);
        }
    g_dim(1.0f);
}

/* Everything drawn so far inside a disc, taken down to k (0..1): what is in front of it stands clear. */
SMALL static void shade_disc(f32 cx, f32 cy, f32 r, f32 k)
{
    int k256 = (int)(sat(k) * 256.0f), y, x, y0 = imax(0, ifloor(cy - r)), y1 = imin(FB_H - 1, ifloor(cy + r) + 1);
    if (k256 >= 256)
        return;
    for (y = y0; y <= y1; y++) {
        f32 dy = (f32)y - cy, hw2 = r * r - dy * dy, hw;
        int xa, xb;
        uint8_t *row = &g_fb[y * FB_W];
        if (hw2 <= 0.0f)
            continue;
        hw = sqrtfx(hw2);
        xa = imax(0, ifloor(cx - hw + 0.5f));
        xb = imin(FB_W - 1, ifloor(cx + hw + 0.5f));
        for (x = xa; x <= xb; x++)
            row[x] = (uint8_t)((row[x] * k256) >> 8);
        if ((y & 15) == 0)
            G_POLL();
    }
}

/* The volume, while it is turned: a ring in the middle of the screen that fills the way a knob turns,
 * from seven o'clock round to five, with the number inside it and whose volume it is under that:
 * GLOBAL (MASTER) or INSTRUMENT (the one in hand: EDIT held, and SELECT or MASTER). It stays up while EDIT is
 * held. The picture behind it sits back while it is up. */
SMALL static void draw_volume(f32 dt)
{
    const char *label = ring_kind == RING_INST ? "INSTRUMENT" : "GLOBAL";
    const f32 cx = 120.0f, cy = 120.0f, t0 = 0.375f, sweep = 0.75f, nsz = 30.0f, nw = 3.9f;
    f32 a, r, x, te, lsz = 9.0f, lw;
    char num[8];
    if ((btn_held & (1u << H1_BTN_EDIT)) && btn_fired[H1_BTN_EDIT] == 1 && name_t >= 1.05f) {   /* (3: it did something else) */
        /* EDIT is held: the instrument's ring stays, and comes back once another volume's ring or a
         * new instrument's name has had its moment */
        if (ring_t >= RING_STAYS + 0.4f)
            ring_show(RING_INST);
        else if (ring_kind == RING_INST)
            ring_t = 0.0f;
    }
    if (!ring_kind || ring_t >= RING_STAYS + 0.4f)
        return;
    spring(&ring_x, &ring_v, ring_value(ring_kind), 40.0f, dt);
    a = 1.0f - smooth01((ring_t - RING_STAYS) / 0.4f);
    if (a <= 0.01f)
        return;
    x = sat(ring_x);
    te = t0 + sweep * x;
    r = 60.0f - 5.0f * (1.0f - ease_out(ring_up / 0.14f));    /* it opens a little as it comes up */
    put_i(num, (int)(ring_value(ring_kind) * 100.0f + 0.5f));
    lw = g_text_w(label, lsz);
    if (lw > 86.0f)
        lsz *= 86.0f / lw;

    shade_disc(cx, cy, r + 17.0f, 1.0f - 0.86f * a * sat(ring_up / 0.09f));
    g_mode(G_MAX);
    g_dim(a);
    g_arc(cx, cy, r, t0, t0 + sweep, 2.0f, 0.3f);
    if (x > 0.002f)
        g_arc(cx, cy, r, t0, te, 8.0f, 1.0f);
    g_disc(cx + r * cos_turns(te), cy + r * sin_turns(te), 6.5f, 1.0f);        /* where the volume stands */
    if (ring_kind == RING_GLOBAL && glob_held >= 0) {                          /* and the knob, until it picks it up */
        f32 tk = t0 + sweep * (f32)vol_seen * 0.001f, rk = r + 11.0f;      /* (outside the ring: seen on either side) */
        g_disc(cx + rk * cos_turns(tk), cy + rk * sin_turns(tk), 3.0f, 0.9f);
    }
    g_text(cx, cy - 20.0f, num, nsz, nw, 1.0f, 1);
    g_text(cx, cy + 19.0f, label, lsz, 1.3f, 0.8f, 1);
    g_dim(1.0f);
}

/* a tiny rounded square: the settings pages' map of the panel's buttons */
SMALL static void rsquare(f32 x, f32 y, f32 sz, f32 a)
{
    g_rect(x + 1.0f, y, sz - 2.0f, sz, a);
    g_rect(x, y + 1.0f, sz, sz - 2.0f, a);
}

/* A take over the loop: the loop's bars along the bottom, what is being recorded filling in where it will be, and a
 * moment longer, once it is, where it went. */
SMALL static void strip_fill(f32 px, f32 from, f32 len, f32 l)
{
    f32 x = px * from, w = px * minf(len, l - from);
    if (w > 0.5f)
        g_rect(x + 1.0f, 226.0f, w, 8.0f, 0.75f);
    if (from + len > l + 0.01f)
        g_rect(1.0f, 226.0f, px * (from + len - l), 8.0f, 0.75f);
}
/* a take with a knob turned in it: the line it draws, along the loop */
SMALL static APART int draw_turn(void)
{
    int lay, lane, x, v, n, low = layview_on();  /* (under the mixer's knobs: lower, and no numbers) */
    f32 l = maxf(1.0f, seq.lbars), px = 239.0f / l, was = -1.0f, h, y = low ? 218.0f : 210.0f;
    char b[8];
    Walk w;
    if (!eng_move_hand(&lay, &lane) || l > 64.5f)
        return 0;
    g_mode(G_PAINT);
    g_rect(0.0f, low ? 215.0f : 196.0f, 240.0f, 44.0f, 0.0f);
    g_mode(G_MAX);
    n = (int)(l + 0.5f);
    for (x = 0; x <= n; x++) {
        if (n > 16 && x % 4)
            continue;
        g_rect((f32)ifloor(px * (f32)x), y, 1.0f, 240.0f - y, x % 4 ? 0.25f : 0.5f);
        if (!low && x < n && (n <= 8 || x % 4 == 0)) {
            put_i(b, x + 1);
            g_text(px * ((f32)x + 0.5f), 199.0f, b, 8.0f, 1.4f, (int)seq.lat == x ? 1.0f : 0.45f, 1);
        }
    }
    walk_from(&w, lay, lane, 1);
    for (x = 0; x < 240; x += 2) {
        if ((v = walk_to(&w, (int)((f32)x / px * (f32)seq_bar_ticks()))) < 0)
            continue;
        if ((f32)x > px * seq.lat)               /* (as far as it has got, this time round) */
            break;
        h = 238.0f - (238.0f - y - 2.0f) * 0.01f * (f32)v;
        g_line((f32)x, was < 0.0f ? h : was, (f32)x + 2.0f, h, 2.4f, 1.0f);
        was = h;
    }
    g_rect(px * minf(seq.lat, l), y - 2.0f, 2.0f, 242.0f - y, 1.0f);
    return 1;
}
SMALL static APART void draw_strip(int rec)
{
    f32 l = maxf(1.0f, seq.lbars), px = 239.0f / l, from = rec ? seq.from : (f32)seq.take_at, len;
    int n = (int)(l + 0.5f), gap = 1, i, last;
    char b[8];
    g_mode(G_PAINT);
    g_rect(0.0f, 220.0f, 240.0f, 20.0f, 0.0f);
    g_mode(G_MAX);
    while (n / gap > 16)
        gap *= 2;
    for (i = 0; i <= n; i += gap)
        g_rect((f32)ifloor(px * (f32)i), 224.0f, 1.0f, 12.0f, i % (4 * gap) ? 0.25f : 0.5f);
    if (from >= 0.0f) {
        from -= (f32)ifloor(from / l) * l;
        len = rec ? seq.lat - from : (f32)seq.take_len;
        if (len < 0.0f)
            len += rec && len > -0.2f ? 0.0f : l;    /* (a note just before the bar: the bar is to come) */
        if (len > 0.0f)
            strip_fill(px, from, minf(len, l), l);
        last = (int)(from + maxf(len - 0.01f, 0.0f));
        for (i = (int)from; i <= last && i < (int)from + n; i++)
            if (i == (int)from || (i == last && px >= 14.0f) || px >= 20.0f) {   /* (the first and the last, or all with room for them) */
                f32 x = px * ((f32)(i % n) + 0.5f);
                put_i(b, i % n + 1);
                x = clampf(x, 7.0f, 233.0f);
                g_mode(G_PAINT);
                g_rect(x - 9.0f, 211.0f, 18.0f, 11.0f, 0.0f);
                g_mode(G_MAX);
                g_text(x, 213.0f, b, 8.0f, 1.4f, 1.0f, 1);
            }
    }
    g_rect(px * minf(seq.lat, l), 221.0f, 2.0f, 18.0f, 1.0f);
}

/* The sequencer's mark, along the very bottom. Loop: a line that fills as the loop goes round (a FREE take:
 * as each bar goes, with the count of its bars by the REC dot).
 * Step: one notch a step, split into bars, a little taller on the beats; a step that holds notes
 * stands up, with a line as far as a long one goes, the one sounding is brightest, and the write cursor blinks under a dot. */
SMALL static void draw_seq_mark(void)
{
    int s = seq.loop_state, i, n, pb, show, till = 0;
    f32 gap, pitch, w, x;
    if (seq.mode == SEQ_LOOP) {
        if (s == LOOP_EMPTY || s == LOOP_IDLE)
            return;
        if (s == LOOP_ARMED) {
            f32 a = beat_pulse();
            if (a > 0.0f)
                g_disc(228.0f, 228.0f, 4.0f, a);
            return;
        }
        if (st.seq[6] && (s == LOOP_DUB || strip_t < 1.25f)) {
            i = s == LOOP_DUB && draw_turn();
            if (!i)
                draw_strip(s == LOOP_DUB);
            if (s == LOOP_DUB && !(i && layview_on()))
            {
                g_mode(G_PAINT);
                g_disc(230.0f, i ? 187.0f : 212.0f, 7.0f, 0.0f);
                g_mode(G_MAX);
                g_disc(230.0f, i ? 187.0f : 212.0f, 4.0f, 1.0f);
            }
            return;
        }
        g_line(0.0f, 238.5f, 240.0f * seq.loop_pos, 238.5f, 2.0f, s == LOOP_PLAY ? 0.6f : 1.0f);
        if (s != LOOP_PLAY)
            g_disc(228.0f, 228.0f, 4.0f, 1.0f);
        if (seq.free_bars) {                     /* a FREE take: the line is its bar, and the bars so far */
            char b[12];
            put_i(b, seq.free_bars);
            g_text(219.0f, 224.0f, b, 9.0f, 1.2f, 1.0f, 2);
        }
        if (st.seq[6])                           /* LAYERS: a dot a layer, the one being recorded blinking */
            for (i = 0; i < layers_n && i < NLAYER; i++) {
                int rec = layer_rec_was && i == layers_n - 1;
                g_disc(8.0f + (f32)i * 7.0f, 230.0f, 2.2f, rec ? 0.3f + 0.7f * beat_pulse() : 0.75f);
            }
        return;
    }
    n = seq.nsteps;
    pb = seq.per_bar;
    show = seq.playing || seq.write || page == PG_SEQ;
    for (i = 0; i < n && !show; i++)
        show = eng_step_own(i);
    if (!show || n < 1)
        return;
    gap = seq.bars > 1 ? 5.0f : 0.0f;
    pitch = (232.0f - gap * (f32)(seq.bars - 1)) / (f32)n;
    w = clampf((f32)ifloor(pitch - 1.0f), 1.0f, 3.0f);
    for (i = 0; i < n; i++) {
        int acc = seq_accent((i % pb) * seq_grid_ticks()), full = eng_step_own(i);
        int at = seq.playing && i == seq.at, cur = seq.write && !seq.playing && i == seq.cursor;
        f32 h = full ? 7.0f : (acc == 2 ? 4.0f : (acc ? 3.0f : 2.0f)), a = full ? 0.85f : (acc ? 0.5f : 0.3f);
        x = 4.0f + (f32)i * pitch + gap * (f32)(i / pb) + (pitch - w) * 0.5f;
        x = (f32)ifloor(x + 0.5f);
        if (full > 1) {                          /* a long one: along to its last step */
            int e = imin(i + full, n) - 1;
            f32 to = 4.0f + ((f32)e + 0.8f) * pitch + gap * (f32)(e / pb);
            g_mode(G_PAINT);
            g_rect(x, 235.0f, to - x + 1.0f, 5.0f, 0.0f);
            g_mode(G_MAX);
            g_rect(x, 236.0f, to - x, 3.0f, 0.7f);
        }
        if (i < till && !full && !cur && !at)
            continue;                            /* (under one: just the line) */
        till = imax(till, i + full);
        if (at) {
            h = full ? 10.0f : 5.0f;
            a = 1.0f;
        }
        if (cur) {
            f32 bl = 0.45f + 0.55f * (fractf(tsec * 2.2f) < 0.6f ? 1.0f : 0.0f);
            h = maxf(h, 4.0f);
            a = maxf(a, bl);
            g_mode(G_PAINT);
            g_disc(x + w * 0.5f - 0.5f, 224.0f, 3.0f, 0.0f);
            g_mode(G_MAX);
            g_disc(x + w * 0.5f - 0.5f, 224.0f, 1.6f, 1.0f);
        }
        g_mode(G_PAINT);                         /* a hair of black round each notch keeps it clear of the art */
        g_rect(x - 1.0f, 238.0f - h, w + 2.0f, h + 2.0f, 0.0f);
        g_mode(G_MAX);
        g_rect(x, 239.0f - h, w, h, a);
    }
}

/* The LFO page's mark, right of its title: a cycle of the shape, as tall as DEPTH lets it be (a faint full one
 * behind), and a dot riding it where the LFO is now (with KEY, a bar at the start a note sends it back to). STEP and DRIFT are random, and move on once a cycle: theirs
 * is four cycles of what the LFO did, written in as the dot sweeps on. */
#define LFO_PTS 33
SMALL static void draw_lfo_mark(f32 x, f32 y, f32 a)
{
    static f32 seen[LFO_PTS];
    static int seen_shape = -1, seen_at = -1, cyc;
    static f32 ph_was;
    const uint8_t *l = st.ip[sound_inst()].lfo;
    f32 xy[2 * (LFO_PTS + 1)], w = 34.0f, hh = 9.0f, d = (f32)l[2] * 0.01f, s = 0.25f + 0.75f * d;
    f32 ph = fractf(vis.lfo_ph), cur = clampf(vis.lfo_raw, -1.0f, 1.0f);
    int i, n, pass, at;
    if (ph < ph_was - 0.5f)
        cyc = (cyc + 1) & 3;
    ph_was = ph;
    if (l[0] >= 4)
        ph = ((f32)cyc + ph) * 0.25f;
    at = imin(LFO_PTS - 1, (int)(ph * (f32)(LFO_PTS - 1)));
    if (l[0] >= 4) {
        if (seen_shape != l[0] || seen_at < 0) {
            for (i = 0; i < LFO_PTS; i++)
                seen[i] = cur;
            seen_at = at;
        }
        for (i = seen_at; i != at; i = (i + 1) % LFO_PTS)   /* (the points passed since the last frame) */
            seen[(i + 1) % LFO_PTS] = cur;
        seen[at] = cur;
        seen_at = at;
    }
    seen_shape = l[0];
    for (pass = 0; pass < 2; pass++) {
        f32 amp = pass ? hh * s : hh;
        for (i = n = 0; i < LFO_PTS; i++) {
            f32 p = (f32)i / (f32)(LFO_PTS - 1), v;
            switch (l[0]) {
            case 1: v = 4.0f * absf(p - 0.5f) - 1.0f; break;
            case 2: v = 1.0f - 2.0f * p; break;
            case 3: v = p < 0.5f ? 1.0f : -1.0f; break;
            case 4:
            case 5: v = seen[i]; break;
            default: v = sin_turns(p); break;
            }
            xy[2 * n] = x + p * w;
            xy[2 * n++ + 1] = y - v * amp;
            if (i == at && l[0] >= 4) {          /* (the dot's own place, so it sits on the line) */
                xy[2 * n] = x + ph * w;
                xy[2 * n++ + 1] = y - cur * amp;
            }
        }
        g_poly(xy, n, 0, pass ? 1.6f : 1.0f, a * (pass ? 1.0f : 0.18f));
    }
    if (l[1] >= LFO_KEY)
        g_rect(x - 0.6f, y - hh - 2.0f, 1.2f, 2.0f * hh + 4.0f, a * 0.6f);
    g_disc(x + ph * w, y - cur * hh * s, 2.6f, a);
}

SMALL static void draw_page(void)
{
    const PageDef *pd = &pages[page];
    char buf[28];
    int i, j;
    f32 intro = ease_out(page_t / 0.22f);
    g_text(12.0f, 14.0f, pd->title, 22.0f, 3.0f, 1.0f, 0);
    if (page == PG_LFO)
        draw_lfo_mark(24.0f + g_text_w(pd->title, 22.0f), 25.0f, intro);
    if (page == PG_GLO || page == PG_LFO) {      /* what holding this page's button does */
        if (page == PG_GLO)
            put_s(put_s(buf, "HOLD GLO: "), O_CLICK[st.seq[5] < 3 ? st.seq[5] : 0]);
        else
            put_s(buf, st.ip[sound_inst()].lfo[1] >= LFO_KEY ? "HOLD LFO: KEY" : st.ip[sound_inst()].lfo[1] >= LFO_SYNC ? "HOLD LFO: SYNC" : "HOLD LFO: FREE");
        g_text(13.0f, 43.0f, buf, 8.0f, 1.0f, 0.5f * intro, 0);
    }
    if (page == PG_FX || page == PG_MASTER)
        g_text(13.0f, 43.0f, page == PG_FX ? "FX AGAIN: MASTER FX" : "FX OVER THE WHOLE MIX", 8.0f, 1.0f, 0.5f * intro, 0);
    if (page == PG_SEQ && step_cursor_live())
        g_text(13.0f, 43.0f, "SELECT: STEP   EDIT: LEAVE BLANK", 8.0f, 1.0f, 0.5f * intro, 0);
    else if (page == PG_SEQ) {
        /* The sequencer's buttons do three things held or paired, more than the line holds: they go by
         * as a marquee, still for a moment when the page opens, then round and round. */
        const char *hint[4];
        f32 wd[4], total = 0.0f, off, x;
        int nh = st.seq[6] ? 4 : 3;
        hint[0] = "HOLD SEQ: LOOP / STEP";
        hint[1] = st.seq[6] ? "SEQ + REC: LAYERS ON" : "SEQ + REC: LAYERS OFF";
        hint[2] = st.seq[6] ? "HOLD REC: CLEAR LAYER, THEN ALL" : "HOLD REC: CLEAR";
        hint[3] = "NEW INSTRUMENT, REC: A NEW LAYER";
        for (i = 0; i < nh; i++) {
            wd[i] = g_text_w(hint[i], 8.0f) + 22.0f;
            total += wd[i];
        }
        off = maxf(0.0f, page_t - 1.4f) * 26.0f;
        off -= total * (f32)ifloor(off / total);
        x = 13.0f - off;
        for (j = 0; j < 2 * nh; j++) {           /* twice round: the line never shows its end */
            i = j % nh;
            if (x + wd[i] > 0.0f && x < 240.0f) {
                g_text(x, 43.0f, hint[i], 8.0f, 1.0f, 0.5f * intro, 0);
                g_disc(x + wd[i] - 11.0f, 47.0f, 1.2f, 0.35f * intro);
            }
            x += wd[i];
        }
        g_mode(G_PAINT);                         /* a margin each side, as the page's other text keeps */
        g_rect(0.0f, 40.0f, 11.0f, 14.0f, 0.0f);
        g_rect(229.0f, 40.0f, 11.0f, 14.0f, 0.0f);
        g_mode(G_MAX);
    }
    for (i = 1; i < PG_BUTTONS; i++)             /* the panel's two rows of six: a square where a button has a page */
        rsquare(165.0f + (f32)PAGE_AT[i][0] * 11.0f, 12.0f + (f32)PAGE_AT[i][1] * 11.0f, 8.0f, i == page || (i == PG_FX && page == PG_MASTER) ? 1.0f : 0.3f);
    for (i = 0; i < 4; i++) {
        const ParamDef *p = page_param(page, i);
        f32 cx = 30.0f + (f32)i * 60.0f;
        f32 lift = (1.0f - ease_out((page_t - (f32)i * 0.035f) / 0.24f)) * 26.0f;
        f32 a = (i == active_col ? 1.0f : 0.62f) * intro;
        f32 top = 62.0f + lift, bot = 150.0f + lift, h = bot - top;
        int v = param_pos(page, i);
        f32 tgt = p->max > p->min ? (f32)(v - p->min) / (f32)(p->max - p->min) : 0.0f;
        spring(&col_v[i], &col_vv[i], tgt, 26.0f, vis.dt);
        g_dim(a);
        if (p->kind == PK_ENUM) {                /* one dash per option, the chosen one wide */
            int n = p->max + 1;
            f32 gap = n > 1 ? h / (f32)(n - 1) : 0.0f, sel = bot - col_v[i] * h;
            if (n > 9) gap = h / (f32)(n - 1);
            for (j = 0; j < n; j++) {
                f32 y = bot - (f32)j * gap;
                g_line(cx - 5.0f, y, cx + 5.0f, y, 2.0f, 0.4f);
            }
            g_line(cx - 15.0f, sel, cx + 15.0f, sel, 5.0f, 1.0f);
        } else {                                 /* a column that fills */
            f32 y = bot - col_v[i] * h;
            g_line(cx, top, cx, bot, 2.0f, 0.3f);
            if (p->show_off < 0) {               /* bipolar: grows from the middle */
                f32 mid = (top + bot) * 0.5f;
                g_line(cx - 9.0f, mid, cx + 9.0f, mid, 2.0f, 0.5f);
                g_line(cx, mid, cx, y, 9.0f, 1.0f);
            } else
                g_line(cx, bot, cx, y, 9.0f, 1.0f);
            g_line(cx - 13.0f, y, cx + 13.0f, y, 3.0f, 1.0f);
        }
        value_text(page, i, buf);
        fit_text(cx, 166.0f + lift, buf, 17.0f, 50.0f, 1.0f);
        fit_text(cx, 196.0f + lift, p->name, 10.0f, 48.0f, 0.75f);
        g_line(cx - 3.0f, 222.0f, cx + 3.0f, 222.0f, 2.0f, i == active_col ? 1.0f : 0.35f);
        g_dim(1.0f);
    }
}

void h1_battery(int level) { batt = level; }

SMALL static int batt_view(void)
{
    uint32_t show = batt > 3 ? (uint32_t)(NLAYER + BATT_TAIL) * BATT_SWEEP : BATT_SHOW;
    return batt >= 0 && batt_shown &&
           ((batt_boot && now - batt_from < show) || ((btn_held >> H1_BTN_HOME) & btn_fired[H1_BTN_HOME]));
}
SMALL static uint32_t whites(int n)
{
    uint32_t m = 0;
    while (n-- > 0)
        m |= 1u << WHITE_KEY[n];
    return m;
}
static uint32_t batt_sweep(int lo, int hi)      /* the keys lo..hi behind the sweep's head */
{
    int head = (int)((now - batt_from) / BATT_SWEEP % (NLAYER + BATT_TAIL)), i;
    uint32_t m = 0;
    for (i = 0; i < NLAYER; i++)
        if (head - i >= lo && head - i <= hi)
            m |= 1u << WHITE_KEY[i];
    return m;
}
SMALL static uint32_t batt_keys(void)
{
    if (batt > 3)
        return batt_sweep(0, 1);
    return whites(imin(NLAYER / 4 * (batt + 1), (int)((now - batt_from) / BATT_STEP) + 1));
}
static uint32_t batt_mid(void) { return batt > 3 ? batt_sweep(2, BATT_TAIL - 1) : 0u; }
SMALL static void batt_watch(void)
{
    if (batt >= 0 && !batt_shown && tsec < 5.0f) {
        batt_shown = batt_boot = 1;
        batt_from = now;
    }
    if (batt > 0)
        batt_low = 0;
    else if (batt == 0 && (!batt_low || now - batt_low_ms > 300000u)) {
        batt_low = 1;
        batt_low_ms = now;
        toast("BATTERY LOW", 0, 0, 0, -1);
    }
}

SMALL void ui_frame(uint32_t now_ms)
{
    f32 dt;
    int i;
    now = now_ms;
    dt = clampf((f32)(now - last_ms) * 0.001f, 0.001f, 0.05f);
    if (!frame_n)
        dt = 0.016f;
    last_ms = now;
    frame_n++;
    tsec += dt;
    chords_frame(now);
    beat_frame(now);
    if (beat_full()) {                            /* (more steps with a pitch, a chance or a roll than there is room for) */
        toast("BEAT FULL", 0, 0, 0, -1);
    }
    slot_took();
    holds();
    guide_held();

    eng_snapshot(&vis);
    chords_beat(vis.beat);
    i = seq.loop_state;
    eng_seq_info(&seq);
    lv_steps = eng_step_layers();
    eng_step_sync(lv_steps);
    if ((i == LOOP_REC || i == LOOP_DUB) && seq.loop_state == LOOP_PLAY && chords_live())
        chords_taken();                          /* (a progression recorded: the loop has it from here) */
    if (seq.write != seq_write_was) {
        seq_write_was = seq.write;
        toast(seq.write ? "WRITE" : "WRITE OFF", 0, 0, 0, -1);
    }
    if (seq.tie != tie_was && seq.tie > 1)
        toast("", seq.tie, 1, " STEPS", -1);
    tie_was = seq.tie;
    strip_t += dt;
    if (seq.take_n != take_was) {                /* a take over the loop, done: where it is */
        take_was = seq.take_n;
        if (st.seq[6] && seq.take_len < trk_bars()) {
            int a = seq.take_at + 1, l = (a + seq.take_len - 2) % trk_bars() + 1;
            char *d = put_i(put_s(toast_s, a == l ? "BAR " : "BARS "), a);
            if (a != l)
                d = put_i(put_s(d, "-"), l);
            put_s(d, " ONCE");
            toast_t = strip_t = 0.0f;
            toast_pips = -1;
        }
    }
    if (st.seq[6] && ((frame_n & 7u) == 0 || layer_rec_was != eng_layer_rec()))
        layers_n = eng_layer_count();
    {
        int lr = st.seq[6] ? eng_layer_rec() : 0;   /* LAYERS: a take has begun on a new layer */
        if (lr && !layer_rec_was)
            toast("LAYER ", layers_n, 1, 0, -1);
        layer_rec_was = lr;
    }
    batt_watch();
    if (eng_loop_full() != loop_full_was) {          /* the loop has no room for another note: say so, every */
        loop_full_was = eng_loop_full();             /* time one is turned away, rather than lose it quietly */
        toast("LOOP FULL", 0, 0, 0, -1);
    }
    for (i = 0; i < 4; i++) {
        if (vis.fresh) {
            vk[i] = vis.k[i];
            vkv[i] = 0.0f;
        }
        spring(&vk[i], &vkv[i], vis.k[i], 32.0f, dt);
        vis.k[i] = sat(vk[i]);
        knob_touch[i] += dt;
    }
    vis.t = tsec;
    vis.dt = dt;
    vis.rng = &vrng;
    vis.algo = st.ip[st.inst].algo;
    vis.algo_t = sat(vis.algo_t + dt / 0.4f);
    name_t += dt;
    page_t += dt;
    toast_t += dt;
    tempo_on = tempo_hand() && btn_fired[H1_BTN_EDIT];
    if (tempo_on) {                              /* EDIT held: the tempo stays the toast */
        if (opt[OPT_CLOCK] == CLOCK_IN)
            put_s(toast_s, "CLOCK IN");
        else
            put_s(put_i(toast_s, st.glo[0]), " BPM");
        toast_t = 0.0f;
        toast_pips = -1;
    }
    vol_t += dt;
    ring_t += dt;
    ring_up += dt;

    build_palette();
    g_clear();
    g_mode(G_MAX);
    g_dim(1.0f);
    g_origin(0.0f, 0.0f);
    if (guide_on()) {
        guide_draw();
        draw_toast();
    } else if (page == PG_HOME) {
        /* the art sits back while the name is up, then comes forward */
        f32 dim = name_t < 0.55f ? 0.3f : 0.3f + 0.7f * smooth01((name_t - 0.55f) / 0.4f);
        g_dim(dim);
        if (chords_view())
            chords_draw(dt, dim, opt[OPT_ANIM]);
        else if (opt[OPT_ANIM] && !beat_live())                       /* SETUP ANIM OFF: no picture, the name and the algorithm still */
            draw_still();
        else
            insts[st.inst]->draw(&vis);
        g_dim(1.0f);
        g_mode(G_MAX);
        g_origin(0.0f, 0.0f);
        if (!beat_view() && (!band_view() || opt[OPT_ANIM] || st.hud))      /* (BAND's knobs are on its picture) */
            draw_hud();
        draw_seq_mark();
        draw_toast();
        draw_name();
    } else {
        draw_page();
        draw_seq_mark();
        draw_toast();
    }
    if (layview_on()) {
        if (lv_tracks) {
            if (lv_tracks == LV_MOVES)
                draw_moves();
            else
                draw_tracks();
            lv_corners();
        } else {
            draw_layview();
            draw_seq_mark();
        }
        draw_toast();
    }
    if (slot_view()) {
        draw_slotview();
        draw_toast();
    }
    draw_volume(dt);
    vis.fresh = 0;
    vis.enter += dt;
}

SMALL void ui_init(void)
{
    guide_close();
    ask = 0;
    chords_init();
    band_init();
    vis.fresh = 1;
    vis.algo = vis.algo_prev = st.ip[st.inst].algo;
    vis.algo_t = 1.0f;
    name_t = 0.0f;
    force_full = 1;
    rq_n = rq_i = 0;                             /* (nothing queued for the panel) */
    pal_key[4] = 0;
    dirty = 0;                                   /* what is in RAM is what was loaded: nothing to save */
    btn_held = 0;                                /* (and no button is down) */
    ring_kind = 0;
    lv_play = lv_pin = lv_defer = mvs_ask = 0;
    lv_key = -1;
    clear_all = 0;
    glob_held = -1;
    master_raw = -1;
    ring_t = 9.0f;
}

/* ---- presenting: only what changed goes to the panel -----------------------------------------
 * A row is 30 tiles of 8 pixels. A tile is dirty when a pixel in it would show another colour than
 * the panel has now (two ink levels that come out as the same colour are the same). Dirty rows are
 * taken up to 20 at a time, and inside such a band every run of dirty tiles goes out as its own
 * rectangle, cut down to the rows that touch it: a ring, or two things far apart, do not drag the
 * unchanged pixels between them along. */
#define TILES (FB_W / 8)
#define PRESENT_RECT 200                 /* what a rectangle costs besides its pixels, in bytes' worth of time */
#define PRESENT_GAP 256                  /* clean pixels' bytes it is cheaper to send than to start another rectangle */
SMALL static uint32_t row_tiles(int y)
{
    const uint32_t *wa = &g_fb_w[y * (FB_W / 4)], *wb = &prev_w[y * (FB_W / 4)];
    uint32_t m = 0;
    int t, i;
    if (force_full)
        return (1u << TILES) - 1u;
    for (t = 0; t < TILES; t++, wa += 2, wb += 2) {
        const uint8_t *a, *b;
        if (wa[0] == wb[0] && wa[1] == wb[1])
            continue;
        a = (const uint8_t *)wa;
        b = (const uint8_t *)wb;
        for (i = 0; i < 8; i++)
            if (a[i] != b[i] && pal[a[i]] != pal[b[i]]) {
                m |= 1u << t;
                break;
            }
    }
    return m;
}

/* What changed is found in one pass and queued as rectangles, and the changed pixels are copied to
 * the panel's copy as they are found. From then on a rectangle is read from that copy, not from the
 * framebuffer: the queue can go out to the panel while the next frame is being drawn. */

SMALL void h1_present_begin(void)
{
    int y = 0;
    rq_n = rq_i = 0;
    rq_bytes = 0;
    while (y < FB_H) {
        uint32_t rm[20], all = row_tiles(y);
        int n = 0, y0 = y, t = 0;
        if (!all) {
            y++;
            continue;
        }
        rm[n++] = all;
        for (y++; y < FB_H && n < 20; y++) {
            uint32_t m = row_tiles(y);
            if (!m)
                break;
            rm[n++] = m;
            all |= m;
        }
        while (t < TILES) {
            uint32_t run;
            int t0, t1, r0 = 0, r1 = n - 1, yy, x0, x1;
            if (!(all >> t & 1u)) {
                t++;
                continue;
            }
            t0 = t1 = t;
            for (;;) {                           /* on through the dirty tiles, and over a gap too small to be worth a rectangle of its own */
                int u = t1 + 1;
                while (u < TILES && !(all >> u & 1u))
                    u++;
                if (u >= TILES)
                    break;
                if ((u - t1 - 1) * 8 * n * 2 > PRESENT_GAP && rq_n < RQ_MAX - FB_H)
                    break;                       /* (a queue that is nearly full takes whole bands: it cannot overflow) */
                t1 = u;
            }
            run = ((t1 - t0 + 1 >= 32 ? 0u : 1u << (t1 - t0 + 1)) - 1u) << t0;
            while (!(rm[r0] & run)) r0++;
            while (!(rm[r1] & run)) r1--;
            x0 = t0 * 8;
            x1 = t1 * 8 + 7;
            for (yy = y0 + r0; yy <= y0 + r1; yy++) {
                const uint32_t *src = &g_fb_w[(yy * FB_W + x0) / 4];
                uint32_t *dst = &prev_w[(yy * FB_W + x0) / 4];
                int k, nw = (x1 - x0 + 1) / 4;
                for (k = 0; k < nw; k++)
                    dst[k] = src[k];
            }
            rq[rq_n][0] = (uint8_t)x0;
            rq[rq_n][1] = (uint8_t)(y0 + r0);
            rq[rq_n][2] = (uint8_t)(x1 - x0 + 1);
            rq[rq_n][3] = (uint8_t)(r1 - r0 + 1);
            rq_n++;
            rq_bytes += (uint32_t)((x1 - x0 + 1) * (r1 - r0 + 1) * 2 + PRESENT_RECT);
            t = t1 + 1;
        }
    }
    force_full = 0;
}

SMALL int h1_present_next(int *x, int *y, int *w, int *h)
{
    if (rq_i >= rq_n)
        return 0;
    *x = rq[rq_i][0];
    *y = rq[rq_i][1];
    *w = rq[rq_i][2];
    *h = rq[rq_i][3];
    rq_i++;
    return 1;
}

int h1_present_left(void) { return rq_n - rq_i; }
uint32_t h1_present_bytes(void) { return rq_bytes; }
int h1_present_rects(void) { return rq_n; }
const uint8_t *h1_panel(void) { return prev_fb; }
void h1_while_drawing(void (*fn)(void)) { g_poll_fn = fn; }

/* all of it at once, for a port that has nothing better to do while it waits */
SMALL uint32_t h1_present(h1_blit_fn blit)
{
    int x, y, w, h;
    h1_present_begin();
    while (h1_present_next(&x, &y, &w, &h))
        if (blit)
            blit(x, y, w, h);
    return rq_bytes;
}

const uint8_t *h1_framebuffer(void) { return g_fb; }
const uint16_t *h1_palette(void) { return pal; }

/* ---- lights ----------------------------------------------------------------------------- */
SMALL static int seq_lights(uint32_t *m)
{
    return (page == PG_SEQ || seq.write || opt[OPT_LEDS] == 1) && eng_seq_leds(m, page == PG_SEQ, fractf(tsec * 2.2f) < 0.6f);
}

SMALL uint32_t h1_key_leds(void)
{
    uint32_t m;
    /* The sequencer has the keys on the SEQ page and while steps are written; elsewhere they show what
     * sounds, as they do while playing alone (#49). SETUP's LEDS SEQ: the sequencer has them while it runs. */
    if (batt_view())
        return batt_keys();
    if (layview_on())
        return layview_keys(2);
    if (slot_view())
        return slot_keys(slot_used() & ~(slot_cur >= 0 && slot_pulse() <= 0.7f ? 1u << slot_cur : 0u));
    if (tempo_hand())                            /* the tap key, on the beat */
        return (eng_sounding_lo() & ~1u) | (vis.beat < 0.25f ? 1u : 0u);
    if (beat_live())                             /* the 808: the drum in hand and its steps */
        return beat_leds(1);
    if (seq_lights(&m))
        return m;
    if (chords_live())                           /* CHORDS: the key down, and what would follow well */
        return chords_leds(1);
    if (opt[OPT_LEDS] == 2) {                    /* LEDS SCALE (0.4.0): the keys in the scale lit, a played one dark */
        int k, n;
        for (m = 0, k = 0; k < H1_NKEYS; k++) {
            n = 53 + k + 12 * st.octave;
            if (st.keys[1] ? scale_snap(n) == n : n % 12 == st.keys[0] % 12)
                m |= 1u << k;                    /* (CHROM: every key is in it, so the roots alone) */
        }
        return m ^ eng_sounding_lo();
    }
    return eng_sounding_lo();
}

SMALL uint32_t h1_key_dim(void)
{
    if (batt_view())
        return whites(NLAYER) & ~batt_keys() & ~batt_mid();
    if (slot_view())                             /* the empty slots: the keys there are, unlit */
        return slot_keys((((1u << H1_NSLOT) - 1u) & ~slot_used()) |
                         (slot_cur >= 0 && slot_pulse() <= 0.25f ? 1u << slot_cur : 0u));
    if (!layview_on())
        return (1u << H1_NKEYS) - 1u;
    return layview_keys(0);
}

SMALL uint32_t h1_button_leds(void)
{
    static const int8_t PAGE_BTN[PG_BUTTONS] = {H1_BTN_HOME, H1_BTN_FX, H1_BTN_SEL, H1_BTN_ENV, H1_BTN_LFO, H1_BTN_GLO, H1_BTN_ARP, H1_BTN_SEQ};
    uint32_t m = 0;
    int s = seq.mode == SEQ_LOOP ? seq.loop_state : LOOP_EMPTY;
    if (page != PG_HOME && page < PG_BUTTONS)
        m |= 1u << PAGE_BTN[page];
    if (page == PG_MASTER)
        m |= 1u << H1_BTN_FX;
    if (chords_live() || (st.ip[st.inst].arp[0] && (page == PG_ARP || beat_pulse() > 0.7f)))   /* CHORDS: steady */
        m |= 1u << H1_BTN_ARP;
    if (st.hud) m |= 1u << H1_BTN_EDIT;
    if (st.keys[3]) m |= 1u << H1_BTN_SEL;
    if (s == LOOP_PLAY || s == LOOP_DUB || s == LOOP_REC) m |= 1u << H1_BTN_PLAY;
    if (s == LOOP_REC || s == LOOP_DUB || (s == LOOP_ARMED && beat_pulse() > 0.7f)) m |= 1u << H1_BTN_REC;
    if (beat_on() || band_running() || chords_running()) m |= 1u << H1_BTN_PLAY;
    if (beat_live() && beat_recording()) m |= 1u << H1_BTN_REC;
    if (seq.playing || seq.loop_state >= LOOP_REC) m |= 1u << H1_BTN_PLAY;
    if (seq.mode == SEQ_STEP && seq.write) m |= 1u << H1_BTN_REC;
    if (st.octave < 0) m |= 1u << H1_BTN_OCTDN;
    if (st.octave > 0) m |= 1u << H1_BTN_OCTUP;
    return m;
}

SMALL uint32_t h1_key_mid(void)
{
    f32 a = slot_pulse();
    if (batt_view())
        return batt_mid();
    if (layview_on())
        return layview_keys(1);
    if (beat_live() && !slot_view() && !tempo_hand())
        return beat_leds(0);
    if (chords_live() && !slot_view() && !tempo_hand()) {
        uint32_t m;
        return seq_lights(&m) ? 0u : chords_leds(0);
    }
    if (a <= 0.25f || a > 0.7f)
        return 0;
    return slot_view() && slot_cur >= 0 ? slot_keys(1u << slot_cur) : 0u;
}

SMALL uint32_t h1_button_mid(void)
{
    f32 a = beat_pulse();
    uint32_t m = 0;
    if (a <= 0.25f || a > 0.7f)
        return 0;
    if (seq.mode == SEQ_LOOP && seq.loop_state == LOOP_ARMED)
        m |= 1u << H1_BTN_REC;
    if (st.ip[st.inst].arp[0] && page != PG_ARP && !chords_live())
        m |= 1u << H1_BTN_ARP;
    return m;
}

/* ---- saved state ------------------------------------------------------------------------ */
int h1_state_dirty(void) { return dirty && now - dirty_ms > 1500u; }
int h1_state_asked(void) { return save_asked; }
void h1_state_saved(void) { dirty = save_asked = 0; }
