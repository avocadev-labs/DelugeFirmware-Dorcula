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

/// Where a storage session is, as the user needs to know it.
enum class SessionState : uint8_t {
	OFF,              ///< normal operation: the Deluge has the card
	WAITING_FOR_HOST, ///< storage mode entered, no computer has configured the drive yet
	CONNECTED,        ///< a computer sees the drive but has not started using it
	MOUNTED,          ///< a computer is using the card
	EJECTED,          ///< the computer ejected the drive: the card is consistent
	DISCONNECTED,     ///< the computer went away (cable pulled, sleep) without the session being left
};

/// Why storage mode cannot be entered.
enum class EntryRefusal : uint8_t {
	NONE,
	NO_CARD,
	RECORDING, ///< a recording is being written to the card
};

/// What a press of BACK does.
enum class BackAnswer : uint8_t {
	LEAVE,       ///< nothing of the computer's is at risk: leave storage mode
	EJECT_FIRST, ///< the computer may hold unwritten data: tell the user to eject there, or to hold BACK
};

/// The life of one USB storage session, with no USB, SD or UI code in it: who has the card, and when leaving is safe.
///
/// From enter() until leave() the card belongs to the computer and nothing on the Deluge may touch the file system.
class StorageSession {
public:
	/// Asks to enter storage mode.
	/// @param cardPresent Whether a card is in the slot.
	/// @param recording Whether anything is being recorded to the card.
	/// @return NONE when the session started; otherwise why not, and nothing changed.
	EntryRefusal enter(bool cardPresent, bool recording);

	/// The computer configured the drive.
	void hostConfigured();

	/// The computer is gone: cable pulled or bus suspended.
	void hostGone();

	/// The computer moved blocks to or from the card.
	void blocksMoved();

	/// The state of the SCSI disk after a command.
	/// @param removalPrevented Whether the computer asked that the medium stay in (it mounted the volume).
	/// @param ejected Whether the computer ejected the disk.
	void diskReported(bool removalPrevented, bool ejected);

	/// @return What BACK does right now.
	[[nodiscard]] BackAnswer backPressed() const;

	/// Leaves storage mode: the card is the Deluge's again. Called for LEAVE, and for a forced exit after a long hold;
	/// leaving while the computer still has the volume mounted can only be forced, and is remembered as a cut-off.
	void leave() {
		if (state_ == SessionState::MOUNTED) {
			cutOffWhileMounted_ = true;
		}
		state_ = SessionState::OFF;
	}

	[[nodiscard]] SessionState state() const { return state_; }

	/// @return Whether the card belongs to the computer.
	[[nodiscard]] bool hostOwnsCard() const { return state_ != SessionState::OFF; }

	/// @return Whether the computer vanished or the user forced an exit while the volume was mounted: the file system
	/// may be dirty and the user should be told after leaving.
	[[nodiscard]] bool wasCutOffWhileMounted() const { return cutOffWhileMounted_; }

private:
	SessionState state_ = SessionState::OFF;
	bool cutOffWhileMounted_ = false;
};

} // namespace deluge::usb_storage
