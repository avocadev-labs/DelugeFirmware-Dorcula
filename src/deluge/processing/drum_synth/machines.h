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

/// Drum machines: SHIFT + SELECT on a drum-synth sound steps through the machines of machine_table.h (BD CLASSIC,
/// BD PUNCH, ... CY DIGITAL), each a factory preset whose synthesis differs from the rest of its family. Each machine
/// remembers its own patch, so switching away and back gives the sound back as it was left; a machine not visited
/// yet starts as its factory preset.
///
/// No dependencies on the rest of the firmware, so the unit tests can use it.

#include "processing/drum_synth/machine_table.h"
#include "processing/drum_synth/presets.h"
#include <array>
#include <cstdint>
#include <iterator>
#include <span>

namespace deluge::drum_synth {

constexpr int32_t kNumMachines = static_cast<int32_t>(std::size(kMachineTable));
static_assert(kNumMachines <= 64, "MachineBank::visited has one bit per machine");

struct MachineBank {
	int32_t current = 0;  // position in kMachineTable
	uint64_t visited = 0; // one bit per machine whose patch is kept in `patches`
	std::array<Patch, kNumMachines> patches{};
};

/// The machine at a position in browse order (clamped to the table)
const MachineDef& machineDef(int32_t machine);

/// The patch a machine starts with: its factory preset
Patch defaultMachinePatch(int32_t machine);

/// The machine a sound counts as before its first machine change: the machine whose preset it is, otherwise the first
/// machine of the category its patch most likely belongs to
int32_t machineForPatch(const Patch& patch);

/// Moves `offset` machines on in browse order (negative goes back; both wrap around), keeping `livePatch` as the patch
/// of the machine being left.
/// @param bank the sound's machines
/// @param livePatch the sound's patch as it plays now, with the macros folded in (patchForSaving)
/// @param offset how many machines to move
/// @return the patch the new current machine plays
Patch switchMachine(MachineBank& bank, const Patch& livePatch, int32_t offset);

/// Bytes a bank takes when saved: the patch size, the current machine's id, the number of machines saved, then id,
/// model and values of each visited machine. Ids, not positions, so the table can grow without breaking files.
constexpr int32_t kMachineBankMaxBytes = 3 + kNumMachines * (2 + Patch::kNumParams);

/// Writes the bank for saving.
/// @return the number of bytes written
int32_t writeMachineBank(const MachineBank& bank, std::span<uint8_t, kMachineBankMaxBytes> out);

/// Reads a saved bank. Files from a build with fewer patch values keep the model's init values for the rest; a
/// machine whose bytes are cut short, invalid, or unknown to this build is treated as not visited.
void readMachineBank(std::span<const uint8_t> bytes, MachineBank& bank);

} // namespace deluge::drum_synth
