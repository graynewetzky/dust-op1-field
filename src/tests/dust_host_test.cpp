// Host tests of DUST's core (src/dust_dsp.h), compiled with the computer's C++ compiler. Run by
// test_dust.py (with AddressSanitizer and UndefinedBehaviorSanitizer where available, and against mutants).
// These tests check arithmetic, state and measured signal properties on a computer; they prove nothing about the unit.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static long g_range_violations = 0;
#define DU_CHECK16(a, b)                                                                              \
    do {                                                                                              \
        if ((a) < -32768 || (a) > 32767 || (b) < -32768 || (b) > 32767) {                             \
            if (g_range_violations++ < 3) std::printf("16-bit operand out of range: %d %d at line %d\n", (a), (b), __LINE__); \
        }                                                                                             \
    } while (0)
static long g_ticks[2] = { 0, 0 };
static const void* g_side0 = 0;
#define DU_NOTE_TICK(side) (++g_ticks[(const void*)(side) == g_side0 ? 0 : 1])

#include "dust_dsp.h"

using namespace du;
typedef long long i64;

static int g_checks = 0, g_failures = 0;
#define CHECK(cond, ...)                                     \
    do {                                                     \
        ++g_checks;                                          \
        if (!(cond)) {                                       \
            ++g_failures;                                    \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                        \
            std::printf("\n");                               \
        }                                                    \
    } while (0)

static const double FS = 44100.0, PI = 3.14159265358979323846;
static const char* NAMES[CHARACTERS] = { "SP-12", "S950", "MPC60", "ASR", "BASEMENT" };

// ---------------------------------------------------------------- signals

static int q31(double v) {
    double s = v * 2147483648.0;
    if (s > 2147483647.0) s = 2147483647.0;
    if (s < -2147483648.0) s = -2147483648.0;
    return (int)std::lrint(s);
}
typedef std::vector<int> Sig;

static Sig sine(double hz, double amp, size_t n, double phase = 0) {
    Sig s(n);
    for (size_t i = 0; i < n; ++i) s[i] = q31(amp * std::sin(2 * PI * hz * (double)i / FS + phase));
    return s;
}
static unsigned g_seed = 12345u;
static double rnd() { g_seed = g_seed * 1664525u + 1013904223u; return ((g_seed >> 8) / 16777216.0) * 2.0 - 1.0; }
static Sig noise(double amp, size_t n) {
    Sig s(n);
    for (size_t i = 0; i < n; ++i) s[i] = q31(amp * rnd());
    return s;
}
static Sig full_noise(size_t n) {          // every bit pattern, extremes included
    Sig s(n);
    for (size_t i = 0; i < n; ++i) {
        g_seed = g_seed * 1664525u + 1013904223u;
        s[i] = (int)g_seed;
        if (i % 97 == 0) s[i] = (int)0x80000000u;
        if (i % 89 == 0) s[i] = 0x7fffffff;
    }
    return s;
}
// A program-like reference: kick, snare, hats and a chord, peaks near -2 dBFS.
static Sig program(size_t n, double gain = 1.0, unsigned seed = 7) {
    Sig s(n);
    unsigned st = seed;
    double beat = 0.6667 * FS;  // 90 BPM
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i / FS;
        double pb = std::fmod((double)i, beat) / FS;          // time in beat
        double kick = std::exp(-pb * 18) * std::sin(2 * PI * (50 + 90 * std::exp(-pb * 30)) * pb) * 0.55;
        double sb = std::fmod((double)i + beat / 2, beat) / FS;
        st = st * 1664525u + 1013904223u;
        double nz = ((st >> 8) / 16777216.0) * 2 - 1;
        double snare = std::exp(-sb * 25) * (0.25 * nz + 0.15 * std::sin(2 * PI * 190 * sb)) * ((size_t)((i + beat / 2) / beat) % 2 ? 1 : 0.0);
        double hb = std::fmod((double)i, beat / 4) / FS;
        double hat = std::exp(-hb * 90) * 0.06 * nz;
        double chord = 0.07 * (std::sin(2 * PI * 220 * t) + std::sin(2 * PI * 277.18 * t) + std::sin(2 * PI * 329.63 * t) +
                               0.5 * std::sin(2 * PI * 440 * t + 0.3) + 0.3 * std::sin(2 * PI * 1318.5 * t));
        s[i] = q31(gain * (kick + snare + hat + chord));
    }
    return s;
}

