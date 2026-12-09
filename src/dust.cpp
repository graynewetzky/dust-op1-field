// DUST: a vintage-sampler character effect in the unit's own effect lists (a sound's, shift and T3;
// the master's, on the mixer), riding the unit's `delay`. It changes no place of the firmware and needs the base
// (release 0.31, base 49).
//
// The sound passes through a soft clipper, an input low-pass, a sample clock with a quantiser, a reconstruction, an
// output low-pass and a DC high-pass (dust_dsp.h, tested on a computer by src/tests), then is mixed with the
// untouched input. This file hands it the blocks; dust_ui.h draws the page.
//
// Values (the unit's knobs on the effect's page, and its LFOs):
//   character  dark blue  0..4: SP-12, S950, MPC60, ASR, BASEMENT. SP-12
//   drive      tan        0..100 %: how hard the clipper is driven; the level after it follows. 35
//   filter     white      0..100: the output low-pass, within the character's own range. 60
//   mix        orange     0..100 %. 100
// The unit turns the values, and the page shows them as the sound plays them. The page takes one key: Help, held, shows
// the Help sheet (dark blue turns its pages; its last page holds the diagnostics).
//
// The values are kept by the unit itself, in the knob words of the effect DUST rides (a sound's in the sound, the
// master's in the master); the base keeps that the place rides DUST and whether it is on. DUST stores nothing.
//
// Audio thread rules: process allocates nothing, logs nothing, calls nothing of the base and divides nothing. The
// counters are single words written by the audio thread and read by the frame function, which logs them.
#include "build_r6e_card.h"
#include "dust_dsp.h"
#include "dust_ui.h"

typedef unsigned int u32;

enum { ASK = 0, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, KINDS = 3, KIND_PATCH = 0, KIND_MASTER = 1, KIND_HOSTED = 2,
       DECLARED_CYCLES = 70000, STATE_BYTES = 512 };
static_assert(sizeof(du::Core) <= (unsigned)STATE_BYTES, "the core fits the recipe's state_bytes");

extern "C" const Op1fCard op1f_card_dust OP1F_NAMED("op1f_card_dust");

// ---------------------------------------------------------------- shared words

struct Diag {
    volatile u32 blocks, fresh, resets, on, off, switches, held, idle;
    volatile u32 sum, count, peak, over, epoch;           // cycles of the blocks that ran the chain
    volatile u32 peak_in, peak_out;                       // the loudest of the blocks since the page last read them
};
static Diag diag[KINDS];
static volatile u32 epoch;
static volatile u32 shown_where, shown_how;

static inline u32 kind_of(u32 place) {
    return place >= (u32)OP1F_PLACE_HOSTED ? (u32)KIND_HOSTED : place >= (u32)OP1F_PLACE_MASTER ? (u32)KIND_MASTER : (u32)KIND_PATCH;
}

static inline u32 cycles_now() {
#ifdef __bfin__
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
#else
    return 0;
#endif
}

// ---------------------------------------------------------------- the audio thread

extern "C" void dust_process(const Op1fEffectBlock* now) OP1F_NAMED("dust_process");
extern "C" void dust_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->state == 0) return;
    u32 t0 = cycles_now();
    du::Core* c = (du::Core*)now->state;
    du::Block b = { now->left, now->right, now->frames, now->values, now->on, now->fresh };
    u32 idle0 = c->n_idle_blocks;
    du::core_process(c, &b);
    u32 all = cycles_now() - t0;

    Diag* d = &diag[kind_of(now->place)];
    if (d->epoch != epoch) { d->epoch = epoch; d->peak = 0; }
    if (c->n_idle_blocks == idle0) {                      // the chain ran
        d->sum = d->sum + all;
        d->count = d->count + 1u;
        if (all > d->peak) d->peak = all;
        if (all > (u32)DECLARED_CYCLES) d->over = d->over + 1u;
    }
    if (c->peak_in > d->peak_in) d->peak_in = c->peak_in;
    if (c->peak_out > d->peak_out) d->peak_out = c->peak_out;
    d->blocks = c->n_blocks; d->fresh = c->n_fresh; d->on = c->n_on; d->off = c->n_off;
    d->switches = c->n_switch; d->held = c->n_held; d->idle = c->n_idle_blocks;
}

// The display thread, before the first block of a new instance.
extern "C" void dust_reset(unsigned place, void* state) OP1F_NAMED("dust_reset");
extern "C" void dust_reset(unsigned place, void* state) {
    Diag* d = &diag[kind_of(place)];
    d->resets = d->resets + 1u;
    if (state != 0) du::core_reset((du::Core*)state);
}

extern "C" void dust_shown(unsigned where, unsigned how) OP1F_NAMED("dust_shown");
extern "C" void dust_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// ---------------------------------------------------------------- a division for the display thread

