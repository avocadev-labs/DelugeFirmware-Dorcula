# Drum-synth benchmark and demo

**`run.sh`** counts the Cortex-A9 instructions each drum-synth voice executes per 64-sample block, with the
firmware's release flags, using qemu's built-in tracing (`-d in_asm,exec,nochain`) and `count_insns.py`. Each voice
is run for 20 and for 120 blocks and the difference divided by 100, so setup isn't counted. One voice of the
Deluge's own DX7 engine is measured the same way for reference. `profile.py` splits a trace by function.

Needs the Deluge toolchain (`./dbt configure`) and `qemu-arm`.

qemu doesn't model timing, so instruction counts are the hard number and cycles an estimate (see
`docs/dorcula/DRUM_SYNTH.md`). On hardware, SETTINGS > Voice usage shows how many voices the Deluge sustains.

Last run (2026-10-27):

```
voice           insns/block   insns/sample
kick_fm               14457          225.9
kick_worst            19713          308.0
snare                 12754          199.3
cymbal                16385          256.0
hat                   16346          255.4
dx7_init               2649           41.4   (Deluge DX7 engine, for reference)
dx7_6op                5492           85.8   (Deluge DX7 engine, for reference)
```

**`demo.cpp`** renders the presets of the example kit (`demo_presets.h`, generated with the kit by
`scripts/dorcula/make_drum_synth_kit.py`) to WAV: one file per preset and a 4-bar pattern.

```sh
g++ -O2 -std=c++20 -I../../src -I../../src/deluge demo.cpp ../../src/deluge/dsp/lxr/lxr_{dsp,voice,tables}.cpp -o demo
./demo out_dir
```
