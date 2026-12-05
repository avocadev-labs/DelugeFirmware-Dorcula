// Drum-synth CPU benchmark: renders each voice model for N blocks. Run it twice with different N under an
// instruction counter (count_insns.py) and the difference is the cost of N - N' blocks, without setup.
// Built with the Deluge's release flags for the Cortex-A9 (see run.sh).
#include "dsp/lxr/lxr_voice.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace deluge::dsp::lxr;

volatile int32_t sink; // keeps the renders from being optimised away

static Patch patchFor(const char* name) {
	if (!strcmp(name, "kick_fm")) {
		Patch p = Patch::init(Model::DRUM);
		p[Patch::FM_AMOUNT] = 90;
		p[Patch::MOD_COARSE] = 72;
		p[Patch::DECAY] = 127;
		p[Patch::DRIVE] = 110;
		return p;
	}
	if (!strcmp(name, "kick_worst")) { // every stage busy: kPwm carrier, noise FM, PCM click, reso filter, decimator
		Patch p = Patch::init(Model::DRUM);
		p[Patch::OSC_WAVE] = kPwm;
		p[Patch::PWM_AMOUNT] = 64;
		p[Patch::MOD_WAVE] = kSaw;
		p[Patch::FM_AMOUNT] = 90;
		p[Patch::TRANS_WAVE] = 5;
		p[Patch::TRANS_VOLUME] = 100;
		p[Patch::FILTER_TYPE] = 1;
		p[Patch::FILTER_RESO] = 100;
		p[Patch::DECIMATION] = 60;
		p[Patch::DECAY] = 127;
		return p;
	}
	if (!strcmp(name, "snare")) {
		Patch p = Patch::init(Model::SNARE);
		p[Patch::DECAY] = 127;
		p[Patch::FILTER_TYPE] = 2;
		p[Patch::FILTER_RESO] = 60;
		return p;
	}
	if (!strcmp(name, "cymbal")) {
		Patch p = Patch::init(Model::CYMBAL);
		p[Patch::OSC_WAVE] = kSine;
		p[Patch::MOD_WAVE] = kSine;
		p[Patch::MOD_COARSE] = 85;
		p[Patch::MOD2_WAVE] = kRec;
		p[Patch::MOD2_COARSE] = 101;
		p[Patch::FM_AMOUNT] = 110;
		p[Patch::FM2_AMOUNT] = 90;
		p[Patch::DECAY] = 127;
		return p;
	}
	Patch p = Patch::init(Model::HIHAT); // "hat"
	p[Patch::DECAY] = 127;
	p[Patch::HAT_OPEN] = 1;
	p[Patch::OPEN_DECAY] = 127;
	return p;
}

int main(int argc, char** argv) {
	const char* name = argc > 1 ? argv[1] : "kick_fm";
	const int blocks = argc > 2 ? atoi(argv[2]) : 100;
	const Patch p = patchFor(name);
	Voice v;
	v.trigger(p, 127);
	int16_t buf[kBlockSize];
	int32_t acc = 0;
	for (int b = 0; b < blocks; b++) {
		v.render(buf, kBlockSize, p, Modulation{}, 1.f);
		acc += buf[b & (kBlockSize - 1)];
	}
	sink = acc;
	printf("%s %d blocks finished=%d\n", name, blocks, (int)v.finished());
	return 0;
}
