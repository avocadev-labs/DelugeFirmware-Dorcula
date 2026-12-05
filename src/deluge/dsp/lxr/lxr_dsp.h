/*
 * Building blocks of the drum-synth engine: oscillators, envelopes, transient generator, filter, shaper and
 * decimator, ported from the LXR-02 firmware's Core/Src/Soundengine/DSPAudio.
 *
 * Copyright (C) 2012-2026 Erica Synths
 * Copyright (C) 2026 Synthstrom Audible Limited (Deluge port)
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Derived from the LXR firmware (Oscillator.c, Decay.c, SlopeEg2.c, snapEg.c, transientGenerator.c,
 * ResonantFilter.c, distortion.c, 1PoleLp.c, BufferTools.h, mixer.c), licensed under the GNU General Public
 * License version 3 with the additional terms in the LXR repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md).
 * Modified 2026 for the Deluge: C++ structs instead of C globals, no hardware dependencies, and the float-to-integer
 * conversions the original leaves to the Cortex-M7 written out explicitly (see toU32()). The arithmetic is kept
 * expression for expression so the sound matches; tests/unit/lxr_golden_tests.cpp checks it against the original C.
 *
 * Everything here works on blocks of int16 samples, as the LXR does. Control-rate work ("async" in the LXR) runs
 * once per kBlockSize samples, and every envelope time in the LXR is defined per block, so the block size is part
 * of the sound and must stay 64.
 */
#pragma once
#include "dsp/lxr/lxr_tables.h"
#include <cmath>
#include <cstdint>
#include <cstring>

// The LXR runs at 44.14 kHz (its I2S clock can't make 44.1 exactly); the Deluge at 44.1 kHz. Tests that compare
// against the original define this to 44140.
#ifndef LXR_SAMPLE_RATE
#define LXR_SAMPLE_RATE 44100.f
#endif

// 1: use fused multiply-add where the LXR source calls fmaf(). Exact on the host, but the Deluge's Cortex-A9 has no
// FMA instruction, so there fmaf() is a slow library call; the unfused form differs by at most one rounding.
#ifndef LXR_EXACT_FMA
#define LXR_EXACT_FMA 0
#endif

