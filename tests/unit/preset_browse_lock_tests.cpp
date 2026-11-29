#include "CppUTest/TestHarness.h"
#include "model/clip/preset_browse_lock.h"

TEST_GROUP(PresetBrowseLock){};

TEST(PresetBrowseLock, bareTurnIsLockedOnSynthAndKit) {
	CHECK_TRUE(isPresetBrowsingLocked(OutputType::SYNTH, false));
	CHECK_TRUE(isPresetBrowsingLocked(OutputType::KIT, false));
}

TEST(PresetBrowseLock, shiftUnlocksSynthAndKit) {
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::SYNTH, true));
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::KIT, true));
}

TEST(PresetBrowseLock, midiAndCvChannelTurnIsNeverLocked) {
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::MIDI_OUT, false));
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::CV, false));
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::MIDI_OUT, true));
	CHECK_FALSE(isPresetBrowsingLocked(OutputType::CV, true));
}
