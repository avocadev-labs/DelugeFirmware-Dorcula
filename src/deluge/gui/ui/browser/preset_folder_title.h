/*
 * Copyright © 2014-2023 Synthstrom Audible Limited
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

#include <cstring>

namespace deluge::gui::browser {

/// @brief The screen title a preset earns from the folder it lives in: the folder's own name.
///
///   "SYNTHS/Bass" -> "Bass"   "SYNTHS/Drums/Kick" -> "Kick"   "SYNTHS" -> nullptr   "" -> nullptr
///
/// A preset in its type's top folder ("SYNTHS", "KITS") earns none, so it keeps the type's own title.
///
/// @param dirPath The preset's folder as the card names it, without a trailing slash (Instrument::dirPath).
/// @return The folder's name - a pointer into @p dirPath - or nullptr when the preset is not in a subfolder.
inline char const* presetFolderTitle(char const* dirPath) {
	char const* lastSlash = std::strrchr(dirPath, '/');
	if (lastSlash == nullptr || lastSlash == dirPath || lastSlash[1] == '\0') {
		return nullptr;
	}
	return lastSlash + 1;
}

} // namespace deluge::gui::browser
