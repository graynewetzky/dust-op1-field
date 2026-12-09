// DUST's page, its Help sheet and the Help key's logic, after LOWLIFE's (the same author's). Display and
// input threads only: the audio never sees this header. The includer declares op1f_paint_box, op1f_paint_text and
// OP1F_COLOUR first, so that the computer's test draws the page with the base's own painting helpers. No division.
#ifndef DUST_UI_H
#define DUST_UI_H

#include "dust_tables.h"

enum { UI_HELP_PAGES = 5, UI_SEGMENTS = 8 };

// What one frame shows.
struct DuView {
    unsigned known;                     // the four values could be read
    int value[4];                       // character, drive, filter, mix, as the sound plays them
    unsigned off, help, page;
    unsigned in, out;                   // peaks, Q31 magnitudes
    unsigned average, peak, over, budget, held;     // the diagnostics page: cycles a block, blocks over, samples held
};

// ---------------------------------------------------------------- the Help key

enum { UI_DOWN = 1, UI_DOWN_SHIFT = 2, UI_UP = 3, UI_TURN = 4 };                 // the base's OP1F_ values
enum { UI_KEY_HELP = 0, UI_KEY_T1 = 6, UI_KEY_T4 = 9, UI_CLICK_BLUE = 54, UI_CLICK_ORANGE = 57, UI_BLUE = 0 };

struct DuKeys { volatile unsigned help, page; };       // written by the input function; the frame closes the sheet

// Whether the page takes the event. Held, Help shows the sheet: the dark blue knob pages it and nothing under it
// changes. Otherwise the page takes nothing: the unit turns the four values and T3 is its own switch.
static inline int du_key(DuKeys* k, unsigned what, unsigned key, int turn, unsigned mine) {
    if (what == UI_UP && key == UI_KEY_HELP) { k->help = 0; return 0; }
    if (!mine) return 0;
    if (what == UI_DOWN && key == UI_KEY_HELP) { k->page = 0; k->help = 1; return 1; }
    if (!k->help) return 0;
    if (what == UI_TURN) {
        if (key == UI_BLUE) {
            int page = (int)k->page + (turn >> 10);
            k->page = page < 0 ? 0u : page >= UI_HELP_PAGES ? UI_HELP_PAGES - 1u : (unsigned)page;
        }
        return 1;
    }
    return (what == UI_DOWN || what == UI_DOWN_SHIFT) &&
           ((key >= UI_CLICK_BLUE && key <= UI_CLICK_ORANGE) || (key >= UI_KEY_T1 && key <= UI_KEY_T4));
}

// ---------------------------------------------------------------- colours

#define UI_PANEL OP1F_COLOUR(0x20, 0x20, 0x20)          // the faceplate
#define UI_EAR OP1F_COLOUR(0x18, 0x18, 0x18)            // the rack ears
#define UI_EDGE OP1F_COLOUR(0x40, 0x40, 0x38)
#define UI_HOLE OP1F_COLOUR(0x00, 0x00, 0x00)
#define UI_CREAM OP1F_COLOUR(0xE0, 0xD4, 0xB8)
#define UI_FADED OP1F_COLOUR(0x98, 0x90, 0x78)
#define UI_GLASS OP1F_COLOUR(0x08, 0x18, 0x08)          // the LCD, unlit
#define UI_GHOST OP1F_COLOUR(0x10, 0x34, 0x10)
#define UI_DIM OP1F_COLOUR(0x38, 0x6C, 0x30)
#define UI_LIT OP1F_COLOUR(0x80, 0xD8, 0x60)

// The encoders' caps: dark blue, tan, white, orange.
static const unsigned UI_KNOB[4] = {OP1F_COLOUR(0x38, 0x60, 0x98), OP1F_COLOUR(0xB8, 0x90, 0x58), OP1F_COLOUR(0xE8, 0xE8, 0xE8),
                                    OP1F_COLOUR(0xF0, 0x68, 0x20)};

