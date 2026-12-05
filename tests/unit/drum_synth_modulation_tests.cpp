// Modulation of the drum synth (Project Dorcula): the macro and modulation-slot params, and how the voice takes their
// offsets. LFOs, envelopes and automation all reach the drum synth as these params' final values.

#include "CppUTest/TestHarness.h"
#include "dsp/lxr/lxr_voice.h"
#include "processing/drum_synth/drum_synth.h"
#include <cmath>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;
namespace params = deluge::modulation::params;

// The drum-synth params are hybrid (cables add) and fit the 64-bit param masks
static_assert(params::LOCAL_DRUM_FM >= params::FIRST_LOCAL__HYBRID);
static_assert(params::LOCAL_DRUM_MOD_B < params::FIRST_LOCAL_EXP);
static_assert(params::kNumParams <= 64);

namespace {

using Finals = std::array<int32_t, params::LOCAL_LAST>;

// A hybrid param's final value with one patch cable (Patcher::combineCablesExp + getFinalParameterValueHybrid, from
// modulation/patch/patcher.cpp and util/functions.cpp): `source` is the LFO/envelope value, `strength` the cable
// amount (1073741824 is a cable at 50, the most the menu gives).
int32_t hybridFinal(int32_t preset, int32_t source = 0, int32_t strength = 0) {
	int64_t combo = (static_cast<int64_t>(source) * strength) >> 32;
	combo += (static_cast<int64_t>(preset) * 1073741824) >> 32;
	combo = std::clamp<int64_t>(combo, INT32_MIN, INT32_MAX);
	const int32_t pre = std::clamp(static_cast<int32_t>(combo) >> 1, -(1 << 28), (1 << 28) - 1);
	return pre << 2;
}
constexpr int32_t kFullCable = 1073741824;

Finals macroFinals(const Patch& stored) {
	Finals finals{};
	for (int32_t i = 0; i < ds::kNumMacros; i++) {
		const auto m = static_cast<ds::Macro>(i);
		finals[ds::macroParam(m)] = hybridFinal(ds::macroPresetValue(stored[ds::macroField(m, stored)]));
	}
	return finals;
}

std::vector<int16_t> render(const Patch& p, const Modulation& mod, int32_t blocks) {
	seedRandom(1);
	Voice v;
	v.trigger(p, 127, mod);
	std::vector<int16_t> out(blocks * kBlockSize);
	for (int32_t b = 0; b < blocks; b++) {
		v.render(&out[b * kBlockSize], kBlockSize, p, mod, 1.f);
	}
	return out;
}

} // namespace

TEST_GROUP(DrumSynthModulationTest){};

// The bug behind "LFOs do nothing": macros on linear params multiplied their cables, so an LFO on a macro at 0 had no
// effect. Hybrid params add: an LFO moves a macro from wherever it sits.
TEST(DrumSynthModulationTest, lfoMovesAMacroSetToZero) {
	const int32_t preset = ds::macroPresetValue(0);
	DOUBLES_EQUAL(0, ds::macroValue01(hybridFinal(preset)), 1e-3);
	DOUBLES_EQUAL(0.5, ds::macroValue01(hybridFinal(preset, INT32_MAX, kFullCable)), 1e-3);
	DOUBLES_EQUAL(0, ds::macroValue01(hybridFinal(preset, INT32_MIN, kFullCable)), 1e-3); // clamps, no wrap
}

TEST(DrumSynthModulationTest, lfoSwingsAMacroBothWays) {
	const int32_t preset = ds::macroPresetValue(64);
	const float centre = ds::macroValue01(hybridFinal(preset));
	const float up = ds::macroValue01(hybridFinal(preset, INT32_MAX, kFullCable / 2));
	const float down = ds::macroValue01(hybridFinal(preset, INT32_MIN, kFullCable / 2));
	DOUBLES_EQUAL(0.25, up - centre, 1e-3);
	DOUBLES_EQUAL(-0.25, down - centre, 1e-3);
}

