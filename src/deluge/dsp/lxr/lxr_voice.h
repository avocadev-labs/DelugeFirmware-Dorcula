/*
 * The drum-synth voice: the LXR-02's drum, snare, cymbal and hi-hat voices as one object that can be instanced
 * per Deluge voice.
 *
 * Copyright (C) 2012-2026 Erica Synths
 * Copyright (C) 2026 Synthstrom Audible Limited (Deluge port)
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Derived from the LXR firmware's DrumVoice.c, Snare.c, CymbalVoice.c, HiHat.c, mixer.c and the parameter
 * handling in MidiParser.c, licensed under the GNU General Public License version 3 with the additional terms in the
 * LXR repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md). Modified 2026 for the Deluge: the LXR has exactly one
 * instance of each voice in global variables, driven by MIDI CCs; here a voice is an object, configured from a
 * Patch of the same 0-127 values, and rendered into any number of samples. Per-voice LFOs, the mod matrix, the
 * mixer and the master FX are left to the Deluge.
 */
#pragma once
#include "dsp/lxr/lxr_dsp.h"
#include <array>
#include <cstdint>

namespace deluge::dsp::lxr {

/// Which LXR voice topology to run.
enum class Model : uint8_t {
	DRUM,   // LXR drum 1-3 (kick, toms): 2-op FM or mix, pitch EG also drives FM depth
	SNARE,  // tonal osc with pitch EG + pitched noise through the filter
	CYMBAL, // 3-op FM, two modulators (usually one is noise) into a carrier
	HIHAT,  // same as cymbal, with separate open and closed decays
	kNumModels
};

/// Every setting of a voice, as the 0-127 values the LXR stores. Field names follow the LXR parameters they come
/// from; not every model uses every field (see Patch::isUsed()).
struct Patch {
	enum Id : uint8_t {
		OSC_WAVE,           // OSC_WAVE_DRUMx / OSC_WAVE_SNARE / WAVE1_CYM / WAVE1_HH, 0-5
		OSC_COARSE,         // F_OSCx_COARSE: absolute note at the default note (60)
		OSC_FINE,           // F_OSCx_FINE, 64 = no detune
		MOD_WAVE,           // MOD_WAVE_DRUMx / WAVE2_CYM / WAVE2_HH
		MOD_COARSE,         // FMDTNx / CYM_MOD_OSC_F1 / MOD_OSC_F1
		MOD2_WAVE,          // WAVE3_CYM / WAVE3_HH
		MOD2_COARSE,        // CYM_MOD_OSC_F2 / MOD_OSC_F2
		FM_AMOUNT,          // FMAMNTx / CYM_MOD_OSC_GAIN1 / MOD_OSC_GAIN1
		FM2_AMOUNT,         // CYM_MOD_OSC_GAIN2 / MOD_OSC_GAIN2
		MIX_MODE,           // CC2_MIX_MOD_x: 0 = FM, 1 = mix the two oscillators
		PITCH_DECAY,        // PITCHDx (MOD_EGx)
		PITCH_SLOPE,        // PITCH_SLOPEx
		PITCH_AMOUNT,       // MODAMNTx
		ATTACK,             // VELOAx
		DECAY,              // VELODx / VELOD6 (closed hat)
		SLOPE,              // VOL_SLOPEx
		REPEAT,             // REPEATx: retrigger the first segment n times (claps, flams)
		OPEN_DECAY,         // VELOD6_OPEN
		HAT_OPEN,           // 0 = play the closed decay, 1 = the open one
		TRANS_WAVE,         // CC2_TRANSx_WAVE: 0 snap, 1 phase offset, 2-13 PCM transients
		TRANS_VOLUME,       // CC2_TRANSx_VOL
		TRANS_PITCH,        // CC2_TRANSx_FREQ
		FILTER_TYPE,        // CC2_FILTER_TYPE_x, 0-7 (+1 gives FilterType; 7 = off)
		FILTER_FREQ,        // FILTER_FREQ_DRUMx / ..._F
		FILTER_RESO,        // RESO_DRUMx / ..._RESO
		FILTER_DRIVE,       // CC2_FILTER_DRIVE_x
		NOISE_FREQ,         // SNARE_NOISE_F
		SNARE_MIX,          // SNARE_MIX: noise against tone
		DRIVE,              // OSCx_DIST / SNARE_ / CYMBAL_ / HAT_DISTORTION
		DECIMATION,         // VOICE_DECIMATIONx, 127 = full rate
		PWM_AMOUNT,         // CC2_PWM_x
		VELOCITY_TO_VOLUME, // CC2_VOLUME_MOD_ON_OFFx
		// Not LXR parameters and not read by the voice: the fields the Deluge's two modulation slots play (field + 1,
		// 0 = off), kept here so they're saved and copied with the rest of the patch
		MOD_A_TARGET,
		MOD_B_TARGET,
		kNumParams
	};

	Model model = Model::DRUM;
	std::array<uint8_t, kNumParams> values{};

	uint8_t operator[](Id id) const { return values[id]; }
	bool operator==(const Patch&) const = default;
	uint8_t& operator[](Id id) { return values[id]; }

