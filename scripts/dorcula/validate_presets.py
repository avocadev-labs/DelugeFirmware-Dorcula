"""Validates the drum-synth factory presets (drum_presets.py): checks every value, renders every preset through the
engine (tests/lxr_presets/preset_render, build it with tests/lxr_presets/build.sh) and checks the audio.

Usage: validate_presets.py [--wav DIR] [--report FILE]
  --wav DIR      also write each preset's hit as a WAV file to DIR
  --report FILE  write a Markdown table of every preset's measurements

Exits with 1 if any check fails."""

import argparse
import itertools
import math
import os
import subprocess
import sys

import drum_presets as lib

HERE = os.path.dirname(os.path.abspath(__file__))
RENDERER = os.path.join(HERE, "..", "..", "tests", "lxr_presets", "preset_render")

NAME_MAX = 16  # fits the OLED's preset line; the 7-segment display scrolls
NAME_CHARS = set("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ")

# Patch::maxValue
MAX_VALUE = {
    "oscWave": 5,
    "modWave": 5,
    "mod2Wave": 5,
    "transWave": 13,
    "filterType": 7,
    "mixMode": 1,
    "hatOpen": 1,
}
MAX_VALUE.update({"veloToVol": 1, "repeat": 32})

# Patch::isUsed: params a model ignores
UNUSED = {
    "drum": {
        "mod2Wave",
        "mod2Coarse",
        "fm2Amount",
        "openDecay",
        "hatOpen",
        "noiseFreq",
        "snareMix",
    },
    "snare": {
        "modWave",
        "modCoarse",
        "fmAmount",
        "mod2Wave",
        "mod2Coarse",
        "fm2Amount",
        "mixMode",
        "openDecay",
    }
    | {"hatOpen"},
    "cymbal": {
        "mixMode",
        "pitchDecay",
        "pitchSlope",
        "pitchAmount",
        "openDecay",
        "hatOpen",
        "noiseFreq",
        "snareMix",
    },
    "hihat": {
        "mixMode",
        "pitchDecay",
        "pitchSlope",
        "pitchAmount",
        "noiseFreq",
        "snareMix",
    },
}

# Models a category may use
CATEGORY_MODELS = {
    "kick": {"drum"},
    "snare": {"snare"},
    "clap": {"snare"},
    "closedHat": {"hihat"},
    "openHat": {"hihat"},
    "tom": {"drum"},
    "perc": {"drum", "snare", "cymbal", "hihat"},
    "cymbal": {"cymbal"},
}

# What each category should sound like, default hit: length to -60 dB (ms), spectral centroid (Hz), pitch (Hz, for
# tuned drums; 0 = not checked)
SHAPE = {
    "kick": {"len": (150, 3000), "centroid": (0, 900), "f0": (25, 110)},
    "snare": {"len": (80, 1600), "centroid": (400, 9000), "f0": (0, 0)},
    "clap": {"len": (100, 1600), "centroid": (700, 9000), "f0": (0, 0)},
    "closedHat": {"len": (15, 300), "centroid": (3000, 20000), "f0": (0, 0)},
    "openHat": {"len": (250, 4000), "centroid": (3000, 20000), "f0": (0, 0)},
    "tom": {"len": (150, 3000), "centroid": (0, 2500), "f0": (35, 400)},
    "perc": {"len": (15, 2500), "centroid": (0, 20000), "f0": (0, 0)},
    "cymbal": {"len": (400, 8000), "centroid": (1200, 20000), "f0": (0, 0)},
}

PEAK_MIN = 3000  # -21 dBFS: quieter than this is a broken preset
CLIP_MAX = 0.01  # share of a hit's samples in flat-topped runs at the rails
DC_MAX = 0.02
PARAM_DISTANCE_MIN = (
    0.25  # summed normalised difference: about 32 steps of 0-127 in all
)
SOUND_DISTANCE_MIN = 3.0  # dB-ish distance of the audio fingerprints within a category


class Checker:
    def __init__(self):
        self.errors = []

    def check(self, ok, message):
        if not ok:
            self.errors.append(message)


