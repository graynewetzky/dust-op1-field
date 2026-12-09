# Building and testing

Nothing here is needed to use DUST: install `dist/dust.pack` (INSTALLATION.md). To rebuild it and check that it is byte-identical:

1. Clone open-field at the commit this pack was built with, and fetch its toolchain (open-field's `docs/build.md`):
   ```bash
   git clone https://github.com/LaP0573/open-field.git
   git -C open-field checkout afed89716566089e00dffc61f24755373676d364
   git clone https://github.com/etcetc000/open-xy.git open-field/open-xy
   git -C open-field/open-xy checkout 9a6b1b8a7fb5d1b06f00ab2bf2955ffb48f3e765
   python3 open-field/open-xy/sdk.py toolchain fetch
   ```
2. From the root of this repository:
   ```bash
   OPEN_FIELD=/path/to/open-field sh scripts/build.sh     # builds with profiles/op1f-1.7.3-n2.json and compares with dist/dust.pack
   OPEN_FIELD=/path/to/open-field sh tests/run.sh         # host tests (c++, python3)
   ```
Expected: `dust.pack` 20,544 bytes, SHA-256 `c4036ee22668c7f8ad9f549bcb0e62f9914eba466a9b244d79d749a3e5c51d6f`; the tests end with `OK` (6 tests: 5.5 million checks of the core and 334 of the page with 0 failures, 17 mutants of 17 caught, and the fingerprint of the approved sound).

`src/dust_card.s` is generated from `src/recipe.json` and `src/dust_tables.h` by `python3 -I src/tools/dust_tables.py`. `scripts/make_icon.py` draws the catalog picture; `scripts/package.py` builds the release zip; `python3 src/tests/test_dust.py --previews <folder>` (with `OPEN_FIELD` set) draws the page; `src/tests/dust_render.cpp` renders synthetic material to WAV files.

The sound is approved as it is: `src/tests/dust_fingerprint.cpp` hashes the core's output, and the tests fail if it changes.

## How it works

### Signal chain

Each side (left and right) runs the same chain with its own state. Both sides share one sample clock, so their timing is identical. The chain works on a Q28 scale (full scale is 2^28, which leaves 18 dB of head room) in 64-frame blocks.

1. **Drive.** `u = x × k + bias`, held to ±1, then `y = 1.5u − 0.5u³ − y(bias)`. This cubic soft clipper has no corner and its peak output is exactly full scale. `k` sets the odd harmonics; the small `bias` adds even harmonics (warmth), and the stage after it removes the DC that the bias creates. Tan moves `k` exponentially between the character's two ends.
2. **Input low-pass.** Two one-pole low-passes at the character's corner act as the anti-aliasing filter. SP-12's corner is high, so most aliasing is kept.
3. **Sampling.** A Q16 phase accumulator ticks at the character's rate. At each tick, the input is read by linear interpolation at the exact point between the two frames where the tick fell, then quantised and held.
4. **Quantiser.** Rounds to the nearest step, so silence and very quiet input give exactly 0 and no DC. MPC60 uses a non-linear 12-bit word: 12 bits at the top, plus one extra bit below half scale, two below a quarter and three below an eighth (finer steps for quiet sound).
5. **Reconstruction.** Between ticks the held samples are joined by *stairs* (zero-order hold, which leaves images above the rate's Nyquist frequency), by *lines* (first-order hold), or by a mix of the two (`blend`).
6. **Output low-pass.** A 2-pole state-variable low-pass (trapezoidal). Its coefficients come from tables and are stable for every corner below Nyquist. White moves its corner within the character's range, so the knob cannot remove a character's basic band limit. The damping `k` sets the corner's gain to `1/k`.
7. **DC high-pass.** A one-pole high-pass at about 7 Hz with no multiply. Its pole product is rounded toward 0, so silence decays to exactly 0.
8. **Level.** The gain after the clipper (Q14) comes from a table for each character and drive value. It is matched to the loudness of a beat at −16 dBFS RMS and capped so that a full-scale input leaves the clipper at no more than −0.7 dBFS.
9. **Mix.** `out = in + 8 × mix × (wet − in/8)`. The difference is taken on the Q28 scale and its share is added to the input itself. At mix 0 the output is the input bit for bit. At every other mix the input's lowest 3 bits pass through. At mix 100 the output is the wet sound plus those 3 bits (about −170 dB).

**Smoothing.** Drive and level move every frame (a line across each block). Filter coefficients and the bias follow a one-pole across blocks (1/8 per block, about 12 ms). Mix and on/off fade at most 1/7 per block (10 ms). Rate and word length change at once on a character change, and neither change makes a step in the sound by itself.

**Switched off.** The effect has `tails` on, so the base keeps calling it. The wet sound fades out over 10 ms, then the core goes idle and leaves the sound untouched. When it is switched on again it starts from silence and fades in.

**Arithmetic on the unit.** Every product in the frame loops is a 16 × 16-bit multiply. A 28-bit signal is multiplied by a 16-bit coefficient as its high and low parts separately. The code uses no division, no 64-bit multiply and no floating point. One line of inline assembly forces the single-cycle multiply, because the compiler otherwise picks a slower 32-bit form for some products. Host builds use the same product in plain C++.

The chain runs in four short passes over a 64-sample scratch buffer, so that each pass fits in the unit's registers.

### The numbers

Values marked **documented** come from published specifications (sources below). Everything else is this pack's own sound-design choice.

| | SP-12 | S950 | MPC60 | ASR | BASEMENT |
| --- | --- | --- | --- | --- | --- |
| Inspired by | E-mu SP-1200 | Akai S950 | Akai MPC60 | Ensoniq ASR-10 | (original) |
| Rate | **26.04 kHz** (documented) | 22.05 kHz (choice; the S950 offers **7.5–48 kHz**) | **40 kHz** (documented) | **29.76 kHz** (one of its **two** documented rates; the other is 44.1 kHz) | 18 kHz |
| Word | **12-bit linear** (documented) | **12-bit** (documented) | **12-bit non-linear** (documented; the exact format is not, so this one is an approximation) | **16-bit** (documented) | 10-bit |
| Input LPF corner | 19 kHz (aliasing kept) | 8.5 kHz | 17 kHz | 13 kHz | 12 kHz |
| Reconstruction | stairs | lines | half and half | lines | mostly stairs (25 % lines) |
| Output filter (white 0 / 60 / 100) | 4.0 / 9.9 / 18 kHz, k 1.10 | 1.8 / 5.0 / 10 kHz, k 1.60 (soft) | 5.0 / 11.3 / 19.5 kHz, k 1.414 | 4.5 / 10.0 / 17 kHz, k 1.414 | 1.2 / 3.7 / 8 kHz, k 1.25 |
| Drive k (tan 0 / 100) | 0.40 / 3.0 | 0.35 / 1.8 | 0.38 / 2.4 | 0.35 / 1.3 | 0.55 / 4.0 |
| Bias (warmth) | 0.04 | 0.12 | 0.03 | 0.08 | 0.10 |

Sources for the documented values: [Wikipedia, E-mu SP-1200](https://en.wikipedia.org/wiki/E-mu_SP-1200) and [Rossum Electro-Music](https://www.rossum-electro.com/pages/education-sp-1200) (26.04 kHz, 12-bit); [MusicRadar, Akai S950 review](https://musicradar.com/news/akai-s950-review) and [Wikipedia, Akai S900](https://en.wikipedia.org/wiki/Akai_S900) (12-bit, up to 48 kHz); [Vintage Synth Explorer, MPC60](https://vintagesynth.com/akai/mpc60) and [Sound Programming, MPC60](https://soundprogramming.net/sequencers/akai/akai-mpc60/) (40 kHz, 12-bit non-linear storage; sources disagree on converter details); [Wikipedia, Ensoniq ASR-10](https://en.wikipedia.org/wiki/Ensoniq_ASR-10) and [Audiofanzine specifications](https://fr.audiofanzine.com/sampleur/ensoniq/asr-10/pedago/astuces/specifications-completes-2322) (16-bit, 29.76 or 44.1 kHz). The SP-1200's analog channel filters vary by channel. DUST models none of them; its SP-12 output filter is a design choice.

#### Measured differences (host, defaults unless stated)

From `tests/dust_host_test.cpp` and `tests/dust_render.cpp`. These are signal measurements on a computer, not listening results.

| Measure | SP-12 | S950 | MPC60 | ASR | BASEMENT |
| --- | --- | --- | --- | --- | --- |
| 8 kHz against 300 Hz | −2.6 dB | −18.1 dB | −3.8 dB | −6.2 dB | −22.9 dB |
| Alias of a 15 kHz tone | −10.9 dB | −20.0 dB | −44.6 dB | −28.7 dB | −9.8 dB |
| Everything else on a −50 dBFS 1 kHz sine | −22.6 dB | −27.3 dB | −30.5 dB | −37.3 dB | −19.5 dB |
| THD, 200 Hz at −6 dBFS | −35.6 dB | −33.5 dB | −38.0 dB | −37.6 dB | −27.8 dB |
| THD at −12 dBFS, drive 0 / 100 | −53 / −25 dB | −45 / −29 dB | −56 / −29 dB | −49 / −36 dB | −43 / −17 dB |
| Level on the complex mix | 0.0 dB | −0.5 dB | 0.0 dB | −0.4 dB | 0.0 dB |
| Spectral centroid, complex mix (dry 274 Hz) | 186 Hz | 143 Hz | 174 Hz | 163 Hz | 147 Hz |
| Energy above 10 kHz, complex mix (dry −22.6 dB) | −33.6 dB | −55.2 dB | −35.7 dB | −40.7 dB | −57.0 dB |

#### Sample-rate reduction compared

At 26.04 kHz, 12-bit, on a 100 Hz to 20 kHz sweep: aliases from the part of the sweep above 14 kHz, measured below 12.5 kHz:

| Method | Aliases | Energy above 10 kHz (sweep) |
| --- | --- | --- |
| Sample and hold only (stairs, no filters) | −5.5 dB | −11.3 dB |
| Band-limited (two one-poles at 11.5 kHz before the hold) | −11.7 dB | −14.4 dB |
| Band-limited, lines, and an 11 kHz output filter | −14.4 dB | −24.7 dB |

The cheap input filter removes about 6 dB of aliasing. Most of the difference between "crude" and "vintage" comes from the reconstruction side: lines plus an output filter remove the stair images that sample-and-hold leaves above the new Nyquist frequency. DUST uses both. Each character sets how much of each it keeps.

#### Dither

DUST does not dither. Undithered rounding gives exactly 0 on silence and leaves the grain of quiet, decaying sounds at 10 and 12 bits, which is part of the character. Dither would add constant hiss (about −70 dBFS at 12 bits) and noise on silence, which the brief rules out.

## Memory and cost

- **Working memory:** 512 bytes for each place that runs it. No audio buffers.
- **Pack file:** 20,544 bytes.
- **Declared cost:** 70,000 cycles a block. The interface allows 84,000.

**No cycle count of DUST has been measured yet.** The estimate counts the issue slots of the compiled loops, for each frame and side:

| Pass | Slots |
| --- | --- |
| Drive and input low-pass | 50 |
| Sampling and reconstruction | 79 at most (MPC60, a tick in the frame), 57 for the others |
| Output low-pass and DC | 55 |
| Level and mix | 43, or 29 at mix 100 % |

The worst case, MPC60 at a mix between 1 and 99 %, is about 227 slots, or about 30,000 a block with the work around the loops. What other packs cost says how many cycles that is: `ping`, `crush` and `dub` were estimated by a like count and then measured at peaks of 1.8, 1.7 and 1.5 cycles for each instruction (open-field, `docs/level-8.md` and `docs/level-6.md`). At 1.8, DUST's worst case is about 54,000 cycles. The declared 70,000 leaves about 30 % over that. Version 1 declared 50,000, which its own worst case could have passed.

An effect's declared cost takes nothing from another pack; it sets the point at which the base counts a block as over. The Help sheet's DIAGNOSTICS page shows the measured average and peak, and the log has them too.