static double rms(const Sig& s, size_t from = 0, size_t to = 0) {
    if (!to) to = s.size();
    double a = 0;
    for (size_t i = from; i < to; ++i) { double v = s[i] / 2147483648.0; a += v * v; }
    return std::sqrt(a / (double)(to - from));
}
static double peak(const Sig& s, size_t from = 0) {
    double p = 0;
    for (size_t i = from; i < s.size(); ++i) p = std::fmax(p, std::fabs(s[i] / 2147483648.0));
    return p;
}
static double db(double r) { return 20 * std::log10(r > 1e-30 ? r : 1e-30); }
// Amplitude of a frequency (Hann-windowed correlation).
static double tone(const Sig& s, double hz, size_t from, size_t to) {
    double re = 0, im = 0, wsum = 0;
    size_t n = to - from;
    for (size_t i = 0; i < n; ++i) {
        double w = 0.5 - 0.5 * std::cos(2 * PI * (double)i / (double)n);
        double v = s[from + i] / 2147483648.0 * w;
        re += v * std::cos(2 * PI * hz * (double)(from + i) / FS);
        im += v * std::sin(2 * PI * hz * (double)(from + i) / FS);
        wsum += w;
    }
    return 2 * std::sqrt(re * re + im * im) / wsum;
}
// Largest second difference (a click shows as a spike in it).
static double second_diff(const Sig& s, size_t from, size_t to) {
    double m = 0;
    for (size_t i = from + 2; i < to; ++i)
        m = std::fmax(m, std::fabs((double)s[i] - 2.0 * s[i - 1] + (double)s[i - 2]) / 2147483648.0);
    return m;
}

// ---------------------------------------------------------------- the effect, block by block

struct Fx {
    Core c;
    int values[4];
    Fx(int ch = CHARACTER_START, int d = DRIVE_START, int f = FILTER_START, int m = MIX_START) {
        core_reset(&c);
        set(ch, d, f, m);
    }
    void set(int ch, int d, int f, int m) { values[0] = ch; values[1] = d; values[2] = f; values[3] = m; }
    void block(int* l, int* r, u32 on = 1, u32 fresh = 0) {
        g_side0 = &c.side[0];
        Block b = { l, r, FRAMES, values, on, fresh };
        core_process(&c, &b);
    }
};
// Runs a stereo signal through, in place.
static void run(Fx& fx, Sig& l, Sig& r, u32 on = 1) {
    for (size_t i = 0; i + FRAMES <= l.size(); i += FRAMES) fx.block(&l[i], &r[i], on);
}
static Sig mono(Fx& fx, const Sig& in) {
    Sig l = in, r = in;
    run(fx, l, r);
    return l;
}

// ---------------------------------------------------------------- tests

static void test_arithmetic() {
    for (int i = 0; i < 200000; ++i) {
        g_seed = g_seed * 1664525u + 1013904223u;
        int x = (int)(g_seed >> 3) - (1 << 28);             // |x| <= 2^28
        if (i < 6) { static const int E[6] = { 0, 1, -1, (1 << 28) - 1, -(1 << 28), -(1 << 29) + 1 }; x = E[i]; }
        int c15 = (int)((g_seed * 2654435761u) >> 17);      // 0..32767
        CHECK(mul15(x, c15) == (int)((((i64)x * c15) >> 15)), "mul15 %d %d", x, c15);
        CHECK(mul14(x, c15) == (int)((((i64)x * c15) >> 14)), "mul14 %d %d", x, c15);
        CHECK(mul12w(x, c15) == (int)((((i64)x * c15) >> 12)), "mul12w %d %d", x, c15);
        int c12 = c15 >> 1;                                 // 0..16383
        if (x < (1 << 28) && x >= -(1 << 28)) CHECK(mul12(x, c12) == (int)((((i64)x * c12) >> 12)), "mul12 %d %d", x, c12);
    }
    CHECK(mix_gain(0) == 0 && mix_gain(100) == (u32)E_ONE, "mix gain ends %u %u", mix_gain(0), mix_gain(100));
    u32 last = 0;
    for (u32 p = 0; p <= 100; ++p) {
        CHECK((mix_gain(p) & 63u) == 0 && mix_gain(p) >= last, "mix gain %u", p);
        last = mix_gain(p);
    }
    CHECK(FADE_STEP % 64 == 0, "fade step a multiple of 64");
}

static void test_clipper() {
    CHECK(clipper(0) == 0, "clipper(0)");
    int last = -(1 << 30);
    for (int u = -(1 << 29); u <= (1 << 29); u += 4099) {
        int y = clipper(u);
        double ud = std::fmax(-1.0, std::fmin(1.0, u / 268435456.0));
        double ref = (1.5 * ud - 0.5 * ud * ud * ud) * 268435456.0;
        CHECK(std::fabs(y - ref) < 65536.0, "clipper %d: %d vs %f", u, y, ref);
        CHECK(y >= last - 16384, "clipper not monotone at %d (more than 2^-14 of full scale)", u);
        CHECK(std::abs(y + clipper(-u)) <= 16384, "clipper not odd at %d: %d %d", u, y, clipper(-u));
        CHECK(y <= ONE + 16384 && y >= -ONE - 16384, "clipper beyond full scale at %d", u);
        last = y;
    }
}