def check_library(c):
    names = [p["name"] for p in lib.PRESETS]
    c.check(
        len(lib.PRESETS) == sum(lib.COUNTS.values()),
        f"{len(lib.PRESETS)} presets, expected 104",
    )
    for cat, n in lib.COUNTS.items():
        have = sum(p["category"] == cat for p in lib.PRESETS)
        c.check(have == n, f"category {cat}: {have} presets, expected {n}")
    for name in names:
        c.check(names.count(name) == 1, f"duplicate name {name}")
        c.check(0 < len(name) <= NAME_MAX, f"{name}: name longer than {NAME_MAX}")
        c.check(
            set(name) <= NAME_CHARS,
            f"{name}: name has characters a file name or display can't take",
        )
    for p in lib.PRESETS:
        name, model, cat = p["name"], p["model"], p["category"]
        c.check(model in lib.MODELS, f"{name}: unknown model {model}")
        c.check(cat in lib.CATEGORIES, f"{name}: unknown category {cat}")
        c.check(
            model in CATEGORY_MODELS.get(cat, ()),
            f"{name}: model {model} doesn't fit category {cat}",
        )
        c.check(p["style"] in lib.STYLES, f"{name}: unknown style {p['style']}")
        for key in p["changes"]:
            c.check(key in lib.IDS, f"{name}: unknown param {key}")
            c.check(
                key not in UNUSED.get(model, ()),
                f"{name}: {key} does nothing on a {model}",
            )
        for key, value in lib.values(model, p["changes"]).items():
            top = MAX_VALUE.get(key, 127)
            c.check(
                isinstance(value, int) and 0 <= value <= top,
                f"{name}: {key}={value} outside 0-{top}",
            )
        v = lib.values(model, p["changes"])
        if model == "hihat":
            c.check(
                v["hatOpen"] == (cat == "openHat") or cat == "perc",
                f"{name}: hatOpen doesn't match {cat}",
            )
    for style in lib.STYLES:
        c.check(
            any(p["style"] == style for p in lib.PRESETS), f"no preset in style {style}"
        )


def param_distance(a, b):
    """Summed difference over the params the model uses, each on its 0-1 range"""
    used = [k for k in lib.IDS if k not in UNUSED[a["model"]]]
    va, vb = lib.values(a["model"], a["changes"]), lib.values(b["model"], b["changes"])
    return sum(abs(va[k] - vb[k]) / MAX_VALUE.get(k, 127) for k in used)


def check_duplicates(c):
    for a, b in itertools.combinations(lib.PRESETS, 2):
        if a["model"] != b["model"]:
            continue
        if lib.value_list(a) == lib.value_list(b):
            c.check(False, f"{a['name']} and {b['name']} are identical")
            continue
        # Within a category; across them (a kick and a tom, a closed hat and its open pair) shared settings are
        # deliberate
        if a["category"] != b["category"]:
            continue
        d = param_distance(a, b)
        c.check(
            d >= PARAM_DISTANCE_MIN,
            f"{a['name']} and {b['name']} nearly identical (d={d:.2f})",
        )


def render(wav_dir):
    lines = []
    for p in lib.PRESETS:
        model = lib.MODELS.index(p["model"])
        lines.append(
            f"{p['name']}\t{model}\t" + " ".join(str(x) for x in lib.value_list(p))
        )
    args = [RENDERER] + ([wav_dir] if wav_dir else [])
    out = subprocess.run(
        args, input="\n".join(lines) + "\n", capture_output=True, text=True, check=True
    ).stdout
    rows = out.splitlines()
    header = rows[0].split("\t")
    results = {}
    for row in rows[1:]:
        f = dict(zip(header, row.split("\t")))
        results.setdefault(f["name"], {})[f["condition"]] = {
            k: (v if k in ("name", "condition") else float(v)) for k, v in f.items()
        }
    return results


def fingerprint(m):
    top = max(m[f"band{b}"] for b in range(12))
    bands = [max(m[f"band{b}"] - top, -60) for b in range(12)]
    env = [m[k] for k in ("env0", "env50", "env200", "env500")]
    return bands + env + [20 * math.log10(max(m["len60_ms"], 1))]


