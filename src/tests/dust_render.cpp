// DUST's render tool (not a test): synthetic material through the core, written as 24-bit stereo WAV files to a folder
// outside the repository, with measures of each render printed. Every source is made here from formulas; nothing is
// sampled. It runs the same core as the unit (dust_dsp.h), compiled for the computer.
//
//   c++ -std=c++11 -O2 -I src src/tests/dust_render.cpp -o /tmp/dust_render
//   /tmp/dust_render <folder outside the repository>
//
// The measures describe the files; they say nothing of how they sound to a listener.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dust_dsp.h"

using namespace du;
static const double FS = 44100.0, PI = 3.14159265358979323846;
static const char* FILES[CHARACTERS] = { "sp12", "s950", "mpc60", "asr", "basement" };
typedef std::vector<double> Wave;

struct Stereo {
    Wave l, r;
    explicit Stereo(size_t n = 0) : l(n, 0.0), r(n, 0.0) {}
    size_t size() const { return l.size(); }
};

static unsigned seed = 99u;
static double rnd() { seed = seed * 1664525u + 1013904223u; return ((seed >> 8) / 16777216.0) * 2.0 - 1.0; }

// ---------------------------------------------------------------- sources

static const size_t N = (size_t)(FS * 5.0);

// Clean tonal material: a soft electric-piano-like chord progression (sines with a little second harmonic).
static Stereo clean_tone() {
    Stereo s(N);
    static const double CH[4][4] = { { 220, 261.63, 329.63, 392 }, { 174.61, 220, 261.63, 329.63 },
                                     { 196, 246.94, 293.66, 349.23 }, { 164.81, 207.65, 246.94, 329.63 } };
    for (size_t i = 0; i < N; ++i) {
        double t = i / FS;
        int c = (int)(t / 1.25) % 4;
        double tc = std::fmod(t, 1.25), env = (1 - std::exp(-tc * 40)) * std::exp(-tc * 0.9);
        double v = 0;
        for (int k = 0; k < 4; ++k) v += std::sin(2 * PI * CH[c][k] * t) + 0.15 * std::sin(4 * PI * CH[c][k] * t);
        s.l[i] = 0.09 * env * v;
        s.r[i] = 0.09 * env * v * 0.95;
    }
    return s;
}

// Guitar-like harmonic material: Karplus-Strong plucks (a minor-key figure), left and right slightly apart.
static void pluck(Wave& out, double start, double hz, double amp, double bright) {
    size_t len = (size_t)(FS / hz), at = (size_t)(start * FS);
    std::vector<double> line(len);
    for (size_t i = 0; i < len; ++i) line[i] = rnd() * amp;
    double last = 0;
    for (size_t i = 0, p = 0; at + i < out.size() && i < (size_t)(FS * 2.5); ++i, p = (p + 1) % len) {
        double v = line[p];
        double next = line[(p + 1) % len];
        line[p] = 0.996 * (bright * v + (1 - bright) * 0.5 * (v + next));
        last = 0.7 * last + 0.3 * v;
        out[at + i] += v * 0.6 + last * 0.4;
    }
}
static Stereo guitar() {
    Stereo s(N);
    static const double NOTES[] = { 110, 164.81, 220, 261.63, 329.63, 261.63, 220, 164.81,
                                    98, 146.83, 196, 246.94, 293.66, 246.94, 196, 146.83 };
    for (int k = 0; k < 16; ++k) {
        pluck(s.l, 0.3 * k, NOTES[k], 0.35, 0.3);
        pluck(s.r, 0.3 * k + 0.008, NOTES[k] * 1.002, 0.3, 0.3);
    }
    return s;
}

// Piano-like transients: inharmonic partials with a fast attack, a hammer click and a two-stage decay.
static void note(Stereo& s, double start, double hz, double amp, double pan) {
    size_t at = (size_t)(start * FS);
    for (size_t i = 0; at + i < s.size() && i < (size_t)(FS * 3); ++i) {
        double t = i / FS, v = 0;
        for (int h = 1; h <= 8; ++h) {
            double f = hz * h * std::sqrt(1 + 0.0004 * h * h);
            v += std::sin(2 * PI * f * t) / (h * h * 0.6 + 0.4) * std::exp(-t * (1.2 + 0.7 * h));
        }
        v *= (1 - std::exp(-t * 2000)) * (0.6 * std::exp(-t * 2.5) + 0.4 * std::exp(-t * 0.6));
        v += rnd() * std::exp(-t * 400) * 0.3;     // hammer
        s.l[at + i] += amp * v * (1 - pan);
        s.r[at + i] += amp * v * pan;
    }
}
static Stereo piano() {
    Stereo s(N);
    static const double M[] = { 261.63, 311.13, 392, 466.16, 523.25, 392, 311.13, 233.08 };
    for (int k = 0; k < 8; ++k) note(s, 0.55 * k, M[k], 0.32, 0.35 + 0.04 * k);
    note(s, 0.0, 130.81, 0.3, 0.45);
    note(s, 2.2, 116.54, 0.3, 0.45);
    return s;
}