static void test_quantiser() {
    static const u32 SHIFTS[3] = { 13, 17, 19 };
    for (u32 k = 0; k < 3; ++k) {
        u32 s = SHIFTS[k];
        int step = 1 << s;
        CHECK(quantise<false>(0, s) == 0, "q(0)");
        CHECK(quantise<false>(step / 2 - 1, s) == 0 && quantise<false>(-(step / 2 - 1), s) == 0, "small values to 0");
        long levels = 0;
        int lastq = (int)0x80000000u;
        for (int v = -ONE; v < ONE; v += 997) {
            int q = quantise<false>(v, s);
            CHECK((q & (step - 1)) == 0, "q not on a step");
            CHECK(std::abs(q - v) <= step / 2, "q error %d %d", v, q);
            if (q != lastq) { ++levels; lastq = q; }
        }
        CHECK(levels <= (1L << (29 - s)) + 1 && levels >= (1L << (29 - s)) - 1, "levels %ld for %u bits", levels, 29 - s);
        // symmetry: no DC from rounding over a symmetric ramp
        double sum = 0;
        for (int v = -ONE + 1; v < ONE; v += 1013) sum += quantise<false>(v, s) - (double)v;
        CHECK(std::fabs(sum / (2.0 * ONE / 1013)) < step * 0.02, "quantiser bias %f", sum);
    }
    // non-linear 12-bit words: step 2^17 above half scale, 2^14 below an eighth
    for (int v = -ONE; v < ONE; v += 1231) {
        int q = quantise<true>(v, 17);
        u32 m = (u32)(v < 0 ? -v : v);
        int step = m >= (1u << 27) ? 1 << 17 : m >= (1u << 26) ? 1 << 16 : m >= (1u << 25) ? 1 << 15 : 1 << 14;
        CHECK(std::abs(q - v) <= step / 2, "nl error %d", v);
    }
    CHECK(quantise<true>(5000, 17) == 0, "nl small to 0");
    CHECK(quantise<false>(ONE + 12345, 19) == ONE, "held at full scale");
}

static void test_rates() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx fx(ch);
        Sig l = sine(440, 0.3, 64 * 690), r = l;
        g_ticks[0] = g_ticks[1] = 0;
        run(fx, l, r);
        double expect = CHARACTER[ch].rate_hz * (64.0 * 690) / FS;
        CHECK(std::fabs(g_ticks[0] - expect) <= 2.0, "%s rate: %ld ticks, %f expected", NAMES[ch], g_ticks[0], expect);
        CHECK(g_ticks[0] == g_ticks[1], "%s: sides ticked %ld and %ld", NAMES[ch], g_ticks[0], g_ticks[1]);
        std::printf("rate %-8s %8.1f Hz measured (%u nominal)\n", NAMES[ch], g_ticks[0] * FS / (64.0 * 690), CHARACTER[ch].rate_hz);
    }
}

static void test_filters() {
    // Every character and every 5th filter step: an impulse decays to exactly 0 and stays bounded.
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int f = 0; f <= 100; f += 5) {
            Fx fx(ch, 35, f, 100);
            Sig l(64 * 700, 0);
            l[64] = q31(0.9);
            Sig r = l;
            run(fx, l, r);
            CHECK(peak(l) < 1.0, "%s f%d impulse peak %f", NAMES[ch], f, peak(l));
            bool zero = true;
            for (size_t i = l.size() - 64 * 20; i < l.size(); ++i) zero = zero && l[i] == 0;
            CHECK(zero, "%s f%d: impulse does not decay to exactly 0", NAMES[ch], f);
        }
    // The response: at the table's corner the output filter takes about 3 dB more than with white at 100 (the rest of
    // the chain is the same in both), and twice the corner lies well below it. Every character, white 0, 20 and 40.
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        for (int f = 0; f <= 40; f += 20) {
            double fc = CUTOFF_100HZ[ch][f] * 100.0;
            Fx a(ch, 0, 100, 100), b(ch, 0, f, 100);
            Sig open = mono(a, sine(fc, 0.05, 44100)), hi = mono(b, sine(fc, 0.05, 44100));
            double rel = db(tone(hi, fc, 8192, 44032) / tone(open, fc, 8192, 44032));
            double expect = -db(CHARACTER[ch].damping_milli / 1000.0);
            CHECK(std::fabs(rel - expect) < 1.5, "%s f%d: %0.1f dB at %0.0f Hz (%0.1f expected)", NAMES[ch], f, rel, fc, expect);
            double fc2 = fc * 2 < 0.45 * CHARACTER[ch].rate_hz ? fc * 2 : 0.45 * CHARACTER[ch].rate_hz;
            Fx c2(ch, 0, 100, 100), d2(ch, 0, f, 100);
            Sig open2 = mono(c2, sine(fc2, 0.05, 44100)), hi2 = mono(d2, sine(fc2, 0.05, 44100));
            double rel2 = db(tone(hi2, fc2, 8192, 44032) / tone(open2, fc2, 8192, 44032));
            CHECK(rel2 < rel - 3.0, "%s f%d: %0.1f dB at %0.0f Hz, not below the corner's %0.1f", NAMES[ch], f, rel2, fc2, rel);
        }
    }
    // Coefficients moving between characters and filter values every block, on loud noise: bounded, then silent.
    Fx fx;
    Sig l = noise(0.9, 64 * 3000), r = noise(0.9, 64 * 3000);
    for (size_t i = 0; i + 64 <= l.size(); i += 64) {
        g_seed = g_seed * 1664525u + 1013904223u;
        fx.set((int)((g_seed >> 8) % 5), (int)((g_seed >> 12) % 101), (g_seed >> 20) & 1 ? 0 : 100, 100);
        if (i >= 64 * 2000) { std::fill(l.begin() + (long)i, l.begin() + (long)i + 64, 0); std::fill(r.begin() + (long)i, r.begin() + (long)i + 64, 0); }
        fx.block(&l[i], &r[i]);
    }
    CHECK(peak(l) <= 1.0 && peak(r) <= 1.0, "switching: peak");
    bool zero = true;
    for (size_t i = l.size() - 64 * 50; i < l.size(); ++i) zero = zero && l[i] == 0 && r[i] == 0;
    CHECK(zero, "switching every block: silence does not return to exactly 0");
}

