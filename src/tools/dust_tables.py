"""Writes src/dust_tables.h: DUST's five characters as integer tables (no floating point on the unit).

    python3 -I src/tools/dust_tables.py > src/dust_tables.h

Every number below is a sound-design choice of this pack, except where a comment marks it as a documented
specification of the instrument that inspired the character. Nothing here comes from any firmware.

Per character:
  rate      the effective sample rate (Hz) of the sample-and-hold
  bits      the quantiser's word length (signed, full scale = 2^(bits-1) steps a side)
  nl        1: 12-bit words with up to three extra bits for quiet samples (a floating-point-like, non-linear word)
  pre       the corner (Hz) of the two one-pole filters before the sample-and-hold (anti-aliasing; high = more aliasing)
  blend     reconstruction: 0 holds each sample (stairs, images above the rate's Nyquist), 1 joins samples with lines
  k_svf     the damping of the output filter (2-pole state-variable, Butterworth at 1.414; lower peaks a little)
  lo, hi    the white knob's range (Hz) for the output filter: 0 is lo, 100 is hi, exponential
  k0, k1    the drive into the soft clipper at tan 0 and tan 100 (exponential between)
  bias      a small offset into the clipper: even harmonics (warmth), its DC removed afterwards
  trim      a level trim (dB) that evens out the characters' loudness (measured with tests/dust_render.cpp)
"""

import math

FS = 44100.0
STEPS = 101          # knob values 0..100
REF_RMS_DB = -16.0   # the reference for loudness matching: a beat at -16 dBFS RMS (see reference())
HEADROOM = 0.92      # the level's ceiling: a full-scale input leaves the clipper at most 0.92 (-0.7 dB) of full scale

CHARACTERS = [
    # SP-1200: documented 26.04 kHz, 12-bit linear. Weak anti-aliasing (aliasing kept), stairs (imaging kept).
    dict(name="SP-12", rate=26040, bits=12, nl=0, pre=19000, blend=0.0, k_svf=1.10, lo=4000, hi=18000,
         k0=0.40, k1=3.0, bias=0.04),
    # S950: documented 12-bit, 7.5 to 48 kHz. 22.05 kHz, a strong input filter, joined samples and a soft, dark output
    # filter are this pack's choices (the S950's own filter is described as 2-pole and non-resonant).
    dict(name="S950", rate=22050, bits=12, nl=0, pre=8500, blend=1.0, k_svf=1.60, lo=1800, hi=10000,
         k0=0.35, k1=1.8, bias=0.12),
    # MPC60: documented 40 kHz, 12-bit stored in a non-linear format (sources differ on the details).
    dict(name="MPC60", rate=40000, bits=12, nl=1, pre=17000, blend=0.5, k_svf=1.414, lo=5000, hi=19500,
         k0=0.38, k1=2.4, bias=0.03),
    # ASR-10: documented 16-bit at 44.1 or 29.76 kHz (29.7619). The 29.76 kHz mode (14.8 kHz bandwidth) is used.
    dict(name="ASR", rate=29762, bits=16, nl=0, pre=13000, blend=1.0, k_svf=1.414, lo=4500, hi=17000,
         k0=0.35, k1=1.3, bias=0.08),
    # BASEMENT: original. Low rate, 10 bits, mostly stairs under a dark filter, the most drive.
    dict(name="BASEMENT", rate=18000, bits=10, nl=0, pre=12000, blend=0.25, k_svf=1.25, lo=1200, hi=8000,
         k0=0.55, k1=4.0, bias=0.10),
]

# Level trims (dB), measured on the reference material at the default settings by tests/dust_render.cpp.
TRIMS = {"SP-12": 0.0, "S950": 0.0, "MPC60": 0.0, "ASR": 0.0, "BASEMENT": 0.0}


def clip(u):
    u = max(-1.0, min(1.0, u))
    return 1.5 * u - 0.5 * u * u * u


def drive_k(c, d):
    return c["k0"] * (c["k1"] / c["k0"]) ** (d / 100.0)


_REFERENCE = []


def reference():
    """A beat like the host tests' program(): kick, snare, hats and a chord, 1.5 s at 90 BPM, every 3rd frame, scaled
    to REF_RMS_DB. Loudness is matched on it, not on a sine, so that drive does not make quiet parts much louder."""
    if _REFERENCE:
        return _REFERENCE
    st = 7
    beat = 0.6667 * FS
    out = []
    for i in range(0, int(1.5 * FS), 3):
        t = i / FS
        pb = math.fmod(i, beat) / FS
        kick = math.exp(-pb * 18) * math.sin(2 * math.pi * (50 + 90 * math.exp(-pb * 30)) * pb) * 0.55
        sb = math.fmod(i + beat / 2, beat) / FS
        st = (st * 1664525 + 1013904223) & 0xffffffff
        nz = ((st >> 8) / 16777216.0) * 2 - 1
        snare = math.exp(-sb * 25) * (0.25 * nz + 0.15 * math.sin(2 * math.pi * 190 * sb)) * (1 if int((i + beat / 2) / beat) % 2 else 0)
        hb = math.fmod(i, beat / 4) / FS
        hat = math.exp(-hb * 90) * 0.06 * nz
        chord = 0.07 * (math.sin(2 * math.pi * 220 * t) + math.sin(2 * math.pi * 277.18 * t) + math.sin(2 * math.pi * 329.63 * t)
                        + 0.5 * math.sin(2 * math.pi * 440 * t + 0.3) + 0.3 * math.sin(2 * math.pi * 1318.5 * t))
        out.append(kick + snare + hat + chord)
    r = math.sqrt(sum(v * v for v in out) / len(out))
    scale = 10 ** (REF_RMS_DB / 20.0) / r
    _REFERENCE.extend(v * scale for v in out)
    return _REFERENCE


