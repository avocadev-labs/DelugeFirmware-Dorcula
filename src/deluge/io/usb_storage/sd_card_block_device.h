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

namespace deluge::usb_storage {

/// The Deluge's SD card as the medium of USB storage mode. It only works while the computer owns the card
/// (cardGiveToHost in storage/card_ownership.h): the disk layer refuses the sector calls otherwise.
class SdCardBlockDevice final : public BlockDevice {
public:
	/// @param readOnly Report the card as write-protected whatever its switch says, and refuse writes. Used until
	/// writing has been proven on hardware.
	explicit SdCardBlockDevice(bool readOnly) : readOnly_(readOnly) {}

	uint32_t blockCount() override;
	bool isWriteProtected() override;
	bool read(uint32_t lba, uint32_t count, uint8_t* destination) override;
	bool write(uint32_t lba, uint32_t count, const uint8_t* source) override;

	/// Writes go straight to the card: there is nothing held back to flush.
	bool flush() override { return true; }

private:
	bool readOnly_;
};

} // namespace deluge::usb_storage