static double thd(const Sig& s, double f0, size_t from, size_t to) {
    double h1 = tone(s, f0, from, to), hs = 0;
    for (int h = 2; h <= 6; ++h) { double a = tone(s, f0 * h, from, to); hs += a * a; }
    return db(std::sqrt(hs) / h1);
}

static void test_saturation() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        double last = -200, t[4];
        static const int D[4] = { 0, 35, 70, 100 };
        for (int k = 0; k < 4; ++k) {
            Fx fx(ch, D[k], 100, 100);
            Sig o = mono(fx, sine(200, 0.25, 44100));
            t[k] = thd(o, 200, 8192, 44032);
            CHECK(t[k] >= last - 1.0, "%s THD falls with drive: %f after %f", NAMES[ch], t[k], last);
            last = t[k];
        }
        CHECK(t[0] < -38.0, "%s drive 0 is not subtle: THD %0.1f dB", NAMES[ch], t[0]);
        CHECK(t[3] > t[0] + 10.0, "%s drive 100 is not much rougher: %0.1f vs %0.1f dB", NAMES[ch], t[3], t[0]);
        std::printf("thd %-8s at -12 dBFS, 200 Hz: drive 0 %6.1f, 35 %6.1f, 70 %6.1f, 100 %6.1f dB\n", NAMES[ch], t[0], t[1], t[2], t[3]);
    }
    // the bias gives even harmonics: S950 at drive 100 has a second harmonic
    Fx fx(1, 100, 100, 100);
    Sig o = mono(fx, sine(200, 0.5, 44100));
    double h2 = db(tone(o, 400, 8192, 44032) / tone(o, 200, 8192, 44032));
    CHECK(h2 > -50.0, "S950 second harmonic %0.1f dB", h2);
}

static void test_gain() {
    Sig ref = program(44100 * 3);
    double in = rms(ref, 22050);
    double lv[CHARACTERS];
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx fx(ch);
        Sig o = mono(fx, ref);
        lv[ch] = db(rms(o, 22050) / in);
        CHECK(std::fabs(lv[ch]) < 1.5, "%s level at the defaults %0.2f dB", NAMES[ch], lv[ch]);
        for (int d = 0; d <= 100; d += 25) {
            Fx f2(ch, d);
            Sig o2 = mono(f2, ref);
            double l2 = db(rms(o2, 22050) / in);
            CHECK(std::fabs(l2) < 3.0, "%s drive %d level %0.2f dB", NAMES[ch], d, l2);
            CHECK(f2.c.n_held == 0, "%s drive %d: %u output samples held at full scale", NAMES[ch], d, f2.c.n_held);
            CHECK(peak(o2) <= 1.0, "%s peak", NAMES[ch]);
        }
        std::printf("level %-8s at the defaults %+5.2f dB (program, %0.1f dBFS RMS)\n", NAMES[ch], lv[ch], db(in));
    }
    double lo = 1e9, hi = -1e9;
    for (int ch = 0; ch < CHARACTERS; ++ch) { lo = std::fmin(lo, lv[ch]); hi = std::fmax(hi, lv[ch]); }
    CHECK(hi - lo < 2.0, "level spread between characters %0.2f dB", hi - lo);
    // a full-scale sine at every character, drive and filter extreme: never louder than full scale; holds counted
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int d = 0; d <= 100; d += 100)
            for (int f = 0; f <= 100; f += 100) {
                Fx fx(ch, d, f, 100);
                Sig o = mono(fx, sine(60, 0.999, 22050));
                CHECK(fx.c.n_held < 64, "%s d%d f%d: %u samples held at full scale on a full-scale sine", NAMES[ch], d, f, fx.c.n_held);
                double jump = 0;
                for (size_t i = 1; i < o.size(); ++i) jump = std::fmax(jump, std::fabs((double)o[i] - o[i - 1]));
                CHECK(jump < 0.5 * 4294967296.0, "%s d%d f%d: the output wrapped", NAMES[ch], d, f);
            }
}

