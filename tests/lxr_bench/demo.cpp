// Renders the example kit's presets (demo_presets.h) through the drum-synth engine to WAV files: one hit each, and a
// short pattern. Raw engine output: no Deluge filter, FX or level, so it's the drum synth alone.
// Build: g++ -O2 -std=c++20 -I../../src -I../../src/deluge demo.cpp ../../src/deluge/dsp/lxr/lxr_{dsp,voice,tables}.cpp
#include "demo_presets.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace deluge::dsp::lxr;

static void writeWav(const std::string& path, const std::vector<float>& s) {
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
		return;
	auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
	auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
	fwrite("RIFF", 1, 4, f);
	w32(36 + s.size() * 2);
	fwrite("WAVEfmt ", 1, 8, f);
	w32(16);
	w16(1);
	w16(1);
	w32(44100);
	w32(88200);
	w16(2);
	w16(16);
	fwrite("data", 1, 4, f);
	w32(s.size() * 2);
	for (float x : s) {
		int16_t v = (int16_t)std::lround(std::fmax(-32767.f, std::fmin(32767.f, x)));
		fwrite(&v, 2, 1, f);
	}
	fclose(f);
}

static Patch toPatch(const DemoPreset& d) {
	Patch p;
	p.model = d.model;
	for (int i = 0; i < Patch::kNumParams; i++)
		p.values[i] = d.values[i];
	return p;
}

int main(int argc, char** argv) {
	const std::string dir = argc > 1 ? argv[1] : ".";
	const int n = sizeof kDemoPresets / sizeof kDemoPresets[0];
	for (int k = 0; k < n; k++) {
		const Patch p = toPatch(kDemoPresets[k]);
		Voice v;
		v.trigger(p, 127);
		std::vector<float> out;
		int16_t buf[kBlockSize];
		while (!v.finished() && out.size() < 44100 * 3) {
			v.render(buf, kBlockSize, p, Modulation{}, 1.f);
			out.insert(out.end(), buf, buf + kBlockSize);
		}
		std::string name = kDemoPresets[k].name;
		for (char& c : name)
			c = (c == ' ') ? '_' : c;
		char path[256];
		snprintf(path, sizeof path, "%s/%02d_%s.wav", dir.c_str(), k + 1, name.c_str());
		writeWav(path, out);
		printf("%-14s %6.0f ms\n", kDemoPresets[k].name, out.size() / 44.1);
	}

	// A 4-bar pattern at 132 BPM, 16 steps per bar. Mono per row like the LXR (a new hit restarts the row's voice);
	// the two hats share one voice, as the kit's choke rows do.
	const char* rows[] = {
	    "x...x...x...x.x.", // Iron Kick
	    "...............x", // Furnace Kick
	    "................", // Girder Tom
	    "....x.......x...", // Rust Snare
	    "............x...", // Shrapnel Clap
	    "x.x.x.x.x.x.x.x.", // Foundry Hat
	    "..o...o...o...o.", // Foundry Open (choked by the closed hat)
	    "x...............", // Sheet Metal
	    ".......x......x.", // Static Zap
	    "..x.....x..x....", // Bitgrinder
	    "........x.......", // Anvil
	    ".x..x..x...x..x.", // Piston Rim
	};
	const double stepSamples = 44100.0 * 60 / 132 / 4;
	const int steps = 64;
	std::vector<float> mix((size_t)(steps * stepSamples) + 44100, 0.f);
	std::vector<Voice> voices(n);
	std::vector<Patch> patches(n);
	std::vector<bool> active(n, false);
	for (int k = 0; k < n; k++)
		patches[k] = toPatch(kDemoPresets[k]);
	const float rowGain[] = {0.9f, 0.8f, 0.6f, 0.7f, 0.6f, 0.35f, 0.35f, 0.4f, 0.4f, 0.5f, 0.45f, 0.4f};
	int16_t buf[kBlockSize];
	for (size_t pos = 0; pos + kBlockSize < mix.size(); pos += kBlockSize) {
		const int step = (int)(pos / stepSamples);
		const int prevStep = pos ? (int)((pos - kBlockSize) / stepSamples) : -1;
		if (step != prevStep && step < steps) {
			for (int k = 0; k < n; k++) {
				const char c = rows[k][step % 16];
				if (c == '.')
					continue;
				voices[k].trigger(patches[k], (step % 4) ? 100 : 127);
				active[k] = true;
				if (k == 5)
					active[6] = false; // closed hat chokes the open one
			}
		}
		for (int k = 0; k < n; k++) {
			if (!active[k])
				continue;
			voices[k].render(buf, kBlockSize, patches[k], Modulation{}, 1.f);
			for (int i = 0; i < kBlockSize; i++)
				mix[pos + i] += buf[i] * rowGain[k];
			if (voices[k].finished())
				active[k] = false;
		}
	}
	float peak = 1;
	for (float x : mix)
		peak = std::fmax(peak, std::fabs(x));
	for (float& x : mix)
		x *= 30000.f / peak;
	writeWav(dir + "/00_industrial_pattern.wav", mix);
	printf("pattern: %d steps at 132 BPM\n", steps);
	return 0;
}