// ---------------------------------------------------------------- text

static inline unsigned ui_put(char* out, unsigned at, const char* text) {
    while (*text) out[at++] = *text++;
    out[at] = 0;
    return at;
}

// Any 32-bit number, by subtraction, with a point before its last digit when `tenths`.
static inline unsigned ui_number(char* out, unsigned at, unsigned n, int tenths = 0) {
    static const unsigned tens[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u};
    unsigned started = 0;
    for (int i = 0; i < 10; ++i) {
        unsigned digit = 0;
        while (n >= tens[i]) { n -= tens[i]; ++digit; }
        if (tenths && i == 9) out[at++] = '.';
        if (digit || started || i >= 9 - tenths) { out[at++] = (char)('0' + digit); started = 1; }
    }
    out[at] = 0;
    return at;
}

static inline int ui_width(const char* text, int scale) {
    int n = 0;
    while (text[n]) ++n;
    return n ? (6 * n - 1) * scale : 0;
}
static inline void ui_text(void* c, int x, int y, const char* text, unsigned colour, int scale) {
    op1f_paint_text(c, x, y, text, colour, scale);
}
static inline void ui_right(void* c, int x, int y, const char* text, unsigned colour, int scale) {
    ui_text(c, x - ui_width(text, scale), y, text, colour, scale);
}

static inline int ui_held(int v, int least, int most) { return v < least ? least : v > most ? most : v; }

// ---------------------------------------------------------------- the page

static inline void ui_rack(void* c) {
    op1f_paint_box(c, 0, 0, 480, 224, UI_PANEL);
    for (int side = 0; side < 2; ++side) {
        int x = side ? 460 : 0;
        op1f_paint_box(c, x, 0, 20, 224, UI_EAR);
        op1f_paint_box(c, side ? 460 : 19, 0, 1, 224, UI_EDGE);
        for (int y = 22; y < 224; y += 168) {                           // the rack's slots
            op1f_paint_box(c, x + 6, y, 8, 12, UI_HOLE);
            op1f_paint_box(c, x + 5, y + 1, 10, 10, UI_HOLE);
        }
    }
}

// How many of the eight segments a peak lights: one for each 6 dB over -48 dB.
static inline int ui_segments(unsigned peak) {
    int lit = UI_SEGMENTS;
    for (unsigned level = 0x40000000u; lit > 0 && peak < level; level >>= 1) --lit;
    return lit;
}
static inline void ui_meter(void* c, int y, const char* name, unsigned peak, unsigned lit_colour) {
    ui_text(c, 348, y, name, UI_DIM, 1);
    int lit = ui_segments(peak);
    for (int i = 0; i < UI_SEGMENTS; ++i) op1f_paint_box(c, 348 + 11 * i, y + 10, 9, 12, i < lit ? lit_colour : UI_GHOST);
}

// One encoder: its cap's colour, its name, its value, and a bar (or the character's place among the five).
static inline void ui_knob(void* c, int i, const char* name, const char* value, int percent) {
    static const int left[4] = {32, 152, 254, 356}, wide[4] = {108, 92, 92, 92};
    int x = left[i], w = wide[i];
    op1f_paint_box(c, x, 140, w, 4, UI_KNOB[i]);
    ui_text(c, x, 150, name, UI_FADED, 2);
    ui_text(c, x, 170, value, UI_CREAM, i ? 3 : 2);
    if (i == 0) {
        for (int n = 0; n < du::CHARACTERS; ++n) op1f_paint_box(c, x + 22 * n, 200, 20, 6, n == percent ? UI_LIT : UI_GHOST);
        return;
    }
    op1f_paint_box(c, x, 200, w, 6, UI_GHOST);
    int fill = (percent * ((w * 656) >> 4)) >> 12;                      // percent x w / 100
    if (fill > 0) op1f_paint_box(c, x, 200, fill > w ? w : fill, 6, UI_LIT);
}

