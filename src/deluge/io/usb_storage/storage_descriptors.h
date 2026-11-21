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

// The USB descriptors of storage mode: one mass-storage interface (SCSI, Bulk-Only) with a bulk OUT and a bulk IN
// endpoint. They are RAM arrays because the Renesas driver writes into them on every bus reset.
//
// The endpoint order and numbers are forced by that driver:
// - the Nth endpoint descriptor gets the Nth row of its pipe table, whose first rows are bulk pipe 4 then bulk pipe 3,
//   so OUT must come first, as in the MIDI descriptors;
// - an odd IN endpoint number makes its generic send path fill a 64-byte pipe with up to 512 bytes
//   (r_usb_creg_abs.c, a precedence slip in the buffer-size test), so IN is endpoint 2 as well;
// - endpoints 3 IN and 4 OUT are avoided: stale audio rows of the pipe table still carry them.
//
// There are two configurations, alike but for the packet size: the port is opened at High Speed in storage mode, and
// the driver answers with the one that fits the speed the bus reset settled on and offers the other as "other speed".

#define USB_STORAGE_DEVICE_DESCRIPTOR_LENGTH 18
#define USB_STORAGE_CONFIGURATION_LENGTH 32
#define USB_STORAGE_STRING_COUNT 7 /* the driver reads the table for any index below 7 */
#define USB_STORAGE_ENDPOINT_OUT 0x02
#define USB_STORAGE_ENDPOINT_IN 0x82
#define USB_STORAGE_QUALIFIER_LENGTH 10
#define USB_STORAGE_FULL_SPEED_PACKET_SIZE 64
#define USB_STORAGE_HIGH_SPEED_PACKET_SIZE 512

#ifdef __cplusplus
extern "C" {
#endif

extern uint8_t g_storage_device[USB_STORAGE_DEVICE_DESCRIPTOR_LENGTH];
extern uint8_t g_storage_configuration[USB_STORAGE_CONFIGURATION_LENGTH];
extern uint8_t g_storage_configuration_high_speed[USB_STORAGE_CONFIGURATION_LENGTH];
extern uint8_t g_storage_qualifier[USB_STORAGE_QUALIFIER_LENGTH];
extern uint8_t* g_storage_string_table[USB_STORAGE_STRING_COUNT];

#ifdef __cplusplus
}
#endif