	/// Largest value a parameter takes (the rest are 0-127)
	static uint8_t maxValue(Id id);
	/// Whether the parameter does anything for the model
	static bool isUsed(Model model, Id id);
	/// Whether the voice takes a Modulation offset for the parameter. The rest (waveforms, coarse tunings, filter type,
	/// transient, repeat count, switches) only change in steps, so they're never modulated.
	static bool isContinuous(Id id);
	/// Short name used when saving
	static const char* name(Id id);

	/// The LXR's own init-kit values for the model's voice (Core/Src/Preset/initKit.c)
	static Patch init(Model model);
};

/// Continuous offsets that the Deluge's patched params add to a Patch, per field, in units of the 0-127 scale. All 0
/// means "the patch as stored". Only Patch::isContinuous() fields are read; the result is clamped to 0-127.
struct Modulation {
	std::array<float, Patch::kNumParams> offset{};

	float operator[](Patch::Id id) const { return offset[id]; }
	float& operator[](Patch::Id id) { return offset[id]; }
	bool operator==(const Modulation&) const = default;
};

class Voice {
public:
	/// Start a hit. Resets the voice the way the LXR does on a trigger (envelope phases, oscillator phases,
	/// filter state) and applies the patch. If a hit is still sounding, its next block is faded out under the new
	/// hit's first block (kBlockSize samples, one control period) instead of being cut to zero in one sample: that
	/// cut was a second attack on top of the new hit's own, heard as a flam on adjacent steps.
	void trigger(const Patch& patch, uint8_t velocity, const Modulation& mod = {});

	/// Renders `n` samples, generating a 64-sample block whenever the previous one is used up. `pitch` is the
	/// factor the Deluge's tuning (transpose, pitch bend, played note) applies to every oscillator; 1 plays the
	/// patch's coarse/fine tune as on the LXR. Patch and modulation are re-applied each block, so knob moves and
	/// LFOs land at the LXR's own control rate.
	/// DC is removed from the output (a 5 Hz high-pass, at block rate), standing in for the LXR's AC-coupled analog
	/// outputs: some LXR settings (PWM especially) produce a large DC offset that the hardware never lets out.
	void render(int16_t* out, int32_t n, const Patch& patch, const Modulation& mod, float pitch);

	/// Whether the hit has ended (amp envelope finished, last block played)
	[[nodiscard]] bool finished() const { return done_ && blockPos_ >= kBlockSize && tailPos_ >= kBlockSize; }

	/// One block, for tests that compare with the LXR block by block
	void renderBlockForTest(int16_t* out, const Patch& patch, const Modulation& mod, float pitch) {
		apply(patch, mod, pitch);
		calcAsync();
		calcSyncBlock(out);
		decimator_.renderBlock(out, kBlockSize);
	}

private:
	void apply(const Patch& patch, const Modulation& mod, float pitch);
	void calcAsync();
	void calcSyncBlock(int16_t* buf);

	void drumSync(int16_t* buf);
	void snareSync(int16_t* buf);
	void metalSync(int16_t* buf, float carrierGain);

	Model model_ = Model::DRUM;
	Osc osc_;
	Osc modOsc_;
	Osc modOsc2_;  // cymbal and hat
	Osc noiseOsc_; // snare
	DecayEg pitchEg_;
	SlopeEg2 ampEg_;
	SnapEg snapEg_;
	Transient transient_;
	Svf filter_;
	Shaper shaper_;
	Decimator decimator_;

	float fmAmount_ = 0.5f;  // drum fmModAmount, cymbal/hat fmModAmount1
	float fmAmount2_ = 0.5f; // cymbal/hat fmModAmount2
	float egPitchModAmount_ = 0.5f;
	float mix_ = 0.f; // snare
	float pwm_ = 0.f;
	float velo_ = 1.f;
	bool volumeMod_ = true;
	bool mixOscs_ = false;
	uint8_t filterType_ = kFilterLp;
	double ampFilterInput_ = 0.; // drum amp gain, interpolated across the block
	double lastGain_ = 0.;
	float egValueOscVol_ = 0.f; // snare/cymbal/hat amp gain, constant across the block
	bool done_ = false;

	void removeDc(int16_t* block);
	float dc_ = 0.f; // running DC estimate

	alignas(4) int16_t block_[kBlockSize]{};
	int32_t blockPos_ = kBlockSize;

	// The previous hit's next block, faded out over the start of the new one (see trigger())
	int16_t tail_[kBlockSize]{};
	int32_t tailPos_ = kBlockSize;
	bool started_ = false; // triggered before, so a hit may still be sounding
	void renderHit(int16_t* out, int32_t n, const Patch& patch, const Modulation& mod, float pitch);
	void mixTail(int16_t* out, int32_t n);

	// What apply() last ran with: re-applying identical settings is skipped (it's about 17 instructions a sample)
	Patch appliedPatch_{};
	Modulation appliedMod_{};
	float appliedPitch_ = -1.f;

	void nextBlock(int16_t* dst, const Patch& patch, const Modulation& mod, float pitch);
};

} // namespace deluge::dsp::lxr
