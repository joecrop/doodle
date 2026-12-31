/* h1 - CHORDS (hold ARP): a white key plays a whole chord of the key you are in (KEYS ROOT and SCALE), the same
 * notes every time. The C key is always home. The notes go to the
 * engine as if they had been played, so ARP, HOLD, the loop, LAYERS and MIDI out have them as any others.
 *
 *   K1 COLOR   what is made of each: from bare fifths by triads, sevenths and elevenths to stacks of fourths,
 *              and the chord a fifth up over the key's own bass (C/F)
 *   K2 SPREAD  how the four notes are set: close, turned over, or opened out (place)
 *   K3 PROG    the order they go in. FREE is by hand; with any other one key starts it, and it goes on by one every bar
 *              itself, each chord led from the last as a hand would (lead)
 *   K4 SET     which seven chords the white keys have (SETS below), and the order they are often played in
 *   STRUM, on the ARP page while that is off: how far apart they are struck, the lowest first
 *
 *   C# D#      back, and on, through the set's order; held, on again every bar. C# first undoes what F# G# A# did
 *   F# G# A#   held under a key, or struck over the chord held: minor or major, a seventh, suspended
 *              All five are taps over a white key held (or a chord HOLD keeps): it has the chord until it is let go
 *
 * The picture is a river running down to a beach on the left. The chord's four notes are four strands, as far
 * apart as they really are; its kind is the colour of the screen; on the right is what would follow well, and
 * the panel's keys light for it. A chord gets to the shore about three seconds after it was played and breaks
 * there, the harder it was played the further up the sand. A sandpiper lives there, and something else does. */
#include "internal.h"
#include "beat.h"
#ifdef __clang__                                 /* all of it small: the core is built for speed, and the time here is in the primitives */
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)
#endif

#define NOWX 172.0f              /* where the strands start: now */
#define SPEED 37.0f              /* pixels a second, to the left */
#define SHORE 57.0f              /* where the sea rests: sand to the left of it */
#define RUN 40.0f                /* the furthest a wave runs up */
#define TRAVEL ((NOWX - SHORE) / SPEED)
#define TURN 0.75f               /* a wave's life from where it breaks: up the sand to here, */
#define GONE 2.7f                /* and drawn back by here */
#define SEMI 5.0f                /* a semitone, in pixels */
#define NV 4
#define NEV 12                   /* the chords the picture remembers */
#define HELD 0xFFFFFFFFu

enum { POWER, TRIAD, SUS2, SUS4, ADD9, SIXTH, SEVENTH, SHELL, NINTH, ELEVENTH, FOURTHS, FIFTHS, SLASH, NCOLOR };
enum { CLOSE, INV1, INV2, DROP2, DROP3, OPEN, WIDE, LOWROOT, NSPREAD };
enum { K_MAJOR, K_MINOR, K_DOM, K_DIM, K_SUS };
static const uint8_t INK[5][3] = {{255, 206, 96}, {112, 176, 255}, {255, 122, 72}, {240, 104, 220}, {112, 238, 150}};
/* how well one chord follows another in a major key, 0..9: common practice, by degree */
static const uint8_t FIT[7][7] = {
    {0, 6, 4, 8, 7, 8, 1}, {4, 0, 3, 3, 9, 3, 4}, {2, 3, 0, 7, 2, 9, 1}, {7, 6, 3, 0, 8, 3, 2},
    {9, 2, 3, 4, 0, 8, 1}, {3, 8, 4, 8, 5, 0, 1}, {8, 1, 6, 1, 2, 4, 0}};

/* The sets. A chord is its root over ROOT, in semitones, and its kind; the C key has the first. The order is by
 * key, from 1 (none: what follows well is worked out from FIT, which reads the keys as the degrees from `at`, or
 * not at all). Where a set has a scale, a chord that is in it takes only its sixths and ninths from it too. */
enum { M, m, D, H, O, A };                       /* major, minor, dominant, half diminished, diminished, altered */
static const uint8_t TONE[6][6] = {              /* third, fifth, sixth, seventh, ninth, eleventh; 0: has none */
    {4, 7, 9, 11, 14, 18}, {3, 7, 9, 10, 14, 17}, {4, 7, 9, 10, 14, 17}, {3, 6, 0, 10, 14, 17}, {3, 6, 0, 9, 0, 0}, {4, 8, 0, 10, 15, 18}};
#define c(root, kind) (uint8_t)((root) << 4 | (kind))
#define FREE 255                                 /* at: the keys are not a scale's degrees */
#define IN_MAJOR 0xAB5
#define IN_MINOR 0x5AD
#define IN_DORIAN 0x6AD
#define DIATONIC {c(0, M), c(2, m), c(4, m), c(5, M), c(7, D), c(9, m), c(11, H)}
typedef struct Set { const char *name, *order; uint16_t scale; uint8_t at, ch[7]; } Set;
static const Set SETS[] = {
    {"MAJOR", "", IN_MAJOR, 0, DIATONIC},        /* (KEYS SCALE MINOR and DORIAN: BY_SCALE) */
    {"DORIAN", "1417", IN_DORIAN, 1, {c(0, m), c(2, m), c(3, M), c(5, D), c(7, m), c(9, H), c(10, M)}},
    {"MIXOLYDIAN", "1174", 0x6B5, 4, {c(0, D), c(2, m), c(4, H), c(5, M), c(7, m), c(9, m), c(10, M)}},
    {"PHRYGIAN", "1232", 0x5AB, 2, {c(0, m), c(1, M), c(3, D), c(5, m), c(7, H), c(8, M), c(10, m)}},
    {"LYDIAN", "1216", 0xAD5, 3, {c(0, M), c(2, D), c(4, m), c(6, H), c(7, M), c(9, m), c(11, m)}},
    {"BORROWED", "1467", 0, 5, {c(0, M), c(2, H), c(3, M), c(5, m), c(7, D), c(8, M), c(10, D)}},
    {"ANDALUSIAN", "1765", IN_MINOR, 5, {c(0, m), c(2, H), c(3, M), c(5, m), c(7, D), c(8, M), c(10, D)}},
    {"III SURPRISE", "1345", 0, FREE, {c(0, m), c(2, H), c(4, M), c(5, m), c(7, D), c(8, M), c(10, D)}},
    {"DIM DESCENT", "1765", 0, FREE, {c(0, m), c(2, H), c(3, M), c(5, m), c(9, O), c(10, O), c(11, O)}},
    {"CHOPIN", "123457", 0, FREE, {c(0, m), c(1, O), c(2, m), c(3, O), c(4, M), c(5, m), c(7, D)}},
    {"CIRCLE", "1473625", IN_MAJOR, 0, DIATONIC},
    {"SECONDARY", "13625174", IN_MAJOR, FREE, {c(0, M), c(2, D), c(4, D), c(5, M), c(7, D), c(9, D), c(0, D)}},
    {"TRITONE", "1327", IN_MAJOR, FREE, {c(0, M), c(2, m), c(3, D), c(6, D), c(7, D), c(10, D), c(1, D)}},
    {"ALTERED", "1625", IN_MAJOR, 0, {c(0, M), c(2, m), c(4, m), c(5, M), c(7, A), c(9, m), c(11, H)}},
    {"COLTRANE", "123456", 0, FREE, {c(0, M), c(3, D), c(8, M), c(11, D), c(4, M), c(7, D), c(2, m)}},
    {"GOSPEL", "736251", IN_MAJOR, 0, {c(0, M), c(2, m), c(4, D), c(5, M), c(7, D), c(9, m), c(11, H)}},
    {"MEDIANTS", "1243", 0, FREE, {c(0, M), c(3, M), c(4, M), c(8, M), c(7, D), c(9, M), c(0, m)}},
    {"OMNIBUS", "1234567", IN_MAJOR, FREE, {c(0, M), c(1, O), c(2, m), c(3, O), c(4, m), c(5, M), c(7, D)}},
    {"CHROMATIC BASS", "1234567", 0, FREE, {c(0, M), c(0, M), c(0, M), c(0, M), c(0, M), c(0, M), c(7, D)}},
    {"BLUES", "1415", 0, 0, {c(0, D), c(2, m), c(4, m), c(5, D), c(7, D), c(9, D), c(6, O)}},
};
#define NSET ((int)(sizeof SETS / sizeof SETS[0]))
/* PROG, the order they go in. FREE: played by hand, and what is lit is the set's own order; from OWN on it plays by itself */
enum { FREE_HAND, OWN, SONGS };
static const struct { const char *name, *order; } PROGS[] = {
    {"FREE", 0}, {"OWN", 0}, {"I-V-VI-IV", "1564"}, {"II-V-I", "2511"}, {"50S", "1645"}, {"CANON", "15634145"},
    {"12 BAR", "111144115415"}, {"ROYAL ROAD", "4536"},
    {"VI-IV-I-V", "6415"}, {"IV-I-V-VI", "4156"}, {"I-IV-VI-V", "1465"}, {"I-VI-II-V", "1625"}, {"VI-IV-V-I", "6451"},
    {"I-III-IV-V", "1345"}, {"I-IV-V-IV", "1454"}, {"VI-V-IV-V", "6545"}, {"IV-III-VI-I", "4361"},
    {"8 BAR", "15441545"}, {"AUTUMN", "25147366"}};
#define NPROG ((int)(sizeof PROGS / sizeof PROGS[0]))
static const Set BY_SCALE[2] = {
    {"MINOR", "", IN_MINOR, 5, {c(0, m), c(2, H), c(3, M), c(5, m), c(7, m), c(8, M), c(10, D)}},
    {"DORIAN", "", IN_DORIAN, 1, {c(0, m), c(2, m), c(3, M), c(5, D), c(7, m), c(9, H), c(10, M)}}};
#undef c
static const uint8_t WALK[7] = {0, 11, 10, 9, 8, 7, 0};      /* CHROMATIC BASS: what goes down under the same chord */
#define IS_WALK(s) ((s) == &SETS[18])
enum { MOD_FLIP = 1, MOD_SEVENTH = 2, MOD_SUS = 4 };
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};

