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

#include "io/usb_storage/bulk_only_transport.h"
#include <algorithm>
#include <cstring>

namespace deluge::usb_storage {

namespace {

constexpr uint32_t kCommandSignature = 0x43425355; // "USBC"
constexpr uint32_t kStatusSignature = 0x53425355;  // "USBS"
constexpr uint8_t kDirectionIn = 0x80;
constexpr uint8_t kMaxCommandLength = 16;

uint32_t readLE32(const uint8_t* bytes) {
	return uint32_t{bytes[0]} | (uint32_t{bytes[1]} << 8) | (uint32_t{bytes[2]} << 16) | (uint32_t{bytes[3]} << 24);
}

void writeLE32(uint8_t* bytes, uint32_t value) {
	bytes[0] = static_cast<uint8_t>(value);
	bytes[1] = static_cast<uint8_t>(value >> 8);
	bytes[2] = static_cast<uint8_t>(value >> 16);
	bytes[3] = static_cast<uint8_t>(value >> 24);
}

} // namespace

TransportStep BulkOnlyTransport::start() {
	state_ = State::AWAITING_COMMAND;
	return {TransportAction::RECEIVE, buffer_, kCommandBlockWrapperSize};
}

TransportStep BulkOnlyTransport::received(uint32_t length) {
	switch (state_) {
	case State::AWAITING_COMMAND: {
		// Command Block Wrapper: signature, tag, data length, flags, LUN, command length, command
		uint8_t commandLength = buffer_[14];
		bool valid = length == kCommandBlockWrapperSize && readLE32(&buffer_[0]) == kCommandSignature
		             && buffer_[13] == 0 && commandLength >= 1 && commandLength <= kMaxCommandLength;
		if (!valid) {
			state_ = State::AWAITING_RESET;
			return {TransportAction::STALL_BOTH, nullptr, 0};
		}
		tag_ = readLE32(&buffer_[4]);
		hostLength_ = readLE32(&buffer_[8]);
		hostExpectsIn_ = (buffer_[12] & kDirectionIn) != 0;
		moved_ = 0;
		status_ = Status::PASSED;
		return startCommand();
	}

	case State::TAKING_BLOCKS: {
		uint32_t wanted = chunkBlocks_ * kBlockSize;
		moved_ += length;
		if (length != wanted) {
			// The host ended its data early: nothing of this chunk is written.
			status_ = Status::PHASE_ERROR;
			return sendStatus();
		}
		if (!disk_.writeBlocks(nextLba_, chunkBlocks_, buffer_)) {
			status_ = Status::FAILED;
			return discard();
		}
		nextLba_ += chunkBlocks_;
		blocksLeft_ -= chunkBlocks_;
		return takeNextChunk();
	}

	case State::DISCARDING:
		moved_ += length;
		// A short transfer means the host has stopped sending.
		if (length < std::min(hostLength_ - (moved_ - length), bufferSize_)) {
			return sendStatus();
		}
		return discard();

	case State::AWAITING_RESET:
		return {TransportAction::STALL_BOTH, nullptr, 0};

	default:
		// Data arrived when none was asked for: the two sides disagree about where they are.
		return start();
	}
}

/// Decides the data stage from what the command needs and what the host announced (BOT 1.0, section 6.7).
TransportStep BulkOnlyTransport::startCommand() {
	// The command block is copied out: the reply is built in the same buffer.
	uint8_t commandLength = buffer_[14];
	uint8_t command[kMaxCommandLength];
	std::memcpy(command, &buffer_[15], kMaxCommandLength);

	ScsiPlan plan = disk_.begin(command, commandLength, buffer_, bufferSize_);
	if (plan.kind == ScsiPlan::Kind::DATA_IN && plan.length == 0) {
		plan.kind = ScsiPlan::Kind::DONE;
	}

	switch (plan.kind) {
	case ScsiPlan::Kind::FAILED:
		status_ = Status::FAILED;
		return endData();

	case ScsiPlan::Kind::DONE:
		return endData();

	case ScsiPlan::Kind::DATA_IN:
		if (!hostExpectsIn_ || hostLength_ == 0) {
			status_ = Status::PHASE_ERROR;
			return endData();
		}
		moved_ = std::min(plan.length, hostLength_);
		state_ = State::SENDING_REPLY;
		return {TransportAction::SEND, buffer_, moved_};

	case ScsiPlan::Kind::READ_BLOCKS:
	case ScsiPlan::Kind::WRITE_BLOCKS: {
		bool isRead = plan.kind == ScsiPlan::Kind::READ_BLOCKS;
		if (hostExpectsIn_ != isRead || hostLength_ == 0) {
			status_ = Status::PHASE_ERROR;
			return endData();
		}
		// Only what the host announced is moved; if that is less than the command asks, the command cannot complete.
		uint32_t hostBlocks = hostLength_ / kBlockSize;
		if (hostBlocks < plan.blocks) {
			status_ = Status::PHASE_ERROR;
		}
		nextLba_ = plan.lba;
		blocksLeft_ = std::min(plan.blocks, hostBlocks);
		return isRead ? sendNextChunk() : takeNextChunk();
	}
	}
	return endData();
}

TransportStep BulkOnlyTransport::sendNextChunk() {
	if (blocksLeft_ == 0) {
		return endData();
	}
	chunkBlocks_ = std::min(blocksLeft_, bufferSize_ / kBlockSize);
	if (!disk_.readBlocks(nextLba_, chunkBlocks_, buffer_)) {
		status_ = Status::FAILED;
		return endData();
	}
	nextLba_ += chunkBlocks_;
	blocksLeft_ -= chunkBlocks_;
	moved_ += chunkBlocks_ * kBlockSize;
	state_ = State::SENDING_BLOCKS;
	return {TransportAction::SEND, buffer_, chunkBlocks_ * kBlockSize};
}

TransportStep BulkOnlyTransport::takeNextChunk() {
	if (blocksLeft_ == 0) {
		return endData();
	}
	chunkBlocks_ = std::min(blocksLeft_, bufferSize_ / kBlockSize);
	state_ = State::TAKING_BLOCKS;
	return {TransportAction::RECEIVE, buffer_, chunkBlocks_ * kBlockSize};
}

/// Takes host data that will not be used, so the host can finish its data stage and read the status.
TransportStep BulkOnlyTransport::discard() {
	if (moved_ >= hostLength_) {
		return sendStatus();
	}
	state_ = State::DISCARDING;
	return {TransportAction::RECEIVE, buffer_, std::min(hostLength_ - moved_, bufferSize_)};
}

/// The device has no more data to move. A host still expecting some must be told before the status can go out:
/// an IN endpoint is halted, OUT data is taken and dropped.
TransportStep BulkOnlyTransport::endData() {
	if (moved_ >= hostLength_) {
		return sendStatus();
	}
	if (hostExpectsIn_) {
		state_ = State::IN_HALTED;
		return {TransportAction::STALL_IN, nullptr, 0};
	}
	return discard();
}

TransportStep BulkOnlyTransport::sendStatus() {
	// Command Status Wrapper: signature, tag, residue, status
	writeLE32(&statusWrapper_[0], kStatusSignature);
	writeLE32(&statusWrapper_[4], tag_);
	writeLE32(&statusWrapper_[8], hostLength_ - std::min(moved_, hostLength_));
	statusWrapper_[12] = static_cast<uint8_t>(status_);
	state_ = State::SENDING_STATUS;
	return {TransportAction::SEND, statusWrapper_, kCommandStatusWrapperSize};
}

TransportStep BulkOnlyTransport::sent() {
	switch (state_) {
	case State::SENDING_REPLY:
		// A reply shorter than the host allowed for ends its data stage by being short; no halt is needed.
		return sendStatus();
	case State::SENDING_BLOCKS:
		return sendNextChunk();
	case State::SENDING_STATUS:
		return start();
	case State::AWAITING_RESET:
		return {TransportAction::STALL_BOTH, nullptr, 0};
	default:
		return start();
	}
}

TransportStep BulkOnlyTransport::inHaltCleared() {
	if (state_ == State::IN_HALTED) {
		return sendStatus();
	}
	if (state_ == State::AWAITING_RESET) {
		return {TransportAction::STALL_BOTH, nullptr, 0};
	}
	return start();
}

} // namespace deluge::usb_storage
