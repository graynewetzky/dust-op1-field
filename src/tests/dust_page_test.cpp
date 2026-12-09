// DUST's page, Help sheet and Help key on the computer, drawn by the base's own painting helpers. With a folder as argument, also
// writes each state there as a PPM picture (2x). Proves the layout and the key logic, nothing about the unit's screen.
#include <stdio.h>
#include <string.h>

#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
extern "C" {
void base_paint_box(void*, int, int, int, int, unsigned);
int base_paint_text(void*, int, int, const char*, unsigned, int);
}
static unsigned short canvas[480 * 256];
extern "C" unsigned op1f_cards_calling() { return 1; }
extern "C" void* op1f_cards_canvas() { return canvas; }
static int checks, failures, outside, calls;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)
extern "C" void host_put(unsigned short* at, unsigned short value) {
    long i = (long)(at - canvas);
    if (i < 0 || i >= 480L * 256L || (i & 255) >= 224) { ++outside; return; }
    canvas[i] = value;
}

struct Text { int x, y, w, h; char s[64]; };
static Text texts[128];
static int text_count;

static void inside(int x, int y, int w, int h) { ++calls; if (x < 0 || y < 0 || x + w > 480 || y + h > 224) ++outside; }
static void op1f_paint_box(void* c, int x, int y, int w, int h, unsigned colour) { inside(x, y, w, h); base_paint_box(c, x, y, w, h, colour); }
static int op1f_paint_text(void* c, int x, int y, const char* s, unsigned colour, int scale) {
    int w = base_paint_text(c, x, y, s, colour, scale);
    inside(x, y, w, 7 * scale);
    if (text_count < 128) {
        Text* t = &texts[text_count++];
        t->x = x; t->y = y; t->w = w; t->h = 7 * scale;
        snprintf(t->s, sizeof t->s, "%s", s);
    }
    return w;
}

#include "../dust_ui.h"

static int shows(const char* s) { for (int i = 0; i < text_count; ++i) if (!strcmp(texts[i].s, s)) return 1; return 0; }
static int overlaps() {
    for (int i = 0; i < text_count; ++i)
        for (int j = i + 1; j < text_count; ++j) {
            const Text* a = &texts[i]; const Text* b = &texts[j];
            if (a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h) {
                printf("overlap: '%s' and '%s'\n", a->s, b->s);
                return 1;
            }
        }
    return 0;
}

static const char* folder;