TEST(DrumSynthModulationTest, modSlotOffsetsItsTargetOnly) {
	Patch stored = Patch::init(Model::DRUM);
	ds::setModSlotTarget(stored, 0, Patch::FILTER_RESO);
	Finals finals = macroFinals(stored);
	finals[ds::kModSlotParams[0]] = hybridFinal(0, INT32_MAX, kFullCable / 2); // LFO at its peak, cable at 25
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, finals.data(), out, mod);
	DOUBLES_EQUAL(63.5, mod[Patch::FILTER_RESO], 0.6);
	LONGS_EQUAL(stored[Patch::FILTER_RESO], out[Patch::FILTER_RESO]); // offset, not replaced
	for (int32_t i = 0; i < Patch::kNumParams; i++) {
		const auto id = static_cast<Patch::Id>(i);
		bool isMacroField = false;
		for (int32_t m = 0; m < ds::kNumMacros; m++) {
			isMacroField |= ds::macroField(static_cast<ds::Macro>(m), stored) == id;
		}
		if (id != Patch::FILTER_RESO && !isMacroField) {
			DOUBLES_EQUAL(0, mod[id], 1e-6);
		}
	}
}

TEST(DrumSynthModulationTest, fullCableSwingsTheWholeRange) {
	DOUBLES_EQUAL(127, ds::modSlotOffset127(hybridFinal(0, INT32_MAX, kFullCable)), 0.1);
	DOUBLES_EQUAL(-127, ds::modSlotOffset127(hybridFinal(0, INT32_MIN, kFullCable)), 0.1);
	DOUBLES_EQUAL(0, ds::modSlotOffset127(hybridFinal(0)), 1e-6);
}

TEST(DrumSynthModulationTest, slotOffOrUnusedTargetModulatesNothing) {
	Patch stored = Patch::init(Model::DRUM);
	Finals finals = macroFinals(stored);
	finals[ds::kModSlotParams[0]] = hybridFinal(0, INT32_MAX, kFullCable);
	finals[ds::kModSlotParams[1]] = hybridFinal(0, INT32_MAX, kFullCable);
	ds::setModSlotTarget(stored, 1, Patch::NOISE_FREQ); // a snare field: a drum doesn't use it
	CHECK(ds::modSlotTarget(stored, 0) == Patch::kNumParams);
	CHECK(ds::modSlotTarget(stored, 1) == Patch::kNumParams);
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, finals.data(), out, mod);
	DOUBLES_EQUAL(0, mod[Patch::NOISE_FREQ], 1e-6);
	stored.model = Model::SNARE;
	CHECK(ds::modSlotTarget(stored, 1) == Patch::NOISE_FREQ); // kept, and back with a model that uses it
}

TEST(DrumSynthModulationTest, discreteFieldsAreNeverTargets) {
	for (Patch::Id target : ds::kModTargets) {
		CHECK(Patch::isContinuous(target));
		for (int32_t m = 0; m < ds::kNumMacros; m++) {
			for (int32_t model = 0; model < static_cast<int32_t>(Model::kNumModels); model++) {
				Patch p = Patch::init(static_cast<Model>(model));
				CHECK(ds::macroField(static_cast<ds::Macro>(m), p) != target || target == Patch::OPEN_DECAY);
			}
		}
	}
	for (Patch::Id discrete : {Patch::OSC_WAVE, Patch::MOD_WAVE, Patch::FILTER_TYPE, Patch::TRANS_WAVE, Patch::REPEAT,
	                           Patch::HAT_OPEN, Patch::OSC_COARSE, Patch::MIX_MODE}) {
		CHECK(!Patch::isContinuous(discrete));
	}
}

TEST(DrumSynthModulationTest, voiceIgnoresOffsetsOnDiscreteFields) {
	const Patch p = Patch::init(Model::DRUM);
	Modulation mod;
	mod[Patch::OSC_WAVE] = 3;
	mod[Patch::FILTER_TYPE] = 2;
	mod[Patch::REPEAT] = 5;
	CHECK(render(p, mod, 40) == render(p, Modulation{}, 40));
}

