# DelugeFirmware-Dorcula

A fork of the Synthstrom Deluge community firmware: bare-metal C/C++ for the Renesas RZ/A1L (Cortex-A9), no OS.
Project Dorcula adds a **Drum synth** oscillator with DSP ported from the Erica Synths LXR-02, drum-machine kits,
multichannel USB audio and instant resume; start with `docs/dorcula/DRUM_SYNTH.md`.

## Commands

Everything goes through `./dbt`, which downloads the toolchain (about 1.4 GB) into `toolchain/` on first run and
installs a pre-commit git hook. **In a git worktree, prefix every call with `DBT_NO_SYNC=1`**, or it exits with
"`.git` directory not found".

| Task | Command |
|---|---|
| List tasks / task options | `./dbt` / `./dbt <task> -h` (sources: `scripts/tasks/task-<name>.py`) |
| Configure (once, before the first build) | `./dbt configure`; "could not load cache" means this was skipped |
| Build | `./dbt build release` (or `debug`, `relwithdebinfo`) → `build/Release/deluge.bin` |
| Test (host) | `./dbt test` (specs + unit tests; `-n` builds only) |
| Run on a Deluge over USB | `./dbt run release` (Deluge on the boot menu with DEV MODE: ON; loads into RAM) |
| Install | Copy `deluge.bin` to the SD card (no install task) |
| Send over MIDI | `./dbt loadfw release`; the firmware on the Deluge must be built after `./dbt configure -DENABLE_SYSEX_LOAD=YES` |
| Format staged files | `./dbt format -g`; `./dbt format -c` checks C/C++ but still fixes Python in place |
| Format C/C++ if the macOS toolchain's clang-format won't run | `./dbt exec "pre-commit run clang-format --files <files>"` (keep the quotes) |
| Check drum presets | `tests/lxr_presets/build.sh && python3 scripts/dorcula/validate_presets.py` |
| Drum-synth CPU bench | `tests/lxr_bench/run.sh` (Linux x86_64 toolchain and `qemu-arm` only) |
| Compare the port with the LXR | `LXR_SRC=<lxr-desktop-app checkout> tests/lxr_golden/build.sh`, then run it with `qemu-arm` |

## Structure

- `src/deluge/`: the application (`gui/`, `model/`, `modulation/`, `playback/`, `processing/`, `storage/`, `dsp/`, ...).
- `src/deluge/dsp/lxr/`: the LXR-02 DSP port. `src/deluge/processing/drum_synth/`: macros, presets and machines
  that connect it to Deluge Sounds. `src/deluge/gui/menu_item/drum_synth/`: its menus.
- `src/deluge/gui/l10n/`: UI strings; edit the `.json` files, never the generated `g_*.cpp`.
- `src/RZA1/`, `NE10/`, `fatfs/`, `gsl/`, `RTT/`, `OSLikeStuff/`: drivers, third-party code and the task scheduler.
- `tests/`: `unit/` (CppUTest; list new files in its `CMakeLists.txt`), `spec/`, `32bit_unit_tests/` (Linux only),
  `qemu/` (ARM), `fuzz/`, `integration/`, `lxr_*` (drum synth).
- `scripts/dorcula/`: generators for the LXR tables, example kit, factory presets and machine tables.
- `docs/dorcula/`: feature docs and the LXR licence notice. `website/`: upstream's community website.

## Conventions

- C++: `.clang-format` (tabs, 120 columns). `camelCase` functions, `PascalCase` types, `kConstant` constants.
  Header `///` comments explain why. Python: ruff.
- New files carry the GPL-3.0-or-later Synthstrom header. LXR-derived files keep the Erica Synths copyright and
  `SPDX-License-Identifier: GPL-3.0-only`, and are listed in `docs/dorcula/NOTICE_LXR.md`.
- The UI says "Drum synth", never "LXR" or "Erica Synths" (licence term 7(e)).
- Existing sounds, kits and songs must keep loading unchanged. Drum-synth patch values and machine ids are saved in
  files: only append, never reorder.
- `main` is the default branch and the base for PRs. Commit subjects are plain sentences, often prefixed with the area.
- Say plainly what was not tested on a real Deluge, as `docs/dorcula/` does.
