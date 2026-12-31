/* The guide on the screen (core/guide.c), on the core alone. Run by tests/run_tests.sh.
 * HOME twice opens it on what was there; a button in it shows its own and does nothing else, held it does what it does;
 * a key plays; every line of every screen fits. With a folder as its argument it writes every screen there. */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int t)
{
    static int32_t out[128];
    uint32_t end = frames + (uint32_t)t * 441u / 10u;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u) h1_frame(ms += 17);
    }
}
static void press(int b, int t) { h1_button(b, 1); go(t); h1_button(b, 0); go(40); }
static void home(void) { press(H1_BTN_HOME, 40); }
static void two(void) { home(); home(); }
static void inst(int i) { if (i != st.inst) h1_encoder(H1_ENC_PRESET, i - st.inst); go(60); }
static int held(void) { int i, n = 0; for (i = 0; i < NVOICE; i++) n += voices[i].stage && voices[i].gate; return n; }
static uint32_t pic(void)
{
    uint32_t h = 5381; int i;
    const uint8_t *b = h1_framebuffer();
    go(1500);
    for (i = 0; i < 240 * 214; i++) h = h * 33u + b[i];
    return h;
}
static const char *dir;
/* every screen of the guide that is open: no two alike one after the other, and nothing in the margin at the right */
static int screens(const char *name)
{
    uint32_t was = 0, h;
    int n, x, y, over = 0;
    for (n = 0; n < 20; n++) {
        const uint8_t *b = h1_framebuffer();
        h = pic();
        if (h == was) break;
        was = h;
        for (y = 0; y < 240; y++) for (x = 231; x < 240; x++) over += b[y * 240 + x] > 20;
        if (dir) {
            char f[300]; FILE *o; const uint16_t *p = h1_palette();
            snprintf(f, sizeof f, "%s/%s-%d.ppm", dir, name, n);
            if ((o = fopen(f, "wb"))) {
                fprintf(o, "P6 240 240 255\n");
                for (x = 0; x < 240 * 240; x++) {
                    fputc((p[b[x]] >> 11) * 255 / 31, o); fputc((p[b[x]] >> 5 & 63) * 255 / 63, o); fputc((p[b[x]] & 31) * 255 / 31, o);
                }
                fclose(o);
            }
        }
        h1_encoder(H1_ENC_SELECT, 1); go(20);
    }
    if (over) printf("%s: a line too long\n", name);
    CHECK(!over, "every line fits");
    CHECK(guide_on(), "still open");
    return n;
}
int main(int argc, char **argv)
{
    static const int B[6] = {H1_BTN_SEL, H1_BTN_ENV, H1_BTN_LFO, H1_BTN_GLO, H1_BTN_ARP, H1_BTN_SEQ};
    static const char *const N[6] = {"keys", "env", "lfo", "glo", "arp", "seq"};
    uint32_t a, b;
    int i, k;
    char s[40];
    dir = argc > 1 ? argv[1] : 0;
    h1_init(44100);
    go(1500);
    inst(1);
    home();
    CHECK(!guide_on() && !strcmp(h1_toast_now(), "HOME AGAIN: GUIDE"), "HOME says how");
    go(1700); home();
    CHECK(!guide_on(), "HOME much later is a first one again");
    home();
    CHECK(guide_on(), "HOME again: the guide");
    home();
    CHECK(!guide_on(), "and HOME closes it");
    home(); press(H1_BTN_OCTUP, 40); home();
    CHECK(!guide_on(), "another button in between: no guide");
    press(H1_BTN_OCTDN, 40); go(1600);
    for (i = 0; i < 16; i++) {
        inst(i); go(1600);
        if (guide_on()) home();
        go(1600);
        if (i == I_BAND) press(H1_BTN_HOME, 40), go(1600), press(H1_BTN_HOME, 40), go(1600);
        two();
        snprintf(s, sizeof s, "i%02d", i);
        k = screens(s);
        CHECK(k == (i == I_BAND ? 7 : i == 4 || i == 12 || i == 13 ? 7 : 6), "an instrument: its own, and the five all have");
        home(); go(1600);
    }
    inst(1); go(1600);
    for (i = 0; i < 6; i++) {                    /* a page, then HOME twice: that page's; the same as its button in the guide */
        press(B[i], 40); two();
        CHECK(guide_on(), "from a page");
        a = pic(); screens(N[i]); home(); press(H1_BTN_EDIT, 40); press(H1_BTN_EDIT, 40); go(1600);
        two(); press(B[i], 40); b = pic();
        CHECK(a == b, "that page's");
        k = *page_value(i == 0 ? PG_KEYS : i == 1 ? PG_ENV : i == 2 ? PG_LFO : i == 3 ? PG_GLO : i == 4 ? PG_ARP : PG_SEQ, 2);
        h1_encoder(H1_ENC_K1 + 2, k > 1 ? -1 : 1);
        CHECK(guide_on() && k != *page_value(i == 0 ? PG_KEYS : i == 1 ? PG_ENV : i == 2 ? PG_LFO : i == 3 ? PG_GLO : i == 4 ? PG_ARP : PG_SEQ, 2), "its knobs work in it");
        home(); go(200); home(); go(1600);
    }
    two(); press(H1_BTN_FX, 40); screens("fx"); press(H1_BTN_FX, 40); screens("master"); press(H1_BTN_FX, 40);
    CHECK(guide_on(), "FX: its page, MASTER FX, and round");
    home(); go(1600); home(); go(1600);
    for (i = PG_MIDI; i <= PG_PLAY; i++) {
        press(H1_BTN_SEQ, 40); h1_encoder(H1_ENC_SELECT, 1); if (i > PG_MIDI) h1_encoder(H1_ENC_SELECT, 1); if (i > PG_SETUP) h1_encoder(H1_ENC_SELECT, 1);
        go(1600); two(); snprintf(s, sizeof s, "p%d", i); screens(s); home(); go(1600); home(); go(1600);
    }
    press(H1_BTN_ARP, 800); go(1600); two(); a = pic(); screens("chords");
    home(); go(1600); CHECK(chords_view(), "from the chords, and back to them");
    press(H1_BTN_ARP, 800); go(1600); CHECK(!chords_view(), "(off)");
    /* the buttons that do things: shown, and nothing done */
    two(); press(H1_BTN_REC, 40); a = pic();
    CHECK(guide_on() && !(h1_button_leds() >> H1_BTN_PLAY & 1u), "REC in the guide starts nothing");
    press(H1_BTN_SAVE, 40); b = pic();
    CHECK(guide_on() && a != b, "SAVE shows its own");
    press(H1_BTN_PLAY, 40); a = pic();
    CHECK(guide_on() && a != b && !(h1_button_leds() >> H1_BTN_PLAY & 1u), "and PLAY starts nothing");
    screens("mixer");
    k = KNOBS_NOW(1)[0]; h1_encoder(H1_ENC_K1, 3);
    CHECK(KNOBS_NOW(1)[0] == k, "the mixer's words: the knobs are not these");
    h1_button(H1_BTN_PLAY, 1); go(700);
    CHECK(!guide_on(), "PLAY held: the mixer itself");
    go(900); h1_button(H1_BTN_PLAY, 0); go(100);
    CHECK(!(h1_button_leds() >> H1_BTN_PLAY & 1u), "and nothing started");
    two(); CHECK(guide_on() && pic() != a, "HOME twice from it: the mixer's screen"); home(); go(1600);
    two(); press(H1_BTN_ARP, 800);
    CHECK(!guide_on() && chords_live(), "ARP held does what the guide says");
    press(H1_BTN_ARP, 800); go(1600);
    two(); press(H1_BTN_HOME, 900);
    CHECK(!guide_on(), "HOME held: HUSH"); go(1600);
    two(); h1_key(7, 1); go(40);
    CHECK(!guide_on() && held() == 1, "a key closes it and plays");
    h1_key(7, 0); go(40); CHECK(!held(), "and lets go");
    two(); h1_encoder(H1_ENC_PRESET, 1); CHECK(guide_on() && st.inst == 2, "PRESETS: the next instrument's"); home(); go(1600);
    press(H1_BTN_REC, 40); go(100); two(); press(H1_BTN_REC, 40); go(100);
    CHECK(!guide_on(), "a take waiting: REC is REC");
    printf("guide: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
