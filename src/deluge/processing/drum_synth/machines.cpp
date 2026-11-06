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
#include "processing/drum_synth/drum_machine_rows.h"
#include <algorithm>
#include <iterator>

namespace deluge::drum_synth {

// The drum machine's rows are in category order, so machine n starts as row n
static_assert(std::size(kDrumMachineRows) == kNumCategories);

namespace {

constexpr std::array<const char*, kNumCategories> kMachineCodes{"BD", "SD", "CP", "CH", "OH", "LT", "RS", "CY"};

constexpr uint8_t bit(int32_t machine) {
	return static_cast<uint8_t>(1u << machine);
}

} // namespace

const char* machineCode(Category machine) {
	return kMachineCodes[std::min(static_cast<int32_t>(machine), kNumCategories - 1)];
}

Patch defaultMachinePatch(Category machine) {
	const DrumMachineRow& row = kDrumMachineRows[std::min(static_cast<int32_t>(machine), kNumCategories - 1)];
	return Patch{row.model, row.values};
}

Patch switchMachine(MachineBank& bank, const Patch& livePatch, int32_t offset) {
	const int32_t from = static_cast<int32_t>(bank.current);
	bank.patches[from] = livePatch;
	bank.visited |= bit(from);

	const int32_t to = ((from + offset) % kNumCategories + kNumCategories) % kNumCategories;
	bank.current = static_cast<Category>(to);
	return (bank.visited & bit(to)) ? bank.patches[to] : defaultMachinePatch(bank.current);
}

int32_t writeMachineBank(const MachineBank& bank, std::span<uint8_t, kMachineBankMaxBytes> out) {
	int32_t length = 0;
	out[length++] = Patch::kNumParams;
	out[length++] = static_cast<uint8_t>(bank.current);
	out[length++] = bank.visited;
	for (int32_t i = 0; i < kNumCategories; i++) {
		if (bank.visited & bit(i)) {
			out[length++] = static_cast<uint8_t>(bank.patches[i].model);
			std::ranges::copy(bank.patches[i].values, out.begin() + length);
			length += Patch::kNumParams;
		}
	}
	return length;
}

void readMachineBank(std::span<const uint8_t> bytes, MachineBank& bank) {
	bank = MachineBank{};
	if (bytes.size() < 3) {
		return;
	}
	const int32_t storedParams = bytes[0];
	bank.current = static_cast<Category>(bytes[1] < kNumCategories ? bytes[1] : 0);
	const uint8_t visited = bytes[2];

	size_t pos = 3;
	for (int32_t i = 0; i < kNumCategories; i++) {
		if (!(visited & bit(i))) {
			continue;
		}
		if (pos + 1 + storedParams > bytes.size()) {
			return; // cut short: this machine and the ones after it start from their defaults
		}
		const uint8_t model = bytes[pos];
		if (model < static_cast<uint8_t>(dsp::lxr::Model::kNumModels)) {
			Patch patch = Patch::init(static_cast<dsp::lxr::Model>(model));
			const int32_t numToCopy = std::min<int32_t>(storedParams, Patch::kNumParams);
			for (int32_t p = 0; p < numToCopy; p++) {
				patch.values[p] = std::min(bytes[pos + 1 + p], Patch::maxValue(static_cast<Patch::Id>(p)));
			}
			bank.patches[i] = patch;
			bank.visited |= bit(i);
		}
		pos += 1 + storedParams;
	}
}

} // namespace deluge::drum_synth