// The hold before the mix. At drive 0 a full-scale square leaves the clipper at -0.7 dB of full scale, and the output
// filter's overshoot carries it past: the hold must catch it, or the sample would come out with the other sign.
static void test_hold() {
    u32 holds = 0;
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int m = 99; m <= 100; ++m) {                     // the two paths of the mix
            Fx fx(ch, 0, 60, m);
            Sig in(44100);
            for (size_t i = 0; i < in.size(); ++i) in[i] = (i / 100) % 2 ? (int)0x80000000u : 0x7fffffff;
            Sig o = mono(fx, in);
            int edges = 0, changes = 0;                       // a sample with the wrong sign is two changes more
            for (size_t i = 4410; i < o.size(); ++i) {
                edges += (in[i] < 0) != (in[i - 1] < 0);
                changes += (o[i] < 0) != (o[i - 1] < 0);
            }
            CHECK(std::abs(changes - edges) <= 1, "%s mix %d: a full-scale square of %d edges changed sign %d times", NAMES[ch], m, edges, changes);
            holds += fx.c.n_held;
        }
    CHECK(holds > 0, "no signal reached the hold");
    std::printf("hold: full-scale squares at drive 0 were held %u times\n", holds);
}

static void test_dc() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx fx(ch, 100);
        Sig o = mono(fx, program(44100 * 3));
        double m = 0;
        for (size_t i = 44100; i < o.size(); ++i) m += o[i] / 2147483648.0;
        m /= (double)(o.size() - 44100);
        Sig in = program(44100 * 3);
        double mi = 0;
        for (size_t i = 44100; i < in.size(); ++i) mi += in[i] / 2147483648.0;
        mi /= (double)(in.size() - 44100);
        CHECK(std::fabs(m) < 1.0 / 2048 && std::fabs(m) <= std::fabs(mi), "%s DC %f (input %f)", NAMES[ch], m, mi);
        std::printf("dc %-8s drive 100, program: mean %+.6f of full scale (input %+.6f)\n", NAMES[ch], m, mi);
        // asymmetric drive on a pure sine: the DC it makes is removed
        Fx f2(ch, 100);
        Sig s = mono(f2, sine(100, 0.8, 44100 * 2));
        double ms = 0;
        for (size_t i = 44100; i < s.size(); ++i) ms += s[i] / 2147483648.0;
        CHECK(std::fabs(ms / 44100.0) < 1.0 / 8192, "%s sine DC %f", NAMES[ch], ms / 44100.0);
    }
}

static void test_stereo() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Sig a = program(44100), b = a;
        Fx fx(ch);
        run(fx, a, b);
        CHECK(a == b, "%s: identical sides differ", NAMES[ch]);
        // left only: the right stays exactly 0, and the left is the same as with something on the right
        Sig l1 = program(44100), r1(44100, 0), l2 = l1, r2 = noise(0.8, 44100);
        Fx f1(ch), f2(ch);
        run(f1, l1, r1);
        run(f2, l2, r2);
        bool zero = true;
        for (size_t i = 0; i < r1.size(); ++i) zero = zero && r1[i] == 0;
        CHECK(zero, "%s: crosstalk into a silent right", NAMES[ch]);
        CHECK(l1 == l2, "%s: the right side changes the left", NAMES[ch]);
        // swapped sides give swapped outputs
        Sig l3 = noise(0.5, 22050), r3 = program(22050), l4 = r3, r4 = l3;
        Fx f3(ch), f4(ch);
        run(f3, l3, r3);
        run(f4, l4, r4);
        CHECK(l3 == r4 && r3 == l4, "%s: sides not symmetric", NAMES[ch]);
    }
}

static void test_silence() {
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int d = 0; d <= 100; d += 100)
            for (int f = 0; f <= 100; f += 100)
                for (int m = 50; m <= 100; m += 50) {
                    Fx fx(ch, d, f, m);
                    Sig l(64 * 200, 0), r = l;
                    run(fx, l, r);
                    bool zero = true;
                    for (size_t i = 0; i < l.size(); ++i) zero = zero && l[i] == 0 && r[i] == 0;
                    CHECK(zero, "%s d%d f%d m%d: silence in, not silence out", NAMES[ch], d, f, m);
                }
    // loud, then silence: back to exactly 0 within 3 s, at every character
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx fx(ch, 100, 50, 100);
        Sig l = program(44100 * 4), r = noise(0.9, 44100 * 4);
        for (size_t i = 44100; i < l.size(); ++i) l[i] = r[i] = 0;
        run(fx, l, r);
        size_t last = 0;
        for (size_t i = 0; i < l.size(); ++i) if (l[i] != 0 || r[i] != 0) last = i;
        CHECK(last < 44100 * 4 - 64, "%s: silence after sound never reaches 0", NAMES[ch]);
        std::printf("silence %-8s exactly 0 from %0.2f s after the sound stops\n", NAMES[ch], (double)(last + 1 - 44100) / FS);
    }
}

