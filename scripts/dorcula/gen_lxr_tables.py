# Extracts the LXR DSP lookup tables verbatim into one C++ source for the Deluge port.
import re
import sys

root = sys.argv[1]
out = sys.argv[2]


def grab(path, name):
    with open(root + path, encoding="latin-1") as f:
        s = f.read()
    m = re.search(r"\b" + re.escape(name) + r"\s*\[[^=]*=\s*\{", s)
    assert m, name
    i = m.end()
    depth = 1
    j = i
    while depth:
        c = s[j]
        depth += (c == "{") - (c == "}")
        j += 1
    body = s[i : j - 1]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.DOTALL)
    body = re.sub(r"//[^\n]*", "", body)
    nums = re.findall(r"-?0x[0-9A-Fa-f]+|-?\d+\.\d*(?:[eE][-+]?\d+)?|-?\d+", body)
    return nums


D = "Core/Src/Soundengine/DSPAudio/"
sine = grab(D + "wavetable.c", "sine_table")
saw = grab(D + "wavetable.c", "sawTable")
rec = grab(D + "wavetable.c", "recTable")
tri = grab(D + "wavetable.c", "triTable")


def grab_rows(path, name):
    with open(root + path, encoding="latin-1") as f:
        s = f.read()
    m = re.search(r"\b" + re.escape(name) + r"\s*\[[^=]*=\s*\{", s)
    i = m.end()
    depth = 1
    j = i
    while depth:
        c = s[j]
        depth += (c == "{") - (c == "}")
        j += 1
    body = re.sub(r"/\*.*?\*/", "", s[i : j - 1], flags=re.DOTALL)
    body = re.sub(r"//[^\n]*", "", body)
    out = []
    for r in re.findall(r"\{([^{}]*)\}", body):
        v = re.findall(r"-?0x[0-9A-Fa-f]+|-?\d+", r)
        assert len(v) <= 2205
        out += v + ["0"] * (2205 - len(v))  # C zero-fills short rows
    assert len(re.findall(r"\{", body)) == 12
    return out


trans = grab_rows(D + "transientTables.c", "transientData")
notes = grab("Core/Inc/Soundengine/MIDI/MidiNoteNumbers.h", "MidiNoteFrequencies")
assert len(sine) == 4097, len(sine)
for t in (saw, rec, tri):
    assert len(t) == 11 * 1024, len(t)
assert len(trans) == 12 * 2205, len(trans)
assert len(notes) >= 128, len(notes)


def i8(v):
    v = int(v, 0)
    return v - 256 if v > 127 else v


def rows(vals, per=16):
    return ",\n".join(
        "    " + ", ".join(vals[k : k + per]) for k in range(0, len(vals), per)
    )


with open(out, "w") as f:
    f.write("""/*
 * Lookup tables for the drum-synth engine, extracted verbatim from the LXR-02 firmware
 * (Core/Src/Soundengine/DSPAudio/wavetable.c, transientTables.c and Core/Inc/Soundengine/MIDI/MidiNoteNumbers.h)
 * by scripts/dorcula/gen_lxr_tables.py. Do not edit by hand.
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Originally part of the LXR firmware, licensed under the GNU General Public License version 3 with the
 * additional terms in the LXR repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md). Modified 2026 for the
 * Deluge: tables only, reformatted, and the three oscillator tables stored contiguously.
 */
#include "dsp/lxr/lxr_tables.h"

// clang-format off

// The oscillator and transient tables (94 KB) live in SDRAM so they don't take internal RAM, which the Deluge
// uses as its fast heap. The sine table, read on every sample of most patches, stays internal.
#if defined(__arm__) && !defined(IN_UNIT_TESTS)
#define LXR_SDRAM_RODATA __attribute__((__section__(".sdram_rodata")))
#else
#define LXR_SDRAM_RODATA
#endif

namespace deluge::dsp::lxr {

""")
    f.write(
        "const int16_t kSineTable[kSineTableSize + 1] = {\n" + rows(sine) + "\n};\n\n"
    )
    f.write(
        "// saw, rect, tri: 11 band-limited tables each (one per octave), 1024 points, in that order. One guard\n"
        "// sample at the end, so reading index 1024 of the last row stays inside the array.\n"
    )
    f.write(
        "LXR_SDRAM_RODATA const int16_t kOscTables[kNumOscTables * kNumOctaveTables * kOscTableSize + 1] = {\n"
    )
    f.write(rows(saw) + ",\n" + rows(rec) + ",\n" + rows(tri) + ",\n    0\n};\n\n")
    f.write(
        "LXR_SDRAM_RODATA const int8_t kTransientData[kNumTransients][kTransientLength] = {\n"
    )
    for k in range(12):
        chunk = [str(i8(v)) for v in trans[k * 2205 : (k + 1) * 2205]]
        f.write("  {\n" + rows(chunk, 20) + "\n  },\n")
    f.write("};\n\n")
    f.write(
        "const float kMidiNoteFrequencies[128] = {\n"
        + rows([n + ("f" if "." in n else ".f") for n in notes[:128]], 6)
        + "\n};\n\n"
    )
    f.write("} // namespace deluge::dsp::lxr\n")
print("ok", len(sine), len(saw), len(trans), len(notes))
