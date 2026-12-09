// DUST's audio fingerprint: a 64-bit FNV-1a hash of every output sample of the core over fixed integer material, for
// each character and for one run that moves every value. The owner approved the sound of the code that gave the values
// in test_dust.py (APPROVED); a change of any of them is a change of the sound. Integers only, so that every computer
// gives the same values.
#include <cstdio>
#include <vector>

#include "dust_dsp.h"
using namespace du;
typedef unsigned long long u64;

static u32 noise_state;
static int noise() { noise_state = noise_state * 1664525u + 1013904223u; return (int)noise_state; }

// Saw chords, decaying noise bursts, a full-scale square, full-scale noise and silence, different on the two sides.
static int material(u32 i, u32 side) {
    u32 part = (i >> 13) & 7u, at = i & 8191u;
    int saw = (int)(i * (side ? 21913099u : 21426000u)) >> 3, low = (int)(i * 5356500u) >> 2;
    int burst = (noise() >> 2) >> (at >> 9);
    switch (part) {
        case 0: return saw + low;
        case 1: return burst;
        case 2: return (saw >> 2) + burst;
        case 3: return (i / (side ? 97u : 110u)) & 1u ? 0x7fffffff : (int)0x80000000u;
        case 4: return saw >> 9;                             // quiet: the quantiser's grain
        case 5: return noise();
        case 6: return low + burst;
        default: return 0;
    }
}

struct Change { u32 block; int v[4]; u32 on; };
static u64 run(const Change* changes, u32 count, u32 blocks) {
    Core c;
    core_reset(&c);
    noise_state = 1u;
    u64 hash = 14695981039346656037ull;
    int values[4] = { 0, 0, 0, 0 };
    u32 on = 1, next = 0;
    for (u32 b = 0; b < blocks; ++b) {
        if (next < count && changes[next].block == b) {
            for (u32 k = 0; k < 4u; ++k) values[k] = changes[next].v[k];
            on = changes[next++].on;
        }
        int l[FRAMES], r[FRAMES];
        for (u32 i = 0; i < (u32)FRAMES; ++i) { l[i] = material(b * 64u + i, 0); r[i] = material(b * 64u + i, 1); }
        Block k = { l, r, FRAMES, values, on, b == 0 ? 1u : 0u };
        core_process(&c, &k);
        for (u32 i = 0; i < (u32)FRAMES; ++i) {
            u32 w[2] = { (u32)l[i], (u32)r[i] };
            for (u32 s = 0; s < 2u; ++s)
                for (u32 n = 0; n < 32u; n += 8u) hash = (hash ^ ((w[s] >> n) & 255u)) * 1099511628211ull;
        }
    }
    return hash;
}

int main() {
    for (int ch = 0; ch < CHARACTERS; ++ch) {
        const Change c[] = { { 0, { ch, DRIVE_START, FILTER_START, MIX_START }, 1 }, { 1024, { ch, 0, 100, 100 }, 1 },
                             { 2048, { ch, 100, 0, 100 }, 1 }, { 3072, { ch, 70, 45, 50 }, 1 }, { 4096, { ch, 70, 45, 0 }, 1 } };
        std::printf("%s %016llx\n", CHARACTER[ch].name, run(c, 5, 5120));
    }
    std::vector<Change> moves;
    u32 seed = 5;
    for (u32 b = 0; b < 8192u; b += 37u) {
        seed = seed * 1664525u + 1013904223u;
        Change c = { b, { (int)((seed >> 8) % 5u), (int)((seed >> 11) % 101u), (int)((seed >> 15) % 101u), (int)((seed >> 19) % 101u) },
                     (seed >> 28) ? 1u : 0u };
        moves.push_back(c);
    }
    std::printf("MOVING %016llx\n", run(&moves[0], (u32)moves.size(), 8192));
    return 0;
}