typedef struct Name { uint8_t letter, bass; int8_t acc, bass_acc; const char *qual; } Name;   /* bass NOBASS: its root */
#define NOBASS 255
typedef struct ChEv {
    uint32_t t, off;             /* ms: struck, let go (HELD: not yet) */
    uint8_t n[NV];               /* its notes as they are set and drawn: not yet moved by the key's octave, OCT or TRANSP */
    uint8_t deg, kind, vel, mod;
    int8_t grp;
    uint8_t cue;                 /* what BAND was told of it (0: it was another instrument's) */
    Name nm;
    f32 from[NV];                /* where its strands came from: the last chord's, wherever they had got to */
} ChEv;
static struct {
    uint8_t on, hide;            /* hide: the instrument's own picture, the chords still on */
    uint8_t river;               /* BAND, where they always are: the river is up, not the records */
    uint8_t k[4], strum;         /* (k[2] is not used: PROG is) */
    uint8_t prog[2];             /* PROG: every other instrument's, and BAND's own */
    uint8_t run;                 /* a progression plays by itself: no key has to be down */
    uint8_t home;                /* BAND started it: it goes on under any other instrument */
    uint8_t own;                 /* the chord that sounds is BAND's own (EV_PROG), not the hand's */
    uint8_t last;                /* the loop has it: it stops at the next bar line */
    uint8_t back;                /* what PLAY stopped, and brings back (chords_play) */
    uint8_t back_home, back_here;        /* it was BAND's; it is dropped as the instrument changes */
    uint8_t seen;                /* its drums have been heard to run: once they stop, so does it */
    int8_t oct;                  /* OCT, as it was when another instrument took it over */
    uint8_t alt;                 /* F# G# A# down now: MOD_ bits */
    int8_t pos;                  /* where in the set's order, -1: before it */
    f32 beats, beat_was;         /* since C# or D# went down */
    f32 at_was;                  /* where in the bar the last frame was */
    uint32_t t_was, slow;        /* when that was, and how long frames take just now (ms) */
    int8_t key;                  /* the key down whose chord sounds, -1 */
    int8_t go, go_grp;           /* C# or D# while it is down, -1; the octave it steps in */
    uint8_t latched;             /* the key is up and HOLD keeps it */
    uint8_t out[NV];             /* the notes sent, to be let go */
    uint8_t next[3];             /* what would follow well (as keys, 0..6), the best first; FREE: nothing, */
    uint8_t to[NV];              /* and the best one's notes */
    Name nn[3];
    uint8_t crab, peeked;        /* the crab: 0 away, 1 its eyes, 2 all of it */
    uint32_t n, crab_t;          /* chords so far; when it came */
    uint32_t rng;
    f32 bird_x, bird_air, step, crab_x, crab_legs;
} C = {.k = {SEVENTH, OPEN, 0, 0}, .strum = 25, .pos = -1, .key = -1, .go = -1, .rng = 0x5EA51DE1u, .bird_x = 40.0f, .crab_x = 22.0f};
static ChEv ring[NEV];
static uint32_t now;
#define EVN(i) (&ring[(uint32_t)(i) % NEV])
#define FIRST ((int)C.n > NEV ? (int)C.n - NEV : 0)

/* ---- the chords ----------------------------------------------------------------------------- */
int chords_on(void) { return C.on; }
static int away(void) { return C.run && C.home && st.inst != I_BAND; }        /* BAND plays by itself, and another is in hand: its keys are notes */
static int bands(void) { return st.inst == I_BAND || away(); }
#define PROG C.prog[bands()]                     /* the one that counts now */
static int kit(void) { const InstDef *d = insts[st.inst]; return d == &inst_bonk || d == &inst_tilt || d == &inst_plunk; }
int chords_live(void) { return st.inst == I_BAND || (C.on && !away() && !kit() && !beat_live()); }       /* (a drum kit's keys stay its drums) */
int chords_view(void) { return st.inst == I_BAND ? C.river : chords_live() && !C.hide; }
void chords_flip(void) { if (st.inst == I_BAND) C.river ^= 1; else C.hide ^= 1; }

static const Set *set_of(void)                   /* (KEYS SCALE counts for the first alone) */
{
    int s = st.keys[1];
    if (C.k[3])
        return &SETS[C.k[3]];
    return s == 2 || s == 4 || s == 5 ? &BY_SCALE[0] : s == 6 ? &BY_SCALE[1] : &SETS[0];
}

SMALL static const char *qual_of(int q, int col)
{
    static const char *const N[6][NCOLOR] = {
        {"5", "", "SUS2", "SUS4", "ADD9", "6", "MAJ7", "MAJ7", "MAJ9", "MAJ11", "4THS", "5THS", ""},
        {"5", "m", "SUS2", "SUS4", "mADD9", "m6", "m7", "m7", "m9", "m11", "4THS", "5THS", ""},
        {"5", "", "SUS2", "SUS4", "ADD9", "6", "7", "7", "9", "11", "4THS", "5THS", ""},
        {"5-", "m-5", "SUS2", "SUS4", "m-5", "m7-5", "m7-5", "m7-5", "m9-5", "m11-5", "4THS", "5THS", ""},
        {"5-", "DIM", "DIM7", "DIM7", "DIM", "DIM7", "DIM7", "DIM7", "DIM7", "DIM7", "4THS", "5THS", ""},
        {"5+", "+", "SUS2", "SUS4", "+", "7+5", "7+5", "7+5", "7+9", "7+11", "4THS", "5THS", ""}};
    return N[q][col];
}

typedef struct Chord {
    int iv[NV], root;            /* its four notes over its root, and the root */
    int pin;                     /* the first stays the lowest, however it is spread */
    int kind;
    Name nm;
} Chord;

SMALL static void spell(int pc, int letter, uint8_t *l, int8_t *acc)
{
    static const uint8_t NAT[7] = {0, 2, 4, 5, 7, 9, 11}, EASY[12] = {0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6};
    int a = (pc - NAT[letter] + 18) % 12 - 6;
    if (a > 1 || a < -1) {                       /* (no double sharps or flats) */
        letter = EASY[pc];
        a = (pc - NAT[letter] + 18) % 12 - 6;
    }
    *l = (uint8_t)letter;
    *acc = (int8_t)a;
}

/* SLASH: the triad a fifth over the root, over the root (C over F), its third and fifth from the set's scale. F# G# A#
 * go to the triad: minor or major, a seventh (for its fifth), its third suspended. Gives how far up it is. */
SMALL static int slash(const Set *s, int r, int q, int mod, Chord *h)
{
    int up = TONE[q][1], third = q == M || q == H ? 4 : 3, fifth = 7, uq;
#define IN(n) (s->scale >> ((r + up + (n)) % 12) & 1u)
    if (s->scale && IN(0) && IN(-up + 12)) {
        third = IN(4) ? 4 : 3;
        fifth = !IN(7) && IN(6) ? 6 : 7;
    }
#undef IN
    if (mod & MOD_FLIP) {
        third = 7 - third;
        fifth = 7;
    }
    if (mod & MOD_SUS)
        fifth = 7;
    uq = third == 4 ? (mod & MOD_SEVENTH ? D : M) : fifth == 6 ? H : m;
    h->iv[0] = 0;
    h->iv[1] = up;
    h->iv[2] = up + (mod & MOD_SUS ? 5 : third);
    h->iv[3] = up + (mod & MOD_SEVENTH ? 10 : fifth);
    h->kind = mod & MOD_SUS ? K_SUS : uq == D ? K_DOM : uq == H ? K_DIM : uq == m ? K_MINOR : K_MAJOR;
    h->nm.qual = qual_of(uq, mod & MOD_SUS ? SUS4 : mod & MOD_SEVENTH ? SEVENTH : TRIAD);
    return up;
}

