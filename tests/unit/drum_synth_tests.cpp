// Host tests for the drum-synth engine (dsp/lxr, ported from the LXR-02) and its Deluge glue. Sample-exact
// comparison with the original LXR code is done separately by tests/lxr_golden (it needs the LXR sources and qemu).
#include "CppUTest/TestHarness.h"
#include "dsp/lxr/lxr_voice.h"
#include "model/drum/drum_piano.h"
#include "processing/drum_synth/drum_machine_rows.h"
#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/drum_synth_presets.h"
#include <cmath>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;

namespace {

std::vector<int16_t> renderHit(const Patch& p, int32_t maxSamples, int32_t chunk = kBlockSize, float pitch = 1.f,
                               uint8_t velocity = 127) {
	seedRandom(1);
	Voice v;
	v.trigger(p, velocity);
	std::vector<int16_t> out;
	std::vector<int16_t> buf(chunk);
	while (static_cast<int32_t>(out.size()) < maxSamples && !v.finished()) {
		v.render(buf.data(), chunk, p, Modulation{}, pitch);
		out.insert(out.end(), buf.begin(), buf.end());
	}
	return out;
}

int32_t peak(const std::vector<int16_t>& s) {
	int32_t m = 0;
	for (int16_t x : s) {
		m = std::max(m, std::abs(static_cast<int32_t>(x)));
	}
	return m;
}

int32_t zeroCrossings(const std::vector<int16_t>& s, size_t from, size_t to) {
	int32_t n = 0;
	for (size_t i = from + 1; i < to && i < s.size(); i++) {
		n += (s[i - 1] < 0) != (s[i] < 0);
	}
	return n;
}

// The Deluge's preset-value-to-final-value path with no cables (Patcher::combineCables* + getFinalParameterValue*),
// written out from modulation/patch/patcher.cpp and util/functions.cpp
int32_t hybridFinal(int32_t preset) {
	const int32_t patched = static_cast<int32_t>((static_cast<int64_t>(preset) * 1073741824) >> 32);
	int32_t pre = patched >> 1;
	pre = std::clamp(pre, -(1 << 28), (1 << 28) - 1);
	return pre << 2;
}
int32_t linearFinal(int32_t preset) {
	const int32_t scaled = static_cast<int32_t>((static_cast<int64_t>(preset) * 1073741824) >> 32);
	const int32_t positive = scaled + 536870912;
	return static_cast<int32_t>(((static_cast<int64_t>(positive) * 5931642) >> 32) << 3);
}

} // namespace

TEST_GROUP(DrumSynthTest){};

TEST(DrumSynthTest, everyModelPlaysAndEnds) {
	for (int32_t m = 0; m < static_cast<int32_t>(Model::kNumModels); m++) {
		const Patch p = Patch::init(static_cast<Model>(m));
		const auto s = renderHit(p, 44100 * 20);
		CHECK(peak(s) > 1000);
		CHECK(static_cast<int32_t>(s.size()) < 44100 * 20); // the amp envelope ended the hit
	}
}

TEST(DrumSynthTest, renderWindowSizeDoesNotChangeTheSound) {
	Patch p = Patch::init(Model::DRUM);
	p[Patch::FM_AMOUNT] = 90;
	p[Patch::MOD_COARSE] = 70;
	p[Patch::TRANS_WAVE] = 5;
	p[Patch::TRANS_VOLUME] = 100;
	const auto ref = renderHit(p, 20000, kBlockSize);
	for (int32_t chunk : {1, 7, 100, 128}) {
		const auto s = renderHit(p, 20000, chunk);
		const size_t n = std::min(ref.size(), s.size());
		for (size_t i = 0; i < n; i++) {
			LONGS_EQUAL(ref[i], s[i]);
		}
	}
}