def post_gain(c, d, trim_db):
    k, b = drive_k(c, d), c["bias"]
    yb = clip(b)
    ref = reference()
    rin = math.sqrt(sum(v * v for v in ref) / len(ref))
    rout = math.sqrt(sum((clip(k * v + b) - yb) ** 2 for v in ref) / len(ref))
    g = rin / rout * 10 ** (trim_db / 20.0)
    peak = max(abs(clip(k * x + b) - yb) for x in (i / 512.0 - 1.0 for i in range(1025)))
    return min(g, HEADROOM / peak, 1.999)


def svf(fc, k):
    g = math.tan(math.pi * fc / FS)
    a1 = 1.0 / (1.0 + g * (g + k))
    a2 = g * a1
    a3 = g * a2
    return a1, a2, a3


def q(v, scale, most):
    r = int(round(v * scale))
    if not 0 <= r <= most:
        raise ValueError("table value out of range: %r" % v)
    return r


def main():
    out = []
    w = out.append
    w("// Generated by src/tools/dust_tables.py; do not edit by hand.")
    w("// DUST's five characters as integers (see that script for the meaning and the source of each number).")
    w("#ifndef DUST_TABLES_H")
    w("#define DUST_TABLES_H")
    w("")
    w("namespace du {")
    w("")
    w("enum { CHARACTERS = %d, STEPS = %d };" % (len(CHARACTERS), STEPS))
    w("")
    w("struct Character {")
    w("    const char* name;")
    w("    const char* rate_text;      // effective sample rate in kHz, for the page")
    w("    unsigned rate_hz;           // effective sample rate")
    w("    unsigned bits;              // word length, for the page")
    w("    unsigned nl;                // 1: non-linear 12-bit words (up to 3 extra bits when quiet)")
    w("    unsigned inc;               // sample clock step a frame, Q16 (rate / 44,100)")
    w("    unsigned rinc;              // 2^28 / inc, for the capture point between two frames")
    w("    unsigned shift;             // quantiser step = 2^shift on the Q28 scale (29 - bits)")
    w("    unsigned pre;               // input one-pole coefficient, Q15")
    w("    unsigned blend;             // reconstruction, Q15: 0 stairs, 32768 lines")
    w("    int bias;                   // clipper offset, Q28")
    w("    unsigned damping_milli;     // the output filter's damping k, in thousandths (its gain at the corner is 1/k)")
    w("};")
    w("")
    w("static const Character CHARACTER[CHARACTERS] = {")
    for c in CHARACTERS:
        inc = q(c["rate"] / FS, 65536, 65536)
        rinc = q(2.0 ** 28 / inc, 1, 1 << 20)
        pre = q(1.0 - math.exp(-2 * math.pi * c["pre"] / FS), 32768, 32767)
        w('    { "%s", "%.2f", %d, %d, %d, %d, %d, %d, %d, %d, %d, %d },' % (
            c["name"], c["rate"] / 1000.0, c["rate"], c["bits"], c["nl"], inc, rinc, 29 - c["bits"], pre,
            q(c["blend"], 32768, 32768), int(round(c["bias"] * (1 << 28))), int(round(c["k_svf"] * 1000))))
    w("};")
    w("")
    w("// The output filter for white 0..100: a1, a2 (Q15) and g (Q12) of a 2-pole state-variable low-pass (trapezoidal).")
    w("static const short SVF[CHARACTERS][STEPS][3] = {")
    for c in CHARACTERS:
        rows = []
        for v in range(STEPS):
            fc = c["lo"] * (c["hi"] / float(c["lo"])) ** (v / 100.0)
            a1, a2, a3 = svf(fc, c["k_svf"])
            g = math.tan(math.pi * fc / FS)
            rows.append("{%d,%d,%d}" % (q(a1, 32768, 32767), q(a2, 32768, 32767), q(g, 4096, 32767)))
        w("    { // %s" % c["name"])
        for i in range(0, STEPS, 8):
            w("        " + ",".join(rows[i:i + 8]) + ",")
        w("    },")
    w("};")
    w("")
    w("// The white knob's corner frequency in 100 Hz, for the page.")
    w("static const unsigned char CUTOFF_100HZ[CHARACTERS][STEPS] = {")
    for c in CHARACTERS:
        vals = [int(round(c["lo"] * (c["hi"] / float(c["lo"])) ** (v / 100.0) / 100.0)) for v in range(STEPS)]
        w("    { " + ",".join(str(x) for x in vals) + " },")
    w("};")
    w("")
    w("// Drive into the clipper (Q12) and the gain after it (Q14) for tan 0..100.")
    w("static const short DRIVE_K[CHARACTERS][STEPS] = {")
    for c in CHARACTERS:
        w("    { " + ",".join(str(q(drive_k(c, d), 4096, 16384)) for d in range(STEPS)) + " },")
    w("};")
    w("static const short POST_G[CHARACTERS][STEPS] = {")
    for c in CHARACTERS:
        trim = TRIMS[c["name"]]
        w("    { " + ",".join(str(q(post_gain(c, d, trim), 16384, 32767)) for d in range(STEPS)) + " },")
    w("};")
    w("")
    w("}  // namespace du")
    w("")
    w("#endif")
    print("\n".join(out))


if __name__ == "__main__":
    main()
