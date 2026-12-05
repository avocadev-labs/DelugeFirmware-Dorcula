/*
 * The drum-synth voice, ported from the LXR-02 firmware. See lxr_voice.h.
 *
 * Copyright (C) 2012-2026 Erica Synths
 * Copyright (C) 2026 Synthstrom Audible Limited (Deluge port)
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Derived from the LXR firmware's DrumVoice.c, Snare.c, CymbalVoice.c, HiHat.c, mixer.c, MidiParser.c and
 * Preset/initKit.c, licensed under the GNU General Public License version 3 with the additional terms in the LXR
 * repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md). Modified 2026 for the Deluge (see lxr_voice.h).
 */
#include "dsp/lxr/lxr_voice.h"
#include <algorithm>

namespace deluge::dsp::lxr {

// ---------------------------------------------------------------------------------------------------------------
// Patch

uint8_t Patch::maxValue(Id id) {
	switch (id) {
	case OSC_WAVE:
	case MOD_WAVE:
	case MOD2_WAVE:
		return kNumWaveforms - 1;
	case TRANS_WAVE:
		return kNumTransientModes - 1;
	case FILTER_TYPE:
		return kFilterOff - 1; // 0-7, stored minus one as on the LXR
	case MIX_MODE:
	case HAT_OPEN:
	case VELOCITY_TO_VOLUME:
		return 1;
	case REPEAT:
		return 32; // the LXR accepts up to 127; beyond a few dozen it's one long tone
	case MOD_A_TARGET:
	case MOD_B_TARGET:
		return kNumParams - 2; // a field + 1, never a target itself
	default:
		return 127;
	}
}

bool Patch::isUsed(Model model, Id id) {
	switch (id) {
	case MOD_WAVE:
	case MOD_COARSE:
	case FM_AMOUNT:
		return model != Model::SNARE;
	case MOD2_WAVE:
	case MOD2_COARSE:
	case FM2_AMOUNT:
		return model == Model::CYMBAL || model == Model::HIHAT;
	case MIX_MODE:
		return model == Model::DRUM;
	case PITCH_DECAY:
	case PITCH_SLOPE:
	case PITCH_AMOUNT:
		return model == Model::DRUM || model == Model::SNARE;
	case OPEN_DECAY:
	case HAT_OPEN:
		return model == Model::HIHAT;
	case NOISE_FREQ:
	case SNARE_MIX:
		return model == Model::SNARE;
	case PWM_AMOUNT:
		return true;
	case MOD_A_TARGET:
	case MOD_B_TARGET:
		return false;
	default:
		return true;
	}
}

bool Patch::isContinuous(Id id) {
	switch (id) {
	case OSC_WAVE:
	case OSC_COARSE:
	case MOD_WAVE:
	case MOD_COARSE:
	case MOD2_WAVE:
	case MOD2_COARSE:
	case MIX_MODE:
	case REPEAT:
	case HAT_OPEN:
	case TRANS_WAVE:
	case FILTER_TYPE:
	case VELOCITY_TO_VOLUME:
	case MOD_A_TARGET:
	case MOD_B_TARGET:
		return false;
	default:
		return true;
	}
}

const char* Patch::name(Id id) {
	static constexpr const char* kNames[kNumParams] = {
	    "oscWave",    "oscCoarse",  "oscFine",    "modWave",    "modCoarse",   "mod2Wave",    "mod2Coarse",
	    "fmAmount",   "fm2Amount",  "mixMode",    "pitchDecay", "pitchSlope",  "pitchAmount", "attack",
	    "decay",      "slope",      "repeat",     "openDecay",  "hatOpen",     "transWave",   "transVolume",
	    "transPitch", "filterType", "filterFreq", "filterReso", "filterDrive", "noiseFreq",   "snareMix",
	    "drive",      "decimation", "pwm",        "veloToVol",  "modATarget",  "modBTarget",
	};
	return kNames[id];
}

Patch Patch::init(Model model) {
	// Values from the LXR's init kit (Core/Src/Preset/initKit.c), decoded per voice: drum 1 for DRUM, then
	// snare, cymbal and hi-hat. Fields a voice doesn't have on the LXR get neutral values.
	Patch p;
	p.model = model;
	auto& v = p.values;
	v.fill(0);
	v[OSC_FINE] = 63;
	v[FILTER_FREQ] = 127;
	v[DRIVE] = 63;
	v[DECIMATION] = 127;
	v[TRANS_PITCH] = 0;
	v[MOD2_WAVE] = kNoise;
	switch (model) {
	case Model::DRUM:
		v[OSC_WAVE] = kSine;
		v[OSC_COARSE] = 31;
		v[MOD_WAVE] = kSine;
		v[MOD_COARSE] = 0;
		v[PITCH_DECAY] = 26;
		v[PITCH_SLOPE] = 22;
		v[PITCH_AMOUNT] = 44;
		v[DECAY] = 21;
		v[SLOPE] = 46;
		v[FILTER_TYPE] = 0; // LP
		break;
	case Model::SNARE:
		v[OSC_WAVE] = kTri;
		v[OSC_COARSE] = 45;
		v[OSC_FINE] = 64;
		v[PITCH_DECAY] = 14;
		v[PITCH_SLOPE] = 15;
		v[PITCH_AMOUNT] = 81;
		v[DECAY] = 10;
		v[SLOPE] = 10;
		v[NOISE_FREQ] = 127;
		v[SNARE_MIX] = 61;
		v[FILTER_TYPE] = 0; // LP
		break;
	case Model::CYMBAL:
		v[OSC_WAVE] = kNoise;
		v[OSC_COARSE] = 127;
		v[MOD_WAVE] = kSine;
		v[MOD2_WAVE] = kSine;
		v[DECAY] = 107;
		v[SLOPE] = 0;
		v[FILTER_TYPE] = 1; // HP
		v[FILTER_FREQ] = 68;
		break;
	case Model::HIHAT:
		v[OSC_WAVE] = kSine;
		v[OSC_COARSE] = 50;
		v[MOD_WAVE] = kSine;
		v[MOD_COARSE] = 56;
		v[MOD2_WAVE] = kSine;
		v[MOD2_COARSE] = 127;
		v[FM_AMOUNT] = 127;
		v[FM2_AMOUNT] = 127;
		v[DECAY] = 5;
		v[OPEN_DECAY] = 17;
		v[SLOPE] = 6;
		v[FILTER_TYPE] = 1; // HP
		v[FILTER_FREQ] = 104;
		break;
	default:
		break;
	}
	return p;
}

// ---------------------------------------------------------------------------------------------------------------
// Voice

namespace {

inline float modulated01(const Patch& p, Patch::Id id, float offset) {
	return std::clamp((p[id] + offset) / 127.f, 0.f, 1.f);
}
inline uint8_t modulated127(const Patch& p, Patch::Id id, float offset) {
	if (offset == 0) {
		return p[id];
	}
	return static_cast<uint8_t>(std::clamp(p[id] + offset + 0.5f, 0.f, 127.f));
}
inline uint8_t waveform(uint8_t v) {
	return v < kNumWaveforms ? v : kNumWaveforms - 1;
}

} // namespace

void Voice::apply(const Patch& p, const Modulation& m, float pitch) {
	using P = Patch;
	model_ = p.model;

	osc_.waveform = waveform(p[P::OSC_WAVE]);
	osc_.midiFreq = (p[P::OSC_COARSE] << 8) | modulated127(p, P::OSC_FINE, m[P::OSC_FINE]);
	osc_.recalcFreq();
	osc_.modNodeValue = pitch;

	modOsc_.waveform = waveform(p[P::MOD_WAVE]);
	modOsc_.midiFreq = (p[P::MOD_COARSE] << 8) | (modOsc_.midiFreq & 0xff);
	modOsc_.recalcFreq();
	modOsc_.modNodeValue = pitch;

	modOsc2_.waveform = waveform(p[P::MOD2_WAVE]);
	modOsc2_.midiFreq = (p[P::MOD2_COARSE] << 8) | (modOsc2_.midiFreq & 0xff);
	modOsc2_.recalcFreq();
	modOsc2_.modNodeValue = pitch;

	filterType_ = std::min<uint8_t>(p[P::FILTER_TYPE], kFilterOff - 1) + 1;
	filter_.setFilterValue(valueShaper(modulated01(p, P::FILTER_FREQ, m[P::FILTER_FREQ]), kFilterShaper));
	filter_.setReso(modulated01(p, P::FILTER_RESO, m[P::FILTER_RESO]));
	filter_.setDrive(modulated01(p, P::FILTER_DRIVE, m[P::FILTER_DRIVE]));

	shaper_.setShape(modulated01(p, P::DRIVE, m[P::DRIVE]));
	decimator_.setFromParam(modulated01(p, P::DECIMATION, m[P::DECIMATION]));

	ampEg_.setAttack(modulated127(p, P::ATTACK, m[P::ATTACK]));
	const uint8_t decay = modulated127(p, P::DECAY, m[P::DECAY]);
	if (model_ == Model::HIHAT) {
		// the LXR keeps both decays and picks one when the hat is triggered
		ampEg_.decay = p[P::HAT_OPEN] ? SlopeEg2::calcDecay(modulated127(p, P::OPEN_DECAY, m[P::OPEN_DECAY]))
		                              : SlopeEg2::calcDecay(decay);
	}
	else {
		ampEg_.setDecay(decay);
	}
	ampEg_.setSlope(modulated127(p, P::SLOPE, m[P::SLOPE]));
	ampEg_.repeat = std::min<uint8_t>(p[P::REPEAT], Patch::maxValue(P::REPEAT));

	pitchEg_.setDecay(modulated127(p, P::PITCH_DECAY, m[P::PITCH_DECAY]));
	pitchEg_.setSlope(modulated127(p, P::PITCH_SLOPE, m[P::PITCH_SLOPE]));
	{
		const float val = modulated01(p, P::PITCH_AMOUNT, m[P::PITCH_AMOUNT]);
		egPitchModAmount_ = val * val * 32; // calcPitchModAmount, continuous
	}

	fmAmount_ = modulated01(p, P::FM_AMOUNT, m[P::FM_AMOUNT]);
	fmAmount2_ = modulated01(p, P::FM2_AMOUNT, m[P::FM2_AMOUNT]);
	mixOscs_ = p[P::MIX_MODE] != 0;
	volumeMod_ = p[P::VELOCITY_TO_VOLUME] != 0;
	pwm_ = modulated01(p, P::PWM_AMOUNT, m[P::PWM_AMOUNT]);

	transient_.setWaveform(p[P::TRANS_WAVE]);
	transient_.volume = modulated01(p, P::TRANS_VOLUME, m[P::TRANS_VOLUME]);
	transient_.pitch = transientPitch(modulated127(p, P::TRANS_PITCH, m[P::TRANS_PITCH]));

	noiseOsc_.waveform = kTri; // as the LXR initialises it; only its frequency calculation is used
	noiseOsc_.freq = modulated01(p, P::NOISE_FREQ, m[P::NOISE_FREQ]) * 22000;
	mix_ = modulated01(p, P::SNARE_MIX, m[P::SNARE_MIX]);

	if (model_ == Model::CYMBAL || model_ == Model::HIHAT) {
		osc_.fmMod = 1; // the carrier's depth is set by the modulator gains
	}
}

void Voice::trigger(const Patch& patch, uint8_t velocity, const Modulation& mod) {
	int16_t tail[kBlockSize];
	const bool handOver = started_ && !finished();
	if (handOver) {
		renderHit(tail, kBlockSize, appliedPatch_, appliedMod_, appliedPitch_);
	}
	*this = Voice{};
	started_ = true;
	if (handOver) {
		std::copy(tail, tail + kBlockSize, tail_);
		tailPos_ = 0;
	}
	apply(patch, mod, 1.f);
	appliedPatch_ = patch;
	appliedMod_ = mod;
	appliedPitch_ = 1.f;

	float offset = 1;
	if (transient_.waveform == 1) { // offset mode: start the waveform part-way, for a softer or harder click
		offset -= transient_.volume;
	}

	switch (model_) {
	case Model::DRUM:
		osc_.resetPhase(offset, true);
		modOsc_.resetPhase(1, true);
		osc_.setBaseNote(kDefaultNote);
		modOsc_.setBaseNote(kDefaultNote);
		pitchEg_.trigger();
		filter_.reset();
		break;
	case Model::SNARE:
		osc_.resetPhase(offset, false);
		pitchEg_.trigger();
		osc_.setBaseNote(kDefaultNote);
		break;
	case Model::CYMBAL:
	case Model::HIHAT:
	default:
		osc_.resetPhase(offset, false);
		modOsc_.phase = 0;
		modOsc2_.phase = 0;
		osc_.setBaseNote(kDefaultNote);
		modOsc_.setBaseNote(kDefaultNote);
		modOsc2_.setBaseNote(kDefaultNote);
		break;
	}
	ampEg_.trigger();
	velo_ = velocity / 127.f;
	transient_.trigger();
	snapEg_.trigger();

	// The LXR's drive smoother runs continuously, so by the time a hit plays it has settled on the drive value.
	// A fresh voice starts it there too instead of sweeping up from zero.
	shaper_.smoother.b = shaper_.shape;
}

void Voice::calcAsync() {
	switch (model_) {
	case Model::DRUM: {
		const float egPitchVal = pitchEg_.calc();
		osc_.pitchMod = 1 + egPitchVal * egPitchModAmount_;
		if (transient_.waveform == 0) {
			osc_.pitchMod += snapEg_.calc(transient_.pitch) * transient_.volume;
		}
		// FM depth follows the pitch envelope: the main reason LXR kicks start bright and settle into a sine
		osc_.fmMod = fmAmount_ * egPitchVal;
		if ((ampEg_.attack == 1) && ((ampEg_.state == SlopeEg2::ATTACK) || (ampEg_.state == SlopeEg2::REPEAT))) {
			ampFilterInput_ = ampEg_.calc();
			lastGain_ = ampFilterInput_;
		}
		else {
			lastGain_ = ampFilterInput_;
			ampFilterInput_ = ampEg_.calc();
		}
		osc_.setFreq();
		modOsc_.setFreq();
		break;
	}
	case Model::SNARE: {
		const float egPitchVal = pitchEg_.calc();
		osc_.pitchMod = 1 + egPitchVal * egPitchModAmount_;
		egValueOscVol_ = ampEg_.calc();
		if (transient_.waveform == 0) {
			osc_.pitchMod += snapEg_.calc(transient_.pitch) * transient_.volume;
		}
		osc_.setFreq();
		noiseOsc_.setFreq();
		break;
	}
	default:
		egValueOscVol_ = ampEg_.calc();
		if (transient_.waveform == 0) {
			osc_.pitchMod = 1 + snapEg_.calc(transient_.pitch) * transient_.volume;
		}
		osc_.setFreq();
		modOsc_.setFreq();
		modOsc2_.setFreq();
		break;
	}
	if (ampEg_.finished()) {
		done_ = true; // this block still plays: the drum voice ramps its gain down across it
	}
}

void Voice::drumSync(int16_t* buf) {
	constexpr int32_t size = kBlockSize;
	int16_t modBuf[size];

	modOsc_.renderBlock(modBuf, size, fmAmount_, pwm_);
	if (mixOscs_) {
		osc_.renderBlock(buf, size, (1.f - fmAmount_), pwm_);
		addBuffersSaturating(buf, modBuf, size);
	}
	else {
		osc_.renderFmBlock(modBuf, buf, size, 1.0f, pwm_);
	}

	transient_.renderBlock(modBuf, size);
	addBuffersSaturating(buf, modBuf, size);

	filter_.renderBlock(filterType_, buf, size);

	// amp envelope, interpolated from the last block's value (bufferTool_addGainInterpolated takes floats)
	const float gain = static_cast<float>(ampFilterInput_);
	const float lastGain = static_cast<float>(lastGain_);
	for (int32_t i = 0; i < size; i++) {
		const double frac = i / (size - 1.f);
		const double currentGain = lastGain + frac * (gain - lastGain);
		buf[i] = toS16(buf[i] * currentGain);
	}

	if (volumeMod_) {
		for (int32_t i = 0; i < size; i++) {
			buf[i] = toS16(buf[i] * velo_);
		}
	}

	shaper_.renderBlockSmoothed(buf, size);
}

void Voice::snareSync(int16_t* buf) {
	constexpr int32_t size = kBlockSize;
	int16_t transBuf[size];
	int16_t oscBuf[size];

	noiseOsc_.renderNoiseBlock(buf, size, 0.9f);
	filter_.renderBlock(filterType_, buf, size);
	osc_.renderBlock(oscBuf, size, (1.f - mix_), pwm_);
	transient_.renderBlock(transBuf, size);

	const float combinedVolume = volumeMod_ ? velo_ * egValueOscVol_ : egValueOscVol_;
	for (int32_t j = 0; j < size; j++) {
		float tmp = fmaLxr(buf[j], mix_, oscBuf[j]);
		tmp += transBuf[j];
		buf[j] = toS16(combinedVolume * tmp);
	}
	shaper_.renderBlock(buf, size);
}

void Voice::metalSync(int16_t* buf, float carrierGain) {
	constexpr int32_t size = kBlockSize;
	int16_t mod[size];
	int16_t mod2[size];

	modOsc_.renderBlock(mod, size, fmAmount_, pwm_);
	modOsc2_.renderBlock(mod2, size, fmAmount2_, pwm_);
	addBuffersSaturating(mod, mod2, size);
	osc_.renderFmBlock(mod, buf, size, carrierGain, pwm_);

	filter_.renderBlock(filterType_, buf, size);

	transient_.renderBlock(mod, size);
	const float combinedVolume = volumeMod_ ? velo_ * egValueOscVol_ : egValueOscVol_;
	for (int32_t j = 0; j < size; j++) {
		buf[j] = toS16(qadd16(buf[j], mod[j]) * combinedVolume);
	}
	shaper_.renderBlock(buf, size);
}

void Voice::calcSyncBlock(int16_t* buf) {
	switch (model_) {
	case Model::DRUM:
		drumSync(buf);
		break;
	case Model::SNARE:
		snareSync(buf);
		break;
	case Model::HIHAT:
		metalSync(buf, 0.5f);
		break;
	default:
		metalSync(buf, 1.f);
		break;
	}
}

void Voice::nextBlock(int16_t* dst, const Patch& patch, const Modulation& mod, float pitch) {
	if (pitch != appliedPitch_ || !(mod == appliedMod_) || !(patch == appliedPatch_)) {
		apply(patch, mod, pitch);
		appliedPatch_ = patch;
		appliedMod_ = mod;
		appliedPitch_ = pitch;
	}
	filter_.recalcFreq();
	calcAsync();
	calcSyncBlock(dst);
	decimator_.renderBlock(dst, kBlockSize);
	removeDc(dst);
}

void Voice::removeDc(int16_t* block) {
	// one-pole low-pass of the block means, at 5 Hz: 1 - exp(-2 pi 5 Hz * 64 / 44.1 kHz)
	constexpr float kCoeff = 0.04456f;
	int32_t sum = 0;
	for (int32_t i = 0; i < kBlockSize; i++) {
		sum += block[i];
	}
	dc_ += kCoeff * (sum * (1.f / kBlockSize) - dc_);
	const int32_t offset = static_cast<int32_t>(std::lround(dc_));
	if (offset != 0) {
		for (int32_t i = 0; i < kBlockSize; i++) {
			block[i] = static_cast<int16_t>(ssat16(block[i] - offset));
		}
	}
}

void Voice::mixTail(int16_t* out, int32_t n) {
	for (int32_t i = 0; i < n && tailPos_ < kBlockSize; i++, tailPos_++) {
		const int32_t faded = tail_[tailPos_] * (kBlockSize - tailPos_) / kBlockSize;
		out[i] = static_cast<int16_t>(ssat16(out[i] + faded));
	}
}

void Voice::render(int16_t* out, int32_t n, const Patch& patch, const Modulation& mod, float pitch) {
	renderHit(out, n, patch, mod, pitch);
	if (tailPos_ < kBlockSize) {
		mixTail(out, n);
	}
}

void Voice::renderHit(int16_t* out, int32_t n, const Patch& patch, const Modulation& mod, float pitch) {
	while (n > 0) {
		if (blockPos_ >= kBlockSize) {
			if (done_) {
				std::memset(out, 0, n * sizeof(int16_t));
				n = 0;
				break;
			}
			if (n >= kBlockSize) {
				// a whole block wanted: render straight into the output
				nextBlock(out, patch, mod, pitch);
				out += kBlockSize;
				n -= kBlockSize;
				continue;
			}
			nextBlock(block_, patch, mod, pitch);
			blockPos_ = 0;
		}
		const int32_t chunk = std::min(n, kBlockSize - blockPos_);
		for (int32_t i = 0; i < chunk; i++) {
			out[i] = block_[blockPos_ + i];
		}
		blockPos_ += chunk;
		out += chunk;
		n -= chunk;
	}
}

} // namespace deluge::dsp::lxr