TEST(DrumSynthTest, pitchFactorTransposesTheWholeVoice) {
	Patch p = Patch::init(Model::DRUM);
	p[Patch::PITCH_AMOUNT] = 0; // no sweep, so the pitch is steady
	p[Patch::DECAY] = 90;
	const auto base = renderHit(p, 20000, kBlockSize, 1.f);
	const auto octave = renderHit(p, 20000, kBlockSize, 2.f);
	const int32_t a = zeroCrossings(base, 2000, 12000);
	const int32_t b = zeroCrossings(octave, 2000, 12000);
	CHECK(a > 10);
	CHECK(std::abs(b - 2 * a) <= 2);
}

TEST(DrumSynthTest, deluge60IsTheLxrDefaultNote) {
	// note 60's phase increment at 44.1 kHz (Voice: noteFrequencyTable[8] >> 6) plays the patch untransposed
	DOUBLES_EQUAL(1.0, ds::pitchFactor(1630727614u >> 6), 1e-6);
}

TEST(DrumSynthTest, floatToUnsignedFollowsArm) {
	// The LXR's FM is half-wave because ARM saturates (uint32_t)negative to 0
	LONGS_EQUAL(0, toU32(-1.f));
	LONGS_EQUAL(0, toU32(-12345.f));
	LONGS_EQUAL(3, toU32(3.7f));
	CHECK(toU32(5e9f) == 0xFFFFFFFFu);
	LONGS_EQUAL(0, toU32(NAN));
}

TEST(DrumSynthTest, lowNotesUseOctaveTableFour) {
	Osc o;
	o.waveform = kSaw;
	o.freq = 100.f;
	o.setFreq();
	LONGS_EQUAL(4, o.tableOffset);
	o.freq = 1000.f; // log2(1000 / 440) = 1 -> (12 + 70) / 12
	o.setFreq();
	LONGS_EQUAL(6, o.tableOffset);
	o.freq = 20000.f;
	o.setFreq();
	LONGS_EQUAL(10, o.tableOffset);
}

TEST(DrumSynthTest, repeatRetriggersTheEnvelope) {
	Patch p = Patch::init(Model::SNARE);
	p[Patch::REPEAT] = 3;
	p[Patch::ATTACK] = 40; // in repeat mode this is the length of each repeat
	p[Patch::DECAY] = 40;
	const auto s = renderHit(p, 44100);
	// count blocks where the level jumps back up: one per repeat
	int32_t rises = 0;
	int32_t last = 0;
	for (size_t b = 0; b + kBlockSize <= s.size(); b += kBlockSize) {
		int32_t m = 0;
		for (int32_t i = 0; i < kBlockSize; i++) {
			m = std::max(m, std::abs(static_cast<int32_t>(s[b + i])));
		}
		if (m > last * 2 && m > 2000) {
			rises++;
		}
		last = m;
	}
	CHECK(rises >= 2);
}

TEST(DrumSynthTest, extremeSettingsStayFinite) {
	for (int32_t m = 0; m < static_cast<int32_t>(Model::kNumModels); m++) {
		Patch p = Patch::init(static_cast<Model>(m));
		p[Patch::FILTER_RESO] = 127;
		p[Patch::FILTER_DRIVE] = 127;
		p[Patch::DRIVE] = 127;
		p[Patch::FM_AMOUNT] = 127;
		p[Patch::PITCH_AMOUNT] = 127;
		p[Patch::PITCH_SLOPE] = 127;
		p[Patch::DECIMATION] = 0;
		for (uint8_t type = 0; type <= Patch::maxValue(Patch::FILTER_TYPE); type++) {
			p[Patch::FILTER_TYPE] = type;
			const auto s = renderHit(p, 8000);
			CHECK(!s.empty());
		}
	}
}

TEST(DrumSynthTest, macroValuesRoundTripThroughDelugeParams) {
	for (int32_t v = 0; v <= 127; v++) {
		const int32_t preset = ds::macroPresetValue(v);
		DOUBLES_EQUAL(v, ds::macroValue01(ds::Macro::FM, hybridFinal(preset)) * 127, 0.6);    // hybrid
		DOUBLES_EQUAL(v, ds::macroValue01(ds::Macro::SWEEP, linearFinal(preset)) * 127, 0.6); // linear
	}
}