/* a key's chord, in COLOR, with what F# G# A# do to it */
SMALL static void make(int deg, int mod, Chord *h)
{
    /* the letter a key is written from, C 0 to B 6: C Db D Eb E F F# G Ab A Bb B, and in minor C# F# G#; and
     * how many letters up a chord so many semitones over it is */
    static const uint8_t MAJ[12] = {0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6}, MIN[12] = {0, 0, 1, 2, 2, 3, 3, 4, 4, 5, 6, 6};
    static const uint8_t UP[12] = {0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6};
    const Set *s = set_of();
    int col = C.k[0], q = s->ch[deg] & 15, r = s->ch[deg] >> 4, root = st.keys[0] % 12, was = q, bass = IS_WALK(s) ? WALK[deg] : 0, over = 0;
    int strict, up, key, i, *iv = h->iv, named = (root + opt[OPT_TRANS]) % 12;       /* (it is called what is heard: PLAY's TRANSP) */
    const uint8_t *t;
    if (col == SLASH) {                          /* (a chord with no fifth to stand one on, or with a bass of its own: not) */
        if (q == O || q == A || IS_WALK(s))
            col = IS_WALK(s) ? TRIAD : SEVENTH;
        else {
            over = slash(s, r, q, mod, h);
            mod = 0;
        }
    }
    if (mod & MOD_FLIP)
        q = q == m ? D : m;
    if (mod & MOD_SEVENTH) {
        if (q == M) q = D;
        col = col == SEVENTH && q == was ? NINTH : SEVENTH;
    }
    if (mod & MOD_SUS)
        col = col == SUS2 || col == SUS4 ? TRIAD : SUS4;
    t = TONE[q];
#define IN(n) (s->scale >> ((r + (n)) % 12) & 1u)
    strict = s->scale && IN(0) && IN(t[0]) && IN(t[1]);
#define HAS(n) ((n) && (!strict || IN(n)))
    if (col == ELEVENTH && !HAS(t[5])) col = NINTH;          /* (one that isn't in the scale bites: a plainer chord there) */
    if (col == NINTH && !HAS(t[4])) col = SEVENTH;
    if (col == SIXTH && !HAS(t[2])) col = SEVENTH;
    if (col == ADD9 && (q == A || !HAS(t[4]))) col = TRIAD;
    if (q == O && (col == SUS2 || col == SUS4)) col = SEVENTH;
    if (col == SUS4 && !HAS(5) && HAS(2)) col = SUS2;
    else if (col == SUS2 && !HAS(2)) col = SUS4;
    if (bass && (col == POWER || col >= FOURTHS)) col = TRIAD;
    h->root = (root > 6 ? root - 12 : root) + r;
    h->pin = IS_WALK(s) || over || st.inst == I_BAND || away();            /* (BAND: the root stays under them, so it can be heard) */
    if (!over) {
        iv[0] = 0; iv[1] = t[0]; iv[2] = t[1]; iv[3] = 12;       /* (a triad: the root twice) */
        switch (col) {
        case POWER: iv[1] = t[1]; iv[2] = 12; iv[3] = 12 + t[1]; break;
        case SUS2: iv[1] = 2; iv[2] = 7; break;
        case SUS4: iv[1] = 5; iv[2] = 7; break;
        case ADD9: iv[3] = t[4]; break;
        case SIXTH: iv[3] = t[2]; break;
        case SEVENTH: iv[3] = t[3]; break;
        case SHELL: iv[2] = t[3]; iv[3] = t[0] + 12; break;
        case NINTH: iv[2] = t[4]; iv[3] = t[3]; break;           /* (in the fifth's place) */
        case ELEVENTH:
            iv[1] = q == D ? t[4] : q == H ? t[1] : t[0];
            iv[2] = t[3]; iv[3] = t[5];
            break;
        case FOURTHS: case FIFTHS:                   /* kept in the scale: where a perfect one isn't, the next one is */
            up = col == FOURTHS ? 5 : 7;
            for (i = 1; i < NV; i++) {
                int n = iv[i - 1] + up, o = iv[i - 1] + 6;
                iv[i] = strict && !IN(n) && IN(o) ? o : n;
            }
            break;
        default: break;
        }
        if (bass) {
            int top = iv[3] % 12 && iv[3] % 12 != bass && col != SHELL ? iv[3] : iv[2] % 12 != bass ? iv[2] : t[1];
            iv[3] = top; iv[2] = iv[1]; iv[1] = bass == 11 ? 12 : 0; iv[0] = bass - 12;
        }
        h->kind = col == SUS2 || col == SUS4 || col >= FOURTHS ? K_SUS : q == H || q == O ? K_DIM : q == m ? K_MINOR :
                  q == A || (q == D && col >= SEVENTH) ? K_DOM : K_MAJOR;
        if (bass && h->kind == K_MAJOR)
            h->kind = bass == 10 ? K_DOM : bass == 9 ? K_MINOR : bass == 8 ? K_DIM : K_MAJOR;
        h->nm.qual = qual_of(q, col);
    }
    key = ((s->ch[0] & 15) == m ? MIN : MAJ)[named];
    i = UP[r];
    if (q == O && (r == 1 || r == 3)) i--;       /* (going up: C# between C and D) */
    if (q == D && r == 6) i++;                   /* (going down: Gb7 to F) */
    spell((named + r) % 12, (key + i) % 7, &h->nm.letter, &h->nm.acc);
    h->nm.bass = NOBASS;
    h->nm.bass_acc = 0;
    if (bass)
        spell((named + bass) % 12, (key + UP[bass]) % 7, &h->nm.bass, &h->nm.bass_acc);
    if (over) {                                  /* (the root is the bass, the letter the chord's a fifth up) */
        h->nm.bass = h->nm.letter;
        h->nm.bass_acc = h->nm.acc;
        spell((named + r + over) % 12, (key + i + 4) % 7, &h->nm.letter, &h->nm.acc);
    }
#undef HAS
#undef IN
}

/* The chord's notes, the lowest first, as SPREAD sets them: the root where its key is (the C key's the C below the
 * middle one, or ROOT nearest it), so a key's chord is the same notes whatever was played before it. */
static int above(const int *n, int skip, int v)  /* v, an octave or more up: the first place no other note is in */
{
    int i;
    do {
        v += 12;
        for (i = 0; i < NV && (i == skip || n[i] != v); i++)
            ;
    } while (i < NV);
    return v;
}
SMALL static int below(const int *n, int skip, int v)
{
    int i;
    do {
        v -= 12;
        for (i = 0; i < NV && (i == skip || n[i] != v); i++)
            ;
    } while (i < NV);
    return v;
}
SMALL static void sort(int *n)
{
    int i, j, v;
    for (i = 1; i < NV; i++)
        for (v = n[i], j = i; j > 0; j--) {
            if (n[j - 1] <= v)
                break;
            n[j] = n[j - 1];
            n[j - 1] = v;
        }
}
SMALL static void place(const Chord *h, uint8_t *to)
{
    int n[NV], i, k, bass, spread = C.k[1];
    for (i = 0; i < NV; i++)
        n[i] = h->iv[i];
    sort(n);
    bass = n[0];
    if (h->pin)
        n[0] -= 60;                              /* (out of the others' way until they are set) */
    switch (spread) {
    case INV1: case INV2:
        for (k = spread == INV1 ? 1 : 2; k; k--) {
            if (h->pin)                          /* (over its own bass: the three above it turned over) */
                n[4 - k] = below(n, 4 - k, n[4 - k]);
            else {
                int twice = n[3] - n[0] == 12;   /* (a triad: the lowest is the one there are two of) */
                n[0] = twice ? n[1] + 12 : above(n, 0, n[0]);
                while (n[0] < n[3])
                    n[0] = above(n, 0, n[0]);
                sort(n);
            }
        }
        break;
    case DROP2: n[2] = below(n, 2, n[2]); break;
    case DROP3: n[1] = below(n, 1, n[1]); break;
    case OPEN: n[1] = above(n, 1, n[1]); break;
    case WIDE:
        if (n[1] + 12 == n[3]) {                 /* (the same note twice: the root, and those three an octave up) */
            n[1] += 12; n[2] += 12; n[3] += 12;
        } else {
            n[3] += 12;
            n[1] = above(n, 1, n[1]);
        }
        break;
    case LOWROOT: n[0] -= 12; bass -= 12; break;
    default: break;
    }
    sort(n);
    for (i = 0; i < NV - 1; i++)
        if (n[i + 1] == n[i] + 1 && n[i + 1] <= 0) {             /* (a semitone that low is mud) */
            n[i + 1] = above(n, i + 1, n[i + 1]);
            sort(n);
        }
    while (h->pin && n[0] < bass && n[0] + 12 <= n[1] - 2)       /* its bass goes back under the rest, near them */
        n[0] += 12;
    for (i = 0; i < NV; i++)
        to[i] = (uint8_t)(48 + h->root + n[i]);
}

/* A progression: not each chord the same shape over its own root, but the way a hand goes from one to the next. Each is
 * fitted to where the home chord lies in this SPREAD: a note goes to the nearest place to one of its four, all four the
 * least way in all, so notes in common stay and the others move a step or two. Fitted to that, and not to the chord before,
 * it is the same every time round. BAND's bass has the root, so any note may be the lowest; without one the root goes under. */
SMALL static void lead(const Chord *h, uint8_t *to)
{
    Chord home;
    uint8_t at[NV];
    int n[NV], x[NV], p, i, j, best = 1 << 20, k0 = C.k[0], under = (st.inst != I_BAND && !away()) || st.seq[0] == SEQ_STEP
        || C.k[1] == LOWROOT || KNOBS_NOW(I_BAND)[1] == 0;
    if (k0 == SLASH)
        C.k[0] = SEVENTH;
    make(0, 0, &home);
    C.k[0] = (uint8_t)k0;
    home.pin |= (uint8_t)under;                  /* (its root under it too) */
    place(&home, at);
    for (i = 0; i < NV; i++)
        n[i] = h->iv[i];
    sort(n);
    for (p = 0; p < 256; p++) {                  /* (which of the home chord's each goes to, two bits a note) */
        int used = 0, cost = 0;
        for (i = 0; i < NV; i++) {
            int slot = p >> 2 * i & 3, d = 48 + h->root + n[i] - at[slot] + 120, low = under && !i ? 9 : 6;
            d = (d + low) % 12 - low;
            used |= 1 << slot;
            x[i] = at[slot] + d;
            cost += d * d;
        }
        if (used != 15 || (under && (p & 3)))
            continue;
        for (i = 0; i < NV; i++)
            for (j = 0; j < i; j++) {
                int d = x[i] - x[j];
                if (d == 0 || (under && !j && d < 3))
                    cost += 1000;                /* (one note, or one under the root) */
                else if (d == 1 || d == -1)
                    cost += 12;                  /* (a semitone rubs) */
            }
        if (cost < best) {
            best = cost;
            for (i = 0; i < NV; i++)
                to[i] = (uint8_t)x[i];
        }
    }
    for (i = 0; i < NV; i++)
        n[i] = to[i];
    sort(n);
    for (i = 0; i < NV; i++)
        to[i] = (uint8_t)n[i];
}
SMALL static void lay_out(const Chord *h, uint8_t *to)
{
    if (PROG)
        lead(h, to);
    else
        place(h, to);
}

static int hold_on(void) { return st.keys[3] == 1 || (st.keys[3] == 2 && st.ip[st.inst].arp[0]); }

static int ahead;                                /* ms until the beat a chord is struck for (chords_beat) */
static void let_go(int key_too)                  /* the notes sent, taken back */
{
    int v;
    if (C.key >= 0)
        for (v = 0; v < NV; v++) {
            if (C.own)
                eng_post_prog(C.out[v], 0, ahead);
            else
                eng_post_off(C.out[v], ahead);
        }
    if (key_too && C.n && EVN(C.n - 1)->off == HELD)
        EVN(C.n - 1)->off = now;
    C.key = -1;
    if (key_too) {
        C.latched = 0;
        C.go = -1;
    }
}
SMALL void chords_stop(void)
{
    if (C.latched || C.run)
        eng_post(EV_UNLATCH, 0);
    let_go(1);
    C.run = 0;
}
/* another instrument is about to be in hand. BAND's progression goes on under it: what sounds is handed over (EV_INST) */
SMALL int chords_kept(void)
{
    if (C.back_here)
        C.back = 0;
    C.back_here = 0;
    if (!C.run || !C.home) {
        chords_stop();
        return 0;
    }
    C.go = -1;
    if (st.inst != I_BAND)
        return 0;
    C.oct = st.octave;
    C.own = 1;
    return 1;
}
int chords_running(void) { return C.run; }
/* The knobs and STRUM are saved in the first three instruments' spare bytes, each 1 up: a state from before CHORDS has
 * zeros there, and takes them as new. One of 0.8.0 or before has no PROG, and its last six SETs were songs;
 * up to 0.10.0 there was one PROG, and it is BAND's: the others' keys start nothing until theirs is turned. */
