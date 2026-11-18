#include "CppUTest/TestHarness.h"
#include "storage/resume_position_record.h"
#include <cstring>

using namespace deluge::resume_position;

namespace {
Record sealed(uint32_t sequence, const char* dir, const char* name, bool arrangementMode, int32_t pos) {
	Record record;
	record.sequence = sequence;
	record.songKey = songKey(dir, name);
	record.arrangement = arrangementMode ? 1 : 0;
	record.pos = pos;
	seal(record);
	return record;
}
} // namespace

TEST_GROUP(ResumePositionRecord){};

TEST(ResumePositionRecord, aSealedRecordIsValidAndSurvivesTheCard) {
	const Record written = sealed(7, "SONGS", "LIVE SET", true, 4608);
	// What the firmware does: the bytes go to the card and come back into a fresh record after power-on
	char card[sizeof(Record)];
	memcpy(card, &written, sizeof(Record));
	Record readBack{};
	memcpy(&readBack, card, sizeof(Record));
	CHECK(isValid(readBack));
	LONGS_EQUAL(4608, readBack.pos);
	CHECK(appliesTo(readBack, songKey("SONGS", "LIVE SET"), true));
}

TEST(ResumePositionRecord, aSlotNeverWrittenOrCutShortIsNotValid) {
	Record empty{};
	empty.magic = 0;
	CHECK_FALSE(isValid(empty));

	// Power went part-way through the write: only the first bytes of the new record landed over the old one
	const Record old = sealed(3, "SONGS", "A", false, 100);
	const Record next = sealed(5, "SONGS", "A", false, 96000);
	for (size_t landed = 1; landed < sizeof(Record); landed++) {
		Record torn = old;
		memcpy(&torn, &next, landed);
		const bool sameAsOld = !memcmp(&torn, &old, sizeof(Record));
		// Never a mix of the two taken for a record: it reads as the old one whole, or as nothing
		CHECK(sameAsOld || !isValid(torn));
	}
}

TEST(ResumePositionRecord, aChangedByteIsCaught) {
	Record record = sealed(1, "SONGS", "A", false, 100);
	record.pos = 101;
	CHECK_FALSE(isValid(record));
}

TEST(ResumePositionRecord, theNewestValidSlotWins) {
	Record slots[kNumSlots] = {sealed(8, "SONGS", "A", false, 10), sealed(9, "SONGS", "A", false, 20)};
	LONGS_EQUAL(1, newestValidSlot(slots));
	slots[1].pos++; // the newer one is damaged: fall back to the older
	LONGS_EQUAL(0, newestValidSlot(slots));
	slots[0].magic = 0;
	LONGS_EQUAL(-1, newestValidSlot(slots));
}

TEST(ResumePositionRecord, writesNeverGoToTheNewestValidSlot) {
	LONGS_EQUAL(0, slotToWrite(-1));
	LONGS_EQUAL(1, slotToWrite(0));
	LONGS_EQUAL(0, slotToWrite(1));

	// A run of writes with the power cut during any one of them always leaves the one before readable
	Record slots[kNumSlots]{};
	slots[0].magic = 0;
	slots[1].magic = 0;
	uint32_t sequence = 0;
	for (int32_t pos = 100; pos < 2000; pos += 100) {
		const int32_t newest = newestValidSlot(slots);
		const int32_t target = slotToWrite(newest);
		const Record before = newest >= 0 ? slots[newest] : Record{};
		// cut: the target slot is garbage
		Record saved = slots[target];
		slots[target].checksum ^= 0x5A5A5A5A;
		slots[target].pos = -1;
		if (newest >= 0) {
			LONGS_EQUAL(newest, newestValidSlot(slots));
			LONGS_EQUAL(before.pos, slots[newestValidSlot(slots)].pos);
		}
		slots[target] = saved;
		// and the write that completes
		slots[target] = sealed(++sequence, "SONGS", "A", false, pos);
		LONGS_EQUAL(target, newestValidSlot(slots));
		LONGS_EQUAL(pos, slots[newestValidSlot(slots)].pos);
	}
}

TEST(ResumePositionRecord, onlyForTheSameSongAndMode) {
	const Record record = sealed(1, "SONGS/Live", "Set 1", true, 500);
	CHECK(appliesTo(record, songKey("SONGS/Live", "Set 1"), true));
	CHECK(appliesTo(record, songKey("songs/live", "SET 1"), true)); // the card doesn't tell case apart
	CHECK_FALSE(appliesTo(record, songKey("SONGS/Live", "Set 2"), true));
	CHECK_FALSE(appliesTo(record, songKey("SONGS", "Set 1"), true));
	CHECK_FALSE(appliesTo(record, songKey("SONGS/Live", "Set 1"), false)); // kept in the arranger, playing song mode
}

TEST(ResumePositionRecord, folderAndNameDontRunTogether) {
	CHECK(songKey("SONGS", "AB") != songKey("SONGSA", "B"));
}

TEST(ResumePositionRecord, theStartOfTheSongIsNothingToResume) {
	CHECK_FALSE(appliesTo(sealed(1, "SONGS", "A", false, 0), songKey("SONGS", "A"), false));
}

TEST(ResumePositionRecord, positionsStayInRange) {
	LONGS_EQUAL(0, foldPosition(-5));
	LONGS_EQUAL(12345, foldPosition(12345));
	// Clip lengths that divide the fold keep their place: 2^31 + 96 ticks is 96 ticks into any power-of-two clip
	LONGS_EQUAL(96, foldPosition((int64_t{1} << 31) + 96));
	CHECK(foldPosition(int64_t{1} << 40) >= 0);
}
