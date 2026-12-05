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

class InstrumentClip;
class ModelStackWithTimelineCounter;

namespace deluge::drum_synth {

/// SHIFT + SELECT in clip and keyboard views. If the clip's current sound is a drum synth (a synth track whose OSC1
/// is the drum synth, or a kit's selected row when not affecting the entire kit), changes that sound's machine
/// (machines.h) and shows its name until SHIFT is released. While stopped, a kit row also plays one short hit. Other
/// rows and tracks are untouched.
/// @param clip the current clip
/// @param modelStack the current clip's model stack
/// @param offset select encoder movement: positive for the next machine, negative for the previous one
/// @return false if the clip has no such sound, so the caller browses presets as usual
bool switchMachineOfClip(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack, int32_t offset);

/// SHIFT + BACK while browsing machines: goes back to the machine the sound had at the first turn of SHIFT + SELECT.
/// @param clip the current clip
/// @param modelStack the current clip's model stack
/// @return false if no browse is under way for the clip's sound, so BACK does what it usually does
bool revertMachineBrowse(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack);

/// Releasing SHIFT keeps the machine browsed to and clears its name from the display.
void endMachineBrowse();

} // namespace deluge::drum_synth
