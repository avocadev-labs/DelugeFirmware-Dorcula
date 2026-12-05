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
#include "processing/drum_synth/machines.h"
#include <algorithm>

namespace deluge::drum_synth {

namespace {

constexpr uint64_t bit(int32_t machine) {
	return uint64_t{1} << machine;
}

/// Position of the machine with this file id, or -1
int32_t machineWithId(uint8_t id) {
	for (int32_t i = 0; i < kNumMachines; i++) {
		if (kMachineTable[i].id == id) {
			return i;
		}
	}
	return -1;
}

} // namespace

const MachineDef& machineDef(int32_t machine) {
	return kMachineTable[std::clamp<int32_t>(machine, 0, kNumMachines - 1)];
}

Patch defaultMachinePatch(int32_t machine) {
	const MachineDef& def = machineDef(machine);
	return factoryPresets(def.category)[def.preset].patch();
}

int32_t machineForPatch(const Patch& patch) {
	const Category category = guessCategory(patch);
	const int32_t preset = findFactoryPreset(category, patch);
	int32_t firstOfCategory = 0;
	for (int32_t i = kNumMachines - 1; i >= 0; i--) {
		if (kMachineTable[i].category == category) {
			if (kMachineTable[i].preset == preset) {
				return i;
			}
			firstOfCategory = i;
		}
	}
	return firstOfCategory;
}

Patch switchMachine(MachineBank& bank, const Patch& livePatch, int32_t offset) {
	const int32_t from = std::clamp<int32_t>(bank.current, 0, kNumMachines - 1);
	bank.patches[from] = livePatch;
	bank.visited |= bit(from);

	const int32_t to = ((from + offset) % kNumMachines + kNumMachines) % kNumMachines;
	bank.current = to;
	return (bank.visited & bit(to)) ? bank.patches[to] : defaultMachinePatch(to);
}

int32_t writeMachineBank(const MachineBank& bank, std::span<uint8_t, kMachineBankMaxBytes> out) {
	int32_t length = 0;
	out[length++] = Patch::kNumParams;
	out[length++] = machineDef(bank.current).id;
	const int32_t countPos = length++;
	uint8_t count = 0;
	for (int32_t i = 0; i < kNumMachines; i++) {
		if (bank.visited & bit(i)) {
			out[length++] = kMachineTable[i].id;
			out[length++] = static_cast<uint8_t>(bank.patches[i].model);
			std::ranges::copy(bank.patches[i].values, out.begin() + length);
			length += Patch::kNumParams;
			count++;
		}
	}
	out[countPos] = count;
	return length;
}

void readMachineBank(std::span<const uint8_t> bytes, MachineBank& bank) {
	bank = MachineBank{};
	if (bytes.size() < 3) {
		return;
	}
	const int32_t storedParams = bytes[0];
	bank.current = std::max<int32_t>(machineWithId(bytes[1]), 0);
	const int32_t count = bytes[2];

	size_t pos = 3;
	for (int32_t n = 0; n < count; n++) {
		if (pos + 2 + storedParams > bytes.size()) {
			return; // cut short: this machine and the ones after it start from their presets
		}
		const int32_t machine = machineWithId(bytes[pos]);
		const uint8_t model = bytes[pos + 1];
		if (machine >= 0 && model < static_cast<uint8_t>(dsp::lxr::Model::kNumModels)) {
			Patch patch = Patch::init(static_cast<dsp::lxr::Model>(model));
			const int32_t numToCopy = std::min<int32_t>(storedParams, Patch::kNumParams);
			for (int32_t p = 0; p < numToCopy; p++) {
				patch.values[p] = std::min(bytes[pos + 2 + p], Patch::maxValue(static_cast<Patch::Id>(p)));
			}
			bank.patches[machine] = patch;
			bank.visited |= bit(machine);
		}
		pos += 2 + storedParams;
	}
}

} // namespace deluge::drum_synth
