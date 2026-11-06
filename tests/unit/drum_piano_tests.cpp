// Host tests for the drum piano keyboard layout's pad mapping (model/drum/drum_piano.h)
#include "CppUTest/TestHarness.h"
#include "model/drum/drum_piano.h"

using namespace deluge::drum_piano;

TEST_GROUP(DrumPianoTest){};

TEST(DrumPianoTest, defaultPutsTheDrumsOwnPitchMidRow) {
	const int32_t root = rootPad(kDefaultPitch);
	CHECK(root > 0 && root < kPadsPerRow - 1);
	LONGS_EQUAL(kRootNoteCode, noteCodeForPad(kDefaultPitch, root));
}

TEST(DrumPianoTest, padsAreOneSemitoneApart) {
	for (int32_t pitch : {kMinPitch, kDefaultPitch, 0, kMaxPitch}) {
		for (int32_t pad = 1; pad < kPadsPerRow; pad++) {
			LONGS_EQUAL(noteCodeForPad(pitch, pad - 1) + 1, noteCodeForPad(pitch, pad));
		}
	}
}

TEST(DrumPianoTest, everyPadStaysAValidNote) {
	CHECK(noteCodeForPad(kMinPitch, 0) >= 0);
	CHECK(noteCodeForPad(kMaxPitch, kPadsPerRow - 1) <= 127);
}

TEST(DrumPianoTest, shiftingIsClampedToTheRange) {
	LONGS_EQUAL(kDefaultPitch + 12, shiftedPitch(kDefaultPitch, 12));
	LONGS_EQUAL(kMinPitch, shiftedPitch(kMinPitch, -1));
	LONGS_EQUAL(kMaxPitch, shiftedPitch(kMaxPitch, 100));
	LONGS_EQUAL(kMaxPitch, shiftedPitch(1000, 0)); // a bad value read from a file
}

TEST(DrumPianoTest, rootPadIsMissingWhenShiftedPastIt) {
	LONGS_EQUAL(0, rootPad(0));
	LONGS_EQUAL(-1, rootPad(1));
	LONGS_EQUAL(-1, rootPad(-kPadsPerRow));
	LONGS_EQUAL(kPadsPerRow - 1, rootPad(-(kPadsPerRow - 1)));
}

TEST(DrumPianoTest, onlyChangedSettingsAreSaved) {
	CHECK(Settings{}.isDefault());
	CHECK(!(Settings{.mode = Mode::PRESET}.isDefault()));
	CHECK(!(Settings{.pitch = 0}.isDefault()));
}
