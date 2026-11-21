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

#include "io/usb_storage/storage_session.h"

namespace deluge::usb_storage {

EntryRefusal StorageSession::enter(bool cardPresent, bool recording) {
	if (state_ != SessionState::OFF) {
		return EntryRefusal::NONE; // already in the mode
	}
	if (!cardPresent) {
		return EntryRefusal::NO_CARD;
	}
	if (recording) {
		return EntryRefusal::RECORDING;
	}
	state_ = SessionState::WAITING_FOR_HOST;
	cutOffWhileMounted_ = false;
	return EntryRefusal::NONE;
}

void StorageSession::hostConfigured() {
	// An ejected disk stays ejected: the computer must not get the card back behind the user's back.
	if (state_ == SessionState::WAITING_FOR_HOST || state_ == SessionState::DISCONNECTED) {
		state_ = SessionState::CONNECTED;
	}
}

void StorageSession::hostGone() {
	if (state_ == SessionState::MOUNTED) {
		cutOffWhileMounted_ = true;
	}
	if (state_ == SessionState::CONNECTED || state_ == SessionState::MOUNTED) {
		state_ = SessionState::DISCONNECTED;
	}
}

void StorageSession::blocksMoved() {
	if (state_ == SessionState::CONNECTED) {
		state_ = SessionState::MOUNTED;
	}
}

void StorageSession::diskReported(bool removalPrevented, bool ejected) {
	if (state_ != SessionState::CONNECTED && state_ != SessionState::MOUNTED) {
		return;
	}
	if (ejected) {
		state_ = SessionState::EJECTED;
	}
	else if (removalPrevented) {
		state_ = SessionState::MOUNTED;
	}
}

BackAnswer StorageSession::backPressed() const {
	bool hostMayHoldData = (state_ == SessionState::CONNECTED || state_ == SessionState::MOUNTED);
	return hostMayHoldData ? BackAnswer::EJECT_FIRST : BackAnswer::LEAVE;
}

} // namespace deluge::usb_storage