// Drum-like transients: a boom bap break at 90 BPM with swing (kick, snare, hats), mostly centred.
static void kick(Stereo& s, double at, double amp) {
    size_t a = (size_t)(at * FS);
    for (size_t i = 0; a + i < s.size() && i < (size_t)(FS * 0.5); ++i) {
        double t = i / FS;
        double v = std::sin(2 * PI * (45 * t + 110 * (1 - std::exp(-t * 35)) / 35)) * std::exp(-t * 9) + rnd() * std::exp(-t * 300) * 0.25;
        s.l[a + i] += amp * v; s.r[a + i] += amp * v;
    }
}
static void snare(Stereo& s, double at, double amp) {
    size_t a = (size_t)(at * FS);
    double lp = 0;
    for (size_t i = 0; a + i < s.size() && i < (size_t)(FS * 0.4); ++i) {
        double t = i / FS;
        lp = 0.6 * lp + 0.4 * rnd();
        double v = (0.7 * lp + 0.3 * rnd()) * std::exp(-t * 18) + 0.5 * std::sin(2 * PI * 185 * t) * std::exp(-t * 30);
        s.l[a + i] += amp * v * 0.95; s.r[a + i] += amp * v;
    }
}
static void hat(Stereo& s, double at, double amp, double len) {
    size_t a = (size_t)(at * FS);
    double hp = 0, x1 = 0;
    for (size_t i = 0; a + i < s.size() && i < (size_t)(FS * len); ++i) {
        double t = i / FS, x = rnd();
        hp = 0.85 * (hp + x - x1); x1 = x;
        double v = hp * std::exp(-t * 4.0 / len);
        s.l[a + i] += amp * v * 0.8; s.r[a + i] += amp * v * 1.1;
    }
}
static Stereo drums() {
    Stereo s(N);
    double beat = 60.0 / 90;
    for (int bar = 0; bar < 2; ++bar) {
        double b0 = bar * 4 * beat;
        kick(s, b0, 0.8); kick(s, b0 + 1.5 * beat + 0.04, 0.6); kick(s, b0 + 2.5 * beat + 0.04, 0.7);
        snare(s, b0 + beat, 0.55); snare(s, b0 + 3 * beat, 0.55); snare(s, b0 + 3.75 * beat + 0.03, 0.2);
        for (int k = 0; k < 8; ++k) hat(s, b0 + k * beat / 2 + (k % 2 ? 0.05 : 0), k % 2 ? 0.12 : 0.18, k == 7 ? 0.25 : 0.06);
    }
    return s;
}

// Complex stereo material: the break, a bass line, the guitar figure on the left, the piano on the right, and a pad
// spread wide with different phases on each side.
static Stereo complex_mix() {
    Stereo d = drums(), g = guitar(), p = piano(), s(N);
    static const double BASS[] = { 55, 55, 65.41, 49 };
    for (size_t i = 0; i < N; ++i) {
        double t = i / FS, beat = 60.0 / 90;
        int k = (int)(t / (2 * beat)) % 4;
        double tb = std::fmod(t, 2 * beat);
        double bass = std::tanh(1.5 * std::sin(2 * PI * BASS[k] * t)) * std::exp(-tb * 1.2) * 0.35;
        double pad_l = 0.04 * (std::sin(2 * PI * 440 * t) + std::sin(2 * PI * 554.37 * t + 1.0) + std::sin(2 * PI * 659.25 * t + 2.0));
        double pad_r = 0.04 * (std::sin(2 * PI * 440.7 * t + 0.5) + std::sin(2 * PI * 554.9 * t + 2.2) + std::sin(2 * PI * 659.9 * t));
        s.l[i] = 0.8 * d.l[i] + bass + 0.7 * g.l[i] + 0.15 * p.l[i] + pad_l;
        s.r[i] = 0.8 * d.r[i] + bass + 0.15 * g.r[i] + 0.7 * p.r[i] + pad_r;
    }
    return s;
}

