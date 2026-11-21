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

/// USB storage mode on the real hardware: the StorageDevice wired to the SD card and to the Renesas USB peripheral.
/// The card is offered read-only until writing has been proven on hardware.
namespace deluge::usb_storage {

/// Starts a session: the card goes to the computer and the Deluge re-appears on USB as a drive. The caller must have
/// stopped everything that reads or writes the card.
/// @return NONE when the mode was entered; otherwise why not, and nothing changed.
EntryRefusal enterStorageMode(bool cardPresent, bool recording);

/// Ends the session: the Deluge re-appears as its MIDI and audio device and has the card again.
void leaveStorageMode();

/// @return The session, for the screen.
const StorageSession& storageSession();

/// The storage task: acts on what the USB driver noted since the last call. Does nothing outside a session.
void storageRoutine();

} // namespace deluge::usb_storage