TEST(DrumSynthTest, macrosReplaceTheirPatchFields) {
	const Patch stored = Patch::init(Model::DRUM);
	int32_t finals[deluge::modulation::params::LOCAL_LAST]{};
	finals[ds::macroParam(ds::Macro::FM)] = hybridFinal(ds::macroPresetValue(100));
	finals[ds::macroParam(ds::Macro::SWEEP)] = linearFinal(ds::macroPresetValue(10));
	finals[ds::macroParam(ds::Macro::DECAY)] = hybridFinal(ds::macroPresetValue(64));
	finals[ds::macroParam(ds::Macro::TONE)] = linearFinal(ds::macroPresetValue(127));
	finals[ds::macroParam(ds::Macro::CLICK)] = linearFinal(ds::macroPresetValue(0));
	finals[ds::macroParam(ds::Macro::DRIVE)] = linearFinal(ds::macroPresetValue(63));
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, finals, out, mod);
	LONGS_EQUAL(0, out[Patch::FM_AMOUNT]);
	DOUBLES_EQUAL(100, mod.fmAmount, 0.6);
	DOUBLES_EQUAL(10, mod.pitchAmount, 0.6);
	DOUBLES_EQUAL(64, mod.decay, 0.6);
	DOUBLES_EQUAL(127, mod.filterFreq, 0.6);
	DOUBLES_EQUAL(0, mod.transientVolume, 0.6);
	DOUBLES_EQUAL(63, mod.drive, 0.6);
	LONGS_EQUAL(stored[Patch::OSC_COARSE], out[Patch::OSC_COARSE]); // non-macro fields untouched
}

TEST(DrumSynthTest, snareFmMacroIsTheMix) {
	const Patch stored = Patch::init(Model::SNARE);
	int32_t finals[deluge::modulation::params::LOCAL_LAST]{};
	finals[ds::macroParam(ds::Macro::FM)] = hybridFinal(ds::macroPresetValue(20));
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, finals, out, mod);
	LONGS_EQUAL(20, out[Patch::SNARE_MIX]);
	DOUBLES_EQUAL(0, mod.fmAmount, 1e-6);
}

TEST(DrumSynthTest, olderShorterPatchesKeepInitValues) {
	Patch p = Patch::init(Model::HIHAT);
	const Patch init = p;
	uint8_t bytes[3] = {kPwm, 200, 10}; // wave, out-of-range coarse, fine
	ds::readPatchBytes(bytes, 3, p);
	LONGS_EQUAL(kPwm, p[Patch::OSC_WAVE]);
	LONGS_EQUAL(127, p[Patch::OSC_COARSE]); // clamped
	LONGS_EQUAL(10, p[Patch::OSC_FINE]);
	LONGS_EQUAL(init[Patch::OPEN_DECAY], p[Patch::OPEN_DECAY]);
}

TEST(DrumSynthTest, modelNamesRoundTrip) {
	for (int32_t m = 0; m < static_cast<int32_t>(Model::kNumModels); m++) {
		const auto model = static_cast<Model>(m);
		CHECK(ds::modelFromFileName(ds::modelNameForFile(model)) == model);
	}
}

TEST(DrumSynthTest, openHatDecayMacroPlaysTheOpenDecay) {
	Patch stored = Patch::init(Model::HIHAT);
	stored[Patch::HAT_OPEN] = 1;
	CHECK(ds::macroField(ds::Macro::DECAY, stored) == Patch::OPEN_DECAY);
	stored[Patch::HAT_OPEN] = 0;
	CHECK(ds::macroField(ds::Macro::DECAY, stored) == Patch::DECAY);

	stored[Patch::HAT_OPEN] = 1;
	int32_t finals[deluge::modulation::params::LOCAL_LAST]{};
	finals[ds::macroParam(ds::Macro::DECAY)] = hybridFinal(ds::macroPresetValue(40));
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, finals, out, mod);
	LONGS_EQUAL(0, out[Patch::OPEN_DECAY]); // played from the macro, not added to it
	DOUBLES_EQUAL(40, mod.decay, 0.6);
}

