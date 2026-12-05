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
#include "processing/drum_synth/drum_synth.h"
#include <algorithm>
#include <cstring>

// The parts of the drum-synth glue with no dependencies on the rest of the firmware, so the unit tests can use them.

namespace deluge::drum_synth {

Patch::Id macroField(Macro m, const Patch& patch) {
	switch (m) {
	case Macro::FM:
		return patch.model == Model::SNARE ? Patch::SNARE_MIX : Patch::FM_AMOUNT;
	case Macro::SWEEP:
		return Patch::PITCH_AMOUNT;
	case Macro::DECAY:
		return (patch.model == Model::HIHAT && patch[Patch::HAT_OPEN]) ? Patch::OPEN_DECAY : Patch::DECAY;
	case Macro::TONE:
		return Patch::FILTER_FREQ;
	case Macro::CLICK:
		return Patch::TRANS_VOLUME;
	default:
		return Patch::DRIVE;
	}
}

Patch::Id modSlotTarget(const Patch& patch, int32_t slot) {
	const uint8_t stored = patch[kModSlotTargetFields[slot]];
	for (Patch::Id target : kModTargets) {
		if (stored == target + 1 && Patch::isUsed(patch.model, target)) {
			return target;
		}
	}
	return static_cast<Patch::Id>(Patch::kNumParams);
}

void setModSlotTarget(Patch& patch, int32_t slot, Patch::Id target) {
	patch[kModSlotTargetFields[slot]] = target < Patch::kNumParams ? target + 1 : 0;
}

Patch reinitPatch(const Patch& old, Model model) {
	return withModSlotTargets(Patch::init(model), old);
}

Patch withModSlotTargets(const Patch& patch, const Patch& routing) {
	Patch out = patch;
	for (Patch::Id field : kModSlotTargetFields) {
		out[field] = routing[field];
	}
	return out;
}

float macroValue01(int32_t finalValue) {
	// Hybrid params: the preset value p gives p / 2, and cables add, saturating at +-2^30. Menu 0..50 spans -2^30..2^30
	return static_cast<float>(finalValue) * (1.f / 2147483648.f) + 0.5f;
}

float modSlotOffset127(int32_t finalValue) {
	return static_cast<float>(finalValue) * (127.f / 1073741824.f);
}

int32_t macroPresetValue(uint8_t value127) {
	// With no cables patched, a hybrid param puts the macro at p / 2^32 + 0.5
	const double v01 = value127 / 127.0;
	const double p = (v01 - 0.5) * 4294967296.0;
	return static_cast<int32_t>(std::clamp(p, -2147483648.0, 2147483647.0));
}

uint8_t macroValue127(int32_t presetValue) {
	const double v01 = presetValue / 4294967296.0 + 0.5;
	return static_cast<uint8_t>(std::clamp(v01 * 127.0 + 0.5, 0.0, 127.0));
}

void effectivePatch(const Patch& stored, const int32_t* paramFinalValues, Patch& out, Modulation& mod) {
	out = stored;
	mod = Modulation{};
	for (int32_t i = 0; i < kNumMacros; i++) {
		const Patch::Id field = macroField(static_cast<Macro>(i), stored);
		// The voice adds Modulation to the patch field and clamps to 0-127: zero the field, carry the value
		out[field] = 0;
		mod[field] = std::clamp(macroValue01(paramFinalValues[kMacroParams[i]]), 0.f, 1.f) * 127.f;
	}
	for (int32_t slot = 0; slot < kNumModSlots; slot++) {
		const Patch::Id target = modSlotTarget(stored, slot);
		if (target < Patch::kNumParams) {
			mod[target] += modSlotOffset127(paramFinalValues[kModSlotParams[slot]]);
		}
	}
}

const char* modelName(Model model) {
	switch (model) {
	case Model::DRUM:
		return "Drum";
	case Model::SNARE:
		return "Snare";
	case Model::CYMBAL:
		return "Cymbal";
	default:
		return "Hi-hat";
	}
}

const char* modelNameForFile(Model model) {
	switch (model) {
	case Model::DRUM:
		return "drum";
	case Model::SNARE:
		return "snare";
	case Model::CYMBAL:
		return "cymbal";
	default:
		return "hihat";
	}
}

Model modelFromFileName(const char* name) {
	for (int32_t m = 0; m < static_cast<int32_t>(Model::kNumModels); m++) {
		if (!strcmp(name, modelNameForFile(static_cast<Model>(m)))) {
			return static_cast<Model>(m);
		}
	}
	return Model::DRUM;
}

void readPatchBytes(const uint8_t* bytes, int32_t length, Patch& patch) {
	const Patch init = Patch::init(patch.model);
	for (int32_t i = 0; i < Patch::kNumParams; i++) {
		const auto id = static_cast<Patch::Id>(i);
		const uint8_t v = i < length ? bytes[i] : init[id];
		patch[id] = std::min(v, Patch::maxValue(id));
	}
}

} // namespace deluge::drum_synth