SMALL void chords_pack(void)
{
    st.ip[0].mix[1] = (uint8_t)((C.k[0] | C.k[1] << 4) + 1);
    st.ip[0].mix[2] = (uint8_t)(C.strum + 1);
    st.ip[1].mix[1] = (uint8_t)(C.k[3] + 1);
    st.ip[1].mix[2] = (uint8_t)(C.prog[1] + 1);
    st.ip[2].mix[2] = (uint8_t)(C.prog[0] + 1);
}
SMALL static void unpack(void)
{
    int a = st.ip[0].mix[1] - 1, b = st.ip[0].mix[2] - 1, c = st.ip[1].mix[1] - 1, p = st.ip[1].mix[2] - 1, q = st.ip[2].mix[2] - 1;
    C.k[0] = (uint8_t)(a >= 0 && (a & 15) < NCOLOR ? a & 15 : SEVENTH);
    C.k[1] = (uint8_t)(a >= 0 && a >> 4 < NSPREAD ? a >> 4 : OPEN);
    C.strum = (uint8_t)(b >= 0 && b <= 100 ? b : 25);
    if (p < 0 && c >= 20 && c < 26) {            /* (a song: its order, over the same chords) */
        p = c - 20 + SONGS;
        c = p == 6 ? 19 : 0;                     /* 12 BAR's are BLUES */
    }
    C.prog[1] = (uint8_t)(p >= 0 && p < NPROG ? p : FREE_HAND);
    C.prog[0] = (uint8_t)(q >= 0 && q < NPROG ? q : FREE_HAND);
    C.k[3] = (uint8_t)(c >= 0 && c < NSET ? c : 0);
}
SMALL void chords_init(void)
{
    C.on = C.hide = C.river = C.latched = C.crab = C.run = C.own = C.back = 0;
    C.key = C.go = -1;
    C.pos = -1;
    C.alt = 0;
    C.n = 0;
    unpack();
}
SMALL void chords_move(void)
{
    const ChEv *e = EVN(C.n - 1);
    int shift, up, i;
    if (C.key < 0 || !C.n || C.own)
        return;
    shift = 12 * (e->grp + st.octave) + opt[OPT_TRANS] - TRANS_MID;
    up = e->n[0] + shift > C.out[0];             /* (the highest first going up: none lands on one still held) */
    for (i = 0; i < NV; i++) {
        int v = up ? NV - 1 - i : i, n = iclamp(e->n[v] + shift, 0, 127);
        eng_post_move(C.out[v], n, e->vel);
        C.out[v] = (uint8_t)n;
    }
}

static f32 note_at(const uint8_t *n, int v)      /* (one too high or too low for the screen is moved in whole) */
{
    return 122.0f - (f32)(n[v] - 61 - imax(n[NV - 1] - 82, 0) + imax(43 - n[0], 0)) * SEMI;
}
static f32 note_y(const ChEv *e, int v) { return note_at(e->n, v) - 7.0f * (f32)e->grp; }
static f32 strand_y(const ChEv *e, int v, f32 age) { return lerpf(e->from[v], note_y(e, v), smooth01(age / 0.5f)); }

static const char *order(void) { return PROG >= SONGS ? PROGS[PROG].order : set_of()->order; }
static int order_n(const char *o) { int n = 0; while (o[n]) n++; return n; }

/* what would follow: the next in the set's order, and what else goes well after the last */
SMALL static void suggest(void)
{
    const Set *s = set_of();
    const char *o = order();
    int n = order_n(o), i, j, k, deg = C.n ? EVN(C.n - 1)->deg : 0;
    Chord h;
    for (k = 0; k < 3; k++) {
        int b = FREE, fit = -1;
        if (k == 0 && n)
            b = o[(C.pos + 1) % n] - '1';
        else if (k == 0 && !C.n)
            b = 0;
        else if (n && PROG)
            ;                                    /* (what comes next is settled) */
        else if (s->at != FREE)
            for (i = 0; i < 7; i++) {
                for (j = 0; j < k && C.next[j] != i; j++)
                    ;
                if (j == k && i != deg && FIT[(deg + s->at) % 7][(i + s->at) % 7] > fit) {
                    b = i;
                    fit = FIT[(deg + s->at) % 7][(i + s->at) % 7];
                }
            }
        C.next[k] = (uint8_t)b;
        if (b != FREE) {
            make(b, 0, &h);
            C.nn[k] = h.nm;
            if (k == 0 && C.n)
                lay_out(&h, C.to);
        }
    }
}

SMALL static void strike(int key, int deg, int grp, int vel, int mod)
{
    ChEv *e = EVN(C.n), *was = C.n ? EVN(C.n - 1) : 0;
    Chord h;
    int v, shift, own = away(), band = own || st.inst == I_BAND;
    if (was && (C.key >= 0 || C.latched || now - was->off < 60u))
        was->off = now;                          /* (straight on: the strands run through) */
    let_go(0);
    C.latched = 0;
    make(deg, mod, &h);
    lay_out(&h, e->n);
    e->kind = (uint8_t)h.kind;
    e->nm = h.nm;
    e->t = now;
    e->off = HELD;
    e->deg = (uint8_t)deg;
    e->mod = (uint8_t)mod;
    e->grp = (int8_t)grp;
    e->vel = (uint8_t)vel;
    for (v = 0; v < NV; v++)
        e->from[v] = was && was->off == now ? strand_y(was, v, (f32)imin((int)(now - was->t), 1000) * 0.001f) : note_y(e, v);
    shift = 12 * (grp + (own ? C.oct : st.octave)) + opt[OPT_TRANS] - TRANS_MID;
    if (band) {                                  /* its drums and bass hear of it first: its lowest note, and the fifth and third over that */
        int fifth = 7, third = 0;
        for (v = 1; v < NV; v++) {
            int d = (h.iv[v] - h.iv[0]) % 12;
            if (d == 6 || d == 8) fifth = d;
            if (d == 3 || d == 4) third = d;
        }
        for (v = 1; v < NV; v++)
            if ((h.iv[v] - h.iv[0]) % 12 == 7) fifth = 7;
        e->cue = (uint8_t)CUE(h.root + h.iv[0] + shift + 120, fifth, third);
        eng_post_band(e->cue, ahead);
    } else
        e->cue = 0;
    for (v = 0; v < NV; v++) {
        int late = !own && st.ip[st.inst].arp[0] ? 0 : v * C.strum * 80 / 100;        /* ms (the ARP does its own) */
        C.out[v] = (uint8_t)iclamp(e->n[v] + shift, 0, 127);
        if (own)
            eng_post_prog(C.out[v], vel, ahead + late);
        else
            eng_post_chord(C.out[v], vel, ahead + late, v > 0);
    }
    C.own = (uint8_t)own;
    C.key = (int8_t)key;
    C.n++;
    suggest();
    if (EGGS_ON) {                               /* the darkest chord there is has it out; a dominant, sometimes, its eyes */
        if (e->kind == K_DIM && C.crab != 2) {
            C.crab = 2;
            C.crab_t = now;
        } else if (e->kind == K_DOM && !C.crab && rng_next(&C.rng) % 3u == 0) {
            C.crab = 1;
            C.crab_t = now;
        }
    }
}
static void again(int key, int mod)              /* the chord held, there and then, as it is now */
{
    const ChEv *e = EVN(C.n - 1);
    strike(C.key >= 0 ? C.key : key, e->deg, e->grp, e->vel, mod);
}

/* C# and D#: one back or on in the set's order. Without one, D# takes what follows best, C# the last but one. */
static int stepping(int key) { return key == 8 || key == 20 ? -1 : key == 10 || key == 22 ? 1 : 0; }
static int white(int deg, int grp)               /* the key with that chord, in that octave (or in the middle one) */
{
    int w = 4 + deg + 7 * grp;
    return WHITE[w >= 0 && w < 16 ? w : 4 + deg];
}
SMALL static void step_key(int key, int dir, int vel)
{
    const char *o = order();
    int n = order_n(o), deg = 0;
    if (n) {
        C.pos = (int8_t)(C.pos < 0 ? 0 : (C.pos + dir + n) % n);
        deg = o[(int)C.pos] - '1';
    } else if (dir > 0 && C.n)
        deg = C.next[0];
    else if (C.n > 1)
        deg = EVN(C.n - 2)->deg;
    if (C.run)                                   /* (the lit key goes along) */
        key = white(deg, C.go_grp);
    else if (C.key >= 0 && !stepping(C.key))     /* (a white key held keeps it) */
        key = C.key;
    strike(key, deg, C.go_grp, vel, C.alt);
}
static SMALL void begin(int grp)                 /* a key struck with PROG on: it goes on by itself from here */
{
    C.beats = 0.0f;
    C.beat_was = eng_beat();
    C.go_grp = (int8_t)grp;
    C.last = 0;
    if (!PROG || C.run)
        return;
    C.run = 1;
    C.home = st.inst == I_BAND;
    C.seen = 0;
}

SMALL void chords_key(int key, int down, int vel)
{
    int w, held = C.n && (C.key >= 0 || C.latched), note = (key + 5) % 12, mod = note == 6 ? MOD_FLIP : note == 8 ? MOD_SEVENTH : note == 10 ? MOD_SUS : 0;
    if (mod) {
        C.alt = (uint8_t)(down ? C.alt | mod : C.alt & ~mod);
        if (down && held)
            again(key, EVN(C.n - 1)->mod ^ mod); /* (struck again, it is taken back) */
        if (down)
            return;
    }
    if (!down) {
        if (key == C.go)
            C.go = -1;
        if (key != C.key || C.run)
            return;
        if (C.go >= 0) {                         /* (C# or D# still down has it now) */
            C.key = C.go;
            return;
        }
        if (hold_on()) {
            let_go(0);
            C.latched = 1;
        } else
            let_go(1);
        return;
    }
    if (stepping(key) < 0 && held && EVN(C.n - 1)->mod) {
        again(key, 0);                           /* back: as it was before F# G# A# */
        return;
    }
    if (stepping(key)) {
        C.go = (int8_t)key;
        begin(held && (C.latched || C.run || !stepping(C.key)) ? EVN(C.n - 1)->grp : key > 19);
        step_key(key, stepping(key), vel);
        return;
    }
    for (w = 0; w < 16 && WHITE[w] != key; w++)
        ;
    if (w < 16) {
        const char *o = order();
        int n = order_n(o), i, deg = (w + 3) % 7, grp = w < 4 ? -1 : w < 11 ? 0 : 1;
        for (i = 1; i <= n; i++)                 /* played by hand, the order goes on from wherever that is in it */
            if (o[(C.pos + i) % n] - '1' == deg) {
                C.pos = (int8_t)((C.pos + i) % n);
                break;
            }
        C.go = -1;
        begin(grp);
        strike(key, deg, grp, vel, C.alt);
    }
}

