# Drum-synth presets (Project Dorcula)

104 factory presets for the drum-synth oscillator, in eight drum categories, compiled into the firmware
(`processing/drum_synth/factory_presets.h`). Every preset is a synthesis patch played by the engine in real time;
none is a recording. Some use the LXR's PCM click transients, as the LXR itself does.

## The library

| Category | Presets | Model |
|---|---:|---|
| Kick | 16 | Drum |
| Snare | 16 | Snare |
| Clap | 12 | Snare (repeat retriggers the envelope) |
| Closed hat | 12 | Hi-hat, closed |
| Open hat | 12 | Hi-hat, open |
| Tom | 12 | Drum |
| Rim / perc | 12 | Drum, snare, cymbal, hi-hat |
| Cymbal | 12 | Cymbal |

Every category covers the same styles: 808, 909, 1990s techno, industrial, electro, breakbeat, UK bass, dark disco,
metallic FM and glitch. The styles describe a character; no preset copies another machine's presets. Names, styles
and every value are in [`scripts/dorcula/drum_presets.py`](../../scripts/dorcula/drum_presets.py), and
[DRUM_PRESETS_MEASURED.md](DRUM_PRESETS_MEASURED.md) lists each preset's length, peak, pitch and brightness.

The example kit and the MOD7 + KIT drum machine take their sounds from the library, so they can't drift apart. Three
of the example kit's presets were turned down while building the library because they clipped hard (9 to 18 % of
the hit flat against the rails): Iron Kick (drive 105 → 70, filter drive 70 → 40), Furnace Kick (drive 120 → 80,
filter drive 100 → 60) and Bitgrinder (drive 120 → 96). The other nine are unchanged.

## Validation

| Check | How | Result |
|---|---|---|
| Every value in range, only the parameters the model uses, names unique and displayable, 104 in the right counts, every style present | `validate_presets.py` and unit tests | pass |
| Accidental duplicates: identical patches anywhere; within a category, summed parameter difference under 0.25 (about 32 steps of 0-127 in all) | `validate_presets.py` | none |
| Look-alike sounds: within a category, the rendered hits' spectra and envelopes compared | `validate_presets.py` | none |
| Rendered through the engine for every preset in 7 conditions: default, velocity 20, an octave down, an octave up, five macros at +127 and all six at -127 (automation or cables at their ends), an odd render size | `tests/lxr_presets/preset_render` | all end within 8 s, stay finite, render size changes nothing |
| Silence, clipping, DC | peak at least -21 dBFS; under 1 % of samples in flat runs at the rails; DC under 2 %; in the four musical conditions | pass |
| Sounds like its category | length, brightness and (kicks, toms) pitch within each category's range | pass |
| Loading and saving a preset don't change it; presets survive the file format; category lookup; user-preset naming and list | `tests/unit/drum_presets_tests.cpp` (15 tests) | pass, whole suite 315/315 |
| **On a Deluge** | | **not done yet**: nothing has been flashed |

Run it:

```sh
tests/lxr_presets/build.sh
python3 scripts/dorcula/validate_presets.py --wav OUT_DIR --report docs/dorcula/DRUM_PRESETS_MEASURED.md
```

After changing a preset, rerun `make_drum_synth_kit.py` (see its docstring) to regenerate
`processing/drum_synth/factory_presets.h`, the example kit, the demo header and the drum-machine rows.