static void draw(const DuView* v, const char* name) {
    memset(canvas, 0, sizeof canvas);
    text_count = outside = calls = 0;
    du_paint(canvas, v);
    CHECK(!outside, "everything inside 480 x 224");
    CHECK(!overlaps(), "no text over text");
    if (!folder) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n960 448\n255\n");
    for (int y = 0; y < 448; ++y)
        for (int x = 0; x < 960; ++x) {
            unsigned p = canvas[((479 - (x >> 1)) << 8) + (y >> 1)];
            unsigned char rgb[3] = {(unsigned char)(((p >> 11) & 31) * 255 / 31), (unsigned char)(((p >> 5) & 63) * 255 / 63),
                                    (unsigned char)((p & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

static DuView view(int ch, int drive, int filter, int mix) {
    DuView v;
    memset(&v, 0, sizeof v);
    v.known = 1;
    v.value[0] = ch; v.value[1] = drive; v.value[2] = filter; v.value[3] = mix;
    v.in = 0x50000000u; v.out = 0x30000000u;
    v.average = 43210; v.peak = 51234; v.budget = 70000;         // made-up numbers: nothing was measured
    return v;
}

int main(int argc, char** argv) {
    folder = argc > 1 ? argv[1] : 0;
    DuView v = view(0, 35, 60, 100);
    draw(&v, "1_sp12");
    CHECK(shows("DUST") && shows("SP-12") && shows("26.04 KHZ  12-BIT") && shows("ON") && shows("HOLD HELP"), "the LCD");
    CHECK(shows("35%") && shows("9.9K") && shows("100%") && shows("IN") && shows("OUT"), "the values");
    CHECK(shows("CHARACTER") && shows("DRIVE") && shows("FILTER") && shows("MIX"), "the names");
    for (int i = 0; i < text_count; ++i) CHECK(!strstr(texts[i].s, "CYC"), "no cycle counter on the page");
    v = view(1, 28, 60, 100); draw(&v, "2_s950");
    CHECK(shows("22.05 KHZ  12-BIT") && shows("5.0K"), "S950");
    v = view(2, 45, 75, 80); draw(&v, "3_mpc60");
    CHECK(shows("40.00 KHZ  12-BIT") && shows("NON-LINEAR"), "MPC60");
    v = view(3, 20, 60, 70); draw(&v, "4_asr");
    CHECK(shows("29.76 KHZ  16-BIT") && !shows("NON-LINEAR"), "ASR");
    v = view(4, 65, 50, 100); v.in = 0x7fffffffu; draw(&v, "5_basement");
    CHECK(shows("18.00 KHZ  10-BIT"), "BASEMENT");
    v = view(0, 35, 60, 100); v.off = 2; v.in = v.out = 0; draw(&v, "6_off");
    CHECK(shows("OFF") && !shows("ON"), "switched off");
    for (int ch = -1; ch <= 5; ++ch)
        for (int k = -1; k <= 101; k += 6) { v = view(ch, k, k, k); v.in = v.out = k & 1 ? 0xffffffffu : 0u; draw(&v, "extreme"); }
    v.known = 0; draw(&v, "extreme");
    CHECK(!shows("SP-12") && shows("-"), "values not known");
    CHECK(ui_segments(0) == 0 && ui_segments(0x7fffffffu) == 8 && ui_segments(0x40000000u) == 8 && ui_segments(0x3fffffffu) == 7 &&
          ui_segments(0x00800000u) == 1 && ui_segments(0x007fffffu) == 0, "a segment each 6 dB, from -48 dB");
    for (unsigned page = 0; page < UI_HELP_PAGES; ++page) {
        static const char* const title[UI_HELP_PAGES] = {"CONTROLS", "CHARACTERS", "TRY IT ON", "ABOUT", "DIAGNOSTICS"};
        v = view(0, 35, 60, 100); v.help = 1; v.page = page;
        if (page == 4) { v.average = v.peak = v.over = v.budget = v.held = 4294967295u; draw(&v, "extreme"); v = view(0, 0, 0, 0); v.help = 1; v.page = 4; }
        char name[16];
        snprintf(name, sizeof name, "7_help_%u", page + 1);
        draw(&v, name);
        CHECK(shows(title[page]), "the sheet's title");
    }

    // The Help key.
    DuKeys k = {0, 0};
    for (unsigned knob = 0; knob < 4; ++knob) CHECK(du_key(&k, UI_TURN, knob, 1024, 1) == 0, "the unit turns the values");
    CHECK(du_key(&k, UI_DOWN, UI_KEY_T1 + 2, 0, 1) == 0, "T3 stays the unit's switch");
    CHECK(du_key(&k, UI_DOWN, UI_KEY_HELP, 0, 0) == 0 && !k.help, "Help on another page is the unit's");
    CHECK(du_key(&k, UI_DOWN_SHIFT, UI_KEY_HELP, 0, 1) == 0 && !k.help, "shift + Help is the unit's");
    CHECK(du_key(&k, UI_DOWN, UI_KEY_HELP, 0, 1) == 1 && k.help && k.page == 0, "Help opens");
    for (int i = 0; i < 8; ++i) CHECK(du_key(&k, UI_TURN, UI_BLUE, 1024, 1) == 1, "dark blue pages, and the character stays");
    CHECK(k.page == UI_HELP_PAGES - 1, "stops at the last page");
    CHECK(du_key(&k, UI_TURN, 1, 1024, 1) == 1 && k.page == UI_HELP_PAGES - 1, "nothing else turns under the sheet");
    CHECK(du_key(&k, UI_TURN, UI_BLUE, -9216, 1) == 1 && k.page == 0, "and at the first");
    CHECK(du_key(&k, UI_DOWN, UI_KEY_T1 + 2, 0, 1) == 1 && du_key(&k, UI_DOWN, UI_CLICK_BLUE, 0, 1) == 1, "T keys and clicks held back");
    CHECK(du_key(&k, UI_DOWN, 40, 0, 1) == 0, "notes still play");
    CHECK(du_key(&k, UI_UP, UI_KEY_HELP, 0, 0) == 0 && !k.help, "release closes, wherever the page went");
    CHECK(du_key(&k, UI_TURN, UI_BLUE, 1024, 1) == 0, "and the knob is the unit's again");
    printf("%d checks, %d failures; last page %d paint calls\n", checks, failures, calls);
    return failures ? 1 : 0;
}
