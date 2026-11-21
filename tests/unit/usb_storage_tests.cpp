#include "CppUTest/TestHarness.h"
#include "io/usb_storage/bulk_only_transport.h"
#include <algorithm>
#include <cstring>
#include <vector>

using namespace deluge::usb_storage;

namespace {

constexpr uint32_t kDiskBlocks = 64;
constexpr uint32_t kStagingSize = 2 * kBlockSize; // small, so block transfers take several chunks

/// A disk in memory that can be told to be missing, write-protected or faulty.
class RamDisk : public BlockDevice {
public:
	RamDisk() : bytes(kDiskBlocks * kBlockSize) {
		for (size_t i = 0; i < bytes.size(); i++) {
			bytes[i] = static_cast<uint8_t>(i * 7 + i / kBlockSize);
		}
	}
	uint32_t blockCount() override { return present ? kDiskBlocks : 0; }
	bool isWriteProtected() override { return writeProtected; }
	bool read(uint32_t lba, uint32_t count, uint8_t* destination) override {
		if (failReads) {
			return false;
		}
		std::memcpy(destination, &bytes[lba * kBlockSize], count * kBlockSize);
		return true;
	}
	bool write(uint32_t lba, uint32_t count, const uint8_t* source) override {
		if (failWrites) {
			return false;
		}
		std::memcpy(&bytes[lba * kBlockSize], source, count * kBlockSize);
		return true;
	}
	bool flush() override {
		flushes++;
		return true;
	}

	std::vector<uint8_t> bytes;
	bool present = true;
	bool writeProtected = false;
	bool failReads = false;
	bool failWrites = false;
	int flushes = 0;
};

/// What the host saw of one command.
struct Outcome {
	std::vector<uint8_t> dataIn;
	bool inStalled = false;
	bool bothStalled = false;
	uint8_t status = 0xFF;
	uint32_t residue = 0;
	uint32_t tag = 0;
};

/// Plays the host: sends a command, moves the data the transport asks for, and collects the status.
struct Host {
	RamDisk ram;
	ScsiDisk disk{ram};
	uint8_t staging[kStagingSize] = {};
	BulkOnlyTransport transport{disk, staging, kStagingSize};
	TransportStep step = transport.start();
	uint32_t nextTag = 0x1000;

	Outcome run(std::vector<uint8_t> command, uint32_t dataLength, bool in, const std::vector<uint8_t>& dataOut = {}) {
		uint8_t wrapper[kCommandBlockWrapperSize] = {'U', 'S', 'B', 'C'};
		uint32_t tag = nextTag++;
		std::memcpy(&wrapper[4], &tag, 4);
		std::memcpy(&wrapper[8], &dataLength, 4);
		wrapper[12] = in ? 0x80 : 0x00;
		wrapper[14] = static_cast<uint8_t>(command.size());
		std::memcpy(&wrapper[15], command.data(), command.size());
		return deliver(wrapper, sizeof(wrapper), dataOut);
	}

	/// Sends raw bytes as the command wrapper, then follows the transport until it waits for the next command.
	Outcome deliver(const uint8_t* wrapper, uint32_t wrapperLength, const std::vector<uint8_t>& dataOut = {}) {
		Outcome outcome;
		CHECK(step.action == TransportAction::RECEIVE);
		std::memcpy(step.data, wrapper, wrapperLength);
		step = transport.received(wrapperLength);
		size_t outOffset = 0;
		for (int guard = 0; guard < 1000; guard++) {
			switch (step.action) {
			case TransportAction::SEND:
				if (step.data != staging) { // the status wrapper
					LONGS_EQUAL(kCommandStatusWrapperSize, step.length);
					CHECK(std::memcmp(step.data, "USBS", 4) == 0);
					std::memcpy(&outcome.tag, &step.data[4], 4);
					std::memcpy(&outcome.residue, &step.data[8], 4);
					outcome.status = step.data[12];
					step = transport.sent();
					return outcome;
				}
				outcome.dataIn.insert(outcome.dataIn.end(), step.data, step.data + step.length);
				step = transport.sent();
				break;
			case TransportAction::RECEIVE: {
				uint32_t length = static_cast<uint32_t>(std::min<size_t>(step.length, dataOut.size() - outOffset));
				std::memcpy(step.data, dataOut.data() + outOffset, length);
				outOffset += length;
				step = transport.received(length);
				break;
			}
			case TransportAction::STALL_IN:
				outcome.inStalled = true;
				step = transport.inHaltCleared();
				break;
			case TransportAction::STALL_BOTH:
				outcome.bothStalled = true;
				return outcome;
			}
		}
		FAIL("the transport never reached the status stage");
		return outcome;
	}

