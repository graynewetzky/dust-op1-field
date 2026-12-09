"""Host tests for DUST (src): the core compiled with the computer's C++ compiler, with AddressSanitizer and
UndefinedBehaviorSanitizer where it has them; mutants of the core that the tests must catch; and, where the Blackfin
compiler is present, a check of the unit's code for calls the pack cannot make and of its size.
Run from the repository root:

    python3 -I -m unittest discover -s src/tests

and, for pictures of the page and the Help sheet drawn by the base's own painting helpers:

    python3 -I src/tests/test_dust.py --previews <folder outside the repository>

These tests check arithmetic, state and measured signal properties on the computer only; they prove nothing about the
OP-1 Field or about how DUST sounds."""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.dirname(HERE)
ROOT = os.environ.get("OPEN_FIELD") or os.path.dirname(os.path.dirname(PACK))      # an open-field checkout
SOURCE = os.path.join(HERE, "dust_host_test.cpp")
COMPILER = next((shutil.which(name) for name in ("c++", "clang++", "g++") if shutil.which(name)), None)
WARNINGS = ["-std=c++11", "-Wall", "-Wextra", "-Werror"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
BFIN = os.path.join(ROOT, "open-xy", "local", "toolchain", "bin", "bfin-elf-g++")

# Each mutant: the exact text in dust_dsp.h (found once), its replacement, and what it breaks.
MUTANTS = [
    ("return (v + (1 << (s - 1))) & ~((1 << s) - 1);", "return v & ~((1 << s) - 1);",
     "the quantiser truncates (DC, small values not to 0)"),
    ("        s -= (u32)(m < (1u << 27)) + (u32)(m < (1u << 26)) + (u32)(m < (1u << 25));\n", "        s -= 0u * m;\n",
     "the non-linear word is linear"),
    ("int t = 16384 - (m16((int)(ph >> 1), rinc) >> 13);", "int t = 16384;",
     "the capture ignores where the tick fell (timing jitter)"),
    ("            hprev = hcur;\n", "", "the reconstruction forgets the last held sample"),
    ("int v2 = ic2 + mul12w(v1, a3);", "int v2 = ic2 + mul12w(v1, a3 - (a3 >> 2));", "the output filter's corner is wrong"),
    ("((~dy >> 31) & ((1 << DC_SHIFT) - 1))", "0", "the DC high-pass never settles to 0 on silence"),
    ("const int most = (int)ONE - 8192;", "const int most = (int)ONE * 2;", "the clipper's input is not held"),
    ("FADE_STEP = 2368,", "FADE_STEP = 16384,", "the wet amount jumps (no 10 ms fade)"),
    ("if (!b->on && e1 == 0u) { c->idle = 1; ++c->n_off; }", "if (0) { c->idle = 1; ++c->n_off; }",
     "switched off, the core never idles"),
    ("        c->e = 0;                                         // a new instance fades in from dry\n", "",
     "fresh keeps the old wet amount"),
    ("        clear_sides(c);                                   // nothing ran while idle: start the chain from silence\n",
     "", "switched on again, the chain resumes stale state"),
    ("side_run(&c->side[1], b->right,", "side_run(&c->side[0], b->right,", "the right side shares the left's state"),
    ("int out = (int)((u32)x + (u32)mul14(wh - (x >> 3), e) * 8u);",
     "int out = (int)((u32)(x & ~7) + (u32)mul14(wh - (x >> 3), e) * 8u);", "the dry side loses resolution"),
    ("r.dg = (gt - c->g) >> 6;", "r.dg = 0;", "the level jumps at block edges (kept only if nothing shows it)"),
    ("    smooth(&c->a1, a1t);\n", "    c->a1 = a1t;\n", "a filter coefficient jumps (kept only if nothing shows it)"),
    ("int out = (int)((u32)wh * 8u + ((u32)buf[i] & 7u));", "int out = (int)((u32)w * 8u + ((u32)buf[i] & 7u));",
     "the level is not held before the mix, at mix 100"),
    ("mul14(wh - (x >> 3), e)", "mul14(w - (x >> 3), e)", "the level is not held before the mix, below mix 100"),
]
# Mutants that guard a second line of defence: the core stays usable without them, so the tests may not see them.
# They are compiled and run, and reported, but a survivor is not a failure.
SECOND_LINE = {what for _, _, what in MUTANTS if "kept only if nothing shows it" in what}


# The sound the owner approved on 2026-12-09 (pack version 1, tag dust-v0.1-approved), as tests/dust_fingerprint.cpp
# says it. A test that fails here means that the sound changed: do not put new values in without the owner's word.
APPROVED = """SP-12 de9bb82d65df8456
S950 06e484cf56a1af6c
MPC60 eea177e539277d81
ASR 665b3a650dc9cb38
BASEMENT 12510616c895f8de
MOVING 8ba7f087e85a655f
"""


def build_page_test(out_dir):
    """The page test, linked with the base's painting helpers (their one shift of a negative number is not checked)."""
    flags = ["-std=c++11", "-Wall", "-Wextra", "-Werror", "-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    paint, binary = os.path.join(out_dir, "paint.o"), os.path.join(out_dir, "page_test")
    subprocess.run([COMPILER] + flags + ["-fno-sanitize=shift-base", "-DOP1F_HOST", "-I", HERE, "-include",
                    os.path.join(HERE, "host_paint_pre.h"), "-c", os.path.join(ROOT, "module", "build_r6b_paint.cpp"), "-o", paint],
                   check=True)
    subprocess.run([COMPILER] + flags + [os.path.join(HERE, "dust_page_test.cpp"), paint, "-o", binary], check=True)
    return binary


def png(ppm):
    """A PPM picture's bytes as a PNG's."""
    _magic, size, _most, pixels = ppm.split(b"\n", 3)
    wide, tall = (int(n) for n in size.split())
    rows = b"".join(b"\0" + pixels[y * wide * 3:(y + 1) * wide * 3] for y in range(tall))

    def chunk(kind, data):
        return len(data).to_bytes(4, "big") + kind + data + zlib.crc32(kind + data).to_bytes(4, "big")
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", wide.to_bytes(4, "big") + tall.to_bytes(4, "big") + b"\x08\x02\0\0\0") +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def previews(folder):
    """Draws every state of the page into `folder` as PNG pictures, twice the unit's size."""
    with tempfile.TemporaryDirectory() as work:
        subprocess.run([build_page_test(work), work], check=True)
        for name in sorted(n for n in os.listdir(work) if n.endswith(".ppm") and n != "extreme.ppm"):
            with open(os.path.join(work, name), "rb") as f, open(os.path.join(folder, name[:-4] + ".png"), "wb") as g:
                g.write(png(f.read()))


def compile_and_run(out_dir, include_dir, sanitize, optimise, strict=True):
    binary = os.path.join(out_dir, "dust_host_test")
    warnings = WARNINGS if strict else [w for w in WARNINGS if w != "-Werror"]   # a mutant may leave a name unused
    command = [COMPILER] + warnings + [optimise] + (SANITIZERS if sanitize else []) + ["-I", include_dir, SOURCE, "-o", binary]
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode != 0:
        return None, done.stderr[-3000:]
    run = subprocess.run([binary], capture_output=True, text=True, timeout=900)
    return run, run.stdout[-6000:] + run.stderr[-2000:]


@unittest.skipUnless(COMPILER, "needs a C++ compiler for the computer (c++, clang++ or g++)")
class TheCore(unittest.TestCase):
    def test_the_host_tests_pass(self):
        with tempfile.TemporaryDirectory() as out_dir:
            run, report = compile_and_run(out_dir, PACK, True, "-O1")
            sanitized = run is not None
            if run is None:                         # a compiler without the sanitizers still runs the checks
                run, report = compile_and_run(out_dir, PACK, False, "-O1")
            self.assertIsNotNone(run, report)
            self.assertEqual(run.returncode, 0, report)
            self.assertIn(" 0 failures", run.stdout, report)
            print("\n(sanitizers: %s)\n" % ("address, undefined" if sanitized else "not available") +
                  "\n".join(line for line in run.stdout.splitlines() if not line.startswith("FAIL")))

    def test_the_sound_is_the_approved_one(self):
        with tempfile.TemporaryDirectory() as work:
            binary = os.path.join(work, "fingerprint")
            subprocess.run([COMPILER] + WARNINGS + ["-O2", "-I", PACK, os.path.join(HERE, "dust_fingerprint.cpp"), "-o", binary], check=True)
            self.assertEqual(subprocess.run([binary], capture_output=True, text=True, check=True).stdout, APPROVED)

    def test_the_page_and_the_help_key(self):
        with tempfile.TemporaryDirectory() as work:
            run = subprocess.run([build_page_test(work)], capture_output=True, text=True, timeout=600)
            self.assertEqual(run.returncode, 0, run.stdout[-3000:] + run.stderr[-3000:])
            print("\npage: " + run.stdout.strip())

    def test_the_units_knob_words(self):
        """What is kept of a value is the knob word of `delay` (whole knob steps): the base never rewrites it when a sound
        or the master is loaded, so the value read from it comes back the same. Here: every value of DUST can be
        stood on, values only grow with the word, and a value written by number (a pick's defaults) stands at most
        one step under it. The mapping is the base's (value_of and word_of, module/build_r6d_effects.cpp)."""
        rows = [(1024, 11264), (3276, 32767), (0, 16384), (0, 32767)]       # delay's knob rows, as the base logs them

        def ratio(to, per):
            whole, rest = divmod(to, per)
            return whole, ((rest << 16) + per - 1) // per
        with open(os.path.join(PACK, "recipe.json")) as f:
            params = json.load(f)["card"]["asks"][0]["params"]
        self.assertEqual([(p["name"], p["low"], p["high"], p["start"]) for p in params],
                         [("character", 0, 4, 0), ("drive", 0, 100, 35), ("filter", 0, 100, 60), ("mix", 0, 100, 100)])
        picked = []
        for p, (low, high) in zip(params, rows):
            (q_in, f_in), (q_out, f_out) = ratio(p["high"], high - low), ratio(high - low, p["high"])

            def read(word):
                return min((word - low) * q_in + (((word - low) * f_in) >> 16), p["high"])

            def write(value):
                return min(low + value * q_out + ((value * f_out) >> 16), high)
            values = [read(word) for word in range(low, high + 1)]
            self.assertEqual(values, sorted(values), p["name"])
            self.assertEqual(set(values), set(range(p["high"] + 1)), p["name"])
            for value in range(p["high"] + 1):
                self.assertIn(value - read(write(value)), (0, 1), p["name"])
            picked.append(read(write(p["start"])))
        print("\na fresh pick stands at character %d, drive %d, filter %d, mix %d" % tuple(picked))

    def test_the_mutants_are_caught(self):
        survivors, second = [], []
        for old, new, what in MUTANTS:
            with tempfile.TemporaryDirectory() as work:
                for name in ("dust_dsp.h", "dust_tables.h"):
                    shutil.copy(os.path.join(PACK, name), work)
                path = os.path.join(work, "dust_dsp.h")
                with open(path) as f:
                    text = f.read()
                self.assertEqual(text.count(old), 1, "mutant text not found once: %r" % old)
                with open(path, "w") as f:
                    f.write(text.replace(old, new))
                run, report = compile_and_run(work, work, False, "-O2", strict=False)
                self.assertIsNotNone(run, "mutant did not compile (%s): %s" % (what, report))
                if run.returncode == 0:
                    (second if what in SECOND_LINE else survivors).append(what)
        self.assertEqual(survivors, [], "mutants not caught")
        print("\n%d mutants: %d caught; second-line guards not seen by the tests: %s" %
              (len(MUTANTS), len(MUTANTS) - len(second), second or "none"))


@unittest.skipUnless(os.path.exists(BFIN), "needs the Blackfin compiler (docs/build.md)")
class TheUnitsCode(unittest.TestCase):
    """The audio function as the unit's compiler makes it: no call but to the pack's own functions in the same file (no
    runtime helper such as a division or a copy, nothing of the base), those calling nothing, a stack frame well under
    the 1 KiB the audio thread allows, no 32-bit multiply in the frame loops, and no more instructions than recorded
    (a regression guard: grow it deliberately, with a reason)."""

    LIMIT = 1400
    FRAME_MOST = 512

    def test_the_audio_function(self):
        with tempfile.TemporaryDirectory() as work:
            out = os.path.join(work, "dust.s")
            command = [BFIN, "-mcpu=bf707", "-O2", "-std=gnu++11", "-ffreestanding", "-fno-exceptions", "-fno-rtti",
                       "-fno-threadsafe-statics", "-fno-use-cxa-atexit", "-fomit-frame-pointer", "-nostdinc++", "-Wall",
                       "-Werror", "-I", os.path.join(ROOT, "module"), "-S", "-o", out, os.path.join(PACK, "dust.cpp")]
            done = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(done.returncode, 0, done.stderr[-3000:])
            with open(out) as f:
                lines = f.read().split("\n")

            def body(name):
                start = lines.index(name + ":")
                end = next(i for i in range(start, len(lines)) if ".size" in lines[i] and name + "," in lines[i])
                return [l.strip() for l in lines[start + 1:end]]

            def code(b):
                return [l for l in b if l and not l.startswith(".") and not l.startswith("//") and not l.endswith(":")
                        and l != "nop;"]

            defined = {l[:-1] for l in lines if re.match(r"^[A-Za-z_][\w.$]*:$", l)}
            top = code(body("dust_process"))
            calls = [l.split()[-1].rstrip(";") for l in top if re.match(r"(?i)call", l)]
            self.assertEqual([c for c in calls if c not in defined], [], "the audio function calls out of the file")
            total = len(top)
            frames = [int(m.group(1)) for m in (re.match(r"LINK (\d+);", l) for l in top) if m]
            for callee in set(calls):
                inner = code(body(callee))
                total += len(inner)
                self.assertEqual([l for l in inner if re.match(r"(?i)call", l)], [], "%s calls out" % callee)
                frames += [int(m.group(1)) for m in (re.match(r"LINK (\d+);", l) for l in inner) if m]
                self.assertEqual([l for l in inner if "*=" in l], [], "%s has a 32-bit multiply" % callee)
            self.assertTrue(sum(frames) <= self.FRAME_MOST, "stack frames %s" % frames)
            self.assertLessEqual(total, self.LIMIT, "the audio code grew to %d instructions" % total)
            print("\ndust_process and callees: %d instructions, frames %s bytes, calls only %s" %
                  (total, frames, sorted(set(calls))))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--previews":
        previews(sys.argv[2])
    else:
        unittest.main()