/* C# or D# held, or a progression: the next every bar, on the engine's own beat (so with the loop, and with CLOCK IN) */
void chords_beat(f32 beat)            /* (the sequencer going, on its bar lines) */
{
    f32 d = fractf(beat - C.beat_was + 1.0f), bar = (f32)seq_bar_ticks() * (1.0f / 96.0f), left, at = eng_bar(), beats;
    int crossed = at >= 0.0f && at < C.at_was - bar * 0.5f;
    C.beat_was = beat;
    C.at_was = at;
    C.slow = (uint32_t)imax(imin((int)(now - C.t_was), 200), (int)(C.slow * 7u / 8u));
    C.t_was = now;
    if (C.run && C.home) {                       /* (whatever stopped its drums has stopped it: PLAY, a clock, a clear) */
        if (band_running())
            C.seen = 1;
        else if (C.seen) {
            chords_stop();
            return;
        }
    }
    if (C.key < 0 || (C.go < 0 && !C.run) || d > 0.75f) /* (more than that: it was set back; a slow frame can be half a beat) */
        return;
    C.beats += d;
    left = bar - C.beats;
    if (at >= 0.0f) {                            /* the next bar line, but for one less than half a bar after the key: */
        left = bar - at;                         /* pressed a little early, it was pressed for that one */
        if (C.beats + left < bar * 0.5f)
            left += bar;
        if (crossed && C.beats > bar * 0.5f)     /* (the frame came too late for it: now, then, and not a bar on) */
            left = 0.0f;
    }
    beats = left;
    left *= 60000.0f / (f32)iclamp(st.glo[0], 40, 240);
    if (left < (f32)imax(60, (int)C.slow * 3 / 2)) {     /* (a frame or two before, however long they take: the engine strikes it on the beat) */
        C.beats = -beats;
        ahead = (int)maxf(left, 0.0f);
        if (C.run && C.go < 0 && !away() && (C.last || eng_take_ends())) {      /* recorded: from here on the loop has it */
            let_go(1);
            C.run = 0;
            ahead = 0;
            if (hold_on())
                eng_post(EV_UNLATCH, 0);
            return;
        }
        step_key(C.go, C.go < 0 ? 1 : stepping(C.go), EVN(C.n - 1)->vel);
        ahead = 0;
    }
}

/* ARP held. BAND's keys are always chords: there it is the river, or the records again */
SMALL int chords_hold(int home)
{
    if (st.inst == I_BAND) {
        C.river = !(home && C.river);
        return 0;
    }
    if (kit() || beat_live()) {
        if (!C.on)
            return 2;
    } else if (away()) {                         /* (BAND has them: they are the hand's again, here) */
        chords_stop();
        C.on = 0;
    }
    chords_toggle();
    return 1;
}
/* PLAY. What it stops it brings back: BAND, with its progression from the first chord or without one, whatever is in hand by
 * then, and a progression on the instrument it was on. Stopped with BAND itself in hand, going on to another is the end of
 * it, and HUSH is anywhere (chords_forget). A progression with nothing else going stops here; with BAND in hand and nothing
 * there at all it starts, at its first chord. */
enum { NOTHING, THE_BAND, THE_CHORDS };
SMALL void chords_forget(void) { C.back = NOTHING; }
SMALL int chords_play(int idle, int stops)
{
    int back = C.back;
    if (stops) {
        C.back = C.run ? THE_CHORDS : band_running() && !band_lay() ? THE_BAND : NOTHING;      /* (a layer's band is the loop's to bring) */
        C.back_home = C.run ? C.home : 1;
        C.back_here = st.inst == I_BAND || !C.back_home;
    } else if (idle)
        C.back = NOTHING;
    if (C.run) {
        if (C.home)
            return 0;                            /* (its drums stop, and it with them) */
        chords_stop();
        return idle;
    }
    if (!idle || stops)
        return 0;
    if (back == THE_CHORDS && (!C.prog[C.back_home] || (!C.back_home && !chords_live())))
        back = C.back_home ? THE_BAND : NOTHING;
    if (back == NOTHING && idle == 2 && st.inst == I_BAND && PROG) {
        back = THE_CHORDS;
        C.back_home = 1;
        C.go_grp = 0;
    }
    if (back == NOTHING)
        return 0;
    if (C.back_home && st.inst != I_BAND)
        ui_say(insts[I_BAND & (NINST - 1)]->name);
    if (back == THE_BAND || idle == 1)
        eng_post(EV_PLAY, C.back_home);
    if (back == THE_CHORDS) {
        C.pos = -1;
        C.go = -1;
        begin(C.go_grp);
        C.run = 1;                               /* (BAND's, from another instrument: that one's PROG has no say) */
        C.home = C.back_home;
        C.seen = 0;
        step_key(-1, 1, C.n ? EVN(C.n - 1)->vel : 100);
    }
    return 1;
}
SMALL void chords_taken(void)
{
    if (C.run && eng_take_late())
        C.last = 1;                              /* (the loop has missed this bar's start: what sounds rings it out) */
    else if (C.run)
        chords_stop();
}
SMALL uint8_t *chords_strum(void) { return chords_live() && !st.ip[st.inst].arp[0] && !page_own ? &C.strum : 0; }

SMALL int chords_toggle(void)
{
    chords_stop();
    C.on ^= 1;
    C.hide = 0;
    C.alt = 0;
    C.pos = -1;
    suggest();
    return C.on;
}

SMALL void chords_loaded(void)
{
    C.back = 0;
    let_go(1);
    C.run = 0;
    unpack();
    C.pos = -1;
    suggest();
}
SMALL void chords_reset(void)
{
    st.ip[0].mix[1] = st.ip[0].mix[2] = st.ip[1].mix[1] = st.ip[1].mix[2] = st.ip[2].mix[2] = 0;
    unpack();
    C.pos = -1;
    suggest();
}

static const uint8_t KMAX[4] = {NCOLOR - 1, NSPREAD - 1, NPROG - 1, NSET - 1};
SMALL const char *chords_knob(int i, int *v, int *max, const char **text)
{
    static const char *const N[4] = {"COLOR", "SPREAD", "PROG", "SET"}, *const SP[NSPREAD] = {"CLOSE", "1ST INV", "2ND INV", "DROP 2",
                             "DROP 3", "OPEN", "WIDE", "LOW ROOT"};
    static const char *const Z[NCOLOR] = {"POWER", "TRIADS", "SUS 2", "SUS 4", "ADD 9", "SIXTHS", "SEVENTHS", "SHELLS", "NINTHS",
                                          "ELEVENTHS", "FOURTHS", "FIFTHS", "SLASH"};
    i &= 3;
    *v = i == 2 ? PROG : C.k[i];
    *max = KMAX[i];
    *text = i == 0 ? Z[C.k[0]] : i == 3 ? set_of()->name : i == 1 ? SP[C.k[1]] : PROGS[PROG].name;
    return N[i];
}
SMALL void chords_turn(int i, int v)
{
    uint8_t *k = (i &= 3) == 2 ? &PROG : &C.k[i];
    v = iclamp(v, 0, KMAX[i]);
    if (v == *k)
        return;
    *k = (uint8_t)v;
    chords_pack();
    if (i == 2 && !v && C.run)
        chords_stop();                           /* FREE: the hand's again */
    if (i == 2 || (i == 3 && (!C.run || PROG == OWN)))
        C.pos = -1;                              /* (the chord held goes on; the next is the new set's) */
    if (i < 2 && C.key >= 0)
        again(C.key, EVN(C.n - 1)->mod);                /* the chord in hand takes its new colour or shape there and then */
    else
        suggest();
}

/* the panel's keys: 1 lit (the one down, and what would follow best), 0 the two other good ones */
SMALL uint32_t chords_leds(int lit)
{
    uint32_t m = 0;
    int w;
    for (w = 0; w < 16; w++) {
        int d = (w + 3) % 7;
        if (lit ? d == C.next[0] && (C.n || (w >= 4 && w < 11)) : C.n && (d == C.next[1] || d == C.next[2]) && d != C.next[0])
            m |= 1u << WHITE[w];                 /* (the first, to start from: in the middle alone) */
    }
    if (!lit)
        m |= 1u << 10 | 1u << 22;                /* D#: on from here */
    if (C.key >= 0)
        m = lit ? m | 1u << C.key : m & ~(1u << C.key);
    if (C.go >= 0)
        m = lit ? m | 1u << C.go : m & ~(1u << C.go);
    return m;
}

SMALL void chords_ink(uint8_t rgb[3])
{
    int c;
    f32 u;
    const uint8_t *a = st.ink[st.inst], *b = a;
    if (!C.n) {
        for (c = 0; c < 3; c++)
            rgb[c] = a[c];
        return;
    }
    b = INK[EVN(C.n - 1)->kind];
    if (C.n > 1)
        a = INK[EVN(C.n - 2)->kind];
    u = smooth01((f32)imin((int)(now - EVN(C.n - 1)->t), 1000) * (1.0f / 160.0f));
    for (c = 0; c < 3; c++)
        rgb[c] = (uint8_t)(lerpf((f32)a[c], (f32)b[c], u) + 0.5f);
}

