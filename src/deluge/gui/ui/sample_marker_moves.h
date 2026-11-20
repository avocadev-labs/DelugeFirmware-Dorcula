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

#include "definitions_cxx.hpp"
#include <cstdint>

/// @brief Whether placing the START or END marker on a pad column carries it across the opposite marker.
///
/// The sample holder always keeps its start boundary left of its end boundary, so a marker cannot really pass the
/// other one. The waveform editor reads the gesture as "play this same slice the other way" instead.
///
/// @param moving The marker being placed, in holder terms (START is the left boundary, END the right one).
/// @param startCol On-screen column of the left boundary.
/// @param endCol On-screen column of the right boundary.
/// @param targetCol The pad column the marker is being placed on.
/// @return true when the target lies beyond the opposite boundary. Always false for loop markers.
constexpr bool movesAcrossOppositeMarker(MarkerType moving, int32_t startCol, int32_t endCol, int32_t targetCol) {
	if (moving == MarkerType::START) {
		return targetCol > endCol;
	}
	if (moving == MarkerType::END) {
		return targetCol < startCol;
	}
	return false;
}