static inline void ui_main(void* c, const DuView* v) {
    char line[24];
    int ch = ui_held(v->value[0], 0, du::CHARACTERS - 1), drive = ui_held(v->value[1], 0, 100);
    int filter = ui_held(v->value[2], 0, 100), mix = ui_held(v->value[3], 0, 100);
    const du::Character* C = &du::CHARACTER[ch];
    unsigned lit = v->off ? UI_DIM : UI_LIT;

    ui_rack(c);
    ui_text(c, 32, 10, "DUST", UI_CREAM, 4);
    ui_text(c, 138, 12, "SAMPLER", UI_FADED, 1);
    ui_text(c, 138, 22, "CHARACTER", UI_FADED, 1);
    ui_text(c, 138, 32, "UNIT", UI_FADED, 1);
    op1f_paint_box(c, 440, 13, 8, 8, v->off ? UI_GHOST : UI_LIT);       // the power light
    ui_right(c, 432, 10, v->off ? "OFF" : "ON", v->off ? UI_FADED : UI_CREAM, 2);
    ui_right(c, 448, 32, "HOLD HELP", UI_FADED, 1);

    // The LCD: the character, what it samples at, and the levels.
    op1f_paint_box(c, 30, 46, 420, 84, UI_HOLE);
    op1f_paint_box(c, 32, 48, 416, 80, UI_GLASS);
    op1f_paint_box(c, 32, 129, 418, 1, UI_EDGE);
    ui_text(c, 44, 58, v->known ? C->name : "-", lit, 5);
    unsigned at = ui_put(line, 0, C->rate_text);
    at = ui_put(line, at, " KHZ  ");
    at = ui_number(line, at, C->bits);
    ui_put(line, at, "-BIT");
    if (v->known) {
        ui_text(c, 44, 106, line, lit, 2);
        if (C->nl) ui_text(c, 44 + ui_width(line, 2) + 10, 111, "NON-LINEAR", UI_DIM, 1);
    }
    op1f_paint_box(c, 338, 56, 1, 64, UI_GHOST);
    ui_meter(c, 60, "IN", v->in, lit);
    ui_meter(c, 92, "OUT", v->out, lit);

    ui_knob(c, 0, "CHARACTER", v->known ? C->name : "-", ch);
    ui_put(line, ui_number(line, 0, (unsigned)drive), "%");
    ui_knob(c, 1, "DRIVE", v->known ? line : "-", drive);
    ui_put(line, ui_number(line, 0, du::CUTOFF_100HZ[ch][filter], 1), "K");
    ui_knob(c, 2, "FILTER", v->known ? line : "-", filter);
    ui_put(line, ui_number(line, 0, (unsigned)mix), "%");
    ui_knob(c, 3, "MIX", v->known ? line : "-", mix);
}

// ---------------------------------------------------------------- the Help sheet

// Pairs of lines: a name, then what is said of it. At most 38 characters a line.
static inline void ui_lines(void* c, const char* const* lines, int count, int y, int step) {
    for (int i = 0; i < count; ++i) ui_text(c, 12, y + step * i, lines[i], i & 1 ? UI_CREAM : UI_LIT, 2);
}