// A sine sweep from 100 Hz to 20 kHz (for the sample-rate comparison).
static Stereo sweep() {
    Stereo s(N);
    double ph = 0;
    for (size_t i = 0; i < N; ++i) {
        double f = 100 * std::pow(200.0, (double)i / N);
        ph += 2 * PI * f / FS;
        s.l[i] = s.r[i] = 0.4 * std::sin(ph);
    }
    return s;
}

// Peak-normalise a source to -1 dBFS, so that every source drives DUST alike.
static Stereo normalised(Stereo s) {
    double p = 0;
    for (size_t i = 0; i < s.size(); ++i) p = std::fmax(p, std::fmax(std::fabs(s.l[i]), std::fabs(s.r[i])));
    double g = std::pow(10.0, -1.0 / 20) / p;
    for (size_t i = 0; i < s.size(); ++i) { s.l[i] *= g; s.r[i] *= g; }
    return s;
}

// ---------------------------------------------------------------- files and measures

static int q31(double v) {
    double s = v * 2147483648.0;
    if (s > 2147483647.0) s = 2147483647.0;
    if (s < -2147483648.0) s = -2147483648.0;
    return (int)std::lrint(s);
}

static void put32(FILE* f, unsigned v) { unsigned char b[4] = { (unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16), (unsigned char)(v >> 24) }; std::fwrite(b, 1, 4, f); }
static void put16(FILE* f, unsigned v) { unsigned char b[2] = { (unsigned char)v, (unsigned char)(v >> 8) }; std::fwrite(b, 1, 2, f); }

static void write_wav(const std::string& path, const std::vector<int>& l, const std::vector<int>& r) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::perror(path.c_str()); std::exit(1); }
    unsigned frames = (unsigned)l.size(), data = frames * 6;
    std::fwrite("RIFF", 1, 4, f); put32(f, 36 + data); std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f); put32(f, 16); put16(f, 1); put16(f, 2); put32(f, 44100); put32(f, 44100 * 6); put16(f, 6); put16(f, 24);
    std::fwrite("data", 1, 4, f); put32(f, data);
    for (unsigned i = 0; i < frames; ++i) {
        int s[2] = { l[i], r[i] };
        for (int c = 0; c < 2; ++c) {
            int v = s[c] >> 8;
            unsigned char b[3] = { (unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16) };
            std::fwrite(b, 1, 3, f);
        }
    }
    std::fclose(f);
}

// Power spectrum averaged over Hann frames of 4096 (both sides summed).
static void fft(std::vector<double>& re, std::vector<double>& im) {
    size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double a = -2 * PI / (double)len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) {
                double wr = std::cos(a * k), wi = std::sin(a * k);
                double ur = re[i + k], ui = im[i + k];
                double vr = re[i + k + len / 2] * wr - im[i + k + len / 2] * wi, vi = re[i + k + len / 2] * wi + im[i + k + len / 2] * wr;
                re[i + k] = ur + vr; im[i + k] = ui + vi;
                re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
            }
    }
}
static std::vector<double> spectrum(const std::vector<int>& l, const std::vector<int>& r) {
    const size_t M = 4096;
    std::vector<double> p(M / 2, 0.0);
    for (size_t at = 0; at + M <= l.size(); at += M / 2)
        for (int c = 0; c < 2; ++c) {
            const std::vector<int>& x = c ? r : l;
            std::vector<double> re(M), im(M, 0.0);
            for (size_t i = 0; i < M; ++i) re[i] = x[at + i] / 2147483648.0 * (0.5 - 0.5 * std::cos(2 * PI * i / M));
            fft(re, im);
            for (size_t k = 0; k < M / 2; ++k) p[k] += re[k] * re[k] + im[k] * im[k];
        }
    return p;
}

struct Measure { double rms_db, peak_db, centroid, above10k_db, corr; };