static void test_dry() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Sig l = full_noise(64 * 300), r = full_noise(64 * 300), l0 = l, r0 = r;
        Fx fx(ch, 100, 0, 0);
        run(fx, l, r);
        CHECK(l == l0 && r == r0, "%s: mix 0 is not bit for bit", NAMES[ch]);
        // from 100 % down to 0: bit for bit once the 10 ms move is done
        Fx f2(ch, 100, 50, 100);
        Sig a = program(64 * 100), b = a;
        run(f2, a, b);
        f2.set(ch, 100, 50, 0);
        Sig c = full_noise(64 * 100), c0 = c, d = c;
        run(f2, c, d);
        bool same = true;
        for (size_t i = 64 * 7; i < c.size(); ++i) same = same && c[i] == c0[i];
        CHECK(same, "%s: after mix to 0, not bit for bit from the 8th block", NAMES[ch]);
    }
}

// The dry side keeps full resolution at every mix: out = in + 8 x (a wet share), so the input's lowest 3 bits pass.
static void test_dry_resolution() {
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int m = 10; m <= 100; m += 45) {
            Fx fx(ch, 60, 50, m);
            Sig l = full_noise(64 * 200), l0 = l, r = noise(0.5, 64 * 200), r0 = r;
            run(fx, l, r);
            bool kept = true;
            for (size_t i = 0; i < l.size(); ++i) kept = kept && ((l[i] ^ l0[i]) & 7) == 0 && ((r[i] ^ r0[i]) & 7) == 0;
            CHECK(kept, "%s mix %d: the dry side lost its low bits", NAMES[ch], m);
        }
}

static double clicks(int ch0, int ch1, int d0, int d1, int f0, int f1, int m0, int m1, double* base) {
    // a 150 Hz sine and a chord, settled, then one jump of the values; the largest second difference around the jump
    // against the largest of the two settled states.
    Sig src = program(44100, 0.6, 3);
    Sig s1 = src, s2 = src;
    Fx a(ch0, d0, f0, m0), b(ch1, d1, f1, m1);
    Sig a2 = s1, b2 = s2;
    run(a, s1, a2);
    run(b, s2, b2);
    *base = std::fmax(second_diff(s1, 22050, 44032), second_diff(s2, 22050, 44032));
    Fx c(ch0, d0, f0, m0);
    Sig s3 = src, s4 = src;
    for (size_t i = 0; i + 64 <= s3.size(); i += 64) {
        if (i == 64 * 400) c.set(ch1, d1, f1, m1);
        c.block(&s3[i], &s4[i]);
    }
    return second_diff(s3, 64 * 399, 64 * 440);
}

static void test_transitions() {
    struct J { int ch0, ch1, d0, d1, f0, f1, m0, m1; const char* what; };
    static const J JUMPS[] = {
        { 0, 0, 0, 100, 60, 60, 100, 100, "drive 0 to 100" }, { 4, 4, 100, 0, 60, 60, 100, 100, "drive 100 to 0" },
        { 0, 0, 35, 35, 0, 100, 100, 100, "filter 0 to 100" }, { 1, 1, 35, 35, 100, 0, 100, 100, "filter 100 to 0" },
        { 0, 0, 35, 35, 60, 60, 0, 100, "mix 0 to 100" }, { 4, 4, 100, 100, 60, 60, 100, 0, "mix 100 to 0" },
    };
    for (const J& j : JUMPS) {
        double base, c = clicks(j.ch0, j.ch1, j.d0, j.d1, j.f0, j.f1, j.m0, j.m1, &base);
        CHECK(c <= base * 1.5 + 1e-4, "%s: second difference %f, settled %f", j.what, c, base);
        std::printf("jump %-16s second difference %.5f (settled %.5f)\n", j.what, c, base);
    }
    double worst = 0;
    for (int a = 0; a < CHARACTERS; ++a)
        for (int b = 0; b < CHARACTERS; ++b) {
            if (a == b) continue;
            double base, c = clicks(a, b, 35, 35, 60, 60, 100, 100, &base);
            CHECK(c <= base * 1.5 + 1e-4, "character %s to %s: second difference %f, settled %f", NAMES[a], NAMES[b], c, base);
            worst = std::fmax(worst, c / base);
        }
    std::printf("character switches: worst second difference %.2f x the settled one\n", worst);
}

