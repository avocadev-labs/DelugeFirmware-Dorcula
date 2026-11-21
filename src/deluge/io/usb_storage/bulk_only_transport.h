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

#include "io/usb_storage/scsi_disk.h"
#include <cstdint>

namespace deluge::usb_storage {

constexpr uint32_t kCommandBlockWrapperSize = 31;
constexpr uint32_t kCommandStatusWrapperSize = 13;

/// What the USB layer must do on the two bulk endpoints.
enum class TransportAction : uint8_t {
	RECEIVE,    ///< take up to `length` bytes from the host into `data`, then call received()
	SEND,       ///< send `length` bytes from `data`, then call sent()
	STALL_IN,   ///< halt the IN endpoint; call inHaltCleared() once the host has cleared it
	STALL_BOTH, ///< halt both endpoints until the host does a Bulk-Only Mass Storage Reset
};

struct TransportStep {
	TransportAction action;
	uint8_t* data;
	uint32_t length;
};

/// USB Mass Storage Bulk-Only Transport (BOT 1.0) over a ScsiDisk, as a state machine with no USB code in it.
///
/// The USB layer does what each returned step says and reports back; every call returns the next step. Block data
/// moves through one staging buffer, a chunk at a time, so a transfer of any size needs no more memory than that.
class BulkOnlyTransport {
public:
	/// @param disk The disk the commands act on.
	/// @param buffer Staging buffer for commands, replies and block data.
	/// @param bufferSize Its size: a multiple of kBlockSize, at least kBlockSize.
	BulkOnlyTransport(ScsiDisk& disk, uint8_t* buffer, uint32_t bufferSize)
	    : disk_(disk), buffer_(buffer), bufferSize_(bufferSize) {}

	/// The interface was configured (or the bus reset): wait for a command.
	TransportStep start();

	/// A RECEIVE step finished.
	/// @param length The number of bytes the host sent.
	TransportStep received(uint32_t length);

	/// A SEND step finished.
	TransportStep sent();

	/// The host cleared the halt of a STALL_IN step.
	TransportStep inHaltCleared();

	/// The class request Bulk-Only Mass Storage Reset arrived: forget the command in progress.
	TransportStep massStorageReset() { return start(); }

	/// @return Whether a broken command halted both endpoints and only a Bulk-Only Mass Storage Reset recovers.
	[[nodiscard]] bool awaitsReset() const { return state_ == State::AWAITING_RESET; }

private:
	enum class State : uint8_t {
		AWAITING_COMMAND,
		SENDING_REPLY,  ///< a short DATA_IN reply is going out
		SENDING_BLOCKS, ///< READ: a chunk is going out
		TAKING_BLOCKS,  ///< WRITE: a chunk is coming in
		DISCARDING,     ///< host data nobody wants is coming in
		IN_HALTED,      ///< waiting for the host to clear the IN halt
		SENDING_STATUS,
		AWAITING_RESET, ///< a broken command arrived; only a reset recovers
	};
	enum class Status : uint8_t { PASSED = 0, FAILED = 1, PHASE_ERROR = 2 };

	TransportStep startCommand();
	TransportStep sendNextChunk();
	TransportStep takeNextChunk();
	TransportStep discard();
	TransportStep endData();
	TransportStep sendStatus();

	ScsiDisk& disk_;
	uint8_t* buffer_;
	uint32_t bufferSize_;
	State state_ = State::AWAITING_COMMAND;

	// The command in progress
	uint32_t tag_ = 0;
	uint32_t hostLength_ = 0; ///< bytes the host said it will move in the data stage
	uint32_t moved_ = 0;      ///< bytes moved so far in the data stage
	bool hostExpectsIn_ = false;
	Status status_ = Status::PASSED;
	uint32_t nextLba_ = 0;
	uint32_t blocksLeft_ = 0;
	uint32_t chunkBlocks_ = 0;
	// Word-aligned: the driver's FIFO writes move four bytes at a time
	alignas(4) uint8_t statusWrapper_[kCommandStatusWrapperSize] = {};
};

} // namespace deluge::usb_storage
