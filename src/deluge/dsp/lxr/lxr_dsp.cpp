/*
 * Building blocks of the drum-synth engine, ported from the LXR-02 firmware. See lxr_dsp.h.
 *
 * Copyright (C) 2012-2026 Erica Synths
 * Copyright (C) 2026 Synthstrom Audible Limited (Deluge port)
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Derived from the LXR firmware's Oscillator.c, Decay.c, SlopeEg2.c, snapEg.c, transientGenerator.c,
 * ResonantFilter.c, distortion.c and MidiParser.c (midiParser_calcDetune), licensed under the GNU General Public
 * License version 3 with the additional terms in the LXR repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md).
 * Modified 2026 for the Deluge (see lxr_dsp.h).
 */
#include "dsp/lxr/lxr_dsp.h"

namespace deluge::dsp::lxr {

namespace {
uint32_t randomState = 0x2545F491u;
} // namespace

uint32_t nextRandom() {
	uint32_t x = randomState;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	randomState = x;
	return x;
}

void seedRandom(uint32_t seed) {
	randomState = seed ? seed : 0x2545F491u;
}

// ---------------------------------------------------------------------------------------------------------------
// Oscillator

namespace {

// freq2PhaseIncr (sine, 4096-point table, 20-bit fraction)
inline uint32_t phaseIncSine(float f) {
	return toU32((((kSineTableSize * f) / kSampleRate)) * 1048576);
}
// freq2PhaseIncr1024 (1024-point tables, 22-bit fraction)
inline uint32_t phaseIncTable(float f) {
	return toU32((((1024 * f) / kSampleRate)) * 4194304);
}
// fast_log2 on an ARM core: CLZ(0) is 32, so 0 gives 31 - 32, stored in a uint8_t as 255
inline uint8_t fastLog2(uint32_t val) {
	const int32_t clz = val ? __builtin_clz(val) : 32;
	return static_cast<uint8_t>(31 - clz);
}
// freqToTableIndex. Below 440 Hz the integer log above wraps to 255, and (12 * 255 + 70) / 12 = 260 truncates to
// table 4: that's how the LXR picks the band-limited table for low notes, and so how we do too.
inline uint8_t freqToTableIndex(float f) {
	const int32_t midiNote = (12 * fastLog2(toU32(f / 440.f))) + 70;
	return static_cast<uint8_t>(midiNote / 12);
}

inline int16_t interpTable(const int16_t* row, uint32_t phase) {
	uint32_t itg = phase >> 22;
	int16_t out = row[itg++];
	const uint32_t frac = phase & 0x3FFFFF;
	return static_cast<int16_t>(out + static_cast<int16_t>(((static_cast<int64_t>(row[itg] - out) * frac) >> 22)));
}

inline int16_t interpSine(uint32_t index) {
	uint32_t itg = index >> 20;
	int16_t out = kSineTable[itg++];
	const uint32_t frac = index & 0xFFFFF;
	return static_cast<int16_t>(out
	                            + static_cast<int16_t>(((static_cast<int64_t>(kSineTable[itg] - out) * frac) >> 20)));
}

const int16_t* tableFor(uint8_t waveform) {
	switch (waveform) {
	case kSaw:
		return oscTable(OscTable::SAW);
	case kTri:
		return oscTable(OscTable::TRI);
	default:
		return oscTable(OscTable::REC);
	}
}

} // namespace

void Osc::setFreq() {
	const float currentFreq = freq * pitchMod * modNodeValue;
	switch (waveform) {
	case kSine:
	case kNoise:
		phaseInc = phaseIncSine(currentFreq);
		break;
	case kSaw:
	case kTri:
	case kRec:
	case kPwm: {
		phaseInc = phaseIncTable(currentFreq);
		const uint8_t overtoneIndex = freqToTableIndex(currentFreq);
		tableOffset = overtoneIndex > 10 ? 10 : overtoneIndex;
		break;
	}
	default:
		break;
	}
}

float calcDetune(uint8_t value) {
	// The original has an if/else on the sign whose branches are identical: a linear +-half-semitone range
	const float frac = (value / 127.f - 0.5f);
	return 1 + frac * (1.0594630943592952645618252949463f - 1);
}

void Osc::setBaseNote(uint8_t note) {
	baseNote = note;
	recalcFreq();
}

void Osc::recalcFreq() {
	const float cent = calcDetune(midiFreq & 0xff);
	int16_t note = (midiFreq >> 8) + (baseNote - kDefaultNote);
	if (note > 127) {
		note = 127;
	}
	if (note < 0) {
		note = 0;
	}
	freq = kMidiNoteFrequencies[note] * cent;
}

void Osc::resetPhase(float offset, bool drumSineVariant) {
	if (waveform == kSine) {
		// The drum voices start the sine one table step past the quarter-cycle point; snare, cymbal and hat start
		// exactly on it. Both are the peak of the sine: a click by design, softened by the offset transient.
		phase = drumSineVariant ? toU32(1024 + ((0x3ff << 20) - 1024) * offset) : toU32((0x3ff << 20) * offset);
	}
	else if (waveform > kSine && waveform <= kRec) {
		phase = toU32((0xff << 22) * offset);
	}
	else {
		phase = 0;
	}
}

void Osc::renderNoiseBlock(int16_t* buf, int32_t size, float gain) {
	for (int32_t i = 0; i < size; i++) {
		const uint32_t lastPhase = phase;
		phase += phaseInc;
		if (lastPhase > phase) {
			// wrapped: draw a new value, held for one period of the oscillator (pitched digital noise)
			output = static_cast<int16_t>(nextRandom());
		}
		buf[i] = toS16(output * gain);
	}
}

void Osc::renderBlock(int16_t* buf, int32_t size, float gain, float pwm) {
	switch (waveform) {
	case kSine:
		for (int32_t i = 0; i < size; i++) {
			const int16_t out = interpSine(phase);
			phase += phaseInc;
			buf[i] = toS16(out * gain);
		}
		break;
	case kSaw:
	case kTri:
	case kRec: {
		const int16_t* row = tableFor(waveform) + tableOffset * kOscTableSize;
		for (int32_t i = 0; i < size; i++) {
			const int16_t out = interpTable(row, phase);
			phase += phaseInc;
			buf[i] = toS16(out * gain);
		}
		break;
	}
	case kNoise:
		renderNoiseBlock(buf, size, gain);
		break;
	case kPwm: {
		// difference of two saws, the second shifted by up to half a cycle
		const int16_t* row = oscTable(OscTable::SAW) + tableOffset * kOscTableSize;
		for (int32_t i = 0; i < size; i++) {
			const uint32_t phase2 = toU32(phase + pwm * (UINT32_MAX / 2));
			const int16_t out = qsub16(interpTable(row, phase), interpTable(row, phase2));
			phase += phaseInc;
			output = out;
			buf[i] = toS16(out * gain);
		}
		break;
	}
	default:
		break;
	}
}

void Osc::renderFmBlock(const int16_t* mod, int16_t* buf, int32_t size, float gain, float pwm) {
	switch (waveform) {
	case kSine:
		for (int32_t i = 0; i < size; i++) {
			const uint32_t index = phase + (toU32(mod[i] * fmMod) << 17);
			const int16_t out = interpSine(index);
			phase += phaseInc;
			buf[i] = toS16(out * gain);
		}
		break;
	case kSaw:
	case kTri:
	case kRec: {
		const int16_t* row = tableFor(waveform) + tableOffset * kOscTableSize;
		for (int32_t i = 0; i < size; i++) {
			const uint32_t index = phase + (toU32(mod[i] * fmMod) << 19);
			const int16_t out = interpTable(row, index);
			phase += phaseInc;
			output = out;
			buf[i] = toS16(out * gain);
		}
		break;
	}
	case kNoise:
		renderNoiseBlock(buf, size, gain); // the LXR has no FM for noise
		break;
	case kPwm: {
		const int16_t* row = oscTable(OscTable::SAW) + tableOffset * kOscTableSize;
		for (int32_t i = 0; i < size; i++) {
			const uint32_t index = phase + (toU32(mod[i] * fmMod) << 19);
			const uint32_t index2 = toU32(index + pwm * (UINT32_MAX / 2));
			const int16_t out = qsub16(interpTable(row, index), interpTable(row, index2));
			phase += phaseInc;
			output = out;
			buf[i] = toS16(out * gain);
		}
		break;
	}
	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Envelopes

namespace {
inline float slopeValue(float val, float slope) {
	return (1 + slope) * val / (1 + slope * std::fabs(val));
}
inline double slopeValue(double val, double slope) {
	return (1.0 + slope) * val / (1.0 + slope * std::fabs(val));
}
} // namespace

float DecayEg::calc() {
	float val = value;
	if (val > 0) {
		val -= decay;
	}
	else {
		val = 0;
	}
	value = val;
	return slopeValue(val, slope);
}

void DecayEg::setDecay(uint8_t data2) {
	constexpr float kTimeK = (2 * 0.99f / (1.f - 0.99f));
	const float val = data2 / 127.f;
	const float ret = (1.f - ((1.f + kTimeK) * val / (1.f + kTimeK * std::fabs(val)))) * 2.f;
	decay = ret > 1.f ? 1.f : ret;
}

void DecayEg::setSlope(uint8_t data2) {
	float amount = ((data2 / 127.f) - 0.5f) * 2;
	// At 127 the original divides by zero and the pitch envelope turns to NaN. Stop just short of it.
	if (amount > 0.99f) {
		amount = 0.99f;
	}
	slope = 2 * amount / (1 - amount);
}

void SlopeEg2::trigger() {
	if (!repeat) {
		state = ATTACK;
	}
	else {
		state = REPEAT;
		value = 1.0;
	}
	repeatCnt = repeat;
}

double SlopeEg2::calc() {
	double val = value;
	switch (state) {
	case STOPPED:
		return 0.0;
	case REPEAT:
		// The attack time doubles as a second decay time, looped repeatCnt times before the real decay
		if (val > 0) {
			val -= attack;
		}
		else {
			repeatCnt--;
			if (repeatCnt > 0) {
				val = 1.0;
			}
			else {
				state = DECAY;
				val = 1.0;
			}
		}
		value = val;
		return slopeValue(val, slope);
	case ATTACK:
		val += attack;
		if (val >= 1.0) {
			val = 1.0;
			state = DECAY;
		}
		value = val;
		return slopeValue(val, invSlope);
	case DECAY:
		if (val > 0) {
			val -= decay;
			value = val;
			return slopeValue(val, slope);
		}
		value = 0;
		return 0;
	default:
		return 0;
	}
}

namespace {
constexpr double kTimeKAttack = (2 * 0.99 / (1.0 - 0.99));
constexpr double kTimeKDecay = (2 * 0.999 / (1.0 - 0.999));
double slopeTime(uint8_t data2, double amount) {
	const double val = (data2) / 127.0;
	const float ret = (1.0 - ((1.0 + amount) * val / (1.0 + amount * std::fabs(val)))) * 2.f;
	if (ret <= 0.f && data2 > 0) {
		// At 127 the LXR's curve gives exactly 0: an attack that never rises, a decay that never ends. On the
		// (monophonic) LXR that's a drone; on the Deluge it would hold a voice forever. Use 126's step instead,
		// which is still minutes long.
		return slopeTime(data2 - 1, amount);
	}
	return ret > 1.f ? 1.f : ret;
}
} // namespace

void SlopeEg2::setAttack(uint8_t data2) {
	attack = slopeTime(data2, kTimeKAttack);
}
void SlopeEg2::setDecay(uint8_t data2) {
	decay = slopeTime(data2, kTimeKDecay);
}
double SlopeEg2::calcDecay(uint8_t data2) {
	return slopeTime(data2, kTimeKDecay);
}
void SlopeEg2::setSlope(uint8_t data2) {
	const double amount = ((data2 / 127.f) - 0.5f) * 1.999f;
	const double invAmount = -amount;
	slope = 2 * amount / (1 - amount);
	invSlope = 2 * invAmount / (1 - invAmount);
}

float SnapEg::calc(float time) {
	float ret = 0;
	if (value > 0) {
		ret = value * value * 24.f; // SNAP_MAX_VALUE
		value -= 0.2f * time;       // SNAP_REDUCTION
	}
	return ret;
}

// ---------------------------------------------------------------------------------------------------------------
// Transient generator

void Transient::renderBlock(int16_t* buf, int32_t size) {
	constexpr uint32_t kEnd = 2311061504u; // 2204 << 20: the last whole sample of a transient
	if ((waveform <= 1) || (phase >= kEnd)) {
		std::memset(buf, 0, size * sizeof(int16_t));
		return;
	}
	for (int32_t i = 0; i < size; i++) {
		if (phase < kEnd) {
			const uint32_t index = phase >> 20;
			buf[i] = toS16(volume * (kTransientData[waveform - 2][index] << 8) * (index < kTransientLength));
			// uint32 + float is evaluated in float on the LXR too, so the phase advances in float steps
			phase = toU32(phase + (pitch * (1 << 20)));
		}
		else {
			buf[i] = 0;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Filter

namespace {
inline float fastTanh(float var) {
	if (var < -1.95f) {
		return -1.0f;
	}
	if (var > 1.95f) {
		return 1.0f;
	}
	return 4.15f * var / (4.29f + var * var);
}
inline float fastTan(float x) {
	const float x2 = x * x;
	const float A = -15 * x + x * x2;
	const float B = 3 * (-5 + 2 * x2);
	return A / B;
}
inline float tanhXdX(float x) {
	const float a = x * x;
	return ((a + 105) * a + 945) / ((15 * a + 420) * a + 945);
}
inline float softClipTwo(float in) {
	return in * tanhXdX(0.5 * in);
}
constexpr float kFilterGain = 0x7fff;
} // namespace

void Svf::setReso(float feedback) {
	q = 1 - feedback;
	if (q < 0.1f) {
		q = 0.02f;
	}
}

void Svf::setFilterValue(float val) {
	f = val * (0.5f * 0.90f);
	g = fastTan(M_PI * f);
}

void Svf::recalcFreq() {
	g = fastTan(M_PI * f);
}

void Svf::renderBlock(uint8_t type, int16_t* buf, int32_t size) {
	const float fg = g;
	const float R = f >= 0.4499f ? 1 : q;
	const float ff = fg * fg;
	if (type == kFilterOff || type == 0 || type > kFilterOff) {
		return;
	}
	if (type == kFilterNaive2Pole) {
		// alternative 2-pole LP, used for kicks
		const float f_lp2 = f * 2.21f;
		for (int32_t i = 0; i < size; i++) {
			const float x = softClipTwo((buf[i] / ((float)0x7fff)) * drive);
			const float qq = (1 - q) * 1.4 + (1 - q) / (1.0 - f_lp2);
			a += f_lp2 * ((x - a) + qq * (a - b));
			if (a > 1) {
				a = 1;
			}
			else if (a < -1) {
				a = -1;
			}
			b += f_lp2 * (a - b);
			if (b > 1) {
				b = 1;
			}
			else if (b < -1) {
				b = -1;
			}
			buf[i] = static_cast<int16_t>(ssat16(toS32(b * kFilterGain)));
		}
		return;
	}

	if (isNan(s1)) {
		s1 = 0.f;
	}
	if (isNan(s2)) {
		s2 = 0.f;
	}
	for (int32_t i = 0; i < size; i++) {
		const float x = softClipTwo((buf[i] / ((float)0x7fff)) * drive);
		const float g0 = 1.f / (1.f + fg * 2 * R);
		const float st1 = s1;
		const float st2 = s2;
		const float f1 = ff * g0;
		const float y1 = (f1 * x + st2 + fg * g0 * st1) / (f1 + 1);
		const float xx = (x - y1);
		const float y0 = (softClipTwo(st1) + fg * xx) * g0;
		s1 = softClipTwo(s1) + 2 * fg * (xx - 2 * R * y0);
		s2 = (s2) + 2 * fg * y0;

		float out;
		switch (type) {
		case kFilterLp:
			out = fastTanh(y1) * 0x7fff;
			break;
		case kFilterHp:
			out = (x - 2 * R * y0 - y1) * kFilterGain;
			break;
		case kFilterBp:
			out = y0 * kFilterGain;
			break;
		case kFilterUnityBp:
			out = 2 * R * y0 * kFilterGain;
			break;
		case kFilterNotch:
			out = (x - 2 * R * y0) * kFilterGain;
			break;
		default: { // kFilterPeak
			const float h = x - 2 * R * y0 - y1;
			out = (y1 - h) * kFilterGain;
			break;
		}
		}
		buf[i] = static_cast<int16_t>(ssat16(toS32(out)));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Shaper

void Shaper::renderBlock(int16_t* buf, int32_t size) const {
	for (int32_t i = 0; i < size; i++) {
		float x = buf[i] / 32767.f;
		x = (1 + shape) * x / (1 + shape * std::fabs(x));
		buf[i] = toS16(x * 32767);
	}
}

void Shaper::renderBlockSmoothed(int16_t* buf, int32_t size) {
	if (smoother.b == shape) {
		// settled: b + r * (shape - b) is exactly b, so this is the unsmoothed shaper
		renderBlock(buf, size);
		return;
	}
	for (int32_t i = 0; i < size; i++) {
		const float s = smoother.calc(shape);
		float x = buf[i] / 32767.f;
		x = (1 + s) * x / (1 + s * std::fabs(x));
		buf[i] = toS16(x * 32767);
	}
}

} // namespace deluge::dsp::lxr