TEST(DrumSynthModulationTest, offsetPlaysLikeTheStoredValue) {
	// A continuous field offset by n sounds exactly like the field stored n higher
	for (Patch::Id id : {Patch::FILTER_RESO, Patch::FM2_AMOUNT, Patch::DECIMATION, Patch::FILTER_DRIVE}) {
		Patch base = Patch::init(Model::CYMBAL);
		base[id] = 20;
		Patch higher = base;
		higher[id] = 70;
		Modulation mod;
		mod[id] = 50;
		CHECK(render(base, mod, 30) == render(higher, Modulation{}, 30));
	}
}

TEST(DrumSynthModulationTest, offsetsAreContinuous) {
	// Between two stored values there's a distinct sound: modulation isn't quantised to the 0-127 steps
	Patch p = Patch::init(Model::DRUM);
	p[Patch::FILTER_FREQ] = 60;
	p[Patch::FILTER_RESO] = 40;
	Modulation half;
	half[Patch::FILTER_RESO] = 0.5f;
	Patch next = p;
	next[Patch::FILTER_RESO] = 41;
	const auto s = render(p, half, 30);
	CHECK(s != render(p, Modulation{}, 30));
	CHECK(s != render(next, Modulation{}, 30));
}

TEST(DrumSynthModulationTest, modulationOnOneVoiceLeavesOthersAlone) {
	// Kit rows each have their own params, so their voices get their own Modulation: render a modulated kick and an
	// unmodulated tom side by side, as the Deluge does with simultaneous hits
	Patch kick = Patch::init(Model::DRUM);
	Patch tom = Patch::init(Model::DRUM);
	tom[Patch::OSC_COARSE] = 50;
	Modulation kickMod;
	kickMod[Patch::FILTER_FREQ] = -60;
	kickMod[Patch::FM_AMOUNT] = 90;

	const auto tomAlone = render(tom, Modulation{}, 40);

	seedRandom(1);
	Voice a;
	Voice b;
	a.trigger(kick, 127, kickMod);
	b.trigger(tom, 127);
	std::vector<int16_t> tomTogether(40 * kBlockSize);
	int16_t scratch[kBlockSize];
	for (int32_t blk = 0; blk < 40; blk++) {
		kickMod[Patch::FILTER_FREQ] = static_cast<float>(blk % 7) * 10 - 30; // an LFO on the kick
		a.render(scratch, kBlockSize, kick, kickMod, 1.f);
		b.render(&tomTogether[blk * kBlockSize], kBlockSize, tom, Modulation{}, 1.f);
	}
	CHECK(tomTogether == tomAlone);
}

TEST(DrumSynthModulationTest, perRowSettingsAreIndependent) {
	// The same final values on two rows only reach each row's own target
	Patch kick = Patch::init(Model::DRUM);
	Patch snare = Patch::init(Model::SNARE);
	ds::setModSlotTarget(kick, 0, Patch::FILTER_RESO);
	ds::setModSlotTarget(snare, 0, Patch::NOISE_FREQ);
	Finals kickFinals = macroFinals(kick);
	Finals snareFinals = macroFinals(snare);
	kickFinals[ds::kModSlotParams[0]] = hybridFinal(0, INT32_MAX, kFullCable);
	Patch out;
	Modulation kickMod;
	Modulation snareMod;
	ds::effectivePatch(kick, kickFinals.data(), out, kickMod);
	ds::effectivePatch(snare, snareFinals.data(), out, snareMod);
	DOUBLES_EQUAL(127, kickMod[Patch::FILTER_RESO], 0.1);
	DOUBLES_EQUAL(0, snareMod[Patch::NOISE_FREQ], 1e-6);
	DOUBLES_EQUAL(0, snareMod[Patch::FILTER_RESO], 1e-6);
}