TEST(DrumSynthTest, longestAttackAndDecayStillEnd) {
	// At 127 the LXR's envelope step is exactly 0; ours uses 126's, so a hit can't hold a voice forever
	SlopeEg2 eg;
	eg.setAttack(127);
	CHECK(eg.attack > 0);
	eg.setDecay(127);
	CHECK(eg.decay > 0);
	CHECK(SlopeEg2::calcDecay(127) > 0);
}

TEST(DrumSynthTest, macroValue127InvertsPresetValue) {
	for (int32_t v = 0; v <= 127; v++) {
		LONGS_EQUAL(v, ds::macroValue127(ds::macroPresetValue(v)));
	}
}

TEST(DrumSynthTest, drumMachineRowsPlayAndEnd) {
	for (const ds::DrumMachineRow& row : ds::kDrumMachineRows) {
		const auto s = renderHit(Patch{row.model, row.values}, 44100 * 20);
		CHECK_TEXT(peak(s) > 1000, row.name);
		CHECK_TEXT(static_cast<int32_t>(s.size()) < 44100 * 20, row.name);
	}
}

TEST(DrumSynthTest, drumMachineRowValuesAreInRange) {
	for (const ds::DrumMachineRow& row : ds::kDrumMachineRows) {
		for (int32_t id = 0; id < Patch::kNumParams; id++) {
			CHECK_TEXT(row.values[id] <= Patch::maxValue(static_cast<Patch::Id>(id)), row.name);
		}
	}
}

TEST(DrumSynthTest, drumMachineStartsWithAKickAndOnlyHatsChoke) {
	CHECK(ds::kDrumMachineRows[0].model == Model::DRUM); // the bottom row
	for (const ds::DrumMachineRow& row : ds::kDrumMachineRows) {
		CHECK_EQUAL(row.model == Model::HIHAT, row.choke);
	}
}

TEST(DrumSynthTest, presetsFitOnePadRowAndAreInRange) {
	CHECK(std::size(ds::kDrumSynthPresets) <= deluge::drum_piano::kPadsPerRow);
	for (const ds::DrumSynthPreset& preset : ds::kDrumSynthPresets) {
		for (int32_t id = 0; id < Patch::kNumParams; id++) {
			CHECK_TEXT(preset.values[id] <= Patch::maxValue(static_cast<Patch::Id>(id)), preset.name);
		}
	}
}

TEST(DrumSynthTest, drumMachineRowsAreAmongThePresets) {
	// So a new drum machine's rows show their preset pad lit
	for (const ds::DrumMachineRow& row : ds::kDrumMachineRows) {
		bool found = false;
		for (const ds::DrumSynthPreset& preset : ds::kDrumSynthPresets) {
			found |= (Patch{preset.model, preset.values} == Patch{row.model, row.values});
		}
		CHECK_TEXT(found, row.name);
	}
}

TEST(DrumSynthTest, presetsPlayAndEndAcrossTheDrumPianoRange) {
	namespace dp = deluge::drum_piano;
	const int32_t lowest = dp::noteCodeForPad(dp::kMinPitch, 0) - dp::kRootNoteCode;
	const int32_t highest = dp::noteCodeForPad(dp::kMaxPitch, dp::kPadsPerRow - 1) - dp::kRootNoteCode;
	for (const ds::DrumSynthPreset& preset : ds::kDrumSynthPresets) {
		for (int32_t semitones : {lowest, 0, highest}) {
			const auto s =
			    renderHit(Patch{preset.model, preset.values}, 44100 * 20, kBlockSize, std::exp2(semitones / 12.f));
			CHECK_TEXT(peak(s) > 0, preset.name);
			CHECK_TEXT(static_cast<int32_t>(s.size()) < 44100 * 20, preset.name);
		}
	}
}
