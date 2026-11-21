#include "CppUTest/TestHarness.h"
#include "io/usb_storage/storage_descriptors.h"
#include "io/usb_storage/storage_device.h"
#include "usb_storage_ram_disk.h"
#include <cstring>
#include <vector>

using namespace deluge::usb_storage;
using namespace usb_storage_test;

namespace {

/// Records what the device asks of the bulk endpoints.
class FakePort : public StoragePort {
public:
	enum class Asked { NOTHING, RECEIVE, SEND, STALL_IN, STALL_BOTH };
	void receive(uint8_t* data, uint32_t length) override {
		asked = Asked::RECEIVE;
		buffer = data;
		this->length = length;
	}
	void send(const uint8_t* data, uint32_t length) override {
		asked = Asked::SEND;
		lastSent.assign(data, data + length);
	}
	void stallIn() override { asked = Asked::STALL_IN; }
	void stallBoth() override { asked = Asked::STALL_BOTH; }

	Asked asked = Asked::NOTHING;
	uint8_t* buffer = nullptr;
	uint32_t length = 0;
	std::vector<uint8_t> lastSent;
};

struct Rig {
	RamDisk ram;
	FakePort port;
	uint8_t staging[kStagingSize] = {};
	StorageDevice device{ram, port, staging, kStagingSize};
	uint32_t tag = 1;

	/// Sends a command with no data stage and returns the status byte of its status wrapper.
	uint8_t command(std::vector<uint8_t> block) { return exchange(block, 0, true).status; }

	struct Reply {
		std::vector<uint8_t> data;
		uint8_t status = 0xFF;
	};

	/// Sends a command, collects the data it sends, and follows it to the status wrapper.
	Reply exchange(std::vector<uint8_t> block, uint32_t dataLength, bool in) {
		Reply reply;
		CHECK(port.asked == FakePort::Asked::RECEIVE);
		uint8_t wrapper[kCommandBlockWrapperSize] = {'U', 'S', 'B', 'C'};
		std::memcpy(&wrapper[4], &tag, 4);
		tag++;
		std::memcpy(&wrapper[8], &dataLength, 4);
		wrapper[12] = in ? 0x80 : 0x00;
		wrapper[14] = static_cast<uint8_t>(block.size());
		std::memcpy(&wrapper[15], block.data(), block.size());
		std::memcpy(port.buffer, wrapper, sizeof(wrapper));
		device.received(sizeof(wrapper));
		for (int guard = 0; guard < 100; guard++) {
			if (port.asked == FakePort::Asked::STALL_IN) {
				device.inHaltCleared();
			}
			else if (port.asked == FakePort::Asked::SEND) {
				bool isStatus = port.lastSent.size() == kCommandStatusWrapperSize
				                && std::memcmp(port.lastSent.data(), "USBS", 4) == 0;
				if (isStatus) {
					reply.status = port.lastSent[12];
					device.sent();
					return reply;
				}
				reply.data.insert(reply.data.end(), port.lastSent.begin(), port.lastSent.end());
				device.sent();
			}
			else {
				break;
			}
		}
		FAIL("no status wrapper");
		return reply;
	}
};

} // namespace

TEST_GROUP(UsbStorageDevice){};

TEST(UsbStorageDevice, nothingHappensBeforeASession) {
	Rig rig;
	rig.device.configured();
	rig.device.received(31);
	CHECK(rig.port.asked == FakePort::Asked::NOTHING);
	CHECK(rig.device.haltMayBeCleared());
}

TEST(UsbStorageDevice, beginIsRefusedLikeTheSession) {
	Rig rig;
	CHECK(rig.device.begin(false, false) == EntryRefusal::NO_CARD);
	CHECK(rig.device.begin(true, true) == EntryRefusal::RECORDING);
	CHECK_FALSE(rig.device.session().hostOwnsCard());
}

