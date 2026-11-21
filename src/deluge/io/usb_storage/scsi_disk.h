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

#pragma once

#include "io/usb_storage/block_device.h"
#include <cstdint>

namespace deluge::usb_storage {

/// SCSI sense keys used by the disk.
enum class SenseKey : uint8_t {
	NO_SENSE = 0x00,
	NOT_READY = 0x02,
	MEDIUM_ERROR = 0x03,
	ILLEGAL_REQUEST = 0x05,
	DATA_PROTECT = 0x07,
};

/// Why the last command failed, as REQUEST SENSE reports it.
struct Sense {
	SenseKey key = SenseKey::NO_SENSE;
	uint8_t code = 0;      ///< additional sense code
	uint8_t qualifier = 0; ///< additional sense code qualifier

	bool operator==(const Sense&) const = default;
};

namespace sense {
constexpr Sense kNone{};
constexpr Sense kMediumNotPresent{SenseKey::NOT_READY, 0x3A, 0x00};
constexpr Sense kInvalidCommand{SenseKey::ILLEGAL_REQUEST, 0x20, 0x00};
constexpr Sense kLbaOutOfRange{SenseKey::ILLEGAL_REQUEST, 0x21, 0x00};
constexpr Sense kInvalidField{SenseKey::ILLEGAL_REQUEST, 0x24, 0x00};
constexpr Sense kWriteProtected{SenseKey::DATA_PROTECT, 0x27, 0x00};
constexpr Sense kReadError{SenseKey::MEDIUM_ERROR, 0x11, 0x00};
constexpr Sense kWriteError{SenseKey::MEDIUM_ERROR, 0x0C, 0x00};
} // namespace sense

/// What a command needs the transport to do after ScsiDisk::begin().
struct ScsiPlan {
	enum class Kind : uint8_t {
		DONE,         ///< finished, no data
		DATA_IN,      ///< `length` bytes of reply are in the reply buffer
		READ_BLOCKS,  ///< send `blocks` blocks from `lba` to the host
		WRITE_BLOCKS, ///< take `blocks` blocks for `lba` from the host
		FAILED,       ///< refused; the sense says why
	};
	Kind kind = Kind::DONE;
	uint32_t length = 0;
	uint32_t lba = 0;
	uint32_t blocks = 0;
};

/// A removable SCSI disk over a BlockDevice: the command set macOS, Windows and Linux use on a USB stick.
///
/// Once the host ejects it (START STOP UNIT with LoEj), it reports MEDIUM NOT PRESENT for good, so the host cannot
/// mount it again behind the user's back; a new ScsiDisk is made for the next storage session.
class ScsiDisk {
public:
	explicit ScsiDisk(BlockDevice& device) : device_(device) {}

	/// Starts a command.
	/// @param cdb The command block.
	/// @param cdbLength Its length, 1 to 16.
	/// @param reply Where a DATA_IN reply is written.
	/// @param replyCapacity Size of `reply`; at least 36.
	/// @return What the transport must do next.
	ScsiPlan begin(const uint8_t* cdb, uint8_t cdbLength, uint8_t* reply, uint32_t replyCapacity);

	/// Reads blocks for a READ_BLOCKS plan; a failure sets the sense.
	bool readBlocks(uint32_t lba, uint32_t count, uint8_t* destination);

	/// Writes blocks for a WRITE_BLOCKS plan; a failure sets the sense.
	bool writeBlocks(uint32_t lba, uint32_t count, const uint8_t* source);

	/// @return Whether the host has ejected the disk.
	[[nodiscard]] bool isEjected() const { return ejected_; }

	/// @return Whether the host asked that the medium stay in (PREVENT ALLOW MEDIUM REMOVAL): it is mounted.
	[[nodiscard]] bool isRemovalPrevented() const { return removalPrevented_; }

	[[nodiscard]] const Sense& sense() const { return sense_; }

	/// @return How many blocks have been read or written since the disk was made (wraps around): a change means the
	/// host is using the medium.
	[[nodiscard]] uint32_t blocksTransferred() const { return blocksTransferred_; }

private:
	[[nodiscard]] bool isReady() { return !ejected_ && device_.blockCount() > 0; }
	ScsiPlan fail(const Sense& sense);
	ScsiPlan transfer(ScsiPlan::Kind kind, const uint8_t* cdb);

	BlockDevice& device_;
	Sense sense_{};
	bool ejected_ = false;
	bool removalPrevented_ = false;
	uint32_t blocksTransferred_ = 0;
};

} // namespace deluge::usb_storage