/* ---- names ----------------------------------------------------------------------------------- */
/* the font has capitals only: the small m and the flat are drawn here */
static SMALL f32 name_run(const Name *nm, f32 x, f32 y, f32 size, f32 w, f32 a, int draw)
{
    char r[3] = {"CDEFGAB"[nm->letter], 0, 0};
    const char *q = nm->qual;
    f32 s = size * 0.5f, x0 = x;
    if (nm->acc > 0) r[1] = '#';
    if (draw) g_text(x, y, r, size, w, a, 0);
    x += g_text_w(r, size) + size * 0.2f;
    if (nm->acc < 0) {
        if (draw) {
            f32 p[10];
            p[0] = x; p[1] = y; p[2] = x; p[3] = y + size * 0.62f; p[4] = x + size * 0.27f; p[5] = y + size * 0.42f;
            p[6] = x + size * 0.2f; p[7] = y + size * 0.3f; p[8] = x; p[9] = y + size * 0.36f;
            g_poly(p, 5, 0, w * 0.85f, a);
        }
        x += size * 0.42f;
    }
    if (*q == 'm') {
        if (draw) {
            f32 b = y + size, t = b - s, u = maxf(size * 0.2f, 3.0f), c = size * 0.09f, p[14], k[10];
            p[0] = x; p[1] = b; p[2] = x; p[3] = t; p[4] = x; p[5] = t + c; p[6] = x + c; p[7] = t; p[8] = x + u - c; p[9] = t;
            p[10] = x + u; p[11] = t + c; p[12] = x + u; p[13] = b;
            k[0] = x + u; k[1] = t + c; k[2] = x + u + c; k[3] = t; k[4] = x + 2.0f * u - c; k[5] = t; k[6] = x + 2.0f * u; k[7] = t + c;
            k[8] = x + 2.0f * u; k[9] = b;
            g_poly(p, 7, 0, w, a);
            g_poly(k, 5, 0, w, a);
        }
        x += 2.0f * maxf(size * 0.2f, 3.0f) + size * 0.22f;
        q++;
    }
    if (*q) {
        if (draw) g_text(x, y, q, s, w * 0.85f, a, 0);
        x += g_text_w(q, s);
    } else
        x -= size * 0.2f;
    if (nm->bass != NOBASS) {                    /* over another note: C/B */
        Name b = {nm->bass, NOBASS, nm->bass_acc, 0, ""};
        x += *q ? 0.0f : size * 0.2f;
        if (draw) g_text(x, y, "/", s, w * 0.85f, a, 0);
        x += g_text_w("/", s) + s * 0.25f;
        x += name_run(&b, x, y, s, w * 0.85f, a, draw);
    }
    return x - x0;
}
static SMALL void name(const Name *nm, f32 x, f32 y, f32 size, f32 w, f32 a, int align)    /* align 1: x its middle, 2: its right end */
{
    f32 l = name_run(nm, 0.0f, 0.0f, size, w, a, 0);
    if (align == 2 && l > 44.0f) {               /* (a long one stays off the strands) */
        size *= 44.0f / l;
        l = 44.0f;
    }
    if (a > 0.01f)
        name_run(nm, align == 1 ? x - l * 0.5f : align == 2 ? x - l : x, y, size, w, a, 1);
}

static int rowed(void) { return PROG && *order(); }
/* PROG: its chords along the bottom, four bars of them, the one that sounds in a box. 0: there is no order to show */
SMALL int chords_row(void)
{
    const char *o = order();
    int n = order_n(o), at = C.pos < 0 || C.pos >= n ? 0 : C.pos, i = at & ~3, end = imin(i + 4, n), k = C.k[0];
    f32 x = 39.0f;
    if (!rowed())
        return 0;
    if (ui_told())                               /* (a word is up there for a moment) */
        return 1;
    C.k[0] = TRIAD;                              /* (their names at their shortest) */
    for (; i < end; i++, x += 54.0f) {
        int on = C.run && i == C.pos && C.n && EVN(C.n - 1)->deg == o[i] - '1';
        f32 l, z = 14.0f;
        Chord h;
        make(o[i] - '1', 0, &h);
        l = name_run(&h.nm, 0.0f, 0.0f, z, 1.9f, 1.0f, 0);
        if (l > 44.0f)
            z *= 44.0f / l;
        if (on) {
            g_rect(x - 24.0f, 219.0f, 48.0f, 21.0f, 1.0f);
            g_mode(G_PAINT);
        }
        name(&h.nm, x, 229.5f - 0.5f * z, z, 1.9f, on ? 0.011f : C.run && i < at ? 0.4f : 0.85f, 1);
        g_mode(G_MAX);
    }
    C.k[0] = (uint8_t)k;
    return 1;
}

/* the chord a cue was made of, as it was named if it is one of the last played; else its triad (a loop from a slot) */
SMALL void chords_name(int cue, f32 x, f32 y, f32 size, f32 w)
{
    static const char *const Q[5] = {"m-5", "+", "m", "", "5"};
    Name nm = {0, NOBASS, 0, 0, Q[(cue - 1) / 12 % 5]};
    f32 l, z = size;
    int i;
    spell((cue - 1) % 12, 0, &nm.letter, &nm.acc);
    for (i = FIRST; i < (int)C.n; i++)
        if (EVN(i)->cue == cue)
            nm = EVN(i)->nm;
    l = name_run(&nm, 0.0f, 0.0f, size, 4.0f, 1.0f, 0);
    if (l > w)
        z *= w / l;
    name(&nm, x, y + (size - z) * 0.5f, z, z * 0.105f, 1.0f, 1);
}

/* ---- the water --------------------------------------------------------------------------------- */
static f32 T, veil;                                /* seconds, for what only goes round; how far the picture is dimmed */
static f32 foam;
#define sea h1_scratch                           /* each row's water's edge now, */
#define wet (h1_scratch + FB_H)                  /* and how far up its sand is wet */
typedef char the_scratch_holds_the_shore[H1_SCRATCH_N >= 2 * FB_H ? 1 : -1];

static f32 secs(uint32_t t) { return (f32)(int32_t)(now - t) * 0.001f; }
static f32 hs(uint32_t x) { x = x * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (f32)(x >> 8) * (1.0f / 16777216.0f); }
/* a run of one row's pixels, straight into the picture: the shore is a few of these a row */
SMALL static void span(int y, f32 x0, f32 x1, f32 a)
{
    uint8_t *row = &g_fb[y * FB_W];
    int xa, xb, x, v = (int)(sat(a * veil) * 255.0f);
    x0 = maxf(x0, 0.0f);
    x1 = minf(x1, (f32)FB_W);
    if (x1 <= x0 || v < 1)
        return;
    xa = (int)x0;
    xb = (int)x1;
    x = (int)((f32)v * (1.0f - (x0 - (f32)xa)));
    if (xa < FB_W && row[xa] < x) row[xa] = (uint8_t)x;
    for (x = xa + 1; x < xb; x++)
        if (row[x] < v) row[x] = (uint8_t)v;
    x = (int)((f32)v * (x1 - (f32)xb));
    if (xb > xa && xb < FB_W && row[xb] < x) row[xb] = (uint8_t)x;
}

/* how much a chord still sounds in the picture, at so many ms after it was struck */
static f32 sound(const ChEv *e, uint32_t t) { return e->off == HELD || (int32_t)(t - e->off) < 0 ? 1.0f : exp2fx(-(f32)(t - e->off) * 0.006f); }

static f32 reach(f32 a) { return a <= 0.0f ? 0.0f : a < TURN ? ease_out(a / TURN) : 1.0f - smooth01((a - TURN) / (GONE - TURN)); }
static f32 ragged(int i, f32 y)                  /* every wave its own outline, 0..1 */
{
    f32 k = hs((uint32_t)i * 77u + 5u);
    return 0.5f + 0.27f * sin_turns(y / 97.0f + k) + 0.15f * sin_turns(y / 41.0f + k * 3.1f) + 0.08f * sin_turns(y / 19.0f + k * 7.7f);
}
static f32 tongues(const ChEv *e, f32 y)         /* 1 where a strand of it comes in, 0 between them */
{
    f32 s = 0.0f;
    int v;
    for (v = 0; v < NV; v++) {
        f32 d = (y - note_y(e, v)) * (1.0f / 8.5f);
        if (d > -2.6f && d < 2.6f)
            s = maxf(s, exp2fx(-d * d));
    }
    return s;
}

/* The shore. Its edge is worked out every fourth row and drawn straight between. */
static SMALL void shore(void)
{
    int w[4], nw = 0, here = -1, i, y, j;
    f32 feed = 0.0f;
    uint32_t th = now - (uint32_t)(TRAVEL * 1000.0f);
    foam = 0.0f;
    for (i = (int)C.n - 1; i >= FIRST; i--) {
        f32 a = secs(EVN(i)->t) - TRAVEL;
        if (a <= 0.0f)
            continue;
        if (here < 0) {
            here = i;
            feed = sound(EVN(i), th);
        }
        if (a < GONE + 3.0f && nw < 4) {
            w[nw++] = i;
            foam = maxf(foam, (0.5f + 0.5f * (f32)EVN(i)->vel / 127.0f) * (1.0f - sat((a - 0.5f) / 2.0f)));
        }
    }
    for (y = 0; y < FB_H + 4; y += 4) {
        f32 fy = (f32)y, base = SHORE + 2.5f * sin_turns(fy / 190.0f + 0.1f) + sin_turns(fy / 53.0f + T * 0.06f), up, dry = 0.0f;
        up = 3.0f + 2.5f * sin_turns(T / 2.9f + fy / 420.0f) + 1.5f * sin_turns(T / 1.7f - fy / 260.0f);     /* lapping, always */
        if (here >= 0 && feed > 0.02f)
            up += feed * tongues(EVN(here), fy) * (4.0f + 1.5f * sin_turns(T / 1.3f + fy / 80.0f));
        for (i = 0; i < nw; i++) {
            const ChEv *e = EVN(w[i]);
            f32 a = secs(e->t) - TRAVEL, far = RUN * (0.35f + 0.65f * (f32)e->vel / 127.0f) * (0.3f + 0.3f * ragged(w[i], fy) + 0.4f * tongues(e, fy));
            up = maxf(up, far * reach(a));
            dry = maxf(dry, a > TURN ? far * sat(1.0f - (a - TURN) / 4.5f) : 0.0f);
        }
        i = imin(y, FB_H - 1);
        sea[i] = base - up;
        wet[i] = base - maxf(dry, up);
        if (y)
            for (j = y - 3; j < i; j++) {
                f32 u = (f32)(j - y + 4) / (f32)(i - y + 4);
                sea[j] = lerpf(sea[y - 4], sea[i], u);
                wet[j] = lerpf(wet[y - 4], wet[i], u);
            }
    }
    for (y = 0; y < FB_H; y++) {                 /* the shallows, darker to the right */
        uint8_t *row = &g_fb[y * FB_W];
        f32 v0 = 61.0f * veil, slope = v0 / (68.0f + 3.0f * sin_turns((f32)y / 90.0f + T * 0.05f));
        int x = imax(0, (int)sea[y]), v = (int)(v0 * 256.0f), dv = (int)(slope * 256.0f);
        for (; v > 0 && x < FB_W; x++, v -= dv)
            row[x] = (uint8_t)(v >> 8);
        if ((y & 15) == 0)
            G_POLL();
    }
}