TEST(UsbStorageDevice, configuredWaitsForACommand) {
	Rig rig;
	rig.device.begin(true, false);
	CHECK(rig.device.session().state() == SessionState::WAITING_FOR_HOST);
	rig.device.configured();
	CHECK(rig.port.asked == FakePort::Asked::RECEIVE);
	LONGS_EQUAL(kCommandBlockWrapperSize, rig.port.length);
	CHECK(rig.device.session().state() == SessionState::CONNECTED);
}

TEST(UsbStorageDevice, readingBlocksMeansTheCardIsInUse) {
	Rig rig;
	rig.device.begin(true, false);
	rig.device.configured();
	LONGS_EQUAL(0, rig.command({0x00, 0, 0, 0, 0, 0})); // TEST UNIT READY
	CHECK(rig.device.session().state() == SessionState::CONNECTED);

	Rig::Reply read = rig.exchange({0x28, 0, 0, 0, 0, 2, 0, 0, 3, 0}, 3 * kBlockSize, true);
	LONGS_EQUAL(0, read.status);
	CHECK(read.data.size() == 3 * kBlockSize);
	CHECK(std::memcmp(read.data.data(), &rig.ram.bytes[2 * kBlockSize], 3 * kBlockSize) == 0);
	CHECK(rig.device.session().state() == SessionState::MOUNTED);
}

TEST(UsbStorageDevice, ejectReachesTheSessionAndANewSessionStartsFresh) {
	Rig rig;
	rig.device.begin(true, false);
	rig.device.configured();
	LONGS_EQUAL(0, rig.command({0x1E, 0, 0, 0, 1, 0})); // prevent removal: mounted
	CHECK(rig.device.session().state() == SessionState::MOUNTED);
	LONGS_EQUAL(0, rig.command({0x1B, 0, 0, 0, 2, 0})); // eject
	CHECK(rig.device.session().state() == SessionState::EJECTED);
	CHECK(rig.device.session().backPressed() == BackAnswer::LEAVE);
	LONGS_EQUAL(1, rig.command({0x00, 0, 0, 0, 0, 0})); // the medium is gone for this host

	rig.device.end();
	CHECK_FALSE(rig.device.session().hostOwnsCard());
	rig.device.begin(true, false);
	rig.device.configured();
	LONGS_EQUAL(0, rig.command({0x00, 0, 0, 0, 0, 0})); // a new session has its medium back
}

TEST(UsbStorageDevice, aBrokenCommandKeepsTheHaltUntilReset) {
	Rig rig;
	rig.device.begin(true, false);
	rig.device.configured();
	std::memset(rig.port.buffer, 0, kCommandBlockWrapperSize);
	rig.device.received(kCommandBlockWrapperSize);
	CHECK(rig.port.asked == FakePort::Asked::STALL_BOTH);
	CHECK_FALSE(rig.device.haltMayBeCleared());

	rig.device.massStorageReset();
	CHECK(rig.device.haltMayBeCleared());
	CHECK(rig.port.asked == FakePort::Asked::RECEIVE);
	LONGS_EQUAL(0, rig.command({0x00, 0, 0, 0, 0, 0}));
}

TEST(UsbStorageDevice, aBusResetMidCommandStartsOver) {
	Rig rig;
	rig.device.begin(true, false);
	rig.device.configured();
	rig.exchange({0x28, 0, 0, 0, 0, 0, 0, 0, 1, 0}, kBlockSize, true);
	rig.device.hostGone();
	CHECK(rig.device.session().state() == SessionState::DISCONNECTED);
	CHECK(rig.device.session().wasCutOffWhileMounted());
	rig.device.configured();
	CHECK(rig.port.asked == FakePort::Asked::RECEIVE);
	LONGS_EQUAL(kCommandBlockWrapperSize, rig.port.length);
	CHECK(rig.device.session().state() == SessionState::CONNECTED);
}

TEST_GROUP(UsbStorageDescriptors){};

TEST(UsbStorageDescriptors, deviceDescriptorNamesTheSerialString) {
	LONGS_EQUAL(18, g_storage_device[0]);
	LONGS_EQUAL(1, g_storage_device[1]);
	LONGS_EQUAL(64, g_storage_device[7]);
	LONGS_EQUAL(0xD0, g_storage_device[8]);
	LONGS_EQUAL(0x16, g_storage_device[9]);
	LONGS_EQUAL(3, g_storage_device[16]); // iSerialNumber
	LONGS_EQUAL(1, g_storage_device[17]);
}