// Fades, seen on a smooth sound: a 100 Hz sine through ASR (lines, the filter open). The wet sound differs from the
// dry by its filters' delay and level, so a jump of the wet amount would show as a step; a fade shows nothing.
static double first_diff(const Sig& s, size_t from, size_t to) {
    double m = 0;
    for (size_t i = from + 1; i < to; ++i) m = std::fmax(m, std::fabs((double)s[i] - (double)s[i - 1]) / 2147483648.0);
    return m;
}
static void test_fades() {
    struct F { int m0, m1; u32 on0, on1; const char* what; };
    static const F FADES[] = { { 0, 100, 1, 1, "mix 0 to 100" }, { 100, 0, 1, 1, "mix 100 to 0" },
                               { 100, 100, 1, 0, "switched off" }, { 100, 100, 0, 1, "switched on" } };
    for (const F& f : FADES) {
        Fx fx(3, 0, 100, f.m0);
        Sig l = sine(100, 0.5, 64 * 400), r = l;
        for (size_t i = 0; i + 64 <= l.size(); i += 64) {
            if (i == 64 * 200) fx.set(3, 0, 100, f.m1);
            fx.block(&l[i], &r[i], i < 64 * 200 ? f.on0 : f.on1);
        }
        double settled = std::fmax(first_diff(l, 64 * 100, 64 * 199), first_diff(l, 64 * 300, 64 * 399));
        double at = first_diff(l, 64 * 199, 64 * 215);
        CHECK(at <= settled * 1.05, "%s: step %f, settled %f", f.what, at, settled);
        std::printf("fade %-14s largest step %.5f (settled %.5f)\n", f.what, at, settled);
    }
}

static void test_bypass() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx fx(ch, 80, 30, 100);
        Sig l = program(64 * 300), r = l, l0 = l;
        for (size_t i = 0; i + 64 <= l.size(); i += 64) fx.block(&l[i], &r[i], i < 64 * 100 || i >= 64 * 200 ? 1u : 0u);
        bool dry = true;
        for (size_t i = 64 * 107; i < 64 * 200; ++i) dry = dry && l[i] == l0[i];
        CHECK(dry, "%s: switched off, not dry from the 8th block", NAMES[ch]);
        CHECK(fx.c.n_off == 1 && fx.c.n_on == 1, "%s: off %u on %u", NAMES[ch], fx.c.n_off, fx.c.n_on);
        CHECK(fx.c.n_idle_blocks >= 90, "%s: idle blocks %u", NAMES[ch], fx.c.n_idle_blocks);
        double base = std::fmax(second_diff(l, 64 * 50, 64 * 99), second_diff(l0, 64 * 150, 64 * 199));
        double c1 = second_diff(l, 64 * 99, 64 * 110), c2 = second_diff(l, 64 * 199, 64 * 210);
        CHECK(c1 <= base * 1.5 + 1e-4 && c2 <= base * 1.5 + 1e-4, "%s: off %f on %f settled %f", NAMES[ch], c1, c2, base);
        // switched on again, it plays as a new instance does (the chain starts from silence)
        Fx n(ch, 80, 30, 100);
        Sig a = program(64 * 300), b = a, a2 = a, b2 = a;
        for (size_t i = 0; i + 64 <= a.size(); i += 64) n.block(&a[i], &b[i], 1u);
        Fx m(ch, 80, 30, 100);
        Sig pre = program(64 * 50), pre2 = pre;
        run(m, pre, pre2);
        for (int k = 0; k < 20; ++k) { Sig z(64, 0), z2(64, 0); m.block(&z[0], &z2[0], 0u); }
        for (size_t i = 0; i + 64 <= a2.size(); i += 64) m.block(&a2[i], &b2[i], 1u);
        CHECK(a == a2, "%s: switched on again, not as a new instance", NAMES[ch]);
    }
    // switched off from the start: never touched
    Fx fx;
    Sig l = full_noise(64 * 50), l0 = l, r = l;
    for (size_t i = 0; i + 64 <= l.size(); i += 64) fx.block(&l[i], &r[i], 0u);
    CHECK(l == l0, "switched off from the start: touched");
}

static void test_lifecycle() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx clean(ch, 70, 40, 80), dirty(ch, 70, 40, 80);
        std::memset(&dirty.c, 0xa5, sizeof(Core));            // garbage, magic wrong
        Sig a = program(64 * 200), b = a, c = a, d = a;
        run(clean, a, b);
        run(dirty, c, d);
        CHECK(a == c, "%s: garbage memory without the magic does not start clean", NAMES[ch]);
        // a host's fresh on memory that holds another instance's state (magic right)
        Fx used(ch, 10, 90, 100);
        Sig e = program(64 * 100), f = noise(0.7, 64 * 100);
        run(used, e, f);
        std::memset(&used.c.side, 0x5a, sizeof(used.c.side));
        used.c.e = 999; used.c.k = 31111; used.c.idle = 1; used.c.ph = 0xffffffffu;
        used.set(ch, 70, 40, 80);
        Sig g = program(64 * 200), h = g;
        used.block(&g[0], &h[0], 1u, 1u);
        for (size_t i = 64; i + 64 <= g.size(); i += 64) used.block(&g[i], &h[i], 1u, 0u);
        CHECK(g == a, "%s: fresh does not start as a new instance", NAMES[ch]);
    }
}

