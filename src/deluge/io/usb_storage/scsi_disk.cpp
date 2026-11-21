/*
 * Copyright © 2026 Synthstrom Audible Limited
 *
 * This file is part of The Synthstrom Audible Deluge Firmware.
 *
 * The Synthstrom Audible Deluge Firmware is free software: you can redistribute it and/or modify it under the
 * terms of the GNU General Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <https://www.gnu.org/licenses/>.
 */

#include "io/usb_storage/scsi_disk.h"
#include <algorithm>
#include <cstring>

namespace deluge::usb_storage {

namespace {

// Operation codes (SPC-4 / SBC-3)
constexpr uint8_t kTestUnitReady = 0x00;
constexpr uint8_t kRequestSense = 0x03;
constexpr uint8_t kInquiry = 0x12;
constexpr uint8_t kModeSense6 = 0x1A;
constexpr uint8_t kStartStopUnit = 0x1B;
constexpr uint8_t kPreventAllowMediumRemoval = 0x1E;
constexpr uint8_t kReadFormatCapacities = 0x23;
constexpr uint8_t kReadCapacity10 = 0x25;
constexpr uint8_t kRead10 = 0x28;
constexpr uint8_t kWrite10 = 0x2A;
constexpr uint8_t kVerify10 = 0x2F;
constexpr uint8_t kSynchronizeCache10 = 0x35;
constexpr uint8_t kModeSense10 = 0x5A;

constexpr uint32_t kInquiryLength = 36;
constexpr uint32_t kSenseLength = 18;

uint32_t readBE32(const uint8_t* bytes) {
	return (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) | (uint32_t{bytes[2]} << 8) | uint32_t{bytes[3]};
}

uint32_t readBE16(const uint8_t* bytes) {
	return (uint32_t{bytes[0]} << 8) | uint32_t{bytes[1]};
}

void writeBE32(uint8_t* bytes, uint32_t value) {
	bytes[0] = static_cast<uint8_t>(value >> 24);
	bytes[1] = static_cast<uint8_t>(value >> 16);
	bytes[2] = static_cast<uint8_t>(value >> 8);
	bytes[3] = static_cast<uint8_t>(value);
}

/// A reply of `length` bytes, cut to what the host allocated for it.
ScsiPlan dataIn(uint32_t length, uint32_t allocation) {
	return {ScsiPlan::Kind::DATA_IN, std::min(length, allocation), 0, 0};
}

} // namespace

ScsiPlan ScsiDisk::fail(const Sense& sense) {
	sense_ = sense;
	return {ScsiPlan::Kind::FAILED, 0, 0, 0};
}

/// READ(10) and WRITE(10) share their layout: LBA in bytes 2-5, block count in bytes 7-8.
ScsiPlan ScsiDisk::transfer(ScsiPlan::Kind kind, const uint8_t* cdb) {
	if (!isReady()) {
		return fail(sense::kMediumNotPresent);
	}
	if (kind == ScsiPlan::Kind::WRITE_BLOCKS && device_.isWriteProtected()) {
		return fail(sense::kWriteProtected);
	}
	uint32_t lba = readBE32(&cdb[2]);
	uint32_t blocks = readBE16(&cdb[7]);
	uint32_t total = device_.blockCount();
	if (lba > total || blocks > total - lba) {
		return fail(sense::kLbaOutOfRange);
	}
	if (blocks == 0) {
		return {ScsiPlan::Kind::DONE, 0, 0, 0};
	}
	return {kind, 0, lba, blocks};
}

ScsiPlan ScsiDisk::begin(const uint8_t* cdb, uint8_t cdbLength, uint8_t* reply, uint32_t replyCapacity) {
	// Every command but REQUEST SENSE starts with a clean slate; REQUEST SENSE reports the previous failure.
	uint8_t operation = cdb[0];
	Sense previous = sense_;
	sense_ = sense::kNone;

	// Short blocks are padded so the fields below can be read without checking each length.
	uint8_t padded[16] = {};
	std::memcpy(padded, cdb, std::min<uint8_t>(cdbLength, sizeof(padded)));
	cdb = padded;

	switch (operation) {
	case kTestUnitReady:
	case kVerify10:
		return isReady() ? ScsiPlan{} : fail(sense::kMediumNotPresent);

	case kRequestSense:
		std::memset(reply, 0, kSenseLength);
		reply[0] = 0x70; // current error, fixed format
		reply[2] = static_cast<uint8_t>(previous.key);
		reply[7] = kSenseLength - 8; // additional length
		reply[12] = previous.code;
		reply[13] = previous.qualifier;
		return dataIn(kSenseLength, cdb[4]);

	case kInquiry:
		if (cdb[1] & 0x01) {
			// Vital product data pages are optional; hosts fall back to the standard data.
			return fail(sense::kInvalidField);
		}
		std::memset(reply, 0, kInquiryLength);
		reply[1] = 0x80;               // removable medium
		reply[2] = 0x04;               // SPC-2
		reply[3] = 0x02;               // response data format
		reply[4] = kInquiryLength - 5; // additional length
		std::memcpy(&reply[8], "Synthstr", 8);
		std::memcpy(&reply[16], "Deluge SD card  ", 16);
		std::memcpy(&reply[32], "1.00", 4);
		return dataIn(kInquiryLength, cdb[4]);

	case kModeSense6:
		std::memset(reply, 0, 4);
		reply[0] = 3; // mode data length that follows
		reply[2] = device_.isWriteProtected() ? 0x80 : 0x00;
		return dataIn(4, cdb[4]);

	case kModeSense10:
		std::memset(reply, 0, 8);
		reply[1] = 6; // mode data length that follows
		reply[3] = device_.isWriteProtected() ? 0x80 : 0x00;
		return dataIn(8, readBE16(&cdb[7]));

	case kPreventAllowMediumRemoval:
		removalPrevented_ = (cdb[4] & 0x01) != 0;
		return {};

	case kStartStopUnit: {
		bool start = (cdb[4] & 0x01) != 0;
		bool loadOrEject = (cdb[4] & 0x02) != 0;
		if (loadOrEject && !start) {
			bool flushed = device_.flush();
			ejected_ = true;
			removalPrevented_ = false;
			if (!flushed) {
				return fail(sense::kWriteError);
			}
		}
		return {};
	}

	case kReadCapacity10:
		if (!isReady()) {
			return fail(sense::kMediumNotPresent);
		}
		writeBE32(&reply[0], device_.blockCount() - 1);
		writeBE32(&reply[4], kBlockSize);
		return dataIn(8, replyCapacity);

	case kReadFormatCapacities:
		if (!isReady()) {
			return fail(sense::kMediumNotPresent);
		}
		std::memset(reply, 0, 12);
		reply[3] = 8; // capacity list length
		writeBE32(&reply[4], device_.blockCount());
		writeBE32(&reply[8], kBlockSize);
		reply[8] = 0x02; // formatted medium
		return dataIn(12, readBE16(&cdb[7]));

	case kRead10:
		return transfer(ScsiPlan::Kind::READ_BLOCKS, cdb);

	case kWrite10:
		return transfer(ScsiPlan::Kind::WRITE_BLOCKS, cdb);

	case kSynchronizeCache10:
		if (!isReady()) {
			return fail(sense::kMediumNotPresent);
		}
		return device_.flush() ? ScsiPlan{} : fail(sense::kWriteError);

	default:
		return fail(sense::kInvalidCommand);
	}
}

bool ScsiDisk::readBlocks(uint32_t lba, uint32_t count, uint8_t* destination) {
	if (device_.read(lba, count, destination)) {
		blocksTransferred_ += count;
		return true;
	}
	sense_ = sense::kReadError;
	return false;
}

bool ScsiDisk::writeBlocks(uint32_t lba, uint32_t count, const uint8_t* source) {
	if (device_.write(lba, count, source)) {
		blocksTransferred_ += count;
		return true;
	}
	sense_ = sense::kWriteError;
	return false;
}

} // namespace deluge::usb_storage