static inline void ui_help(void* c, const DuView* v) {
    static const char* const title[UI_HELP_PAGES] = {"CONTROLS", "CHARACTERS", "TRY IT ON", "ABOUT", "DIAGNOSTICS"};
    unsigned page = v->page < UI_HELP_PAGES ? v->page : 0u;
    char line[40];
    op1f_paint_box(c, 0, 0, 480, 224, UI_PANEL);
    ui_text(c, 12, 8, title[page], UI_CREAM, 3);
    ui_put(line, ui_number(line, 0, page + 1u), "/5");
    ui_right(c, 468, 10, line, UI_FADED, 2);
    op1f_paint_box(c, 12, 34, 456, 1, UI_EDGE);
    if (page == 0u) {
        static const char* const knob[4] = {"DARK BLUE", "TAN", "WHITE", "ORANGE"};
        static const char* const name[4] = {"CHARACTER", "DRIVE", "FILTER", "MIX"};
        static const char* const what[4] = {"WHICH SAMPLER", "INPUT SATURATION", "DARK TO BRIGHT", "DRY TO SAMPLED"};
        for (int i = 0; i < 4; ++i) {
            int y = 46 + 34 * i;
            op1f_paint_box(c, 12, y, 4, 24, UI_KNOB[i]);
            ui_text(c, 24, y, knob[i], UI_FADED, 2);
            ui_text(c, 144, y, name[i], UI_LIT, 2);
            ui_text(c, 264, y, what[i], UI_CREAM, 2);
        }
        ui_text(c, 12, 186, "T3 SWITCHES DUST ON AND OFF.", UI_CREAM, 2);
    } else if (page == 1u) {
        static const char* const what[5] = {"GRITTY, BRIGHT EDGES", "DARK, SMOOTH, WARM", "CLEAN AND PUNCHY", "SUBTLE, SMOOTH, 16-BIT",
                                            "DARKEST AND DIRTIEST"};
        for (int i = 0; i < 5; ++i) {
            ui_text(c, 12, 46 + 32 * i, du::CHARACTER[i].name, UI_LIT, 2);
            ui_text(c, 132, 46 + 32 * i, what[i], UI_CREAM, 2);
        }
    } else if (page == 2u) {
        static const char* const lines[8] = {"MELODIC SAMPLES", "  S950 OR ASR, DRIVE 15 TO 40", "DRUMS AND BREAKS",
                                             "  SP-12 OR MPC60, DRIVE 35 TO 70", "WHOLE BEAT ON THE MASTER",
                                             "  MPC60 OR ASR, DRIVE 10 TO 30", "DIRT", "  BASEMENT, TURN MIX DOWN TO BLEND"};
        ui_lines(c, lines, 8, 44, 20);
    } else if (page == 3u) {
        static const char* const lines[6] = {"INSPIRED BY THE SP-1200, S950, MPC60", "AND ASR-10. NOT EXACT EMULATIONS:",
                                             "RATES AND WORD LENGTHS ARE PUBLISHED", "ONES OR CHOICES. THE REST IS OUR OWN.",
                                             "NOT MADE OR ENDORSED BY THE MAKERS", "OF THOSE INSTRUMENTS."};
        for (int i = 0; i < 6; ++i) ui_text(c, 12, 48 + 24 * i, lines[i], UI_CREAM, 2);
    } else {
        ui_number(line, ui_put(line, 0, "AVERAGE  "), v->average);
        ui_text(c, 12, 48, line, UI_LIT, 2);
        ui_number(line, ui_put(line, 0, "PEAK     "), v->peak);
        ui_text(c, 12, 72, line, UI_LIT, 2);
        ui_number(line, ui_put(line, 0, "DECLARED "), v->budget);
        ui_text(c, 12, 96, line, UI_LIT, 2);
        ui_number(line, ui_put(line, 0, "OVER     "), v->over);
        ui_text(c, 12, 120, line, UI_LIT, 2);
        ui_number(line, ui_put(line, 0, "CLIPPED  "), v->held);
        ui_text(c, 12, 144, line, UI_LIT, 2);
        ui_text(c, 12, 176, "CYCLES A BLOCK. OVER: BLOCKS PAST THE DECLARED COST.", UI_FADED, 1);
        ui_text(c, 12, 188, "CLIPPED: OUTPUT SAMPLES HELD AT FULL SCALE.", UI_FADED, 1);
    }
    ui_text(c, 12, 212, "TURN DARK BLUE: PAGE      RELEASE HELP: BACK", UI_FADED, 1);
}

static inline void du_paint(void* c, const DuView* v) {
    if (v->help) ui_help(c, v);
    else ui_main(c, v);
}

#endif