namespace deluge::dsp::lxr {

constexpr int32_t kBlockSize = 64; // OUTPUT_DMA_SIZE with USE_BIG_SAMPLE_BUFFER
constexpr float kSampleRate = LXR_SAMPLE_RATE;
constexpr uint8_t kDefaultNote = 60; // SEQ_DEFAULT_NOTE: the note at which the coarse tune values are absolute

// ---------------------------------------------------------------------------------------------------------------
// Numeric helpers

/// float -> uint32 the way ARM's VCVT does it, which is what the LXR (and the Deluge) execute for `(uint32_t)x`:
/// truncate toward zero and saturate, negative and NaN giving 0. In C++ the plain cast is undefined for those
/// values, and x86 returns something else entirely. This matters for the sound: the LXR computes FM offsets as
/// `(uint32_t)(modulator * depth)`, so negative modulator half-waves add no phase at all.
/// On ARM this is the VCVT instruction itself (written as asm, so no optimiser can treat it as undefined); elsewhere
/// it's spelt out.
#if defined(__arm__) && defined(__ARM_FP)
inline uint32_t toU32(float x) {
	float r;
	asm("vcvt.u32.f32 %0, %1" : "=t"(r) : "t"(x));
	uint32_t u;
	std::memcpy(&u, &r, sizeof u);
	return u;
}
inline uint32_t toU32(double x) {
	float r;
	asm("vcvt.u32.f64 %0, %P1" : "=t"(r) : "w"(x));
	uint32_t u;
	std::memcpy(&u, &r, sizeof u);
	return u;
}
/// float -> int32 the way VCVT does it (saturating, NaN -> 0)
inline int32_t toS32(float x) {
	float r;
	asm("vcvt.s32.f32 %0, %1" : "=t"(r) : "t"(x));
	int32_t i;
	std::memcpy(&i, &r, sizeof i);
	return i;
}
inline int32_t toS32(double x) {
	float r;
	asm("vcvt.s32.f64 %0, %P1" : "=t"(r) : "w"(x));
	int32_t i;
	std::memcpy(&i, &r, sizeof i);
	return i;
}
#else
inline uint32_t toU32(float x) {
	if (!(x > 0.f)) {
		return 0;
	}
	if (x >= 4294967296.f) {
		return 0xFFFFFFFFu;
	}
	return static_cast<uint32_t>(x);
}
inline uint32_t toU32(double x) {
	if (!(x > 0.0)) {
		return 0;
	}
	if (x >= 4294967296.0) {
		return 0xFFFFFFFFu;
	}
	return static_cast<uint32_t>(x);
}
inline int32_t toS32(float x) {
	if (!(x == x)) {
		return 0;
	}
	if (x >= 2147483648.f) {
		return INT32_MAX;
	}
	if (x <= -2147483648.f) {
		return INT32_MIN;
	}
	return static_cast<int32_t>(x);
}
inline int32_t toS32(double x) {
	if (!(x == x)) {
		return 0;
	}
	if (x >= 2147483648.0) {
		return INT32_MAX;
	}
	if (x <= -2147483648.0) {
		return INT32_MIN;
	}
	return static_cast<int32_t>(x);
}
#endif
/// float -> int16 as the LXR's compiler emits it: VCVT to int32, then store the low half-word.
inline int16_t toS16(float x) {
	return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(toS32(x))));
}
inline int16_t toS16(double x) {
	return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(toS32(x))));
}
/// __SSAT(x, 16)
inline int32_t ssat16(int32_t x) {
	return x > 32767 ? 32767 : (x < -32768 ? -32768 : x);
}
/// One lane of __QADD16
inline int16_t qadd16(int16_t a, int16_t b) {
	return static_cast<int16_t>(ssat16(static_cast<int32_t>(a) + b));
}
/// One lane of __QSUB16
inline int16_t qsub16(int16_t a, int16_t b) {
	return static_cast<int16_t>(ssat16(static_cast<int32_t>(a) - b));
}
inline void addBuffersSaturating(int16_t* a, const int16_t* b, int32_t n) {
	for (int32_t i = 0; i < n; i++) {
		a[i] = qadd16(a[i], b[i]);
	}
}
inline float fmaLxr(float a, float b, float c) {
#if LXR_EXACT_FMA
	return std::fmaf(a, b, c);
#else
	return a * b + c;
#endif
}
/// NaN test that survives -ffast-math (which lets the compiler assume x == x)
inline bool isNan(float x) {
	uint32_t bits;
	std::memcpy(&bits, &x, sizeof bits);
	return (bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0;
}

/// The LXR's hardware RNG, replaced by a xorshift generator. One shared stream, as on the LXR.
uint32_t nextRandom();
void seedRandom(uint32_t seed);

// ---------------------------------------------------------------------------------------------------------------
// Oscillator (Oscillator.c)

enum Waveform : uint8_t { kSine, kTri, kSaw, kRec, kNoise, kPwm, kNumWaveforms };

struct Osc {
	int16_t output = 0;
	uint32_t phaseInc = 0;
	uint32_t phase = 0;
	float freq = 440.f;
	uint8_t waveform = kSine;
	uint8_t tableOffset = 0;
	float pitchMod = 1.f;               // pitch envelope factor
	float fmMod = 0.f;                  // FM depth
	float modNodeValue = 1.f;           // external pitch factor (the LXR's modulation node; here, the Deluge's pitch)
	uint16_t midiFreq = (70 << 8) | 64; // coarse note << 8 | fine
	uint8_t baseNote = kDefaultNote;

	void setFreq(); // osc_setFreq
	void setBaseNote(uint8_t note);
	void recalcFreq();
	void setCoarse(uint8_t coarse) {
		midiFreq = (midiFreq & 0x00ff) | (coarse << 8);
		recalcFreq();
	}
	void setFine(uint8_t fine) {
		midiFreq = (midiFreq & 0xff00) | fine;
		recalcFreq();
	}
	/// Phase the LXR resets a main oscillator to on trigger
	void resetPhase(float offset, bool drumSineVariant);

	void renderBlock(int16_t* buf, int32_t size, float gain, float pwm); // calcNextOscSampleBlock
	void renderFmBlock(const int16_t* mod, int16_t* buf, int32_t size, float gain,
	                   float pwm);                                 // calcNextOscSampleFmBlock
	void renderNoiseBlock(int16_t* buf, int32_t size, float gain); // calcNoiseBlock
};

float calcDetune(uint8_t fine); // midiParser_calcDetune

// ---------------------------------------------------------------------------------------------------------------
// Pitch envelope (Decay.c): linear decay per block, bent by the slope curve

struct DecayEg {
	float decay = 0.01f;
	float slope = 0.f;
	float value = 0.f;

	void trigger() { value = 1.f; }
	float calc();
	void setDecay(uint8_t data2);
	void setSlope(uint8_t data2);
};

// ---------------------------------------------------------------------------------------------------------------
// Amp envelope (SlopeEg2.c): attack, decay, slope and repeat

struct SlopeEg2 {
	enum State : uint8_t { STOPPED = 0, ATTACK = 1, DECAY = 2, REPEAT = 3 };
	double attack = 0.01;
	double decay = 0.01;
	double slope = 0.;
	double invSlope = 0.;
	uint8_t repeat = 0;
	uint8_t repeatCnt = 0;
	double value = 0.;
	uint8_t state = STOPPED;

	SlopeEg2() { setSlope(0); } // slopeEg2_init calls setSlope(eg, 0.5f), which truncates to 0
	void trigger();
	double calc();
	void setAttack(uint8_t data2);
	void setDecay(uint8_t data2);
	void setSlope(uint8_t data2);
	static double calcDecay(uint8_t data2);
	[[nodiscard]] bool finished() const { return state == STOPPED || (state == DECAY && value <= 0.); }
};

// ---------------------------------------------------------------------------------------------------------------
// Snap envelope (snapEg.c): a quadratic pitch spike on the attack

struct SnapEg {
	float value = 0.f;
	void trigger() { value = 1.f; }
	float calc(float time);
};

// ---------------------------------------------------------------------------------------------------------------
// Transient generator (transientGenerator.c): 0 = snap, 1 = phase offset, 2..13 = PCM transients

constexpr uint8_t kNumTransientModes = kNumTransients + 2;

struct Transient {
	uint32_t phase = 0;
	float pitch = 1.f;
	uint8_t waveform = 0;
	float volume = 1.f;

	void trigger() { phase = 0; }
	void setWaveform(uint8_t w) { waveform = w < kNumTransientModes ? w : 0; }
	void renderBlock(int16_t* buf, int32_t size);
};

// ---------------------------------------------------------------------------------------------------------------
// One-pole smoother (1PoleLp.c)

struct OnePole {
	float b = 0.f;
	float r = 0.01f;
	float calc(double input) {
		b = fmaLxr(r, static_cast<float>(input - b), b);
		return b;
	}
};

// ---------------------------------------------------------------------------------------------------------------
// Resonant filter (ResonantFilter.c): zero-delay-feedback SVF with soft-clipped input and state

enum FilterType : uint8_t {
	kFilterLp = 1,
	kFilterHp,
	kFilterBp,
	kFilterUnityBp,
	kFilterNotch,
	kFilterPeak,
	kFilterNaive2Pole,
	kFilterOff
};

struct Svf {
	float f = 0.20f;
	float g = 0.f;
	float q = 0.9f;
	float s1 = 0.f;
	float s2 = 0.f;
	float a = 0.f;
	float b = 0.f;
	float drive = 0.315f;

	Svf() { setFilterValue(0.25f); }
	void reset() { s1 = s2 = a = b = 0.f; }
	void setReso(float feedback);
	void setDrive(float d) { drive = 0.4f + d * d * 6; }
	void setFilterValue(float val); // SVF_directSetFilterValue
	void recalcFreq();
	void renderBlock(uint8_t type, int16_t* buf, int32_t size); // SVF_calcBlockZDF
};

/// valueShaperF2F
inline float valueShaper(float val, float shape) {
	const float k = 2 * shape / (1.0001f - shape);
	return ((1 + k) * val / (1 + k * std::fabs(val)));
}
constexpr float kFilterShaper = -0.9f; // FILTER_SHAPER

// ---------------------------------------------------------------------------------------------------------------
// Voice shaper (distortion.c): (1+k)x / (1+k|x|)

struct Shaper {
	float shape = 0.f;
	OnePole smoother; // DriveParamFilter, used by the drum voices

	void setShape(float s) {
		s -= 0.0078125f; // keeps the division away from zero, as the LXR does
		shape = 2 * s / (1 - s);
	}
	void renderBlock(int16_t* buf, int32_t size) const;   // calcDistBlock
	void renderBlockSmoothed(int16_t* buf, int32_t size); // calcDistBlockFiltered
};

// ---------------------------------------------------------------------------------------------------------------
// Sample-rate reduction (mixer.c, mixer_decimateBlock): fractional sample-and-hold

struct Decimator {
	float rate = 1.f; // 1 = full rate
	float count = 0.f;
	int16_t held = 0;

	void setFromParam(float value01) { rate = valueShaper(value01, -0.7f); }
	void renderBlock(int16_t* buf, int32_t size) {
		if (rate == 1.f && count == 0.f) {
			// full rate: count goes 0 -> 1 -> 0 on every sample and each sample is held as it passes, so the block is
			// unchanged. Only the held value moves on.
			held = buf[size - 1];
			return;
		}
		for (int32_t i = 0; i < size; i++) {
			count += rate;
			if (count >= 1.f) {
				count -= 1.f;
				held = buf[i];
			}
			buf[i] = held;
		}
	}
};

/// calcPitchModAmount: the pitch envelope depth, squared, up to 32x
inline float pitchModAmount(uint8_t data2) {
	const float val = data2 / 127.f;
	return val * val * 32; // PITCH_AMOUNT_FACTOR
}
/// CC2_TRANSx_FREQ: transient playback speed, about 0.25x to 4x
inline float transientPitch(uint8_t data2) {
	return 1.f + ((data2 / 33.9f) - 0.75f);
}

} // namespace deluge::dsp::lxr
