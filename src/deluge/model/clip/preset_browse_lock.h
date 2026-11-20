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

/// @brief Whether a SELECT turn in clip or keyboard view must leave the loaded preset alone.
///
/// A bumped SELECT would swap the preset - the whole track's sound - and wipe the undo history, so SYNTH and KIT
/// presets only change while SHIFT is held. MIDI and CV clips have no preset to lose: their turn picks a channel.
///
/// @param outputType The type of the clip's output.
/// @param shiftHeld Whether SHIFT is down right now - the momentary override.
/// @return true when the turn must not browse presets.
constexpr bool isPresetBrowsingLocked(OutputType outputType, bool shiftHeld) {
	bool hasPreset = (outputType == OutputType::SYNTH || outputType == OutputType::KIT);
	return hasPreset && !shiftHeld;
}
