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

#include "io/usb_storage/storage_device.h"

namespace deluge::usb_storage {

EntryRefusal StorageDevice::begin(bool cardPresent, bool recording) {
	EntryRefusal refusal = session_.enter(cardPresent, recording);
	if (refusal == EntryRefusal::NONE) {
		// A disk the previous session's host ejected must not stay ejected for the next one
		disk_.emplace(medium_);
		transport_.emplace(*disk_, staging_, stagingSize_);
		blocksSeen_ = 0;
	}
	return refusal;
}

void StorageDevice::configured() {
	if (!transport_) {
		return;
	}
	session_.hostConfigured();
	perform(transport_->start());
}

void StorageDevice::received(uint32_t length) {
	if (transport_) {
		perform(transport_->received(length));
	}
}

void StorageDevice::sent() {
	if (transport_) {
		perform(transport_->sent());
	}
}

void StorageDevice::inHaltCleared() {
	if (transport_) {
		perform(transport_->inHaltCleared());
	}
}

void StorageDevice::massStorageReset() {
	if (transport_) {
		perform(transport_->massStorageReset());
	}
}

/// Does what the transport asks, and tells the session what the command changed.
void StorageDevice::perform(const TransportStep& step) {
	if (disk_->blocksTransferred() != blocksSeen_) {
		blocksSeen_ = disk_->blocksTransferred();
		session_.blocksMoved();
	}
	session_.diskReported(disk_->isRemovalPrevented(), disk_->isEjected());

	switch (step.action) {
	case TransportAction::RECEIVE:
		port_.receive(step.data, step.length);
		break;
	case TransportAction::SEND:
		port_.send(step.data, step.length);
		break;
	case TransportAction::STALL_IN:
		port_.stallIn();
		break;
	case TransportAction::STALL_BOTH:
		port_.stallBoth();
		break;
	}
}

} // namespace deluge::usb_storage
