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

#include <stdint.h>

// What the Renesas USB driver (C) asks and tells the storage mode (C++, usb_storage_mode.cpp) while the storage
// descriptors are in use. Every call is made from the USB task, not from an interrupt, and only notes the event: the
// storage task acts on it, because acting means reading the SD card.

// bRequest of the two Bulk-Only class requests, shifted as the driver keeps it in the request's type word
#define USB_STORAGE_GET_MAX_LUN 0xFE00u
#define USB_STORAGE_MASS_STORAGE_RESET 0xFF00u

#ifdef __cplusplus
extern "C" {
#endif

/// Non-zero while the mass-storage descriptors are the ones the host sees. The driver then routes endpoint events to
/// its generic handlers and to these hooks, and leaves MIDI and USB audio alone.
extern volatile uint8_t usbStorageActive;

/// The host set the configuration.
void usbStorageHookConfigured(void);

/// The bus was reset, suspended or detached.
void usbStorageHookHostGone(void);

/// The bus resumed from suspend; the configuration is still in force.
void usbStorageHookResumed(void);

/// The class request Bulk-Only Mass Storage Reset arrived.
void usbStorageHookMassStorageReset(void);

/// @return Non-zero if CLEAR_FEATURE(ENDPOINT_HALT) may clear the halt. Zero after a broken command: both endpoints
/// stay halted until a Bulk-Only Mass Storage Reset.
int usbStorageHookMayClearHalt(void);

/// The host cleared the halt of the endpoint served by `pipe`.
void usbStorageHookHaltCleared(uint16_t pipe);

/// Swaps the descriptor set the peripheral is opened with: the host sees a disconnect, then the other device.
/// Call with usbLock held. Implemented in RZA1/usb/USBConnection.c.
/// @param storage Non-zero for the mass-storage descriptors, zero for MIDI and audio.
void switchUSBPeripheralDescriptors(int storage);

#ifdef __cplusplus
}
#endif
