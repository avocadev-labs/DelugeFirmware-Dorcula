#include "CppUTest/TestHarness.h"
#include "gui/menu_item/drum/voice_defaults.h"
#include "gui/menu_item/value_scaling.h"

using namespace deluge::gui::menu_item::drum;
namespace params = deluge::modulation::params;

TEST_GROUP(DrumVoiceDefaultsTest){};

TEST(DrumVoiceDefaultsTest, menuValuesStayOnTheStandardScale) {
	for (PatchedDefault const& d : kPatchedDefaults) {
		CHECK(d.menuValue >= 0 && d.menuValue <= 50);
		CHECK(d.param >= 0 && d.param < params::FIRST_GLOBAL);
	}
}

TEST(DrumVoiceDefaultsTest, clickIsShorterThanSweep) {
	int32_t sweep = -1, click = -1;
	for (PatchedDefault const& d : kPatchedDefaults) {
		if (d.param == envParam(params::LOCAL_ENV_0_DECAY, kSweepEnvelope))
			sweep = d.menuValue;
		if (d.param == envParam(params::LOCAL_ENV_0_DECAY, kClickEnvelope))
			click = d.menuValue;
	}
	CHECK(click >= 0 && sweep >= 0);
	CHECK(click < sweep);
}

TEST(DrumVoiceDefaultsTest, cablesUseTheEnvelopesThatWereConfigured) {
	for (CableDefault const& c : kCableDefaults) {
		CHECK(c.source == PatchSource::ENVELOPE_1 || c.source == PatchSource::ENVELOPE_2);
		CHECK(c.percent > 0 && c.percent <= 100);
	}
}

TEST(DrumVoiceDefaultsTest, cableAmountIsFixedPointWithFullScaleAtTwoToTheThirty) {
	CHECK_EQUAL(1 << 30, cableAmountFromPercent(100));
	CHECK_EQUAL(1 << 28, cableAmountFromPercent(25));
	CHECK_EQUAL(-(1 << 29), cableAmountFromPercent(-50));
	CHECK_EQUAL(0, cableAmountFromPercent(0));
}
