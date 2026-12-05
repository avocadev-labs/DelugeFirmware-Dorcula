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

/// How the drum piano keyboard layout plays one kit row. Each row of pads is one kit row, in one of two modes, and
/// keeps its own mode and pitch, saved with the drum.

#include <algorithm>
#include <cstdint>

namespace deluge::drum_piano {

enum class Mode : uint8_t {
	PITCH,  ///< the pads play the drum chromatically, one semitone apart
	PRESET, ///< the pads load drum-synth presets into the drum
};

/// Pads per row of the drum piano: the main grid's width
constexpr int32_t kPadsPerRow = 16;

/// The drum's own pitch (kNoteForDrum): a drum at this note code plays untransposed
constexpr int32_t kRootNoteCode = 60;

/// Semitones of the leftmost pitch pad. The default puts the drum's own pitch in the middle of the row.
constexpr int32_t kDefaultPitch = -7;
constexpr int32_t kMinPitch = -48;
constexpr int32_t kMaxPitch = 48 - (kPadsPerRow - 1);

struct Settings {
	Mode mode = Mode::PITCH;
	int8_t pitch = kDefaultPitch; ///< semitones of the leftmost pad, kMinPitch to kMaxPitch

	[[nodiscard]] bool isDefault() const { return mode == Mode::PITCH && pitch == kDefaultPitch; }
};

/// @param pitch semitones of the leftmost pad
/// @param pad the pad's column, 0 to kPadsPerRow - 1
/// @return the note code the pad plays the drum at
constexpr int32_t noteCodeForPad(int32_t pitch, int32_t pad) {
	return kRootNoteCode + pitch + pad;
}

/// @return the column of the pad that plays the drum at its own pitch, or -1 if the row is shifted past it
constexpr int32_t rootPad(int32_t pitch) {
	const int32_t pad = -pitch;
	return (pad >= 0 && pad < kPadsPerRow) ? pad : -1;
}

/// @return `pitch` moved by `semitones`, kept in range
constexpr int32_t shiftedPitch(int32_t pitch, int32_t semitones) {
	return std::clamp(pitch + semitones, kMinPitch, kMaxPitch);
}

} // namespace deluge::drum_piano
