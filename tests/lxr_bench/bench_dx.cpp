// Reference point for the drum-synth benchmark: one voice of the Deluge's own DX7 engine (dsp/dx), measured the
// same way. Allocator hooks are plain malloc: allocation isn't part of what's measured.
#include "dsp/dx/dx7note.h"
#include "dsp/dx/engine.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "dsp/dx/env.h"
#include "dsp/dx/math_lut.h"
#include "dsp/dx/pitchenv.h"
#include <new>

// What dsp/dx/engine.cpp's init_engine() does, minus the Deluge memory allocator
DxEngine* dxEngine = nullptr;
uint32_t jcong = 380116160;
static DxEngine* setUpEngine() {
	void* mem = aligned_alloc(alignof(DxEngine), (sizeof(DxEngine) + alignof(DxEngine) - 1) & -alignof(DxEngine));
	dxEngine = new (mem) DxEngine();
	dx_init_lut_data();
	PitchEnv::init(44100);
	Env::init_sr(44100);
	return dxEngine;
}

volatile int32_t sink;

int main(int argc, char** argv) {
	const int blocks = argc > 2 ? atoi(argv[2]) : 100;
	setUpEngine();
	DxPatch* patch = new DxPatch;
	if (argc > 1 && !strcmp(argv[1], "dx7_6op")) {
		for (int op = 0; op < 6; op++) {
			patch->params[op * 21 + 16] = 99; // every operator at full output level
		}
	}
	DxVoice* v = new DxVoice;
	v->init(*patch, 60, 100);
	alignas(16) int32_t buf[64];
	DxVoiceCtrl ctrl{};
	const int logpitch = (int)(log2f(25480118.f) * (1 << 24)) - 278023814;
	int32_t acc = 0;
	for (int b = 0; b < blocks; b++) {
		memset(buf, 0, sizeof buf);
		v->compute(buf, 64, logpitch, patch, &ctrl);
		acc += buf[b & 63];
	}
	sink = acc;
	printf("%s %d blocks\n", argc > 1 ? argv[1] : "dx7", blocks);
	return 0;
}
