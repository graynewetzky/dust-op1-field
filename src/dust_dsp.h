// DUST: the vintage-sampler core. Plain integer C++ with no base call, no division, no 64-bit multiply and no floating
// point, so that the same file runs on the unit (inside dust_process) and on a computer (src/tests).
//
// One side (left or right) of one 64-frame block, per frame, on a Q28 scale (full scale = 2^28, 18 dB of head room):
//   1. drive      u = x * k + bias, held to [-1, 1]; y = 1.5u - 0.5u^3 - y(bias). A cubic soft clipper: smooth, no
//                 corner, odd harmonics from k, even harmonics (warmth) from the bias. Its DC is removed in step 6.
//   2. input LPF  two one-pole low-passes at the character's corner (the sampler's anti-aliasing filter: open on SP-12)
//   3. sampling   a sample clock at the character's rate (Q16 phase, the same for both sides). At each tick the input
//                 is read between the two frames around the tick (linear), quantised to the character's word (round
//                 to nearest, so silence stays 0) and held
//   4. output     between ticks the held samples are joined: by stairs (blend 0: zero-order hold, images above the
//                 rate's Nyquist), by lines (blend 1: first-order hold, a gentler reconstruction) or in between
//   5. output LPF a 2-pole state-variable low-pass (trapezoidal, stable for every corner below Nyquist), the white knob
//   6. DC         a one-pole high-pass at about 7 Hz (no multiply), which decays to exactly 0 on silence
//   7. level      the gain after the clipper (Q14), from the character's table for the tan value: it evens out loudness
//   8. mix        out = dry + (wet - dry) x e, the difference on the Q28 scale and its product added to the dry input
//                 itself (full Q1.31 resolution): with e = 0 the output is the input bit for bit; at e = 1 it is the
//                 wet sound plus the input's lowest three bits.
// Every product in the frame loop is of two 16-bit numbers (one cycle on the unit): a 28-bit signal is multiplied by a
// 16-bit coefficient as its high and low parts apart, so the signal keeps its precision.
// Values change smoothly: drive and level move every frame (a line across the block), the filters' coefficients and
// the bias move every block (a one-pole of 1/8 a block, about 12 ms), the wet amount e at most 1/7 a block (10 ms).
// The rate and the word length change at once on a character change; neither makes a step in the sound by itself.
// Switched off (the base keeps calling, tails), e falls to 0 in 10 ms, then the core idles and leaves the sound alone.
#ifndef DUST_DSP_H
#define DUST_DSP_H

#include "dust_tables.h"

// Hooks for the host tests (nothing on the unit): every 16-bit product's operands, and every tick of the sample clock.
#ifndef DU_CHECK16
#define DU_CHECK16(a, b) ((void)0)
#endif
#ifndef DU_NOTE_TICK
#define DU_NOTE_TICK(side) ((void)0)
#endif

#if defined(__GNUC__)
#define DU_INLINE __attribute__((always_inline)) inline
#else
#define DU_INLINE inline
#endif

