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

/// Drum machines: SHIFT + SELECT on a drum-synth sound steps through eight machines, one per preset category (BD,
/// SD, CP, CH, OH, LT, RS, CY). Each machine remembers its own patch, so switching away and back gives the sound back
/// as it was left. A machine not visited yet starts as the drum machine's row for it (drum_machine_rows.h).
///
/// No dependencies on the rest of the firmware, so the unit tests can use it.

#include "processing/drum_synth/presets.h"
#include <array>
#include <cstdint>
#include <span>

namespace deluge::drum_synth {

struct MachineBank {
	Category current = Category::KICK;
	uint8_t visited = 0; // one bit per machine whose patch is kept in `patches`
	std::array<Patch, kNumCategories> patches{};
};

/// Two-letter machine name, as on drum machines: BD, SD, CP, CH, OH, LT, RS, CY
const char* machineCode(Category machine);

/// The patch a machine starts with: the drum machine's row for its category
Patch defaultMachinePatch(Category machine);

/// Moves `offset` machines on (negative goes back; both wrap around), keeping `livePatch` as the patch of the machine
/// being left.
/// @param bank the sound's machines
/// @param livePatch the sound's patch as it plays now, with the macros folded in (patchForSaving)
/// @param offset how many machines to move
/// @return the patch the new current machine plays
Patch switchMachine(MachineBank& bank, const Patch& livePatch, int32_t offset);

/// Bytes a bank takes when saved: the patch size, the current machine, the visited bits, then model and values of
/// each visited machine
constexpr int32_t kMachineBankMaxBytes = 3 + kNumCategories * (1 + Patch::kNumParams);

/// Writes the bank for saving.
/// @return the number of bytes written
int32_t writeMachineBank(const MachineBank& bank, std::span<uint8_t, kMachineBankMaxBytes> out);

/// Reads a saved bank. Files from a build with fewer patch values keep the model's init values for the rest; a
/// machine whose bytes are cut short or invalid is treated as not visited.
void readMachineBank(std::span<const uint8_t> bytes, MachineBank& bank);

} // namespace deluge::drum_synth
