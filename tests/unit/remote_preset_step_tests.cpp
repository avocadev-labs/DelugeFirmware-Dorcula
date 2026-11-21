#include "CppUTest/TestHarness.h"
#include "model/clip/remote_preset_step.h"

TEST_GROUP(RemotePresetStepCheck){};

TEST(RemotePresetStepCheck, stepsSynthAndKitInAnIdleClipView) {
	CHECK(checkRemotePresetStep(true, true, true, OutputType::SYNTH, 1) == RemotePresetStep::DONE);
	CHECK(checkRemotePresetStep(true, true, true, OutputType::KIT, -1) == RemotePresetStep::DONE);
}

TEST(RemotePresetStepCheck, zeroOffsetIsNoStep) {
	CHECK(checkRemotePresetStep(true, true, true, OutputType::SYNTH, 0) == RemotePresetStep::NO_STEP);
}

TEST(RemotePresetStepCheck, refusedOutsideAClipView) {
	CHECK(checkRemotePresetStep(false, true, true, OutputType::SYNTH, 1) == RemotePresetStep::NOT_IN_CLIP_VIEW);
}

TEST(RemotePresetStepCheck, refusedWhileAGestureIsInProgress) {
	CHECK(checkRemotePresetStep(true, false, true, OutputType::KIT, 1) == RemotePresetStep::UI_BUSY);
}

TEST(RemotePresetStepCheck, refusedWhereThereIsNoPreset) {
	CHECK(checkRemotePresetStep(true, true, true, OutputType::MIDI_OUT, 1) == RemotePresetStep::NO_PRESET);
	CHECK(checkRemotePresetStep(true, true, true, OutputType::CV, 1) == RemotePresetStep::NO_PRESET);
	CHECK(checkRemotePresetStep(true, true, false, OutputType::AUDIO, 1) == RemotePresetStep::NO_PRESET);
	// An audio clip's output type must not be trusted just because it reads SYNTH
	CHECK(checkRemotePresetStep(true, true, false, OutputType::SYNTH, 1) == RemotePresetStep::NO_PRESET);
}

TEST(RemotePresetStepCheck, anyOffsetMovesOnePreset) {
	LONGS_EQUAL(1, remotePresetStepDirection(1));
	LONGS_EQUAL(1, remotePresetStepDirection(40));
	LONGS_EQUAL(-1, remotePresetStepDirection(-1));
	LONGS_EQUAL(-1, remotePresetStepDirection(-40));
	LONGS_EQUAL(0, remotePresetStepDirection(0));
}
