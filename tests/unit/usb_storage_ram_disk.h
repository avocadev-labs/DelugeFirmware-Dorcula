#pragma once

#include "io/usb_storage/block_device.h"
#include <cstring>
#include <vector>

// A disk in memory for the USB storage tests.

namespace usb_storage_test {

using deluge::usb_storage::BlockDevice;
using deluge::usb_storage::kBlockSize;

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

} // namespace usb_storage_test
