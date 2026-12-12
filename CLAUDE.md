# DelugeFirmware-Dorcula

A fork of the Synthstrom Deluge community firmware (bare-metal C/C++ for the Renesas RZ/A1L, Cortex-A9).
Project Dorcula adds a **Drum synth** oscillator type whose DSP is ported from the Erica Synths LXR-02, plus
drum-kit workflow features; see `docs/dorcula/DRUM_SYNTH.md`.

## Commands

All tasks go through `./dbt`: it sets up the toolchain env, syncs submodules, then runs `python3 dbt.py`.
If missing, the ARM toolchain is downloaded into `toolchain/v<REQUIRED_VERSION>/` on first run.

| Task | Command |
|---|---|
| List all tasks | `./dbt` |
| Configure | `./dbt configure` |
| Build firmware | `./dbt build release` (also `debug`, `relwithdebinfo`, `all`); `make` = debug + release |
| Unit tests (host, CppUTest) | `./dbt test` (`-n` builds only); configures `build/tests` with Ninja Multi-Config |
| Format C/C++ | `./dbt format -g` (changed files), `./dbt format -c` (check only) |
| Python lint/format | ruff, via `.pre-commit-config.yaml` (`ruff-check --fix`, `ruff-format`) |
| Install on a Deluge | No install task: copy the built `deluge.bin` to the SD card, or `./dbt loadfw` over MIDI SysEx (key from SETTINGS > COMMUNITY FEATURES) |
| Drum-synth CPU bench | `tests/lxr_bench/run.sh` (needs toolchain + `qemu-arm`) |
| Drum-synth golden test | `tests/lxr_golden/build.sh` (needs an LXR source checkout, see its README) |
| Regenerate LXR tables | `python3 scripts/dorcula/gen_lxr_tables.py <LXR source root> <out .cpp>` |
| Regenerate example kit + headers | `python3 scripts/dorcula/make_drum_synth_kit.py` with 5 output paths (kit XML, 4 headers) |

Task sources live in `scripts/tasks/task-<name>.py`.

## Structure

- `src/deluge/`: the application (`gui/`, `model/`, `modulation/`, `playback/`, `processing/`, `storage/`, `dsp/`, ...).
- `src/deluge/dsp/lxr/`: the LXR-02 DSP port (GPL-3.0-only files, keep their headers).
- `src/deluge/processing/drum_synth/`: glue between the LXR engine and Deluge Sounds (macros, voice pool, patches).
- `src/deluge/gui/menu_item/drum_synth/`: drum-synth menus.
- `src/` also holds vendored/low-level code: `RZA1/`, `NE10/`, `fatfs/`, `gsl/`, `OSLikeStuff/`, `RTT/`.
- `tests/unit/`: host unit tests; new test files must be listed in `tests/unit/CMakeLists.txt`.
- `tests/32bit_unit_tests/`, `tests/spec/`, `tests/fuzz/`, `tests/integration/`: other test suites.
- `tests/lxr_bench/`, `tests/lxr_golden/`: drum-synth performance and bit-exactness checks against the LXR.
- `docs/dorcula/`: Dorcula feature docs (drum synth, presets, instant resume, integration release),
  LXR audit, licence. `docs/dev/`: upstream dev notes.
- `contrib/dorcula/`: generated example kits. `website/`: upstream community website.

## Conventions

- C++: clang-format (LLVM base, tabs for indentation, width 4, 120 columns).
- Naming: `camelCase` functions, `PascalCase` types, `kConstant` constants, `enum class`, namespaces like
  `deluge::drum_synth`; `gsl::owner<>` for owning raw pointers; `///` doc comments on headers explaining *why*.
- New files carry the GPL-3.0-or-later Synthstrom header; files ported from the LXR keep Erica Synths' copyright,
  `SPDX-License-Identifier: GPL-3.0-only`, and say what they were ported from (`docs/dorcula/NOTICE_LXR.md`).
- Do not use "Erica Synths", "LXR" or "LXR-02" in the UI; the engine is called **Drum synth** (licence term 7(e)).
- Existing sounds, kits and files must load and save exactly as before; the drum-synth patch hex attribute is
  append-only.
- Branches are `dorcula/<topic>`, merged into `dorcula/drum-synth` (the default branch) with `[skip ci]`.
  Commit subjects are plain sentences saying what changed for the user.
- Firmware is flashed to hardware only when the user approves; say plainly what was not tested on the device.
