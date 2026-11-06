# Drum-synth presets (Project Dorcula)

104 factory presets for the drum-synth oscillator, browsed per drum, plus user presets saved to the SD card. Every
preset is a synthesis patch played by the engine in real time; none is a recording. Some use the LXR's PCM click
transients, as the LXR itself does.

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

## Using presets

On a drum-synth row or synth (OSC1 = Drum synth), open the sound editor, **OSC1 > Type > Drum synth** (select), then
**Presets**:

| Item | Does |
|---|---|
| **Category** | Which drum to browse (`CAT`: KICK SNAR CLAP CHAT OHAT TOM PERC CYMB). It starts at the sound's own category: a factory preset's category, otherwise a guess from the model (and the pitch or repeat). |
| **Preset** | The category's factory presets, then its user presets. Turning to one loads it straight away; tap the row's pad to hear it. |
| **Save preset** | Saves the current patch, with the six macros where they are now, as a new user preset in the browsed category. The display shows its name. |

Loading a preset changes only the drum-synth patch and its six macros, and sets ENV1 back to a gate, like
**Model** and **Init drum voice** do. Everything else in the Sound stays: Deluge filters, FX, level, polyphony,
patch cables, the row's name. So a preset plays the same on a kit row, a drum-machine row and a synth track, in
mono, poly or choke polyphony, transposed or played from the keyboard. Automation recorded on a macro still plays
over the preset's value, as it does over a knob turn.

Kits, songs and synth presets save the drum-synth patch as before (`drumSynthModel` and `drumSynthPatch` on
`osc1`); presets add nothing to those files.

## User presets on the card

```
DRUMSYNTH/
  KICK/        KICK001.XML  KICK002.XML ...
  SNARE/       SNAR001.XML ...
  CLAP/  CLOSED HAT/  OPEN HAT/  TOM/  PERC/  CYMBAL/
```

Each file is one tag with the two attributes the oscillator saves everywhere else:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<drumSynthPreset
	firmwareVersion="c1.3.0-dev"
	drumSynthModel="drum"
	drumSynthPatch="001D3F0000040000000000001E1E28004A2800..." />
```

- **Nothing is overwritten.** Factory presets are compiled into the firmware, so no save can touch them. Saving a
  user preset takes the lowest free number (KICK001 to KICK999) and creates the file with overwriting disallowed,
  so an existing user preset is never replaced either. Replacing or deleting one is done on a computer, on purpose.
- **Renaming** a file on a computer renames the preset: the browser lists the `.XML` files in the folder, sorted,
  the first 64. Names longer than 24 characters are left out.
- A missing value (a file from an older version) takes the model's init value, as in kits.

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
| Firmware | `./dbt build release` | builds; the presets add about 9 KB of code and data in internal RAM (4 KB is the table) and 1.6 KB in SDRAM |
| **On a Deluge** | | **not done yet**: nothing has been flashed |

Run it:

```sh
tests/lxr_presets/build.sh
python3 scripts/dorcula/validate_presets.py --wav OUT_DIR --report docs/dorcula/DRUM_PRESETS_MEASURED.md
```

After changing a preset, rerun `make_drum_synth_kit.py` (see its docstring) to regenerate
`processing/drum_synth/factory_presets.h`, the example kit, the demo header and the drum-machine rows.

## On hardware (to do)

The host renders are the raw engine; on a Deluge the Sound's filters, level and the 25 % velocity cable come after.
To check when a build is flashed:

1. Open **Presets** on a drum-synth row; scroll a category and tap the pad on each preset. Listen for level jumps
   between presets of a category, harshness the meters can't judge, and pops when switching while a hit rings.
2. **Save preset** twice: two files, `KICK001` and `KICK002`; both appear in the list after the factory presets.
3. Save a kit with presets loaded, reload it, and check it sounds the same; same for a song and a synth preset.
4. A user preset with a renamed file, and a card without a `DRUMSYNTH` folder (the list shows factory presets only).
5. SETTINGS > Voice usage with a busy pattern of long presets (Gong, Crash 909, Sub Weight are the longest).