namespace du {

typedef unsigned int u32;

enum { FRAMES = 64, ONE = 1 << 28, UNITY = 65536, MAGIC = 0x44555354u };
enum { V_CHARACTER = 0, V_DRIVE = 1, V_FILTER = 2, V_MIX = 3 };
enum { CHARACTER_START = 0, DRIVE_START = 35, FILTER_START = 60, MIX_START = 100, PERCENT = 100 };
enum {
    E_ONE = 16384,                      // the wet amount e is Q14
    FADE_STEP = 2368,                   // e moves at most this a block: 16384 in 7 blocks (about 10 ms); a multiple of 64
    SMOOTH = 3,                         // coefficients move 1/8 of the way each block
    DC_SHIFT = 10                       // DC high-pass pole 1 - 2^-10: about 6.9 Hz
};

struct Side {
    int p1, p2;                         // input low-passes
    int prev;                           // the input low-pass's last frame (for the capture between two frames)
    int hprev, hcur;                    // the last two held samples
    int ic1, ic2;                       // output filter
    int dx, dy;                         // DC high-pass
};

struct Core {
    u32 magic;
    u32 started;                        // 0 until the first block set the values
    u32 idle;                           // 1: switched off and faded out; the sound is left alone
    u32 ch;                             // the character in use
    u32 ph;                             // the sample clock, Q16 of one held sample
    int k, g;                           // drive (Q12) and level (Q14) at the end of the last block
    int bias, yb;                       // clipper offset (Q28) and its own output
    int blend, pre, a1, a2, a3;         // reconstruction (Q15), input LPF (Q15), output filter (Q15)
    u32 e;                              // wet amount at the end of the last block, Q14
    Side side[2];
    // counters for the page and the log (single words)
    u32 n_blocks, n_fresh, n_switch, n_on, n_off, n_held, n_idle_blocks;
    u32 peak_in, peak_out;              // this block's peaks, Q31 magnitudes
    int tmp[FRAMES];                    // one side's block between the passes
};

struct Block {
    int* left;
    int* right;
    u32 frames;
    const int* values;
    u32 on, fresh;
};

static inline int held(int v, int least, int most) { return v < least ? least : v > most ? most : v; }

// A value of 0 to 100 as a gain in 16384ths, a multiple of 64: 100 is 16384 exactly.
static inline u32 mix_gain(u32 percent) { return ((percent * 167773u) >> 10) & ~63u; }

// The product of two 16-bit numbers: one single-cycle multiply on the unit. Written out for the unit's compiler, which
// otherwise turns some of them into slower 32-bit multiplies; the same product as plain C++ on a computer.
// Each operand is taken as its low 16 bits, signed (the unit's multiply reads only the low half of the register).
static DU_INLINE int m16(int a, int b) {
#ifdef __bfin__
    int r;
    asm("%0 = %1.L * %2.L (IS);" : "=d"(r) : "d"(a), "d"(b));
    return r;
#else
    DU_CHECK16(a, b);
    return (int)(short)a * (int)(short)b;
#endif
}

// x * c / 2^15 for c in [0, 32767] (Q15) and |x| < 2^30, rounded down: x's high and low parts apart.
static DU_INLINE int mul15(int x, int c) {
    return m16(x >> 15, c) + (m16(x & 0x7fff, c) >> 15);
}
// x * c / 2^14 for c in [0, 32767] (Q14: up to 2) and |x| < 2^30, rounded down.
static DU_INLINE int mul14(int x, int c) {
    return m16(x >> 15, c) * 2 + (m16(x & 0x7fff, c) >> 14);
}
// x * c / 2^12 for c in [0, 16384] (Q12: up to 4) and |x| <= 2^28, rounded down.
static DU_INLINE int mul12(int x, int c) {
    return m16(x >> 13, c) * 2 + (m16(x & 0x1fff, c) >> 12);
}
// x * c / 2^12 for c in [0, 32767] (Q12: up to 8) and |x| < 2^30, rounded down.
static DU_INLINE int mul12w(int x, int c) {
    return m16(x >> 15, c) * 8 + (m16(x & 0x7fff, c) >> 12);
}


// The soft clipper on Q28: u held to +-(1 - 2^-15), then 1.5u - 0.5u^3 (the cube at 16 bits, the linear part at 28).
static DU_INLINE int clipper(int u) {
    const int most = (int)ONE - 8192;                   // u >> 13 then lies in [-32767, 32767]
    u = u > most ? most : u < -most ? -most : u;
    int u15 = u >> 13;
    int u2 = m16(u15, u15) >> 15;
    int u3 = m16(u2, u15) >> 15;
    return (3 * u - u3 * 8192) >> 1;
}

// Round to the nearest step of 2^shift, held to the scale; non-linear words (NL) take up to 3 more bits when quiet:
// one more below half scale, two below a quarter, three below an eighth.
template <bool NL>
static DU_INLINE int quantise(int v, u32 shift) {
    v = v > (int)ONE - 1 ? (int)ONE - 1 : v < -(int)ONE ? -(int)ONE : v;
    u32 s = shift;
    if (NL) {
        u32 m = (u32)(v < 0 ? -v : v);
        s -= (u32)(m < (1u << 27)) + (u32)(m < (1u << 26)) + (u32)(m < (1u << 25));
    }
    return (v + (1 << (s - 1))) & ~((1 << s) - 1);
}

static inline void smooth(int* now, int target) {
    int step = (target - *now) >> SMOOTH;
    *now = step == 0 ? target : *now + step;
}

static void clear_sides(Core* c) {
    for (u32 i = 0; i < 2u; ++i) {
        Side* s = &c->side[i];
        s->p1 = s->p2 = s->prev = s->hprev = s->hcur = s->ic1 = s->ic2 = s->dx = s->dy = 0;
    }
    c->ph = 0;
}

static inline void core_reset(Core* c) {
    u32* w = (u32*)c;
    for (u32 i = 0; i < sizeof(Core) / 4u; ++i) w[i] = 0;
    c->magic = MAGIC;
}

// What one side needs for one block.
struct Run {
    int k, dk, g, dg;                   // drive and level at the block's start, and their step a frame
    int e, de;                          // wet amount (Q14) at the start and its step a frame
    int bias, yb;
    u32 pre, inc, rinc, shift, nl, blend, a1, a2, a3;
    u32 ph;                             // the sample clock at the block's start
};

// Pass 2 of side_run: 3. sampling and quantising at the clock's ticks, 4. reconstruction. Returns the clock.
template <bool NL>
static u32 pass_sample(Side* s, int* tmp, u32 n, const Run* r) {
    u32 ph = r->ph;
    int prev = s->prev, hprev = s->hprev, hcur = s->hcur;
    const u32 inc = r->inc, shift = r->shift;
    const int half_blend = (int)(r->blend >> 1), rinc = (int)r->rinc;
    for (u32 i = 0; i < n; ++i) {
        int p = tmp[i];
        ph += inc;
        if (ph >= (u32)UNITY) {
            ph -= (u32)UNITY;
            // where the tick fell between the last frame and this (Q14): 1 - ph / inc
            int t = 16384 - (m16((int)(ph >> 1), rinc) >> 13);
            int v = prev + mul14(p - prev, t);
            hprev = hcur;
            hcur = quantise<NL>(v, shift);
            DU_NOTE_TICK(s);
        }
        prev = p;
        // phi = 1 is the held sample (stairs), phi = ph the line between the last two (Q14)
        int phi = 16384 - (m16(half_blend, 16384 - (int)(ph >> 2)) >> 14);
        tmp[i] = hprev + mul14(hcur - hprev, phi);
    }
    s->prev = prev; s->hprev = hprev; s->hcur = hcur;
    return ph;
}

// One side of a block, in four short passes over `tmp` (each pass keeps its few values in the unit's registers).
// Returns the sample clock at the block's end; adds output clamps to *held_count.
static u32 side_run(Side* s, int* buf, int* tmp, u32 n, const Run* r, u32* peak_in, u32* peak_out, u32* held_count) {
    // Pass 1: 1. drive and 2. the input low-pass.
    {
        int k = r->k, p1 = s->p1, p2 = s->p2;
        const int dk = r->dk, bias = r->bias, yb = r->yb, pre = (int)r->pre;
        u32 pin = *peak_in;
        for (u32 i = 0; i < n; ++i) {
            int x = buf[i];
            u32 ai = (u32)(x ^ (x >> 31));
            pin = ai > pin ? ai : pin;
            k += dk;
            int y = clipper(m16(x >> 16, k) * 2 + bias) - yb;   // x (Q15) times k (Q12), on Q28
            p1 += mul15(y - p1, pre);
            p2 += mul15(p1 - p2, pre);
            tmp[i] = p2;
        }
        s->p1 = p1; s->p2 = p2;
        *peak_in = pin;
    }
    // Pass 2: 3. sampling and quantising at the clock's ticks, 4. reconstruction.
    u32 ph = r->nl ? pass_sample<true>(s, tmp, n, r) : pass_sample<false>(s, tmp, n, r);
    // Pass 3: 5. the output low-pass (state-variable, trapezoidal) and 6. the DC high-pass, whose pole's product is
    // rounded toward 0 so that silence decays to exactly 0.
    {
        int ic1 = s->ic1, ic2 = s->ic2, dx = s->dx, dy = s->dy;
        const int a1 = (int)r->a1, a2 = (int)r->a2, a3 = (int)r->a3;
        for (u32 i = 0; i < n; ++i) {
            int v3 = tmp[i] - ic2;
            int v1 = mul15(ic1, a1) + mul15(v3, a2);
            int v2 = ic2 + mul12w(v1, a3);                     // a3 holds g (Q12): g x v1 = a2 x ic1 + a3' x v3
            ic1 = 2 * v1 - ic1;
            ic2 = 2 * v2 - ic2;
            dy = (v2 - dx) + dy - ((dy + ((~dy >> 31) & ((1 << DC_SHIFT) - 1))) >> DC_SHIFT);
            dx = v2;
            tmp[i] = dy;
        }
        s->ic1 = ic1; s->ic2 = ic2; s->dx = dx; s->dy = dy;
    }
    // Pass 4: 7. the level, held to full scale, and 8. the mix: the difference on the Q28 scale (|wh - x28| < 2^29),
    // its share added to the input itself; the result lies between x and wh * 8 + (x & 7), so it cannot overflow.
    // With e at 0 all through the block the input is not touched; with e at 1 all through, no product is needed.
    if (r->e == 0 && r->de == 0) return ph;
    if (r->e == (int)E_ONE && r->de == 0) {
        int g = r->g;
        const int dg = r->dg;
        u32 pout = *peak_out, clamps = 0;
        for (u32 i = 0; i < n; ++i) {
            g += dg;
            int w = mul14(tmp[i], g);
            int wh = w > (int)ONE - 1 ? (int)ONE - 1 : w < -(int)ONE ? -(int)ONE : w;
            clamps += (u32)(wh != w);
            int out = (int)((u32)wh * 8u + ((u32)buf[i] & 7u));
            buf[i] = out;
            u32 ao = (u32)(out ^ (out >> 31));
            pout = ao > pout ? ao : pout;
        }
        *peak_out = pout; *held_count += clamps;
        return ph;
    }
    {
        int g = r->g, e = r->e;
        const int dg = r->dg, de = r->de;
        u32 pout = *peak_out, clamps = 0;
        for (u32 i = 0; i < n; ++i) {
            int x = buf[i];
            g += dg; e += de;
            int w = mul14(tmp[i], g);
            int wh = w > (int)ONE - 1 ? (int)ONE - 1 : w < -(int)ONE ? -(int)ONE : w;
            clamps += (u32)(wh != w);
            int out = (int)((u32)x + (u32)mul14(wh - (x >> 3), e) * 8u);
            buf[i] = out;
            u32 ao = (u32)(out ^ (out >> 31));
            pout = ao > pout ? ao : pout;
        }
        *peak_out = pout; *held_count += clamps;
    }
    return ph;
}

static inline void core_process(Core* c, const Block* b) {
    if (c->magic != (u32)MAGIC) core_reset(c);           // memory never reset (a host's fresh): start clean
    ++c->n_blocks;
    c->peak_in = c->peak_out = 0;
    const int* v = b->values;
    u32 ch = (u32)held(v[V_CHARACTER], 0, CHARACTERS - 1);
    u32 d = (u32)held(v[V_DRIVE], 0, PERCENT);
    u32 f = (u32)held(v[V_FILTER], 0, PERCENT);
    u32 et = b->on ? mix_gain((u32)held(v[V_MIX], 0, PERCENT)) : 0u;
    const Character* C = &CHARACTER[ch];
    int kt = DRIVE_K[ch][d], gt = POST_G[ch][d];
    int bias_t = C->bias, blend_t = (int)C->blend, pre_t = (int)C->pre;
    int a1t = SVF[ch][f][0], a2t = SVF[ch][f][1], a3t = SVF[ch][f][2];

    u32 snap = 0;
    if (b->fresh || !c->started) {
        ++c->n_fresh;
        clear_sides(c);
        c->e = 0;                                         // a new instance fades in from dry
        c->idle = 0;
        c->started = 1;
        snap = 1;
    }
    if (c->idle) {
        if (et == 0u) { ++c->n_idle_blocks; return; }      // switched off and faded: the sound goes by untouched
        ++c->n_on;
        clear_sides(c);                                   // nothing ran while idle: start the chain from silence
        c->idle = 0;
        snap = 1;
    }
    if (ch != c->ch) { ++c->n_switch; c->ch = ch; }
    if (snap) {
        c->k = kt; c->g = gt; c->bias = bias_t; c->blend = blend_t; c->pre = pre_t;
        c->a1 = a1t; c->a2 = a2t; c->a3 = a3t;
    }

    Run r;
    r.k = c->k; r.g = c->g;
    r.dk = (kt - c->k) >> 6;
    r.dg = (gt - c->g) >> 6;
    u32 e0 = c->e;
    u32 e1 = et > e0 ? (et - e0 > (u32)FADE_STEP ? e0 + (u32)FADE_STEP : et)
                     : (e0 - et > (u32)FADE_STEP ? e0 - (u32)FADE_STEP : et);
    r.e = (int)e0;
    r.de = (int)(e1 - e0) >> 6;                           // exact: e0 and e1 are multiples of 64
    smooth(&c->bias, bias_t);
    smooth(&c->blend, blend_t);
    smooth(&c->pre, pre_t);
    smooth(&c->a1, a1t);
    smooth(&c->a2, a2t);
    smooth(&c->a3, a3t);
    r.bias = c->bias;
    r.yb = clipper(c->bias);
    r.pre = (u32)c->pre; r.blend = (u32)c->blend;
    r.a1 = (u32)c->a1; r.a2 = (u32)c->a2; r.a3 = (u32)c->a3;
    r.inc = C->inc; r.rinc = C->rinc; r.shift = C->shift; r.nl = C->nl;
    r.ph = c->ph;

    u32 n = b->frames > (u32)FRAMES ? (u32)FRAMES : b->frames;
    u32 pin = 0, pout = 0, clamps = 0;
    u32 ph = side_run(&c->side[0], b->left, c->tmp, n, &r, &pin, &pout, &clamps);
    if (b->right != b->left) side_run(&c->side[1], b->right, c->tmp, n, &r, &pin, &pout, &clamps);
    c->ph = ph;                                           // both sides ran the same clock
    c->k = kt; c->g = gt; c->e = e1;
    c->n_held += clamps;
    c->peak_in = pin; c->peak_out = pout;
    if (!b->on && e1 == 0u) { c->idle = 1; ++c->n_off; }
}

}  // namespace du

#endif