// n / d, rounded down, by shifts and subtractions (the pack links no runtime division). 0 when d is 0.
static u32 udiv(u32 n, u32 d) {
    if (d == 0) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return q;
}

// ---------------------------------------------------------------- the page, on the display thread

static const char LOG_FILE[] = "op1f/dust.cpp";
static DuKeys keys;
static u32 page_in[KINDS], page_out[KINDS], page_sum[KINDS], page_count[KINDS], page_average[KINDS];

static u32 fallen(u32 shown, u32 heard) { return heard > shown ? heard : shown - (shown >> 4); }   // about 0.56 dB a frame

static void paint(void* canvas, u32 where, u32 how) {
    u32 kind = kind_of(where);
    Diag* d = &diag[kind];
    DuView v;
    v.known = 1;
    for (u32 i = 0; i < 4u; ++i) {
        v.value[i] = 0;
        if (op1f_param_heard(&op1f_card_dust, ASK, where, i, &v.value[i]) != 0) v.known = 0;
    }
    v.off = how & (u32)OP1F_SHOWN_OFF;
    v.help = keys.help;
    v.page = keys.page;
    u32 in = d->peak_in, out = d->peak_out, count = d->count, sum = d->sum;
    d->peak_in = 0; d->peak_out = 0;
    v.in = page_in[kind] = fallen(page_in[kind], in);
    v.out = page_out[kind] = fallen(page_out[kind], out);
    if (count - page_count[kind] >= 512u) {               // the diagnostics' average, over about 0.75 s
        page_average[kind] = udiv(sum - page_sum[kind], count - page_count[kind]);
        page_sum[kind] = sum; page_count[kind] = count;
    }
    v.average = page_average[kind];
    v.peak = d->peak; v.over = d->over; v.budget = DECLARED_CYCLES; v.held = d->held;
    du_paint(canvas, &v);
}

// ---------------------------------------------------------------- input: the Help key alone

extern "C" int dust_input(const Op1fInput* e) OP1F_NAMED("dust_input");
extern "C" int dust_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    return du_key(&keys, e->what, e->key, e->turn, e->mine && (shown_how & (u32)OP1F_SHOWN_UP) ? 1u : 0u);
}

// ---------------------------------------------------------------- the log

enum { PERIOD_FRAMES = 256, QUIET_EVERY = 8 };
struct Said { u32 blocks, sum, count, signature, periods; };
static Said said[KINDS];
static u32 frames_seen, page_said;
static const char* const KIND_NAMES[KINDS] = { "patch", "master", "hosted" };

static void log_kind(u32 k) {
    Diag* d = &diag[k];
    Said* z = &said[k];
    u32 blocks = d->blocks;
    if (blocks == z->blocks) return;
    u32 sig = d->fresh * 3u + d->resets * 5u + d->on * 7u + d->off * 11u + d->switches * 13u + d->held * 17u + d->over * 19u;
    ++z->periods;
    int speak = z->periods <= 3u || sig != z->signature || (z->periods & (QUIET_EVERY - 1)) == 0;
    z->signature = sig;
    u32 cnt = d->count - z->count, avg = udiv(d->sum - z->sum, cnt);
    z->count = d->count; z->sum = d->sum; z->blocks = blocks;
    if (!speak) return;
    op1f_log(3, LOG_FILE, 1, "dust: %s cycles avg %u peak %u (%u blocks) over %u of %u",
             KIND_NAMES[k], avg, d->peak, cnt, d->over, (u32)DECLARED_CYCLES);
    op1f_log(3, LOG_FILE, 2, "dust: %s blocks %u idle %u fresh %u resets %u on %u off %u switches %u held %u",
             KIND_NAMES[k], blocks, d->idle, d->fresh, d->resets, d->on, d->off, d->switches, d->held);
    epoch = epoch + 1u;
}

extern "C" void dust_frame(const Op1fFrame* now) OP1F_NAMED("dust_frame");
extern "C" void dust_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    u32 how = shown_how, where = shown_where;
    u32 page = (how & (u32)OP1F_SHOWN_UP) ? (1u | (how & (u32)OP1F_SHOWN_OFF) | ((where & 63u) << 4)) : 0u;
    if (page != page_said) {
        page_said = page;
        op1f_log(3, LOG_FILE, 3, "dust: page %s place %u%s", page ? "up" : "gone", where, (how & (u32)OP1F_SHOWN_OFF) ? " off" : "");
    }
    if (++frames_seen >= (u32)PERIOD_FRAMES) {
        frames_seen = 0;
        for (u32 k = 0; k < (u32)KINDS; ++k) log_kind(k);
    }
    if (!(how & (u32)OP1F_SHOWN_UP)) keys.help = 0;       // the page left: no sheet when it comes back
    if (now->page == &op1f_card_dust && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, where, how);
}