namespace {

/// Checks one configuration: a single Bulk-Only SCSI interface whose two bulk endpoints carry `packetSize`.
void checkConfiguration(const uint8_t* config, int descriptorType, int packetSize) {
	LONGS_EQUAL(descriptorType, config[1]);
	LONGS_EQUAL(USB_STORAGE_CONFIGURATION_LENGTH, config[2] | (config[3] << 8));
	LONGS_EQUAL(1, config[4]); // bNumInterfaces

	// Walk the descriptors by their own lengths
	int endpoints = 0;
	uint8_t addresses[2] = {};
	for (int offset = 0; offset < USB_STORAGE_CONFIGURATION_LENGTH; offset += config[offset]) {
		CHECK(config[offset] > 0);
		if (config[offset + 1] == 4) { // interface
			LONGS_EQUAL(2, config[offset + 4]);
			LONGS_EQUAL(0x08, config[offset + 5]);
			LONGS_EQUAL(0x06, config[offset + 6]);
			LONGS_EQUAL(0x50, config[offset + 7]);
		}
		if (config[offset + 1] == 5) { // endpoint
			CHECK(endpoints < 2);
			addresses[endpoints++] = config[offset + 2];
			LONGS_EQUAL(0x02, config[offset + 3]); // bulk
			LONGS_EQUAL(packetSize, config[offset + 4] | (config[offset + 5] << 8));
		}
	}
	LONGS_EQUAL(2, endpoints);
	// OUT first: the driver hands its pipe rows out in descriptor order. IN on an even number: its send path breaks
	// on odd ones.
	LONGS_EQUAL(USB_STORAGE_ENDPOINT_OUT, addresses[0]);
	LONGS_EQUAL(USB_STORAGE_ENDPOINT_IN, addresses[1]);
	LONGS_EQUAL(0, (USB_STORAGE_ENDPOINT_IN & 0x0F) % 2);
}

} // namespace

TEST(UsbStorageDescriptors, fullSpeedConfigurationIsOneBulkOnlyScsiInterface) {
	checkConfiguration(g_storage_configuration, 2, USB_STORAGE_FULL_SPEED_PACKET_SIZE);
}

TEST(UsbStorageDescriptors, highSpeedConfigurationDiffersOnlyInTypeAndPacketSize) {
	// It starts as the "other speed" one; the driver swaps the two type bytes when the bus settles on High Speed
	checkConfiguration(g_storage_configuration_high_speed, 7, USB_STORAGE_HIGH_SPEED_PACKET_SIZE);
}

TEST(UsbStorageDescriptors, qualifierMatchesTheDeviceDescriptor) {
	LONGS_EQUAL(USB_STORAGE_QUALIFIER_LENGTH, g_storage_qualifier[0]);
	LONGS_EQUAL(6, g_storage_qualifier[1]);
	LONGS_EQUAL(g_storage_device[2], g_storage_qualifier[2]); // bcdUSB
	LONGS_EQUAL(g_storage_device[3], g_storage_qualifier[3]);
	LONGS_EQUAL(g_storage_device[7], g_storage_qualifier[7]);  // bMaxPacketSize0
	LONGS_EQUAL(g_storage_device[17], g_storage_qualifier[8]); // bNumConfigurations
}

TEST(UsbStorageDescriptors, everyStringIndexTheDriverMayReadIsAString) {
	for (int index = 0; index < USB_STORAGE_STRING_COUNT; index++) {
		const uint8_t* string = g_storage_string_table[index];
		CHECK(string != nullptr);
		LONGS_EQUAL(3, string[1]);
		CHECK(string[0] >= 4);
		LONGS_EQUAL(0, string[0] % 2);
	}
	// Bulk-Only Transport: at least twelve serial digits
	CHECK((g_storage_string_table[g_storage_device[16]][0] - 2) / 2 >= 12);
}