static SMALL void sand(void)                           /* over what ran past the water's edge */
{
    int y, x, i;
    for (y = 0; y < FB_H; y++) {
        uint8_t *row = &g_fb[y * FB_W];
        for (x = 0; x < (int)sea[y]; x++)
            row[x] = 0;
        span(y, wet[y], sea[y], 0.17f);          /* wet, it shines */
    }
    for (i = 0; i < 230; i++) {
        int gx = (int)(59.0f * hs((uint32_t)i)), gy = (int)(239.0f * hs((uint32_t)i + 1000u)), v = (int)(veil * (50.0f + 60.0f * hs((uint32_t)i + 3000u)));
        if ((f32)gx < sea[gy] - 1.0f && g_fb[gy * FB_W + gx] < v)
            g_fb[gy * FB_W + gx] = (uint8_t)v;
    }
    G_POLL();
}

static SMALL void surf(void)                           /* foam, bubbles, spray */
{
    int y, i, v, w;
    for (y = 0; y < FB_H; y++) {
        f32 fy = (f32)y, lace = 0.5f + 0.5f * sin_turns(fy / 13.0f + 0.3f * sin_turns(fy / 37.0f) + T * 0.05f), f = maxf(foam, 0.25f) * (0.55f + 0.45f * lace);
        span(y, sea[y], sea[y] + 2.0f + 10.0f * f * (0.4f + 0.6f * lace), 0.55f * f);
        span(y, sea[y], sea[y] + 1.6f + 5.0f * f, 0.5f + 0.5f * f);
    }
    for (i = 0; i < 30; i++) {
        uint32_t id = (uint32_t)i;
        f32 fy = 236.0f * hs(id + 300u) + 2.0f * sin_turns(T * 0.2f + hs(id)), rr = 1.0f + 2.0f * hs(id + 90u);
        g_ellipse(sea[iclamp((int)fy, 0, FB_H - 1)] + 7.0f + 26.0f * hs(id + 50u) * (0.4f + 0.6f * foam), fy, rr * 0.9f, rr * 1.3f, 1.0f, 0.12f + 0.6f * foam * hs(id + 70u));
    }
    for (w = (int)C.n - 1; w >= FIRST; w--) {    /* where each strand of it breaks */
        const ChEv *e = EVN(w);
        f32 a = secs(e->t) - TRAVEL, hit = 0.4f + 0.6f * (f32)e->vel / 127.0f;
        if (a < 0.0f) continue;
        if (a > 0.8f) break;
        for (v = 0; v < NV; v++) {
            f32 y0 = note_y(e, v);
            g_glow(SHORE - 6.0f, y0, 20.0f, 0.55f * hit * (1.0f - a / 0.8f));
            for (i = 0; i < 9; i++) {
                uint32_t id = (uint32_t)(w * 400 + v * 40 + i);
                f32 q = 0.5f + 0.34f * (hs(id) - 0.5f), sp = (35.0f + 75.0f * hs(id + 7u)) * hit;
                g_disc(SHORE - 2.0f + sp * cos_turns(q) * a, y0 + sp * sin_turns(q) * a - 22.0f * a + 85.0f * a * a, 0.5f + 1.9f * (1.0f - a / 0.8f) * hs(id + 3u), 1.0f - a / 0.8f);
            }
        }
    }
}

/* ---- who is about -------------------------------------------------------------------------------- */
#define CRAB_STAYS 2.9f
#define CRAB_LOOKS 1.5f
static SMALL void crab(f32 dt)                         /* as big as the sandpiper is */
{
    f32 a, up, to = 40.0f, y0 = 203.0f, y, d, out, look = 0.5f * sin_turns(T * 0.45f), cx;
    int i, k;
    if (!C.crab)
        return;
    a = secs(C.crab_t) - 0.5f;
    up = C.crab == 2 ? smooth01(a / 0.45f) * (1.0f - smooth01((a - CRAB_STAYS) / 0.35f))
                     : 0.42f * smooth01(a / 0.3f) * (1.0f - smooth01((a - CRAB_LOOKS) / 0.2f));
    if (a > CRAB_STAYS + 0.4f)
        C.crab = 0;
    if (up < 0.01f)
        return;
    out = sat((up - 0.6f) * 2.5f);
    for (i = 194; i < 210; i++)
        to = minf(to, sea[i] - 11.0f);
    to = maxf(to - 7.0f + 7.0f * out * sin_turns(T * 0.55f), 9.0f);          /* sideways, up and down its patch */
    d = clampf(to - C.crab_x, -35.0f * dt, 35.0f * dt) * out;
    cx = C.crab_x += d;
    C.crab_legs = fractf(C.crab_legs + absf(d) * 0.2f);
    y = y0 + 8.0f * (1.0f - up);
    g_mode(G_PAINT);
    g_ellipse(cx, y, 6.0f, 4.2f, 0.0f, 0.0f);
    g_mode(G_MAX);
    for (k = -1; k <= 1; k += 2) {
        f32 s1 = (f32)k, wave = out * (0.5f + 0.5f * sin_turns(T / 0.6f + (k > 0 ? 0.0f : 0.5f))), ax = cx + s1 * 6.2f, ay = y - 2.0f - 3.4f * wave;
        for (i = 0; i < 3 && up > 0.5f; i++) {
            f32 s = 0.9f * sin_turns(C.crab_legs + (f32)i * 0.33f + (k > 0 ? 0.5f : 0.0f)), lx = cx + s1 * (2.6f + 1.2f * (f32)i);
            g_line(lx, y + 1.4f, lx + s1 * 1.4f + s, y + 4.6f - 0.5f * (f32)i, 0.9f, 0.7f);
        }
        if (up > 0.5f) {                         /* an arm, and its claw, open and shut */
            g_line(cx + s1 * 3.8f, y - 0.6f, ax, ay, 1.1f, 0.85f);
            g_line(ax, ay, ax - s1 * 0.9f, ay - 2.4f, 1.2f, 1.0f);
            g_line(ax, ay, ax + s1 * (0.8f + 0.9f * wave), ay - 2.2f, 1.2f, 1.0f);
        }
        g_line(cx + s1 * 1.6f, y - 2.0f, cx + s1 * 1.8f, y - 4.0f, 0.9f, 0.9f);
        g_disc(cx + s1 * 1.8f + look * (1.0f - out), y - 4.6f, 1.15f, 1.0f);
    }
    g_ellipse(cx, y, 4.6f, 2.8f, 0.0f, 0.95f);
    if (up < 0.98f) {                            /* what is still under the sand (and not a pixel of the sea) */
        for (i = 0; i < 11; i++) {
            int ry = (int)(y0 + 3.0f - 2.0f * (1.0f - up)) + i, x, x1 = imin((int)cx + 10, (int)sea[ry] - 1);
            for (x = imax(0, (int)cx - 10); x < x1; x++)
                g_fb[ry * FB_W + x] = 0;
        }
        for (i = -3; i <= 3; i++)                /* the heap it comes up through */
            g_disc(cx + 1.8f * (f32)i, y0 + 3.0f - 0.12f * (f32)(9 - i * i) + 1.4f * hs((uint32_t)(i + 40)), 0.7f, 0.6f * sat(3.0f * (1.0f - up)));
    }
}

static SMALL void bird(f32 dt)                         /* after the water as it draws back, off when the crab is out */
{
    f32 by = (rowed() ? 200.0f : 222.0f) + 5.0f * sin_turns(T * 0.06f), to = 99.0f, d, face, peck, s1, hx, hy, bx;
    int y, away = C.crab == 2 && secs(C.crab_t) > 0.7f;
    C.bird_air = sat(C.bird_air + (away ? dt : -dt) * (1.0f / 1.7f));
    if (C.bird_air >= 1.0f)
        return;
    for (y = (int)by - 8; y < (int)by + 9; y++)
        to = minf(to, sea[iclamp(y, 0, FB_H - 1)]);
    to = maxf(to - 12.0f, 8.0f);
    if (C.bird_air > 0.0f) {                     /* up over the beach and out of the top, or down again */
        f32 air = C.bird_air, flap = sin_turns(T * 5.5f), x = C.bird_x + 13.0f * sin_turns(air * 0.8f), yy = by - 4.0f - 236.0f * air * (0.35f + 0.65f * air), w = 8.5f;
        int k;
        g_mode(G_PAINT);
        g_ellipse(x, yy, 7.0f, 4.5f, 0.0f, 0.0f);
        g_mode(G_MAX);
        g_ellipse(x, yy, 5.2f, 2.6f, 0.0f, 0.95f);
        g_disc(x + 5.0f, yy - 1.8f, 2.2f, 0.95f);
        g_line(x + 6.5f, yy - 1.6f, x + 10.5f, yy - 0.8f, 1.1f, 0.9f);
        g_line(x - 4.0f, yy, x - 8.5f, yy + 1.0f, 1.6f, 0.8f);
        for (k = 0; k < 2; k++) {
            f32 o = (f32)k * 2.5f - 1.0f, a = k ? 1.0f : 0.6f;
            g_line(x + o, yy - 1.0f, x + o - 2.5f, yy - 1.0f - w * 0.6f * flap, 2.6f, a);
            g_line(x + o - 2.5f, yy - 1.0f - w * 0.6f * flap, x + o - 6.0f, yy - 1.0f - w * 1.15f * flap, 1.7f, a);
        }
        return;
    }
    d = (to - C.bird_x) * minf(1.0f, dt * (to < C.bird_x ? 12.0f : 2.8f));
    bx = C.bird_x += d;
    C.step = fractf(C.step + minf(absf(d) * 0.2f, 0.24f));
    face = d < -5.0f * dt ? -1.0f : 1.0f;
    peck = absf(d) < 5.0f * dt ? 2.5f * sat(sin_turns(T * 1.4f) * 3.0f - 1.5f) : 0.0f;
    s1 = 2.4f * sin_turns(C.step);
    hx = bx + 4.6f * face; hy = by - 4.0f + peck;
    g_mode(G_PAINT);
    g_ellipse(bx, by, 6.6f, 4.6f, 0.0f, 0.0f);
    g_disc(hx, hy, 3.6f, 0.0f);
    g_mode(G_MAX);
    g_line(bx - 0.8f, by + 2.0f, bx - 0.8f + s1, by + 7.0f, 1.1f, 0.8f);
    g_line(bx + 0.8f, by + 2.0f, bx + 0.8f - s1, by + 7.0f, 1.1f, 0.8f);
    g_ellipse(bx, by, 5.0f, 3.1f, 0.0f, 0.95f);
    g_line(bx - 3.6f * face, by - 0.4f, bx - 7.0f * face, by + 0.4f, 1.7f, 0.8f);
    g_disc(hx, hy, 2.4f, 0.95f);
    g_line(hx + 2.0f * face, hy + 0.3f, hx + 5.8f * face, hy + 1.3f + peck, 1.1f, 0.9f);
}

