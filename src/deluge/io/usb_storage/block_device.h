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

#include <cstdint>

namespace deluge::usb_storage {

/// Every block is this many bytes, the SD card's sector size.
constexpr uint32_t kBlockSize = 512;

/// The medium a computer sees in USB storage mode. The firmware's implementation is the SD card; tests use a RAM disk.
class BlockDevice {
public:
	virtual ~BlockDevice() = default;

	/// @return The number of blocks on the medium; 0 when there is no medium.
	virtual uint32_t blockCount() = 0;

	/// @return Whether writes must be refused.
	virtual bool isWriteProtected() = 0;

	/// @param lba First block to read.
	/// @param count Number of blocks.
	/// @param destination Receives count * kBlockSize bytes.
	/// @return false when the medium could not be read.
	virtual bool read(uint32_t lba, uint32_t count, uint8_t* destination) = 0;

	/// @param lba First block to write.
	/// @param count Number of blocks.
	/// @param source count * kBlockSize bytes.
	/// @return false when the medium could not be written.
	virtual bool write(uint32_t lba, uint32_t count, const uint8_t* source) = 0;

	/// Makes every accepted write durable.
	/// @return false when the medium reported an error.
	virtual bool flush() = 0;
};

} // namespace deluge::usb_storage
