#include "CppUTest/TestHarness.h"
#include "storage/usb_write_progress.h"

using namespace deluge::usb_write_progress;

TEST_GROUP(UsbWriteProgress){};

TEST(UsbWriteProgress, percentRunsFromZeroToAHundred) {
	LONGS_EQUAL(0, percent(0, 1792604));
	LONGS_EQUAL(49, percent(896301, 1792604));
	LONGS_EQUAL(99, percent(1792603, 1792604));
	LONGS_EQUAL(100, percent(1792604, 1792604));
}

TEST(UsbWriteProgress, percentNeverLeavesItsRange) {
	LONGS_EQUAL(0, percent(500, 0));                  // no size announced
	LONGS_EQUAL(100, percent(900, 800));              // the host wrote more than it said
	LONGS_EQUAL(50, percent(0x80000000, 0xFFFFFFFF)); // no 32-bit overflow
}

TEST(UsbWriteProgress, firmwareImageIsABinInTheRootFolder) {
	CHECK_TRUE(isFirmwareImage("/deluge-1.3.0-remote-preset-step-02c28bc9.bin"));
	CHECK_TRUE(isFirmwareImage("DELUGE.BIN"));
	CHECK_FALSE(isFirmwareImage("/FIRMWARE BACKUP/deluge-c1_3_0.bin")); // the bootloader only looks in the root
	CHECK_FALSE(isFirmwareImage("/KITS/My Kits/Absynth.XML"));
	CHECK_FALSE(isFirmwareImage("/.bin"));
	CHECK_FALSE(isFirmwareImage(""));
}
