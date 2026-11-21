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

#include "definitions_cxx.hpp"
#include <cstdint>

/// Outcome of a preset step asked for over USB (the JSON sysex "preset" command). The number is the reply's "err".
enum class RemotePresetStep : int32_t {
	DONE = 0,
	NO_STEP = 1,          ///< offset 0: nothing was asked
	NOT_IN_CLIP_VIEW = 2, ///< song or arranger view, or a menu or browser is on top
	UI_BUSY = 3,          ///< a pad or button gesture is in progress
	NO_PRESET = 4,        ///< audio, MIDI or CV clip: there is no preset to step
};

/// @brief Whether a preset step asked for over USB may run, the way SHIFT + SELECT would on the machine.
///
/// The step swaps the whole track's sound and wipes the undo history, so it only runs where a SELECT turn would browse
/// presets: a SYNTH or KIT clip open in clip or keyboard view, with nothing held and no menu on top.
///
/// @param clipViewOnTop Whether the UI on top is the root UI and shows a clip.
/// @param uiIdle Whether no pad or button gesture is in progress (UI_MODE_NONE).
/// @param isInstrumentClip Whether the open clip is an instrument clip, so its output type is meaningful.
/// @param outputType The type of the open clip's output.
/// @param offset The step asked for: negative = previous, positive = next.
/// @return DONE when the step may run, otherwise why not.
constexpr RemotePresetStep checkRemotePresetStep(bool clipViewOnTop, bool uiIdle, bool isInstrumentClip,
                                                 OutputType outputType, int32_t offset) {
	if (offset == 0) {
		return RemotePresetStep::NO_STEP;
	}
	if (!clipViewOnTop) {
		return RemotePresetStep::NOT_IN_CLIP_VIEW;
	}
	if (!uiIdle) {
		return RemotePresetStep::UI_BUSY;
	}
	if (!isInstrumentClip || (outputType != OutputType::SYNTH && outputType != OutputType::KIT)) {
		return RemotePresetStep::NO_PRESET;
	}
	return RemotePresetStep::DONE;
}

/// One preset per request, whatever size was asked: a stray large offset must not page through a folder.
constexpr int32_t remotePresetStepDirection(int32_t offset) {
	return (offset > 0) - (offset < 0);
}
