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

/// @brief Whether a marker is one of the two slice boundaries, rather than a loop point or no marker at all.
///
/// @param type The marker to test.
/// @return true for START and END.
constexpr bool isBoundaryMarker(MarkerType type) {
	return type == MarkerType::START || type == MarkerType::END;
}

/// @brief The slice boundary at the other end from the given one.
///
/// @param type A boundary marker: START or END.
/// @return END for START, START for anything else.
constexpr MarkerType oppositeBoundaryMarker(MarkerType type) {
	return (type == MarkerType::START) ? MarkerType::END : MarkerType::START;
}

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

/// @brief Whether a SELECT turn would step the START or END marker onto or beyond the opposite marker.
///
/// Unlike a pad press, a turn walks the marker column by column, so reaching the opposite marker's column already
/// counts: there is no closer position left at this zoom.
///
/// @param moving The marker being turned, in holder terms (START is the left boundary, END the right one).
/// @param startCol On-screen column of the left boundary.
/// @param endCol On-screen column of the right boundary.
/// @param targetCol The column the turn asks for.
/// @return true when the target reaches or passes the opposite boundary. Always false for loop markers.
constexpr bool runsIntoOppositeMarker(MarkerType moving, int32_t startCol, int32_t endCol, int32_t targetCol) {
	if (moving == MarkerType::START) {
		return targetCol >= endCol;
	}
	if (moving == MarkerType::END) {
		return targetCol <= startCol;
	}
	return false;
}

/// @brief Whether the pad columns are fine enough for a blocked SELECT turn to cross the markers.
///
/// Coarser than a millisecond per column, a blocked turn zooms in instead, so a slice can be trimmed short before the
/// turn that would otherwise cross.
///
/// @param samplesPerCol The waveform zoom: samples covered by one pad column.
/// @param sampleRate The sample's rate in Hz.
/// @return true when one column covers a millisecond or less.
constexpr bool isColumnFineEnoughToCross(int32_t samplesPerCol, uint32_t sampleRate) {
	return static_cast<int64_t>(samplesPerCol) * 1000 <= static_cast<int64_t>(sampleRate);
}
