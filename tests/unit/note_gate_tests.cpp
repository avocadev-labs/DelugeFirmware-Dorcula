#include "CppUTest/TestHarness.h"
#include "model/note/note.h"

namespace {
constexpr uint8_t kTestDefaultLift = 64;
}

TEST_GROUP(NoteGate){};

TEST(NoteGate, setLiftClearsGateSoNewNotesStartUngated) {
	Note note;
	note.setLiftAndGate(0xFF); // as if the memory was uninitialised
	note.setLift(100);
	CHECK_FALSE(note.isGated());
	LONGS_EQUAL(100, note.getLift());
}

TEST(NoteGate, gateFlagDoesNotLeakIntoLiftVelocity) {
	Note note;
	note.setLift(127);
	note.setGated(true);
	CHECK_TRUE(note.isGated());
	LONGS_EQUAL(127, note.getLift());
	note.setGated(false);
	CHECK_FALSE(note.isGated());
	LONGS_EQUAL(127, note.getLift());
}

TEST(NoteGate, copyingLiftAndGateKeepsBoth) {
	Note source;
	source.setLift(90);
	source.setGated(true);
	Note copy;
	copy.setLiftAndGate(source.getLiftAndGate());
	CHECK_TRUE(copy.isGated());
	LONGS_EQUAL(90, copy.getLift());
}

TEST(NoteGate, fileByteKeepsGateAndDefaultsMissingLift) {
	LONGS_EQUAL(70, Note::liftAndGateFromFile(70, kTestDefaultLift));
	LONGS_EQUAL(kTestDefaultLift, Note::liftAndGateFromFile(0, kTestDefaultLift));
	LONGS_EQUAL(Note::kGateFlag | 70, Note::liftAndGateFromFile(Note::kGateFlag | 70, kTestDefaultLift));
	LONGS_EQUAL(Note::kGateFlag | kTestDefaultLift, Note::liftAndGateFromFile(Note::kGateFlag, kTestDefaultLift));
}
