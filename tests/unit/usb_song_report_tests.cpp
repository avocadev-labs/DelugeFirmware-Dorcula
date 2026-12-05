#include "CppUTest/TestHarness.h"
#include "model/usb_song_report.h"
#include <cstring>
#include <string>

using namespace UsbSongReport;

TEST_GROUP(UsbSongReportName){};

TEST(UsbSongReportName, plainNamePassesThrough) {
	char out[kMaxNameChars + 1];
	copyJsonSafe("BASS 2", out, sizeof(out));
	STRCMP_EQUAL("BASS 2", out);
}

TEST(UsbSongReportName, nullIsEmpty) {
	char out[8] = "junk";
	copyJsonSafe(nullptr, out, sizeof(out));
	STRCMP_EQUAL("", out);
}

// A quote or backslash would end the JSON string early, and a byte over 0x7F cannot travel inside sysex at all.
TEST(UsbSongReportName, unsafeCharactersBecomeQuestionMarks) {
	char out[kMaxNameChars + 1];
	copyJsonSafe("a\"b\\c\n\xC3\xA9", out, sizeof(out));
	STRCMP_EQUAL("a?b?c???", out);
}

TEST(UsbSongReportName, longNamesAreCutAtTheLimit) {
	std::string longName(kMaxNameChars + 10, 'x');
	char out[kMaxNameChars + 20];
	copyJsonSafe(longName.c_str(), out, sizeof(out));
	LONGS_EQUAL(kMaxNameChars, strlen(out));
}

TEST(UsbSongReportName, smallBufferIsNeverOverrun) {
	char out[4];
	copyJsonSafe("KICK", out, sizeof(out));
	STRCMP_EQUAL("KIC", out);
}

TEST_GROUP(UsbSongReportHash){};

TEST(UsbSongReportHash, matchesFnv1aReference) {
	// Published FNV-1a 32-bit value for "a".
	UNSIGNED_LONGS_EQUAL(0xE40C292Cu, hashBytes(kHashSeed, "a", 1));
}

TEST(UsbSongReportHash, routingChangeChangesHash) {
	uint16_t before = 1 << 1;
	uint16_t after = 1 << 9;
	CHECK(hashBytes(kHashSeed, &before, sizeof(before)) != hashBytes(kHashSeed, &after, sizeof(after)));
}
