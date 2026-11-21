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
#include <string_view>

/// The display's part in a file written to the card over USB (the JSON sysex file API): how far it is, and whether it
/// is a firmware image, so the user knows not to pull the card or the power in the middle of it.
namespace deluge::usb_write_progress {

/// A write that goes quiet for this long is taken as abandoned by the host.
constexpr uint32_t kStalledAfterSeconds = 5;

/// @param written Bytes written so far.
/// @param total The size the host announced when it opened the file.
/// @return 0 to 100; 0 when no size was announced.
constexpr int32_t percent(uint32_t written, uint32_t total) {
	if (total == 0) {
		return 0;
	}
	if (written >= total) {
		return 100;
	}
	return static_cast<int32_t>((uint64_t{written} * 100) / total);
}

/// @param path Card path of the file, with or without a leading slash.
/// @return Whether it is a firmware image the bootloader would flash: a .bin in the card's root folder.
constexpr bool isFirmwareImage(std::string_view path) {
	if (!path.empty() && path.front() == '/') {
		path.remove_prefix(1);
	}
	if (path.size() < 5 || path.find('/') != std::string_view::npos) {
		return false;
	}
	std::string_view extension = path.substr(path.size() - 4);
	auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c; };
	return extension[0] == '.' && lower(extension[1]) == 'b' && lower(extension[2]) == 'i'
	       && lower(extension[3]) == 'n';
}

} // namespace deluge::usb_write_progress
