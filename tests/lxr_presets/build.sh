#!/bin/bash
# Builds the host preset renderer (preset_render) next to this script.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
c++ -O2 -std=c++20 -I"$REPO/src" -I"$REPO/src/deluge" "$HERE/preset_render.cpp" \
	"$REPO"/src/deluge/dsp/lxr/lxr_{dsp,voice,tables}.cpp -o "$HERE/preset_render"
