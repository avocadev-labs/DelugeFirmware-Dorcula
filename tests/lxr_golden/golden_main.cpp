// Golden test: the drum-synth port against the original LXR-02 voice code, sample by sample, on emulated ARM.
#include "dsp/lxr/lxr_voice.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

extern "C" {
void ref_reset(void);
void ref_cc(int isCc2, int num, int val);
void ref_prepare(int voice, int repeat);
void ref_trigger(int voice, int vel, int hatOpen);
void ref_block(int voice, int16_t* out);
void ref_seed(uint32_t s);
int ref_map(int model, int id);
}

using namespace deluge::dsp::lxr;
static_assert(Patch::kNumParams == 32, "ref_map.c rows follow Patch::Id");

struct Case {
	const char* name;
	Model model;
	std::vector<std::pair<Patch::Id, uint8_t>> set;
	uint8_t velocity = 127;
	int blocks = 300;
};

static void writeWav(const char* path, const std::vector<int16_t>& s) {
	FILE* f = fopen(path, "wb");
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
	fwrite(s.data(), 2, s.size(), f);
	fclose(f);
}

#ifndef LXR_GOLDEN_EXACT
#define LXR_GOLDEN_EXACT 1
#endif

int main(int argc, char** argv) {
	constexpr bool exact = LXR_GOLDEN_EXACT;
	using P = Patch;
	std::vector<Case> cases = {
	    {"kick_init", Model::DRUM, {}},
	    {"kick_fm",
	     Model::DRUM,
	     {{P::MOD_COARSE, 72}, {P::FM_AMOUNT, 90}, {P::PITCH_AMOUNT, 100}, {P::PITCH_DECAY, 40}, {P::DECAY, 50}}},
	    {"kick_tri_lowtable",
	     Model::DRUM,
	     {{P::OSC_WAVE, kTri}, {P::OSC_COARSE, 24}, {P::MOD_WAVE, kSaw}, {P::MOD_COARSE, 60}, {P::FM_AMOUNT, 70}}},
	    {"drum_mix_mode",
	     Model::DRUM,
	     {{P::MIX_MODE, 1},
	      {P::OSC_WAVE, kRec},
	      {P::MOD_WAVE, kSaw},
	      {P::MOD_COARSE, 43},
	      {P::FM_AMOUNT, 64},
	      {P::DECAY, 60}}},
	    {"drum_pwm_noise_fm",
	     Model::DRUM,
	     {{P::OSC_WAVE, kPwm},
	      {P::PWM_AMOUNT, 80},
	      {P::MOD_WAVE, kNoise},
	      {P::MOD_COARSE, 100},
	      {P::FM_AMOUNT, 50},
	      {P::DECAY, 60}}},
	    {"drum_noise_reso_lp",
	     Model::DRUM,
	     {{P::OSC_WAVE, kNoise},
	      {P::OSC_COARSE, 90},
	      {P::FILTER_FREQ, 50},
	      {P::FILTER_RESO, 110},
	      {P::FILTER_DRIVE, 90},
	      {P::DECAY, 60}}},
	    {"drum_filter_hp",
	     Model::DRUM,
	     {{P::MOD_COARSE, 67},
	      {P::FM_AMOUNT, 80},
	      {P::FILTER_TYPE, 1},
	      {P::FILTER_FREQ, 64},
	      {P::FILTER_RESO, 100},
	      {P::DECAY, 60}}},
	    {"drum_filter_bp",
	     Model::DRUM,
	     {{P::MOD_COARSE, 67},
	      {P::FM_AMOUNT, 80},
	      {P::FILTER_TYPE, 2},
	      {P::FILTER_FREQ, 64},
	      {P::FILTER_RESO, 100},
	      {P::DECAY, 60}}},
	    {"drum_filter_ubp",
	     Model::DRUM,
	     {{P::MOD_COARSE, 67},
	      {P::FM_AMOUNT, 80},
	      {P::FILTER_TYPE, 3},
	      {P::FILTER_FREQ, 64},
	      {P::FILTER_RESO, 100},
	      {P::DECAY, 60}}},
	    {"drum_filter_notch",
	     Model::DRUM,
	     {{P::MOD_COARSE, 67},
	      {P::FM_AMOUNT, 80},
	      {P::FILTER_TYPE, 4},
	      {P::FILTER_FREQ, 64},
	      {P::FILTER_RESO, 100},
	      {P::DECAY, 60}}},
	    {"drum_filter_peak",
	     Model::DRUM,
	     {{P::MOD_COARSE, 67},
	      {P::FM_AMOUNT, 80},
	      {P::FILTER_TYPE, 5},
	      {P::FILTER_FREQ, 64},
	      {P::FILTER_RESO, 100},
	      {P::DECAY, 60}}},
	    {"kick_naive2pole",
	     Model::DRUM,
	     {{P::FILTER_TYPE, 6},
	      {P::FILTER_FREQ, 40},
	      {P::FILTER_RESO, 90},
	      {P::FILTER_DRIVE, 100},
	      {P::FM_AMOUNT, 60},
	      {P::MOD_COARSE, 55}}},
	    {"kick_snap", Model::DRUM, {{P::TRANS_WAVE, 0}, {P::TRANS_VOLUME, 100}, {P::TRANS_PITCH, 50}}},
	    {"kick_offset_click", Model::DRUM, {{P::TRANS_WAVE, 1}, {P::TRANS_VOLUME, 60}}},
	    {"kick_decimated_driven",
	     Model::DRUM,
	     {{P::DECIMATION, 30}, {P::DRIVE, 120}, {P::FM_AMOUNT, 70}, {P::MOD_COARSE, 80}}},
	    {"drum_velocity", Model::DRUM, {{P::VELOCITY_TO_VOLUME, 1}}, 70},
	    {"drum_slopes", Model::DRUM, {{P::SLOPE, 127}, {P::PITCH_SLOPE, 120}, {P::ATTACK, 10}}},
	    {"snare_init", Model::SNARE, {}},
	    {"snare_clap_repeat",
	     Model::SNARE,
	     {{P::FILTER_TYPE, 2},
	      {P::FILTER_FREQ, 90},
	      {P::FILTER_RESO, 60},
	      {P::SNARE_MIX, 110},
	      {P::REPEAT, 4},
	      {P::ATTACK, 25},
	      {P::DECAY, 40}}},
	    {"snare_saw_pcm",
	     Model::SNARE,
	     {{P::OSC_WAVE, kSaw}, {P::TRANS_WAVE, 6}, {P::TRANS_VOLUME, 100}, {P::TRANS_PITCH, 40}}},
	    {"snare_lofi_noise_hp",
	     Model::SNARE,
	     {{P::NOISE_FREQ, 30}, {P::FILTER_TYPE, 1}, {P::FILTER_FREQ, 70}, {P::DRIVE, 110}, {P::DECIMATION, 60}}},
	    {"cymbal_init", Model::CYMBAL, {}, 127, 600},
	    {"cymbal_metal_fm",
	     Model::CYMBAL,
	     {{P::OSC_WAVE, kSine},
	      {P::MOD_WAVE, kSine},
	      {P::MOD_COARSE, 85},
	      {P::MOD2_WAVE, kRec},
	      {P::MOD2_COARSE, 101},
	      {P::FM_AMOUNT, 110},
	      {P::FM2_AMOUNT, 90},
	      {P::FILTER_FREQ, 80},
	      {P::FILTER_RESO, 40},
	      {P::DECAY, 90}},
	     127,
	     600},
	    {"cymbal_repeat_pcm",
	     Model::CYMBAL,
	     {{P::REPEAT, 2},
	      {P::ATTACK, 30},
	      {P::TRANS_WAVE, 9},
	      {P::TRANS_VOLUME, 90},
	      {P::MOD2_WAVE, kNoise},
	      {P::FM2_AMOUNT, 100}}},
	    {"hat_closed", Model::HIHAT, {}},
	    {"hat_open", Model::HIHAT, {{P::HAT_OPEN, 1}}},
	    {"hat_noise_bp_pwm",
	     Model::HIHAT,
	     {{P::OSC_WAVE, kPwm},
	      {P::PWM_AMOUNT, 40},
	      {P::MOD2_WAVE, kNoise},
	      {P::FILTER_TYPE, 2},
	      {P::FILTER_FREQ, 110},
	      {P::FILTER_RESO, 70},
	      {P::HAT_OPEN, 1}}},
	};
	if (argc > 1 && !strcmp(argv[1], "dbg")) {
		cases = {
		    {"snare_bp", Model::SNARE, {{P::FILTER_TYPE, 2}}},
		    {"snare_freq90", Model::SNARE, {{P::FILTER_FREQ, 90}}},
		    {"snare_reso60", Model::SNARE, {{P::FILTER_RESO, 60}}},
		    {"snare_mix110", Model::SNARE, {{P::SNARE_MIX, 110}}},
		    {"snare_repeat4", Model::SNARE, {{P::REPEAT, 4}}},
		    {"snare_attack25", Model::SNARE, {{P::ATTACK, 25}}},
		    {"snare_decay40", Model::SNARE, {{P::DECAY, 40}}},
		    {"snare_saw", Model::SNARE, {{P::OSC_WAVE, kSaw}}},
		    {"snare_pcm6", Model::SNARE, {{P::TRANS_WAVE, 6}, {P::TRANS_VOLUME, 100}}},
		    {"snare_noise30", Model::SNARE, {{P::NOISE_FREQ, 30}}},
		    {"snare_drive110", Model::SNARE, {{P::DRIVE, 110}}},
		    {"snare_dec60", Model::SNARE, {{P::DECIMATION, 60}}},
		    {"cym_repeat2", Model::CYMBAL, {{P::REPEAT, 2}}},
		    {"cym_attack30", Model::CYMBAL, {{P::ATTACK, 30}}},
		    {"cym_pcm9", Model::CYMBAL, {{P::TRANS_WAVE, 9}, {P::TRANS_VOLUME, 90}}},
		    {"cym_mod2noise", Model::CYMBAL, {{P::MOD2_WAVE, kNoise}, {P::FM2_AMOUNT, 100}}},
		    {"drum_noise", Model::DRUM, {{P::OSC_WAVE, kNoise}, {P::OSC_COARSE, 90}, {P::DECAY, 60}}},
		    {"drum_noise_reso",
		     Model::DRUM,
		     {{P::OSC_WAVE, kNoise}, {P::OSC_COARSE, 90}, {P::FILTER_FREQ, 50}, {P::FILTER_RESO, 110}, {P::DECAY, 60}}},
		};
	}
	else
		for (uint8_t t = 2; t < kNumTransientModes; t++) {
			static char names[16][24];
			snprintf(names[t], sizeof names[t], "kick_pcm_transient_%02d", t);
			cases.push_back(
			    {names[t], Model::DRUM, {{P::TRANS_WAVE, t}, {P::TRANS_VOLUME, 110}, {P::TRANS_PITCH, 34}}});
		}

	const bool writeWavs = argc > 1 && strcmp(argv[1], "dbg");
	int failures = 0;
	double worstSnr = 1e9;
	printf("%-26s %8s %9s %7s %9s\n", "case", "samples", "identical", "maxdiff", "SNR dB");
	for (const Case& c : cases) {
		Patch p = Patch::init(c.model);
		for (auto [id, v] : c.set)
			p[id] = v;
		const int model = static_cast<int>(c.model);
		const int voice = model == 0 ? 0 : model + 2;

		ref_reset();
		ref_seed(12345);
		for (int id = 0; id < Patch::kNumParams; id++) {
			const int cc = ref_map(model, id);
			if (cc >= 0)
				ref_cc((cc & 0x1000) != 0, cc & 0xfff, p.values[id]);
		}
		ref_prepare(voice, c.model == Model::DRUM ? p[P::REPEAT] : 0);
		ref_trigger(voice, c.velocity, p[P::HAT_OPEN]);

		seedRandom(12345);
		Voice v;
		v.trigger(p, c.velocity);

		std::vector<int16_t> ref, port;
		int16_t a[kBlockSize], b[kBlockSize];
		for (int k = 0; k < c.blocks; k++) {
			ref_block(voice, a);
			v.renderBlockForTest(b, p, Modulation{}, 1.f);
			ref.insert(ref.end(), a, a + kBlockSize);
			port.insert(port.end(), b, b + kBlockSize);
		}
		size_t first = ref.size();
		for (size_t i = 0; i < ref.size(); i++)
			if (ref[i] != port[i]) {
				first = i;
				break;
			}
		if (first < ref.size() && exact)
			printf("   first diff at %zu (block %zu): ref %d port %d\n", first, first / 64, ref[first], port[first]);
		size_t same = 0;
		int maxDiff = 0;
		double sig = 0, err = 0;
		for (size_t i = 0; i < ref.size(); i++) {
			const int d = ref[i] - port[i];
			same += d == 0;
			if (std::abs(d) > maxDiff)
				maxDiff = std::abs(d);
			sig += double(ref[i]) * ref[i];
			err += double(d) * d;
		}
		const double snr = err == 0 ? INFINITY : 10 * std::log10(sig / err);
		if (snr < worstSnr)
			worstSnr = snr;
		// exact builds must match bit for bit; release builds (-ffast-math, no FMA) within 16 LSB (-66 dBFS)
		const bool ok = exact ? err == 0 : maxDiff <= 16;
		failures += !ok;
		printf("%-26s %8zu %8.2f%% %7d %9.1f %s\n", c.name, ref.size(), 100.0 * same / ref.size(), maxDiff, snr,
		       ok ? "" : "<-- FAIL");
		if (writeWavs) {
			char path[96];
			snprintf(path, sizeof path, "wav/ref_%s.wav", c.name);
			writeWav(path, ref);
			snprintf(path, sizeof path, "wav/port_%s.wav", c.name);
			writeWav(path, port);
		}
	}
	printf("\n%zu cases, %d failed (%s); worst SNR %.1f dB\n", cases.size(), failures,
	       exact ? "bit-exact required" : "max 16 LSB difference allowed", worstSnr);
	return failures != 0;
}