	Sense requestSense() {
		Outcome outcome = run({0x03, 0, 0, 0, 18, 0}, 18, true);
		LONGS_EQUAL(18, outcome.dataIn.size());
		return {static_cast<SenseKey>(outcome.dataIn[2]), outcome.dataIn[12], outcome.dataIn[13]};
	}
};

std::vector<uint8_t> read10(uint32_t lba, uint16_t blocks) {
	return {0x28,
	        0,
	        static_cast<uint8_t>(lba >> 24),
	        static_cast<uint8_t>(lba >> 16),
	        static_cast<uint8_t>(lba >> 8),
	        static_cast<uint8_t>(lba),
	        0,
	        static_cast<uint8_t>(blocks >> 8),
	        static_cast<uint8_t>(blocks),
	        0};
}

std::vector<uint8_t> write10(uint32_t lba, uint16_t blocks) {
	std::vector<uint8_t> command = read10(lba, blocks);
	command[0] = 0x2A;
	return command;
}

constexpr uint8_t kPassed = 0, kFailed = 1, kPhaseError = 2;

} // namespace

TEST_GROUP(UsbStorage){};

TEST(UsbStorage, inquiryDescribesARemovableDisk) {
	Host host;
	Outcome outcome = host.run({0x12, 0, 0, 0, 36, 0}, 36, true);
	LONGS_EQUAL(kPassed, outcome.status);
	LONGS_EQUAL(0, outcome.residue);
	LONGS_EQUAL(0x1000, outcome.tag);
	LONGS_EQUAL(36, outcome.dataIn.size());
	LONGS_EQUAL(0x00, outcome.dataIn[0]); // direct-access device
	LONGS_EQUAL(0x80, outcome.dataIn[1]); // removable
	CHECK(std::memcmp(&outcome.dataIn[16], "Deluge SD card  ", 16) == 0);
}