static void test_extremes() {
    // values out of range are held to the range
    static const int BAD[][4] = { { -5, -10, -10, -10 }, { 99, 1000, 1000, 1000 }, { 4, 101, -1, 101 } };
    static const int GOOD[][4] = { { 0, 0, 0, 0 }, { 4, 100, 100, 100 }, { 4, 100, 0, 100 } };
    for (int k = 0; k < 3; ++k) {
        Fx a(BAD[k][0], BAD[k][1], BAD[k][2], BAD[k][3]), b(GOOD[k][0], GOOD[k][1], GOOD[k][2], GOOD[k][3]);
        Sig x = program(64 * 100), y = x, z = x, w = x;
        run(a, x, y);
        run(b, z, w);
        CHECK(x == z, "out-of-range values case %d", k);
    }
    // every bit pattern at every character, extremes of the values: no 16-bit operand out of range (counted globally)
    for (int ch = 0; ch < CHARACTERS; ++ch)
        for (int d = 0; d <= 100; d += 50)
            for (int f = 0; f <= 100; f += 50)
                for (int m = 0; m <= 100; m += 50) {
                    Fx fx(ch, d, f, m);
                    Sig l = full_noise(64 * 40), r = full_noise(64 * 40);
                    run(fx, l, r);
                }
    // a block's frames below 64 (a host may not, but the core takes them)
    Fx fx;
    Sig l = program(64), r = l;
    Block b = { &l[0], &r[0], 17, fx.values, 1, 0 };
    core_process(&fx.c, &b);
    CHECK(true, "short block");
}

// The characters differ: bandwidth, aliasing, noise floor and drive, measured at the defaults.
static void test_distinct() {
    double m[CHARACTERS][4];
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        Fx a(ch), b(ch), c(ch), d(ch);
        Sig lo = mono(a, sine(300, 0.1, 44100));
        Sig hi = mono(b, sine(8000, 0.1, 44100));
        m[ch][0] = db(tone(hi, 8000, 8192, 44032) / tone(lo, 300, 8192, 44032));      // brightness at 8 kHz
        // aliasing: 15 kHz in, the image folded at |rate - 15 kHz|
        Sig al = mono(c, sine(15000, 0.3, 44100));
        double fold = std::fabs(CHARACTER[ch].rate_hz - 15000.0);
        m[ch][1] = db(tone(al, fold, 8192, 44032) / 0.3);
        // quiet sine: what the word length leaves (all but the tone, after the filter)
        Sig q = mono(d, sine(1000, 0.003, 44100));
        double t = tone(q, 1000, 8192, 44032), all = rms(q, 8192, 44032) * std::sqrt(2.0);
        m[ch][2] = db(std::sqrt(std::fmax(all * all - t * t, 1e-30)) / t);
        Fx e(ch);
        Sig s = mono(e, sine(200, 0.5, 44100));
        m[ch][3] = thd(s, 200, 8192, 44032);
        std::printf("character %-8s 8 kHz %6.1f dB, alias of 15 kHz %6.1f dB, quiet-sine noise %6.1f dB, THD at -6 dBFS %6.1f dB\n",
                    NAMES[ch], m[ch][0], m[ch][1], m[ch][2], m[ch][3]);
    }
    for (int a = 0; a < CHARACTERS; ++a)
        for (int b = a + 1; b < CHARACTERS; ++b) {
            double most = 0;
            for (int k = 0; k < 4; ++k) most = std::fmax(most, std::fabs(m[a][k] - m[b][k]));
            CHECK(most >= 4.0, "%s and %s differ by at most %0.1f dB in every measure", NAMES[a], NAMES[b], most);
        }
}

// The capture point between frames: a 2 kHz sine through ASR (16-bit, lines) keeps a clean spectrum.
static void test_capture() {
    Fx fx(3, 0, 100, 100);
    Sig o = mono(fx, sine(2000, 0.3, 44100));
    double t = tone(o, 2000, 8192, 44032), all = rms(o, 8192, 44032) * std::sqrt(2.0);
    double n = std::sqrt(std::fmax(all * all - t * t, 1e-30)) / t;
    std::printf("capture: ASR 2 kHz sine, all else %0.1f dB\n", db(n));
    CHECK(db(n) < -40.0, "ASR 2 kHz: all else %0.1f dB", db(n));
}

int main() {
    test_arithmetic();
    test_clipper();
    test_quantiser();
    test_rates();
    test_filters();
    test_saturation();
    test_gain();
    test_hold();
    test_dc();
    test_stereo();
    test_silence();
    test_dry();
    test_dry_resolution();
    test_transitions();
    test_fades();
    test_bypass();
    test_lifecycle();
    test_extremes();
    test_distinct();
    test_capture();
    CHECK(g_range_violations == 0, "%ld 16-bit products had an operand out of range", g_range_violations);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
