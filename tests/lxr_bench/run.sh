#!/bin/bash
# Instruction-count benchmark of the drum-synth voices on a Cortex-A9, using qemu's built-in tracing.
# usage: ./run.sh   (needs the Deluge toolchain and qemu-arm)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; cd "$HERE"; REPO="$(cd ../.. && pwd)"
TC="$(ls -d $REPO/toolchain/*/linux-x86_64/arm-none-eabi-gcc/bin | head -1)"
FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -O2 -ffast-math -std=gnu++20 -I$REPO/src -I$REPO/src/deluge"
$TC/arm-none-eabi-g++ $FLAGS --specs=rdimon.specs bench_main.cpp $REPO/src/deluge/dsp/lxr/lxr_{dsp,voice,tables}.cpp -o bench.elf
count() { qemu-arm -cpu cortex-a9 -d in_asm,exec,nochain -D trace.log bench.elf $1 $2 >/dev/null; python3 -I count_insns.py trace.log; rm -f trace.log; }
REF="-include cstdint -std=gnu++23 -fno-rtti -I$REPO/build/_deps/argon-src/include -I$REPO/src/lib -I$REPO/build/src/deluge -isystem $REPO/build/_deps/etl-src/include -DIN_UNIT_TESTS=1"
D=$REPO/src/deluge/dsp/dx
$TC/arm-none-eabi-g++ $FLAGS $REF --specs=rdimon.specs bench_dx.cpp $D/{dx7note,EngineMkI,fm_core,fm_op_kernel,env,pitchenv,math_lut}.cpp $D/neon_fm_kernel.s -o bench_dx.elf
countdx() { qemu-arm -cpu cortex-a9 -d in_asm,exec,nochain -D trace.log bench_dx.elf $1 $2 >/dev/null; python3 -I count_insns.py trace.log; rm -f trace.log; }
printf "%-12s %14s %14s\n" voice "insns/block" "insns/sample"
for v in kick_fm kick_worst snare cymbal hat; do
  a=$(count $v 20); b=$(count $v 120)
  per=$(( (b - a) / 100 ))
  printf "%-12s %14d %14.1f\n" $v $per $(echo "$per / 64" | bc -l)
done
for v in dx7_init dx7_6op; do
  a=$(countdx $v 20); b=$(countdx $v 120)
  per=$(( (b - a) / 100 ))
  printf "%-12s %14d %14.1f   (Deluge DX7 engine, for reference)\n" $v $per $(echo "$per / 64" | bc -l)
done
