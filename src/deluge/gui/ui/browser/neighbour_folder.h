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

#include "util/name_compare.h"
#include <cstdint>
#include <cstring>
#include <strings.h>

namespace deluge::gui::browser {

/// The top folders whose subfolders the select encoder scrolls across.
inline constexpr char const* kFolderScrollTopFolders[] = {"SYNTHS", "KITS"};

/// @brief Whether a folder sits directly inside a top folder.
///
///   ("SYNTHS/Bass", "SYNTHS") -> true   ("SYNTHS", "SYNTHS") -> false   ("SYNTHS/Drums/Kick", "SYNTHS") -> false
///
/// @param dirPath The folder as the card names it, without a trailing slash.
/// @param topFolder The top folder's name, e.g. "SYNTHS".
/// @return true when @p dirPath is exactly one level below @p topFolder (case ignored, as on the card).
inline bool isDirectSubfolderOf(char const* dirPath, char const* topFolder) {
	size_t topLength = std::strlen(topFolder);
	if (strncasecmp(dirPath, topFolder, topLength) != 0 || dirPath[topLength] != '/') {
		return false;
	}
	char const* folderName = dirPath + topLength + 1;
	return *folderName != '\0' && std::strchr(folderName, '/') == nullptr;
}

/// @brief The top folder whose subfolders scrolling carries across from a given folder.
///
///   "SYNTHS/Bass" -> "SYNTHS"   "KITS/Artists" -> "KITS"   "SYNTHS" -> nullptr   "SAMPLES/Drums" -> nullptr
///
/// @param dirPath The folder as the card names it, without a trailing slash.
/// @return The top folder's name, or nullptr when scrolling stays inside @p dirPath.
inline char const* folderScrollTopFolder(char const* dirPath) {
	for (char const* topFolder : kFolderScrollTopFolders) {
		if (isDirectSubfolderOf(dirPath, topFolder)) {
			return topFolder;
		}
	}
	return nullptr;
}

/// @brief Finds the folder that follows (or precedes) the current one in browser order, from names fed in any order.
///
/// A card directory is read in no particular order, so this keeps a running answer rather than sorting a list. Past
/// the last folder it wraps to the first, and before the first to the last.
class NeighbourFolderPicker {
public:
	/// Longest folder name the card can hold, plus the terminator.
	static constexpr size_t kNameBufferSize = 256;

	/// @param currentFolder The folder being left; must outlive the picker.
	/// @param direction Positive for the next folder, negative for the previous one.
	NeighbourFolderPicker(char const* currentFolder, int32_t direction)
	    : currentFolder_(currentFolder), sign_(direction >= 0 ? 1 : -1) {}

	/// @param folderName One sibling folder's name; the current folder itself is ignored.
	void consider(char const* folderName) {
		if (std::strlen(folderName) >= kNameBufferSize) {
			return;
		}
		int32_t travel = strcmpspecial(folderName, currentFolder_) * sign_;
		if (travel > 0) {
			keepIfNearer(nearestAhead_, folderName);
		}
		else if (travel < 0) {
			keepIfNearer(farthestBehind_, folderName);
		}
	}

	/// @return The neighbouring folder's name, or nullptr when the current folder has no sibling.
	[[nodiscard]] char const* get() const {
		if (nearestAhead_[0] != '\0') {
			return nearestAhead_;
		}
		return farthestBehind_[0] != '\0' ? farthestBehind_ : nullptr;
	}

private:
	/// Both slots want the name that comes first along the direction of travel.
	void keepIfNearer(char* kept, char const* folderName) const {
		if (kept[0] == '\0' || strcmpspecial(folderName, kept) * sign_ < 0) {
			std::strcpy(kept, folderName);
		}
	}

	char const* currentFolder_;
	int32_t sign_;
	char nearestAhead_[kNameBufferSize] = "";
	char farthestBehind_[kNameBufferSize] = ""; // Where travel lands after wrapping round.
};

} // namespace deluge::gui::browser