static Measure measure(const std::vector<int>& l, const std::vector<int>& r) {
    Measure m;
    double a = 0, pk = 0, lr = 0, ll = 0, rr = 0;
    for (size_t i = 0; i < l.size(); ++i) {
        double x = l[i] / 2147483648.0, y = r[i] / 2147483648.0;
        a += x * x + y * y; pk = std::fmax(pk, std::fmax(std::fabs(x), std::fabs(y)));
        lr += x * y; ll += x * x; rr += y * y;
    }
    m.rms_db = 10 * std::log10(a / (2.0 * l.size()) + 1e-30);
    m.peak_db = 20 * std::log10(pk + 1e-30);
    m.corr = lr / std::sqrt(ll * rr + 1e-30);
    std::vector<double> p = spectrum(l, r);
    double tot = 0, w = 0, hi = 0;
    for (size_t k = 1; k < p.size(); ++k) {
        double f = k * FS / 4096;
        tot += p[k]; w += p[k] * f;
        if (f >= 10000) hi += p[k];
    }
    m.centroid = w / (tot + 1e-30);
    m.above10k_db = 10 * std::log10(hi / (tot + 1e-30) + 1e-30);
    return m;
}

// ---------------------------------------------------------------- runs

struct Out { std::vector<int> l, r; unsigned held; };

static Out through(const Stereo& s, int ch, int drive, int filter, int mix) {
    Out o;
    o.l.resize(s.size()); o.r.resize(s.size());
    for (size_t i = 0; i < s.size(); ++i) { o.l[i] = q31(s.l[i]); o.r[i] = q31(s.r[i]); }
    Core c;
    core_reset(&c);
    int values[4] = { ch, drive, filter, mix };
    for (size_t i = 0; i + FRAMES <= s.size(); i += FRAMES) {
        Block b = { &o.l[i], &o.r[i], FRAMES, values, 1, 0 };
        core_process(&c, &b);
    }
    o.held = c.n_held;
    return o;
}

// The sample-rate comparison: 26.04 kHz, 12 bits, drive light, three ways of reducing the rate (see the README).
static Out reduced(const Stereo& s, int way) {
    Out o;
    o.l.resize(s.size()); o.r.resize(s.size());
    for (size_t i = 0; i < s.size(); ++i) { o.l[i] = q31(s.l[i]); o.r[i] = q31(s.r[i]); }
    const Character& C = CHARACTER[0];
    auto svf = [](double fc, int* a1, int* a2, int* g) {
        double gg = std::tan(PI * fc / FS), k = 1.414, aa1 = 1 / (1 + gg * (gg + k));
        *a1 = (int)std::lrint(aa1 * 32768); if (*a1 > 32767) *a1 = 32767;
        *a2 = (int)std::lrint(gg * aa1 * 32768);
        *g = (int)std::lrint(gg * 4096);
    };
    int a1, a2, g;
    svf(way == 2 ? 11000 : 19500, &a1, &a2, &g);                 // 0, 1: open (19.5 kHz, the tables' highest); 2: under the Nyquist
    double pre_fc = way == 0 ? 0 : 11500;                       // 1 and 2: an input filter under it
    Run r;
    r.k = DRIVE_K[0][10]; r.dk = 0; r.g = POST_G[0][10]; r.dg = 0;
    r.e = E_ONE; r.de = 0; r.bias = 0; r.yb = 0;
    r.pre = way == 0 ? 32767u : (u32)std::lrint((1 - std::exp(-2 * PI * pre_fc / FS)) * 32768);
    r.inc = C.inc; r.rinc = C.rinc; r.shift = C.shift; r.nl = 0;
    r.blend = way == 2 ? 32768u : 0u;
    r.a1 = (u32)a1; r.a2 = (u32)a2; r.a3 = (u32)g;
    Side sides[2];
    std::memset(sides, 0, sizeof(sides));
    int tmp[FRAMES];
    u32 pin = 0, pout = 0, held = 0;
    r.ph = 0;
    for (size_t i = 0; i + FRAMES <= s.size(); i += FRAMES) {
        u32 ph = side_run(&sides[0], &o.l[i], tmp, FRAMES, &r, &pin, &pout, &held);
        side_run(&sides[1], &o.r[i], tmp, FRAMES, &r, &pin, &pout, &held);
        r.ph = ph;
    }
    o.held = held;
    return o;
}

static void report(const char* name, const Out& o, const Measure& dry) {
    Measure m = measure(o.l, o.r);
    std::printf("%-34s level %+6.2f dB  peak %6.2f dBFS  centroid %6.0f Hz  above 10 kHz %6.1f dB  L/R corr %5.3f  held %u\n",
                name, m.rms_db - dry.rms_db, m.peak_db, m.centroid, m.above10k_db, m.corr, o.held);
}

