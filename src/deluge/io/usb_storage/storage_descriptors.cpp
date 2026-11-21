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

#include "io/usb_storage/storage_descriptors.h"

namespace {

constexpr uint8_t kTypeDevice = 1;
constexpr uint8_t kTypeConfiguration = 2;
constexpr uint8_t kTypeString = 3;
constexpr uint8_t kTypeInterface = 4;
constexpr uint8_t kTypeEndpoint = 5;
constexpr uint8_t kTypeDeviceQualifier = 6;
constexpr uint8_t kTypeOtherSpeedConfiguration = 7;
constexpr uint8_t kBulk = 0x02;

// The Deluge's own vendor and product ids, as in the MIDI descriptors. The release number is one above theirs, so a
// host that remembers descriptors by id and release (Windows) does not take this for the MIDI and audio device.
constexpr uint16_t kVendorId = 0x16D0;
constexpr uint16_t kProductId = 0x0CE2;
constexpr uint16_t kRelease = 0x0201;

uint8_t languages[] = {4, kTypeString, 0x09, 0x04}; // English (United States)

uint8_t manufacturer[] = {
    2 + 2 * 18, kTypeString, 'S', 0,   'y', 0,   'n', 0,   't', 0,   'h', 0,   's', 0,   't', 0,   'r', 0,   'o',
    0,          'm',         0,   ' ', 0,   'A', 0,   'u', 0,   'd', 0,   'i', 0,   'b', 0,   'l', 0,   'e', 0,
};

uint8_t product[] = {
    2 + 2 * 14, kTypeString, 'D', 0,   'e', 0,   'l', 0,   'u', 0,   'g', 0,   'e', 0,   ' ',
    0,          'S',         0,   't', 0,   'o', 0,   'r', 0,   'a', 0,   'g', 0,   'e', 0,
};

// Bulk-Only Transport asks for a serial number of at least twelve hexadecimal digits.
uint8_t serial[] = {
    2 + 2 * 12, kTypeString, '0', 0,   '0', 0,   '0', 0,   '0', 0,   '0', 0,   '0',
    0,          '0',         0,   '0', 0,   '0', 0,   '0', 0,   '0', 0,   '1', 0,
};

} // namespace

extern "C" {

uint8_t g_storage_device[USB_STORAGE_DEVICE_DESCRIPTOR_LENGTH] = {
    USB_STORAGE_DEVICE_DESCRIPTOR_LENGTH, // bLength
    kTypeDevice,                          // bDescriptorType
    0x00,
    0x02, // bcdUSB 2.00
    0x00, // bDeviceClass: given by the interface
    0x00, // bDeviceSubClass
    0x00, // bDeviceProtocol
    64,   // bMaxPacketSize0
    kVendorId & 0xFF,
    kVendorId >> 8,
    kProductId & 0xFF,
    kProductId >> 8,
    kRelease & 0xFF,
    kRelease >> 8,
    1, // iManufacturer
    2, // iProduct
    3, // iSerialNumber
    1, // bNumConfigurations
};

// The driver swaps the type bytes of the two configurations on a bus reset that settles on High Speed.
#define STORAGE_CONFIGURATION(descriptorType, packetSize)                                                              \
	{                                                                                                                  \
	    /* Configuration */                                                                                            \
	    9,                                                                                                             \
	    descriptorType,                                                                                                \
	    USB_STORAGE_CONFIGURATION_LENGTH,                                                                              \
	    0,    /* wTotalLength */                                                                                       \
	    1,    /* bNumInterfaces */                                                                                     \
	    1,    /* bConfigurationValue */                                                                                \
	    0,    /* iConfiguration */                                                                                     \
	    0x80, /* bmAttributes: bus-powered, as the MIDI configuration declares */                                      \
	    250,  /* bMaxPower, 500 mA */                                                                                  \
                                                                                                                       \
	    /* Interface: mass storage, SCSI transparent command set, Bulk-Only Transport */                               \
	    9,                                                                                                             \
	    kTypeInterface,                                                                                                \
	    0, /* bInterfaceNumber */                                                                                      \
	    0, /* bAlternateSetting */                                                                                     \
	    2, /* bNumEndpoints */                                                                                         \
	    0x08,                                                                                                          \
	    0x06,                                                                                                          \
	    0x50,                                                                                                          \
	    0, /* iInterface */                                                                                            \
                                                                                                                       \
	    /* Bulk OUT */                                                                                                 \
	    7,                                                                                                             \
	    kTypeEndpoint,                                                                                                 \
	    USB_STORAGE_ENDPOINT_OUT,                                                                                      \
	    kBulk,                                                                                                         \
	    (packetSize) & 0xFF,                                                                                           \
	    (packetSize) >> 8,                                                                                             \
	    0, /* bInterval */                                                                                             \
                                                                                                                       \
	    /* Bulk IN */                                                                                                  \
	    7,                                                                                                             \
	    kTypeEndpoint,                                                                                                 \
	    USB_STORAGE_ENDPOINT_IN,                                                                                       \
	    kBulk,                                                                                                         \
	    (packetSize) & 0xFF,                                                                                           \
	    (packetSize) >> 8,                                                                                             \
	    0, /* bInterval */                                                                                             \
	}

uint8_t g_storage_configuration[USB_STORAGE_CONFIGURATION_LENGTH] =
    STORAGE_CONFIGURATION(kTypeConfiguration, USB_STORAGE_FULL_SPEED_PACKET_SIZE);

uint8_t g_storage_configuration_high_speed[USB_STORAGE_CONFIGURATION_LENGTH] =
    STORAGE_CONFIGURATION(kTypeOtherSpeedConfiguration, USB_STORAGE_HIGH_SPEED_PACKET_SIZE);

// What a High Speed capable device answers about itself at the speed it is not running at
uint8_t g_storage_qualifier[USB_STORAGE_QUALIFIER_LENGTH] = {
    USB_STORAGE_QUALIFIER_LENGTH, // bLength
    kTypeDeviceQualifier,         // bDescriptorType
    0x00,
    0x02, // bcdUSB 2.00
    0x00, // bDeviceClass: given by the interface
    0x00, // bDeviceSubClass
    0x00, // bDeviceProtocol
    64,   // bMaxPacketSize0
    1,    // bNumConfigurations
    0,    // bReserved
};

// Indexes past the serial number are never referenced; they point at the product name so a stray request gets a string.
uint8_t* g_storage_string_table[USB_STORAGE_STRING_COUNT] = {
    languages, manufacturer, product, serial, product, product, product,
};

} // extern "C"