def check_audio(c, results):
    for p in lib.PRESETS:
        name, cat = p["name"], p["category"]
        conds = results.get(name)
        c.check(conds is not None, f"{name}: not rendered")
        if conds is None:
            continue
        for cond, m in conds.items():
            c.check(m["ended"] == 1, f"{name} [{cond}]: still sounding after 8 s")
            c.check(
                math.isfinite(m["rms_db"]) and m["peak"] <= 32768,
                f"{name} [{cond}]: unstable output",
            )
            # The macro extremes are deliberately unmusical (a 20 ms hit can't lose its DC): only stability counts
            if cond in ("default", "soft", "oct_down", "oct_up"):
                c.check(
                    abs(m["dc"]) <= DC_MAX, f"{name} [{cond}]: DC offset {m['dc']:.3f}"
                )
                c.check(
                    m["clipped"] <= CLIP_MAX * m["samples"],
                    f"{name} [{cond}]: clips ({m['clipped']:.0f} samples)",
                )
        d = conds["default"]
        c.check(d["peak"] >= PEAK_MIN, f"{name}: too quiet (peak {d['peak']:.0f})")
        c.check(conds["soft"]["peak"] > 0, f"{name}: silent at low velocity")
        # The hit's length rounds up to the render size, which moves level windows near its end a little; what it
        # plays doesn't change
        odd = conds["chunk_37"]
        same = (
            all(odd[k] == d[k] for k in ("peak", "centroid", "f0"))
            and abs(odd["len60_ms"] - d["len60_ms"]) <= 10
        )
        same = same and abs(odd["rms_db"] - d["rms_db"]) < 0.1
        c.check(same, f"{name}: output depends on the render size")
        shape = SHAPE[cat]
        lo, hi = shape["len"]
        c.check(
            lo <= d["len60_ms"] <= hi,
            f"{name}: length {d['len60_ms']:.0f} ms outside {lo}-{hi} for {cat}",
        )
        lo, hi = shape["centroid"]
        c.check(
            lo <= d["centroid"] <= hi,
            f"{name}: brightness {d['centroid']:.0f} Hz outside {lo}-{hi} for {cat}",
        )
        lo, hi = shape["f0"]
        if hi:
            c.check(
                lo <= d["f0"] <= hi,
                f"{name}: pitch {d['f0']:.0f} Hz outside {lo}-{hi} for {cat}",
            )
    for cat in lib.CATEGORIES:
        members = [
            p["name"]
            for p in lib.PRESETS
            if p["category"] == cat and p["name"] in results
        ]
        for a, b in itertools.combinations(members, 2):
            fa, fb = (
                fingerprint(results[a]["default"]),
                fingerprint(results[b]["default"]),
            )
            dist = math.sqrt(sum((x - y) ** 2 for x, y in zip(fa, fb)) / len(fa))
            c.check(
                dist >= SOUND_DISTANCE_MIN,
                f"{a} and {b} sound nearly the same (distance {dist:.1f})",
            )


def write_report(path, results):
    lines = [
        "# Drum-synth factory presets: measurements",
        "",
        "Generated by `scripts/dorcula/validate_presets.py --report`. Each preset's default hit (velocity 127, note 60,",
        "raw engine output). Length: until the level stays 60 dB under the peak. Pitch: the periodicity 100-200 ms in,",
        "shown only for tuned hits. Brightness: spectral centroid of the first 93 ms.",
        "",
        "| # | Preset | Category | Style | Model | Length | Peak | Pitch | Brightness |",
        "|---:|---|---|---|---|---:|---:|---:|---:|",
    ]
    for i, p in enumerate(lib.PRESETS, 1):
        d = results[p["name"]]["default"]
        peak = 20 * math.log10(max(d["peak"], 1) / 32768)
        pitch = f"{d['f0']:.0f} Hz" if d["clarity"] > 0.5 else "-"
        lines.append(
            f"| {i} | {p['name']} | {p['category']} | {p['style']} | {p['model']} | {d['len60_ms']:.0f} ms "
            f"| {peak:.1f} dB | {pitch} | {d['centroid']:.0f} Hz |"
        )
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--wav")
    parser.add_argument("--report")
    args = parser.parse_args()
    c = Checker()
    check_library(c)
    check_duplicates(c)
    if args.wav:
        os.makedirs(args.wav, exist_ok=True)
    results = render(args.wav)
    check_audio(c, results)
    if args.report:
        write_report(args.report, results)
    for e in c.errors:
        print("FAIL", e)
    print(f"{len(lib.PRESETS)} presets, {len(c.errors)} failures")
    return 1 if c.errors else 0


if __name__ == "__main__":
    sys.exit(main())