int main(int argc, char** argv) {
    if (argc != 2) { std::fprintf(stderr, "usage: dust_render <folder outside the repository>\n"); return 2; }
    std::string dir = argv[1];
    struct Src { const char* name; Stereo s; };
    std::vector<Src> srcs;
    srcs.push_back({ "tone", normalised(clean_tone()) });
    srcs.push_back({ "guitar", normalised(guitar()) });
    srcs.push_back({ "piano", normalised(piano()) });
    srcs.push_back({ "drums", normalised(drums()) });
    srcs.push_back({ "mix", normalised(complex_mix()) });
    for (Src& src : srcs) {
        Out dry = through(src.s, 0, 0, 0, 0);
        Measure dm = measure(dry.l, dry.r);
        write_wav(dir + "/" + src.name + "_0_dry.wav", dry.l, dry.r);
        std::printf("\n%s (dry: %.1f dBFS RMS, centroid %.0f Hz, above 10 kHz %.1f dB, L/R corr %.3f)\n", src.name, dm.rms_db,
                    dm.centroid, dm.above10k_db, dm.corr);
        for (int ch = 0; ch < CHARACTERS; ++ch) {
            Out o = through(src.s, ch, DRIVE_START, FILTER_START, MIX_START);
            std::string n = std::string(src.name) + "_" + std::to_string(ch + 1) + "_" + FILES[ch];
            write_wav(dir + "/" + n + ".wav", o.l, o.r);
            report(n.c_str(), o, dm);
        }
        if (std::string(src.name) == "drums" || std::string(src.name) == "mix") {
            for (int ch = 0; ch < CHARACTERS; ++ch)
                for (int d = 0; d <= 80; d += 80) {
                    Out o = through(src.s, ch, d, FILTER_START, MIX_START);
                    std::string n = std::string(src.name) + "_" + std::to_string(ch + 1) + "_" + FILES[ch] + "_drive" + std::to_string(d);
                    write_wav(dir + "/" + n + ".wav", o.l, o.r);
                    report(n.c_str(), o, dm);
                }
        }
    }
    // Sample-rate reduction, three ways, on the sweep and the drums.
    static const char* WAYS[3] = { "1_sample_hold", "2_bandlimited", "3_reconstructed" };
    Stereo sw = sweep(), dr = normalised(drums());
    Out sd = through(sw, 0, 0, 0, 0);
    Measure sm = measure(sd.l, sd.r);
    write_wav(dir + "/rate_sweep_0_dry.wav", sd.l, sd.r);
    Out dd = through(dr, 0, 0, 0, 0);
    Measure dm = measure(dd.l, dd.r);
    std::printf("\nsample-rate reduction at 26.04 kHz, 12 bits\n");
    for (int w = 0; w < 3; ++w) {
        Out a = reduced(sw, w), b = reduced(dr, w);
        write_wav(dir + "/rate_sweep_" + WAYS[w] + ".wav", a.l, a.r);
        write_wav(dir + "/rate_drums_" + WAYS[w] + ".wav", b.l, b.r);
        report((std::string("rate_sweep_") + WAYS[w]).c_str(), a, sm);
        report((std::string("rate_drums_") + WAYS[w]).c_str(), b, dm);
        // The sweep from 14 kHz up (above the rate's Nyquist, 13.02 kHz) can only come back below 12.5 kHz as aliases
        // (they fold to 6 to 12 kHz): their level against the dry sweep's in that part.
        size_t from = (size_t)(a.l.size() * 0.934);
        std::vector<double> p = spectrum(std::vector<int>(a.l.begin() + (long)from, a.l.end()), std::vector<int>(a.r.begin() + (long)from, a.r.end()));
        std::vector<double> q = spectrum(std::vector<int>(sd.l.begin() + (long)from, sd.l.end()), std::vector<int>(sd.r.begin() + (long)from, sd.r.end()));
        double below = 0, dry_all = 0;
        for (size_t k = 1; k < p.size(); ++k) { dry_all += q[k]; if (k * FS / 4096 < 12500) below += p[k]; }
        std::printf("    sweep 14 to 20 kHz: aliases below 12.5 kHz at %6.1f dB of the dry sweep\n",
                    10 * std::log10(below / (dry_all + 1e-30) + 1e-30));
    }
    return 0;
}
