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

#include "io/usb_storage/storage_session.h"

namespace deluge::usb_storage {

/// The widest line the OLED shows in the normal text size.
constexpr int32_t kScreenLineChars = 21;

/// How long BACK must be held to leave while the computer still has the card.
constexpr uint32_t kForcedExitHoldSeconds = 3;

/// What the storage screen says under its title: where the session is, and what the user can do about it.
struct ScreenLines {
	const char* status;
	const char* hint;
	const char* sevenSegment; ///< the same, in four characters
};

/// @return The lines for a session state. OFF is the screen before the mode is started.
constexpr ScreenLines screenLines(SessionState state) {
	switch (state) {
	case SessionState::OFF:
		return {"STOPS PLAYBACK", "SELECT: START", "STOR"};
	case SessionState::WAITING_FOR_HOST:
		return {"WAITING FOR COMPUTER", "BACK: EXIT", "WAIT"};
	case SessionState::CONNECTED:
		return {"COMPUTER CONNECTED", "EJECT THERE TO EXIT", "CONN"};
	case SessionState::MOUNTED:
		return {"IN USE: DO NOT UNPLUG", "EJECT ON THE COMPUTER", "BUSY"};
	case SessionState::EJECTED:
		return {"EJECTED", "BACK: EXIT", "DONE"};
	case SessionState::DISCONNECTED:
		return {"COMPUTER GONE", "BACK: EXIT", "GONE"};
	}
	return {"", "", ""};
}

} // namespace deluge::usb_storage
