# Drum-synth preset renderer

`preset_render` renders drum-synth presets through the engine (`src/deluge/dsp/lxr`) on the host and measures each
hit: length, peak, clipping, DC, pitch, brightness and a spectral fingerprint. `scripts/dorcula/validate_presets.py`
feeds it the factory library and checks the results; see `docs/dorcula/DRUM_PRESETS.md`.

```sh
./build.sh                                   # builds preset_render here
python3 ../../scripts/dorcula/validate_presets.py --wav out
```

Input, one preset per line on stdin: `name<TAB>model<TAB>v0 ... v31` (model 0-3, values in `Patch::Id` order).
Output: one tab-separated line per preset and render condition. With a directory argument it also writes each
preset's default hit as a WAV file.
