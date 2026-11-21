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
#include "io/usb_storage/bulk_only_transport.h"
#include "io/usb_storage/scsi_disk.h"
#include "io/usb_storage/storage_session.h"
#include <cstdint>
#include <optional>

namespace deluge::usb_storage {

/// The two bulk endpoints of the storage interface, as the device asks things of them. The USB layer reports the
/// outcome back through StorageDevice::received(), sent() and inHaltCleared().
class StoragePort {
public:
	virtual ~StoragePort() = default;
	/// Take up to `length` bytes from the host into `data`.
	virtual void receive(uint8_t* data, uint32_t length) = 0;
	/// Send `length` bytes from `data` to the host.
	virtual void send(const uint8_t* data, uint32_t length) = 0;
	/// Halt the IN endpoint.
	virtual void stallIn() = 0;
	/// Halt both endpoints.
	virtual void stallBoth() = 0;
};

/// One USB storage device: the session, a fresh disk and transport for each session, and the port they talk through.
/// It turns USB events into transport calls and transport steps into port calls, and keeps the session informed, so
/// the USB layer needs to know nothing of mass storage and the user interface nothing of USB.
///
/// Every method must be called from one context (the storage task), never from an interrupt: commands read and write
/// the medium inside these calls.
class StorageDevice {
public:
	/// @param medium The card.
	/// @param port The bulk endpoints.
	/// @param staging Buffer for commands and block data.
	/// @param stagingSize Its size: a multiple of kBlockSize.
	StorageDevice(BlockDevice& medium, StoragePort& port, uint8_t* staging, uint32_t stagingSize)
	    : medium_(medium), port_(port), staging_(staging), stagingSize_(stagingSize) {}

	/// Starts a session with a disk the host has not seen or ejected.
	/// @return NONE when it started; otherwise why not.
	EntryRefusal begin(bool cardPresent, bool recording);

	/// Ends the session: the card is the Deluge's again.
	void end() { session_.leave(); }

	/// The host configured the interface (also after a bus reset): wait for its first command.
	void configured();

	/// The host suspended the bus or is gone.
	void hostGone() { session_.hostGone(); }

	/// The bus resumed from suspend. The configuration and the transfer in progress are still in force.
	void resumed() { session_.hostConfigured(); }

	/// A receive finished with `length` bytes.
	void received(uint32_t length);

	/// A send finished.
	void sent();

	/// The host cleared the halt of the IN endpoint.
	void inHaltCleared();

	/// The host sent a Bulk-Only Mass Storage Reset.
	void massStorageReset();

	/// @return Whether CLEAR_FEATURE may clear a halted endpoint. After a broken command the endpoints stay halted
	/// until a Bulk-Only Mass Storage Reset.
	[[nodiscard]] bool haltMayBeCleared() const { return !transport_ || !transport_->awaitsReset(); }

	[[nodiscard]] const StorageSession& session() const { return session_; }

private:
	void perform(const TransportStep& step);

	BlockDevice& medium_;
	StoragePort& port_;
	uint8_t* staging_;
	uint32_t stagingSize_;
	StorageSession session_;
	std::optional<ScsiDisk> disk_;
	std::optional<BulkOnlyTransport> transport_;
	uint32_t blocksSeen_ = 0;
};

} // namespace deluge::usb_storage
