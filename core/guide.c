/* h1 - the guide: what the knobs, the keys and the buttons do where you are. HOME twice opens it (ui.c). Its words are
 * docs/guide.txt, packed by tools/guide.py into guide_data.h; the knobs' names are the instrument's or the page's own. */
#include "internal.h"
#include "guide_data.h"

enum { G_DRUMS = 16, G_BASICS, G_MIXER, G_CHORDS, G_PAGES };             /* (before them the instruments, in insts[]'s order) */
_Static_assert(GUIDE_TOPICS == G_PAGES + NPAGE - 1, "docs/guide.txt: a topic for each");

static int8_t top = -1;                          /* the topic open, -1: none */
static uint8_t scr, nscr;                        /* its screen, of so many */

typedef struct Rd { const uint8_t *p; uint8_t st[20]; int n; } Rd;
SMALL static int rd(Rd *r)
{
    int c = r->n ? r->st[--r->n] : *r->p++;
    while (c > 127) {
        if (r->n < 20)
            r->st[r->n++] = GUIDE_PAIR[2 * c - 255];
        c = GUIDE_PAIR[2 * c - 256];
    }
    return c;
}
/* the topics that follow one another under top: an instrument's go on with the drums' keys, and what every one shares */
static int part(int i)
{
    int drums = top == 4 || top == 12 || top == 13;
    if (!i) return top;
    if (top >= G_DRUMS || i > 1 + drums) return -1;
    return drums && i == 1 ? G_DRUMS : G_BASICS;
}
static const char *title(int t)
{
    static const char *const T[4] = {"DRUMS", "GUIDE", "MIXER", "CHORDS"};
    return t < G_DRUMS ? insts[t]->name : t < G_PAGES ? T[t - G_DRUMS] : pages[t - G_PAGES + 1].title;
}
static const char *knob(int t, int i)
{
    const char *s;
    int a, b;
    return t < G_DRUMS ? insts[t]->knob[i] : t < G_PAGES ? chords_knob(i, &a, &b, &s) : page_param(t - G_PAGES + 1, i)->name;
}

/* all of it, once through: how many screens there are, and the one that is open drawn. want: the first screen of that topic */
SMALL static int walk(int draw, int want)
{
    int i, t, c, n = -1, row = 0, len = 0, knobs = 0, first = 0;
    char s[40], num[2] = "1";
    for (i = 0; (t = part(i)) >= 0; i++) {
        Rd r = {GUIDE, {0}, 0};
        if (t == want)
            first = n + 1;
        for (c = t; c;)
            c -= *r.p++ == 5;
        while ((c = rd(&r)) != 5) {
            f32 y = 62.0f + 37.0f * (f32)(row - 1), x = knobs ? 44.0f : 12.0f;
            if (c == 3 || c == 4) {
                n++;
                knobs = c == 3;
                row = 0;
            } else if (c > 2) {
                if (len < 39)
                    s[len++] = (char)c;
            } else {
                s[len] = 0;
                len = 0;
                if (draw && n == scr) {
                    if (!row) {
                        g_text(12.0f, 14.0f, title(t), 22.0f, 3.0f, 1.0f, 0);
                        g_text(13.0f, 43.0f, s, 9.0f, 1.1f, 0.6f, 0);
                    } else if (c == 2)
                        g_text(x, y, s, 12.0f, 1.8f, 1.0f, 0);
                    else {
                        if (knobs) {
                            num[0] = (char)('0' + row);
                            g_ring(22.0f, y + 12.0f, 10.0f, 1.6f, 0.8f);
                            g_text(22.0f, y + 7.0f, num, 10.0f, 1.6f, 1.0f, 1);
                            g_text(x, y, knob(t, row - 1), 12.0f, 1.8f, 1.0f, 0);
                        }
                        g_text(x, y + 17.0f, s, 9.0f, 1.15f, 0.72f, 0);
                    }
                }
                row += c == 1;
            }
        }
    }
    nscr = (uint8_t)(n + 1);
    return first;
}

int guide_on(void) { return top >= 0; }
void guide_close(void) { top = -1; }
SMALL static void go(int t, int sub, int n)
{
    top = (int8_t)t;
    scr = (uint8_t)(walk(0, sub) + n);
}
void guide_inst(void) { go(st.inst, -1, 0); }
void guide_basics(int n) { go(st.inst, G_BASICS, n); }
void guide_mixer(int n) { go(G_MIXER, -1, n); }
void guide_chords(void) { go(G_CHORDS, -1, 0); }
void guide_page(int pg) { go(G_PAGES + pg - 1, -1, 0); }
int guide_knobs(void) { return top != G_MIXER; } /* the knobs are the ones it tells of */
SMALL void guide_turn(int d) { scr = (uint8_t)iclamp(scr + d, 0, nscr - 1); }

SMALL void guide_draw(void)
{
    int i;
    walk(1, -1);
    for (i = 0; i < nscr && nscr > 1; i++) {
        f32 x = 226.0f - (f32)(nscr - 1 - i) * 10.0f;
        if (i == scr) g_disc(x, 25.0f, 3.2f, 1.0f);
        else g_ring(x, 25.0f, 2.6f, 1.2f, 0.6f);
    }
    g_line(12.0f, 214.0f, 228.0f, 214.0f, 1.0f, 0.3f);
    g_text(12.0f, 222.0f, scr < nscr - 1 ? "SELECT: MORE" : "TRY ANY BUTTON", 8.5f, 1.1f, 0.6f, 0);
    g_text(228.0f, 222.0f, "HOME: CLOSE", 8.5f, 1.1f, 0.6f, 2);
}