/* ---- the river ------------------------------------------------------------------------------------- */
static SMALL void words(int still)
{
    const ChEv *e = C.n ? EVN(C.n - 1) : 0;
    f32 a = e ? secs(e->t) : 0.0f, open, mid;
    int i;
    if (!e) {
        g_text(136.0f, 104.0f, "PLAY A", 15.0f, 2.0f, 0.9f, 1);
        g_text(136.0f, 128.0f, "WHITE KEY", 15.0f, 2.0f, 0.9f, 1);
        g_text(136.0f, 160.0f, set_of()->name, 10.0f, 1.3f, 0.6f, 1);
        return;
    }
    name(&e->nm, 120.0f, still ? 90.0f : 14.0f - 3.0f * exp2fx(-minf(a, 9.0f) * 7.0f), still ? 44.0f : 28.0f, still ? 4.4f : 3.0f, 1.0f, 1);
    open = still ? 1.0f : smooth01((a - 0.25f) / 0.4f);
    mid = still ? 170.0f : 0.5f * (note_at(C.to, 0) + note_at(C.to, 3));
    for (i = 0; i < 3; i++) {
        f32 size = i ? 10.0f : 14.0f;
        if (C.next[i] == FREE)
            continue;
        name(&C.nn[i], still ? 120.0f + (i == 1 ? -70.0f : i ? 70.0f : 0.0f) : 236.0f, mid - size * 0.5f + (still || !i ? 0.0f : i == 1 ? -52.0f : 52.0f),
             size, i ? 1.2f : 1.7f, open * (i ? 0.45f : 1.0f), still ? 1 : 2);
    }
}

static SMALL void strands(void)
{
    int e = (int)C.n - 1, v, x, i;
    f32 yp[NV] = {0}, drift = 0.9f * sin_turns(T * 0.3f);
    uint8_t ended[NV] = {0};
    for (x = (int)NOWX; x > 10 && e >= FIRST; x--) {
        uint32_t t = now - (uint32_t)((NOWX - (f32)x) * (1000.0f / SPEED));
        const ChEv *c;
        f32 age, lv, up, top = 0.0f, bot = 0.0f;
        while (e >= FIRST && (int32_t)(t - EVN(e)->t) < 0) {
            e--;
            for (v = 0; v < NV; v++) yp[v] = 0.0f;
        }
        if (e < FIRST) break;
        c = EVN(e);
        lv = sound(c, t);
        if (lv < 0.03f) {
            for (v = 0; v < NV; v++) yp[v] = 0.0f;
            continue;
        }
        age = minf((f32)(t - c->t) * 0.001f, 20.0f);
        up = smooth01(age / 0.18f);
        for (v = 0; v < NV; v++) {
            f32 y = strand_y(c, v, age) + drift, hw, q, a, lo, hi;
            if (!v) bot = y;
            top = y;
            hw = lv * (2.6f + 0.4f * (f32)(3 - v) + (1.0f + 2.4f * (f32)c->vel / 127.0f) * up * exp2fx(-age * 2.2f));
            q = ((f32)x - sea[iclamp((int)y, 0, FB_H - 1)]) / 34.0f;       /* the last of it: it spreads, and thins to foam */
            if (q <= 0.0f || ended[v]) {
                ended[v] = 1;
                continue;
            }
            q = smooth01(q);
            a = (0.3f + 0.7f * q) * (0.35f + 0.65f * lv);
            hw *= 1.0f + 1.7f * (1.0f - q);
            if (yp[v] == 0.0f) yp[v] = y;
            lo = minf(y, yp[v]); hi = maxf(y, yp[v]);
            g_vspan(x, lo - hw * 1.1f - 3.0f, hi + hw * 1.1f + 3.0f, 0.19f * a);
            g_vspan(x, lo - hw * 0.9f - 1.2f, hi + hw * 0.9f + 1.2f, 0.32f * a);
            g_vspan(x, lo - hw * 0.5f, hi + hw * 0.5f, (v == 0 || v == 3 ? 0.95f : 0.8f) * a);
            yp[v] = y;
        }
        if ((f32)x > SHORE - 6.0f)
            g_vspan(x, top, bot, 0.13f * lv);
    }
    if (C.n) {                                   /* the heads, where the notes are now, and the way on */
        const ChEv *c = EVN(C.n - 1);
        f32 lv = sound(c, now), a0 = minf(secs(c->t), 20.0f), open = smooth01((a0 - 0.25f) / 0.4f), hit = 0.45f + 0.55f * (f32)c->vel / 127.0f;
        for (v = 0; v < NV; v++) {
            f32 a = a0 - 0.0008f * (f32)(v * C.strum), pop = a > 0.0f ? exp2fx(-a * 5.0f) : 0.0f, y = strand_y(c, v, a0) + drift, y1 = note_at(C.to, v), px, py;
            if (lv > 0.03f) {
                g_glow(NOWX, y, 13.0f + 9.0f * pop * hit, (0.3f + 0.4f * pop) * lv);
                g_disc(NOWX, y, (3.6f + 2.6f * pop * hit) * sat(lv * 1.5f), 1.0f);
            }
            if (a > 0.0f && a < 0.8f)
                g_ring(NOWX, y, 6.0f + 24.0f * hit * ease_out(a / 0.8f), 1.3f, (1.0f - a / 0.8f) * 0.65f);
            px = NOWX + 7.0f; py = y;
            for (i = 1; i <= 6 && open > 0.02f; i++) {
                f32 w = (f32)i / 6.0f, qx = NOWX + 7.0f + 19.0f * open * w, qy = lerpf(y, y1, smooth01(w));
                g_line(px, py, qx, qy, 1.4f, open * (0.55f - 0.4f * w));
                px = qx; py = qy;
            }
        }
    }
}

static SMALL void swells(void)                         /* each change going by: dots, that rise into a swell as it nears the beach */
{
    int i, j;
    for (i = (int)C.n - 1; i >= FIRST; i--) {
        const ChEv *e = EVN(i);
        f32 cx = NOWX - secs(e->t) * SPEED, u = smooth01((SHORE + 52.0f - cx) / 46.0f), big = 0.4f + 0.6f * (f32)e->vel / 127.0f;
        if (cx < SHORE - 2.0f) break;
        for (j = 0; j < 14; j++)
            g_disc(cx, 54.0f + (f32)j * 11.5f, 0.8f, 0.3f * (1.0f - u));
        for (j = 0; j < FB_H && u > 0.02f; j++) {
            f32 r = ragged(i, (f32)(j & ~3)), x = cx + 5.0f * (r - 0.5f);
            span(j, x, x + (2.0f + 6.0f * r) * u * big + 3.0f, 0.3f * u * big);
            span(j, x, x + 1.0f + 1.2f * u * big, 0.75f * u * big);
        }
        /* its name under it, while there is room before the next */
        if (!rowed() && (i == (int)C.n - 1 || NOWX - secs(EVN(i + 1)->t) * SPEED - cx > 40.0f))
            name(&e->nm, cx - 2.0f, 219.0f, 11.0f, 1.3f, sat((cx - SHORE - 8.0f) / 22.0f) * (i == (int)C.n - 1 ? 0.95f : 0.55f), 0);
        G_POLL();
    }
}

SMALL void chords_draw(f32 dt, f32 dim, int still)
{
    int i;
    T = (f32)(now & 0x3FFFFFu) * 0.001f;
    veil = dim;
    if (still) {
        words(1);
        chords_row();
        return;
    }
    shore();
    for (i = 0; i < 22; i++) {                   /* what floats on it */
        f32 s = fractf((f32)i * 0.618f), fx = NOWX - (NOWX - SHORE) * fractf(T * SPEED * (0.75f + 0.35f * s) / (NOWX - SHORE) + (f32)i * 0.377f);
        g_line(fx, 62.0f + 130.0f * s, fx + 3.0f + 5.0f * s, 62.0f + 130.0f * s, 1.0f, 0.3f * sat((fx - SHORE) / 20.0f));
    }
    swells();
    strands();
    sand();
    surf();
    crab(dt);
    bird(dt);
    words(0);
    if (rowed()) {
        g_mode(G_PAINT);
        g_rect(0.0f, 217.0f, 240.0f, 23.0f, 0.0f);
        g_mode(G_MAX);
        chords_row();
    }
}

/* every frame, shown or not: HOLD switched off lets go; what came long ago stays ten minutes old, so the clock can go round */
SMALL void chords_frame(uint32_t ms)
{
    static uint32_t key_was;
    uint32_t key_is = (uint32_t)st.keys[0] | (uint32_t)st.keys[1] << 8 | (uint32_t)opt[OPT_TRANS] << 16 | (uint32_t)bands() << 24;
    int i;
    now = ms;
    if (key_is != key_was) {                     /* ROOT, SCALE or TRANSP turned, or it is the other PROG's: what would follow is another chord now */
        key_was = key_is;
        suggest();
    }
    for (i = FIRST; i < (int)C.n; i++) {
        ChEv *e = EVN(i);
        if (now - e->t > 600000u) e->t = now - 600000u;
        if (e->off != HELD && now - e->off > 600000u) e->off = now - 600000u;
    }
    if (C.latched && !hold_on() && C.n) {
        EVN(C.n - 1)->off = now;
        C.latched = 0;
    }
    if (C.n > NEV && C.n % NEV == 0 && C.n > 1000000u)
        C.n = NEV;
}
#ifdef __clang__
#pragma clang attribute pop
#endif
