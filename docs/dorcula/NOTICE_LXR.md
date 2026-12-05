# Code from the Erica Synths LXR-02 firmware

The drum-synth engine of this firmware contains code and data ported from the LXR-02 firmware:

- Source: https://github.com/erica-synths/lxr-desktop-app (snapshot used: `main`, October 2026)
- Copyright (C) 2012-2026 Erica Synths
- Licence: GNU General Public License version 3 only (GPL-3.0-only), with an additional permission and additional
  terms under GPL-3.0 section 7, as set out in that repository's `NOTICE.md`.

## Files

| File here | From (LXR repository) | Changes |
|---|---|---|
| `src/deluge/dsp/lxr/lxr_tables.h`, `lxr_tables.cpp` | `Core/Src/Soundengine/DSPAudio/wavetable.c`, `transientTables.c`, `Core/Inc/Soundengine/MIDI/MidiNoteNumbers.h` | Data unchanged; reformatted by `scripts/dorcula/gen_lxr_tables.py`, the three oscillator tables stored contiguously, placed in SDRAM |
| `src/deluge/dsp/lxr/lxr_dsp.h`, `lxr_dsp.cpp` | `Oscillator.c`, `Decay.c`, `SlopeEg2.c`, `snapEg.c`, `transientGenerator.c`, `ResonantFilter.c`, `distortion.c`, `1PoleLp.c`, `BufferTools.h`, `mixer.c` (decimator), `MidiParser.c` (detune, value shaping) | C structs and globals as C++ classes; no hardware dependencies; float-to-integer conversions written out with ARM semantics; arithmetic kept expression for expression |
| `src/deluge/dsp/lxr/lxr_voice.h`, `lxr_voice.cpp` | `DrumVoice.c`, `Snare.c`, `CymbalVoice.c`, `HiHat.c`, `mixer.c`, `MidiParser.c` (parameter mapping), `Preset/initKit.c` (init values) | One class for all four voice types, instanced per Deluge voice; configured from 0-127 values; rendered into any number of samples; output DC removal added; per-voice LFOs, mod matrix, mixer and FX left out |
| `tests/lxr_golden/` | none (it compiles the LXR sources from a separate checkout; nothing of the LXR is copied) | Test harness |

## Additional terms (from the LXR's NOTICE.md, GPL-3.0 section 7)

1. **Trademarks (7(e)).** No rights are granted in the names "Erica Synths", "LXR" and "LXR-02" or the associated
   logos. They may not be used in a way that suggests that this firmware comes from, is approved by or is
   affiliated with Erica Synths. Truthful statements such as "DSP ported from the Erica Synths LXR-02 firmware" are
   allowed. This firmware is not made, approved or supported by Erica Synths.
2. **Marking of modified versions (7(c)).** The code here is a modified version of the LXR's and is marked as such
   in each file and in the table above. It runs on the Synthstrom Deluge, not on LXR hardware, and is not presented
   as Erica Synths firmware.

These terms travel with the files above.

## Licence compatibility

The Deluge firmware is GPL-3.0-or-later; these files are GPL-3.0-only. Firmware built with them is distributed
under GPL-3.0. Corresponding source is this repository.

## Transient samples

`kTransientData` holds the LXR's 12 transients. In the LXR source they are labelled: `js_expClick`, `js_click2`,
`4102__patchen__atik-2-10-stereoatik`, `82279__kevoy__acoustic-kick`, `altemark_rs03 rimshot`, `neotone_drip2`,
`pj cohen pedal chic`, `Shiftr 808 clap`, `Mattel kick`, `md 16 17`, `md 16 36` and `md 16 81`. Several are
recordings from other sources. Erica Synths publishes the file under GPL-3.0; the samples' own provenance isn't
documented beyond those labels.
