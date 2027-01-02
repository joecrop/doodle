/* The order on PRESETS: MOCHI first, then the others as they always were, and B-SIDE last. Only the knob's order: a saved
 * state, a loop and a slot know an instrument by its place in insts[], and that has not moved. (The other tests are built
 * with -DI_FIRST=0, where the two orders are the same: they count in insts[]'s.) */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
static uint32_t ms; static int n, fails;
#define CHECK(c, what) do { n++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int k) { static int32_t b[735 * 2]; while (k--) { ms += 17; h1_render(b, 735); h1_frame(ms); } }
static const char *const WHEEL[NINST] = {"MOCHI", "COZY", "KOI", "TIDE", "PIP", "BONK", "URCHIN", "TWANG", "LAVA", "KNOT", "INK", "BARD", "TURBO", "TILT", "PLUNK", "B-SIDE"};
static const char *name(void) { return h1_instrument_name(h1_instrument()); }
int main(void)
{
    static uint8_t blob[sizeof(H1State)]; const char *nm, *tx; const void *p; uint32_t sz; int i, lo, hi;
    h1_init(44100); go(4);
    CHECK(!strcmp(name(), "MOCHI"), "a new Doodle starts on MOCHI");
    for (i = 0; i < NINST; i++) {
        CHECK(!strcmp(name(), WHEEL[i]), "a click on PRESETS is the next one");
        CHECK(h1_control(H1_ENC_PRESET, &lo, &hi, &nm, &tx) == i && lo == 0 && hi == NINST - 1 && !strcmp(tx, WHEEL[i]), "and the knob says its place");
        h1_encoder(H1_ENC_PRESET, 1); go(4);
    }
    CHECK(!strcmp(name(), "MOCHI"), "round to the first");
    h1_encoder(H1_ENC_PRESET, -1); go(4); CHECK(!strcmp(name(), "B-SIDE"), "and back from it to the last");
    h1_encoder(H1_ENC_PRESET, -15); go(4); CHECK(!strcmp(name(), "MOCHI"), "several clicks at once");
    for (i = NINST - 1; i >= 0; i--) { h1_control_set(H1_ENC_PRESET, i); go(4); CHECK(!strcmp(name(), WHEEL[i]), "set to a place"); }
    /* what is saved: insts[]'s numbers, as in every version before */
    CHECK(!strcmp(insts[0]->name, "COZY") && !strcmp(insts[14]->name, "MOCHI") && !strcmp(insts[15]->name, "B-SIDE"), "insts[] has not moved");
    h1_control_set(H1_ENC_PRESET, 3); go(4); p = h1_state(&sz); memcpy(blob, p, sz);
    CHECK(((H1State *)(void *)blob)->inst == 2, "TIDE is saved as the 2 it always was");
    ((H1State *)(void *)blob)->inst = 0; h1_init(44100); go(2);
    CHECK(h1_state_load(blob, sz) == 0 && !strcmp(name(), "COZY"), "a state left on COZY comes back on COZY");
    printf("order: %d checks, %d failed\n", n, fails);
    return fails != 0;
}