TEST(DrumSynthModulationTest, noStuckValuesWhenModulationStops) {
	// After modulation goes back to none, the voice plays the stored patch again: its "skip unchanged settings"
	// shortcut must not keep the last modulated values
	const Patch p = Patch::init(Model::DRUM);
	Modulation mod;
	mod[Patch::FILTER_FREQ] = -50;
	mod[Patch::DRIVE] = 40;
	Modulation ignored; // differs from `mod` and from none, but only on a field the voice ignores
	ignored[Patch::OSC_WAVE] = 1;

	auto run = [&](const Modulation& after) {
		seedRandom(1);
		Voice v;
		v.trigger(p, 127, mod);
		std::vector<int16_t> out(40 * kBlockSize);
		for (int32_t b = 0; b < 40; b++) {
			v.render(&out[b * kBlockSize], kBlockSize, p, b < 10 ? mod : after, 1.f);
		}
		return out;
	};
	CHECK(run(Modulation{}) == run(ignored));
}

TEST(DrumSynthModulationTest, effectivePatchKeepsNoState) {
	Patch stored = Patch::init(Model::HIHAT);
	ds::setModSlotTarget(stored, 1, Patch::FM2_AMOUNT);
	Finals finals = macroFinals(stored);
	Patch first;
	Modulation firstMod;
	ds::effectivePatch(stored, finals.data(), first, firstMod);
	Finals modulated = finals;
	modulated[ds::kModSlotParams[1]] = hybridFinal(0, INT32_MAX, kFullCable);
	modulated[ds::macroParam(ds::Macro::TONE)] = hybridFinal(0, INT32_MIN, kFullCable);
	Patch out;
	Modulation mod;
	ds::effectivePatch(stored, modulated.data(), out, mod);
	ds::effectivePatch(stored, finals.data(), out, mod);
	CHECK(out == first);
	CHECK(mod == firstMod);
}

TEST(DrumSynthModulationTest, slotTargetsSurviveModelChangeAndInit) {
	Patch p = Patch::init(Model::DRUM);
	ds::setModSlotTarget(p, 0, Patch::FILTER_RESO);
	ds::setModSlotTarget(p, 1, Patch::DECIMATION);
	const Patch snare = ds::reinitPatch(p, Model::SNARE);
	CHECK(snare.model == Model::SNARE);
	CHECK(ds::modSlotTarget(snare, 0) == Patch::FILTER_RESO);
	CHECK(ds::modSlotTarget(snare, 1) == Patch::DECIMATION);
	LONGS_EQUAL(Patch::init(Model::SNARE)[Patch::NOISE_FREQ], snare[Patch::NOISE_FREQ]); // the rest is init
}

TEST(DrumSynthModulationTest, slotTargetsSaveAndLoad) {
	Patch p = Patch::init(Model::CYMBAL);
	ds::setModSlotTarget(p, 0, Patch::FM2_AMOUNT);
	ds::setModSlotTarget(p, 1, Patch::TRANS_PITCH);
	Patch loaded = Patch::init(Model::CYMBAL);
	ds::readPatchBytes(p.values.data(), Patch::kNumParams, loaded);
	CHECK(loaded == p);

	// A patch saved before the slots existed (32 fields) loads with both slots off
	Patch old = Patch::init(Model::CYMBAL);
	ds::readPatchBytes(p.values.data(), 32, old);
	CHECK(ds::modSlotTarget(old, 0) == Patch::kNumParams);
	CHECK(ds::modSlotTarget(old, 1) == Patch::kNumParams);

	// Garbage in the target fields reads as off
	uint8_t bytes[Patch::kNumParams];
	std::copy(p.values.begin(), p.values.end(), bytes);
	bytes[Patch::MOD_A_TARGET] = Patch::OSC_WAVE + 1; // not a target
	bytes[Patch::MOD_B_TARGET] = 250;                 // out of range: clamped, still not a target
	Patch bad = Patch::init(Model::CYMBAL);
	ds::readPatchBytes(bytes, Patch::kNumParams, bad);
	CHECK(ds::modSlotTarget(bad, 0) == Patch::kNumParams);
	CHECK(ds::modSlotTarget(bad, 1) == Patch::kNumParams);
}
