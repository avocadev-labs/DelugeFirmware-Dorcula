# Drum-synth golden test

Checks the drum-synth engine (`src/deluge/dsp/lxr/`) against the original LXR-02 sound engine it was ported
from, sample by sample. The original C sources are compiled unmodified, driven through the LXR's own MIDI CC
handler (so the parameter mapping is checked as well as the DSP), and both are run on an emulated Cortex-A9, so
float-to-integer conversions behave as on real ARM hardware.

Needs: an `erica-synths/lxr-desktop-app` checkout, the Deluge toolchain (`./dbt configure`), and `qemu-arm`
(Debian/Ubuntu: `apt install qemu-user`).

```sh
LXR_SRC=~/src/lxr-desktop-app ./build.sh exact   && qemu-arm -cpu cortex-a9 golden_exact.elf
LXR_SRC=~/src/lxr-desktop-app ./build.sh deluge  && qemu-arm -cpu cortex-a9 golden_deluge.elf
qemu-arm -cpu cortex-a9 golden_exact.elf wav     # also writes wav/ref_*.wav and wav/port_*.wav
qemu-arm -cpu cortex-a9 golden_exact.elf dbg     # single-parameter cases, with the first differing sample
```

- `exact`: both sides strict IEEE with fused `fmaf`. The port must match **bit for bit**.
- `deluge`: the port built with the Deluge's release flags (`-O2 -ffast-math`, no FMA instruction on the
  Cortex-A9). Allowed to differ by up to 16 LSB (-66 dBFS); in practice at most 9 LSB, 60-111 dB SNR. The LXR's
  own build (`-ffast-math` with FMA on the Cortex-M7) departs from strict math in the same way.

Level, pan, LFOs, the mod matrix and the master FX are not compared: on the Deluge those are the Deluge's own.
`shim/` stands in for the STM32 HAL and `stubs.c` for the LXR's sequencer, menu and FX code, none of which the
voices use for sound.

Last run (2026-10-27): 39/39 bit-exact; 39/39 within tolerance with release flags (worst 59.6 dB, max 9 LSB).
