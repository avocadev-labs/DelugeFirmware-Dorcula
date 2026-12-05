#!/bin/bash
# Builds the drum-synth golden test for a semihosted Cortex-A9 (run it with qemu-arm, see README.md).
# usage: LXR_SRC=<path to lxr-desktop-app checkout> build.sh [exact|deluge]
#   exact:  strict IEEE and fused fmaf on both sides: the port must match the LXR bit for bit
#   deluge: the port built with the Deluge's release flags (-O2 -ffast-math, no FMA)
set -e
V=${1:-exact}
HERE="$(cd "$(dirname "$0")" && pwd)"; cd "$HERE"
REPO="$(cd "$HERE/../.." && pwd)"
LXR="${LXR_SRC:?set LXR_SRC to an erica-synths/lxr-desktop-app checkout}/Core"
TC="${ARM_TOOLCHAIN:-$REPO/toolchain/current/arm-none-eabi-gcc/bin}"
[ -x "$TC/arm-none-eabi-gcc" ] || TC="$(ls -d $REPO/toolchain/*/linux-x86_64/arm-none-eabi-gcc/bin | head -1)"
DSRC=$REPO/src/deluge
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
CREF="$ARCH -mfp16-format=ieee -O2 -ffp-contract=off -std=gnu11 -Ishim -I$LXR/Inc -w -DDWT_STM32_DELAY_H"
if [ $V = exact ]; then PFL="-O2 -ffp-contract=off -DLXR_EXACT_FMA=1 -DLXR_GOLDEN_EXACT=1"; else PFL="-O2 -ffast-math -DLXR_EXACT_FMA=0 -DLXR_GOLDEN_EXACT=0"; fi
CPORT="$ARCH -std=gnu++20 $PFL -DLXR_SAMPLE_RATE=44140.f -I$REPO/src -I$REPO/src/deluge"
mkdir -p obj_$V
for f in Soundengine/DSPAudio/{random,Oscillator,Decay,SlopeEg2,snapEg,transientGenerator,transientTables,ResonantFilter,distortion,1PoleLp,wavetable,DrumVoice,Snare,CymbalVoice,HiHat} Soundengine/MIDI/MidiParser; do
  $TC/arm-none-eabi-gcc $CREF -c $LXR/Src/$f.c -o obj_$V/ref_$(basename $f).o
done
for f in ref_side ref_map stubs; do $TC/arm-none-eabi-gcc $CREF -c $f.c -o obj_$V/$f.o; done
for f in lxr_dsp lxr_voice lxr_tables; do $TC/arm-none-eabi-g++ $CPORT -c $DSRC/dsp/lxr/$f.cpp -o obj_$V/$f.o; done
$TC/arm-none-eabi-g++ $CPORT -c golden_main.cpp -o obj_$V/golden_main.o
$TC/arm-none-eabi-g++ $ARCH --specs=rdimon.specs obj_$V/*.o -o golden_$V.elf -Wl,--gc-sections
echo "built $HERE/golden_$V.elf"