TEST(UsbStorage, readCapacityReportsLastBlockAndBlockSize) {
	Host host;
	Outcome outcome = host.run({0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 8, true);
	LONGS_EQUAL(kPassed, outcome.status);
	const std::vector<uint8_t> expected = {0, 0, 0, kDiskBlocks - 1, 0, 0, 2, 0};
	CHECK(outcome.dataIn == expected);
}

TEST(UsbStorage, readMovesBlocksInChunks) {
	Host host;
	Outcome outcome = host.run(read10(3, 5), 5 * kBlockSize, true);
	LONGS_EQUAL(kPassed, outcome.status);
	LONGS_EQUAL(0, outcome.residue);
	LONGS_EQUAL(5 * kBlockSize, outcome.dataIn.size());
	CHECK(std::memcmp(outcome.dataIn.data(), &host.ram.bytes[3 * kBlockSize], 5 * kBlockSize) == 0);
	CHECK_FALSE(outcome.inStalled);
}

TEST(UsbStorage, writeStoresBlocksInChunks) {
	Host host;
	std::vector<uint8_t> data(5 * kBlockSize);
	for (size_t i = 0; i < data.size(); i++) {
		data[i] = static_cast<uint8_t>(0xA5 ^ i);
	}
	Outcome outcome = host.run(write10(10, 5), 5 * kBlockSize, false, data);
	LONGS_EQUAL(kPassed, outcome.status);
	LONGS_EQUAL(0, outcome.residue);
	CHECK(std::memcmp(&host.ram.bytes[10 * kBlockSize], data.data(), data.size()) == 0);
}

TEST(UsbStorage, writeProtectedDiskRefusesWritesAndSaysWhy) {
	Host host;
	host.ram.writeProtected = true;
	std::vector<uint8_t> before = host.ram.bytes;
	Outcome modeSense = host.run({0x1A, 0, 0x3F, 0, 192, 0}, 192, true);
	LONGS_EQUAL(4, modeSense.dataIn.size());
	LONGS_EQUAL(0x80, modeSense.dataIn[2]);
	LONGS_EQUAL(188, modeSense.residue);

	Outcome outcome = host.run(write10(0, 2), 2 * kBlockSize, false, std::vector<uint8_t>(2 * kBlockSize, 0xEE));
	LONGS_EQUAL(kFailed, outcome.status);
	CHECK(host.ram.bytes == before);
	CHECK(host.requestSense() == sense::kWriteProtected);
	CHECK(host.requestSense() == sense::kNone); // reported once
}

TEST(UsbStorage, readPastTheEndFailsWithAHaltedInEndpoint) {
	Host host;
	Outcome outcome = host.run(read10(kDiskBlocks - 1, 2), 2 * kBlockSize, true);
	LONGS_EQUAL(kFailed, outcome.status);
	LONGS_EQUAL(2 * kBlockSize, outcome.residue);
	CHECK(outcome.inStalled);
	CHECK(outcome.dataIn.empty());
	CHECK(host.requestSense() == sense::kLbaOutOfRange);
}

TEST(UsbStorage, unknownCommandFails) {
	Host host;
	Outcome outcome = host.run({0xA0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0, false);
	LONGS_EQUAL(kFailed, outcome.status);
	CHECK(host.requestSense() == sense::kInvalidCommand);
}

TEST(UsbStorage, ejectFlushesAndTheMediumStaysGone) {
	Host host;
	LONGS_EQUAL(kPassed, host.run({0x1E, 0, 0, 0, 1, 0}, 0, false).status); // prevent removal = mounted
	CHECK(host.disk.isRemovalPrevented());
	LONGS_EQUAL(kPassed, host.run({0x1B, 0, 0, 0, 0x02, 0}, 0, false).status); // eject
	LONGS_EQUAL(1, host.ram.flushes);
	CHECK(host.disk.isEjected());
	CHECK_FALSE(host.disk.isRemovalPrevented());

	LONGS_EQUAL(kFailed, host.run({0x00, 0, 0, 0, 0, 0}, 0, false).status);
	CHECK(host.requestSense() == sense::kMediumNotPresent);
	LONGS_EQUAL(kFailed, host.run(read10(0, 1), kBlockSize, true).status);
	LONGS_EQUAL(kPassed, host.run({0x1B, 0, 0, 0, 0x03, 0}, 0, false).status); // a load request does not bring it back
	CHECK(host.disk.isEjected());
}

TEST(UsbStorage, missingMediumIsNotReady) {
	Host host;
	host.ram.present = false;
	LONGS_EQUAL(kFailed, host.run({0x00, 0, 0, 0, 0, 0}, 0, false).status);
	LONGS_EQUAL(kFailed, host.run({0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 8, true).status);
	CHECK(host.requestSense() == sense::kMediumNotPresent);
}

TEST(UsbStorage, synchronizeCacheFlushes) {
	Host host;
	LONGS_EQUAL(kPassed, host.run({0x35, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0, false).status);
	LONGS_EQUAL(1, host.ram.flushes);
}

TEST(UsbStorage, mediumErrorsFailTheCommand) {
	Host host;
	host.ram.failReads = true;
	Outcome read = host.run(read10(0, 4), 4 * kBlockSize, true);
	LONGS_EQUAL(kFailed, read.status);
	LONGS_EQUAL(4 * kBlockSize, read.residue);
	CHECK(read.inStalled);
	CHECK(host.requestSense() == sense::kReadError);

	host.ram.failWrites = true;
	Outcome write = host.run(write10(0, 4), 4 * kBlockSize, false, std::vector<uint8_t>(4 * kBlockSize, 1));
	LONGS_EQUAL(kFailed, write.status);
	CHECK(host.requestSense() == sense::kWriteError);
}

TEST(UsbStorage, brokenCommandWrapperHaltsUntilReset) {
	Host host;
	uint8_t wrapper[kCommandBlockWrapperSize] = {'N', 'O', 'P', 'E'};
	CHECK(host.deliver(wrapper, sizeof(wrapper)).bothStalled);
	CHECK(host.transport.inHaltCleared().action == TransportAction::STALL_BOTH); // clearing a halt is not enough

	host.step = host.transport.massStorageReset();
	LONGS_EQUAL(kPassed, host.run({0x00, 0, 0, 0, 0, 0}, 0, false).status);

	uint8_t shortWrapper[10] = {'U', 'S', 'B', 'C'};
	CHECK(host.deliver(shortWrapper, sizeof(shortWrapper)).bothStalled);
}

TEST(UsbStorage, directionMismatchIsAPhaseError) {
	Host host;
	// The host announces data for the device, but INQUIRY sends data to the host.
	Outcome outcome = host.run({0x12, 0, 0, 0, 36, 0}, 36, false, std::vector<uint8_t>(36, 0));
	LONGS_EQUAL(kPhaseError, outcome.status);
	// And the other way round: a write the host wants to read from.
	Outcome write = host.run(write10(0, 1), kBlockSize, true);
	LONGS_EQUAL(kPhaseError, write.status);
	CHECK(write.inStalled);
}

TEST(UsbStorage, hostAnnouncingTooLittleGetsAPhaseError) {
	Host host;
	std::vector<uint8_t> before = host.ram.bytes;
	Outcome outcome = host.run(read10(0, 4), 2 * kBlockSize, true);
	LONGS_EQUAL(kPhaseError, outcome.status);
	LONGS_EQUAL(2 * kBlockSize, outcome.dataIn.size());
	CHECK(host.ram.bytes == before);
}

TEST(UsbStorage, hostAnnouncingTooMuchGetsTheResidue) {
	Host host;
	Outcome outcome = host.run(read10(0, 1), 3 * kBlockSize, true);
	LONGS_EQUAL(kPassed, outcome.status);
	LONGS_EQUAL(2 * kBlockSize, outcome.residue);
	LONGS_EQUAL(kBlockSize, outcome.dataIn.size());
	CHECK(outcome.inStalled);
}
