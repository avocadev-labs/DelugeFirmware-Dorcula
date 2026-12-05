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
#include "processing/drum_synth/presets.h"
#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/factory_presets.h"
#include <algorithm>
#include <cctype>
#include <cstring>

namespace deluge::drum_synth {

namespace {

struct CategoryNames {
	const char* name;
	const char* shortName; // also the prefix of new user-preset files
	const char* folder;
};

constexpr std::array<CategoryNames, kNumCategories> kCategoryNames{{
    {"Kick", "KICK", "KICK"},
    {"Snare", "SNAR", "SNARE"},
    {"Clap", "CLAP", "CLAP"},
    {"Closed hat", "CHAT", "CLOSED HAT"},
    {"Open hat", "OHAT", "OPEN HAT"},
    {"Tom", "TOM", "TOM"},
    {"Rim / perc", "PERC", "PERC"},
    {"Cymbal", "CYMB", "CYMBAL"},
}};

// Above this, a drum voice that isn't a factory preset is more likely a tom than a kick, and above the next a
// percussion sound (the coarse tune is a MIDI note: 36 = 65 Hz, 64 = 330 Hz)
constexpr uint8_t kHighestKickNote = 36;
constexpr uint8_t kHighestTomNote = 64;
// A snare voice with this little noise is a rim or a click
constexpr uint8_t kRimMaxNoise = 40;

const CategoryNames& names(Category category) {
	return kCategoryNames[std::min(static_cast<int32_t>(category), kNumCategories - 1)];
}

int32_t compareIgnoringCase(const char* a, const char* b) {
	for (;; a++, b++) {
		const int32_t ca = std::toupper(static_cast<unsigned char>(*a));
		const int32_t cb = std::toupper(static_cast<unsigned char>(*b));
		if (ca != cb || ca == 0) {
			return ca - cb;
		}
	}
}

/// Whether `patch` is the preset, whatever its modulation-slot targets (the routing is the sound's, not the preset's)
bool isPreset(const FactoryPreset& preset, const Patch& patch) {
	return withModSlotTargets(preset.patch(), patch) == patch;
}

} // namespace

const char* categoryName(Category category) {
	return names(category).name;
}

const char* categoryShortName(Category category) {
	return names(category).shortName;
}

const char* categoryFolder(Category category) {
	return names(category).folder;
}

std::span<const FactoryPreset> factoryPresets(Category category) {
	// The table is grouped by category, in Category order
	const auto* begin = std::find_if(std::begin(kFactoryPresets), std::end(kFactoryPresets),
	                                 [category](const FactoryPreset& p) { return p.category == category; });
	const auto* end = std::find_if(begin, std::end(kFactoryPresets),
	                               [category](const FactoryPreset& p) { return p.category != category; });
	return {begin, end};
}

int32_t findFactoryPreset(Category category, const Patch& patch) {
	const std::span<const FactoryPreset> presets = factoryPresets(category);
	for (size_t i = 0; i < presets.size(); i++) {
		if (isPreset(presets[i], patch)) {
			return static_cast<int32_t>(i);
		}
	}
	return -1;
}

Category guessCategory(const Patch& patch) {
	for (const FactoryPreset& preset : kFactoryPresets) {
		if (isPreset(preset, patch)) {
			return preset.category;
		}
	}
	switch (patch.model) {
	case dsp::lxr::Model::DRUM:
		if (patch[Patch::OSC_COARSE] <= kHighestKickNote) {
			return Category::KICK;
		}
		return patch[Patch::OSC_COARSE] <= kHighestTomNote ? Category::TOM : Category::PERC;
	case dsp::lxr::Model::SNARE:
		if (patch[Patch::REPEAT] > 0) {
			return Category::CLAP;
		}
		return patch[Patch::SNARE_MIX] < kRimMaxNoise ? Category::PERC : Category::SNARE;
	case dsp::lxr::Model::HIHAT:
		return patch[Patch::HAT_OPEN] ? Category::OPEN_HAT : Category::CLOSED_HAT;
	default:
		return Category::CYMBAL;
	}
}

Patch patchForSaving(const Patch& stored, std::span<const int32_t> macroPresetValues) {
	Patch out = stored;
	for (int32_t i = 0; i < kNumMacros && i < static_cast<int32_t>(macroPresetValues.size()); i++) {
		out[macroField(static_cast<Macro>(i), stored)] = macroValue127(macroPresetValues[i]);
	}
	return out;
}

PresetName userPresetName(Category category, int32_t number) {
	// Written out by hand: the firmware doesn't link the C library's printf family
	PresetName name{};
	const char* prefix = categoryShortName(category);
	const size_t length = strlen(prefix);
	memcpy(name.data(), prefix, length);
	number = std::clamp<int32_t>(number, 0, kMaxUserPresetNumber);
	name[length] = static_cast<char>('0' + number / 100);
	name[length + 1] = static_cast<char>('0' + number / 10 % 10);
	name[length + 2] = static_cast<char>('0' + number % 10);
	return name;
}

bool UserPresetList::add(const char* name) {
	int32_t at = 0;
	while (at < count && compareIgnoringCase(names[at].data(), name) < 0) {
		at++;
	}
	if (at >= kMaxUserPresets) {
		return false; // full, and it sorts after everything kept
	}
	if (count >= kMaxUserPresets) {
		count--; // drop the last to make room
	}
	for (int32_t i = count; i > at; i--) {
		names[i] = names[i - 1];
	}
	strncpy(names[at].data(), name, kMaxUserPresetNameLength);
	names[at][kMaxUserPresetNameLength] = 0;
	count++;
	return true;
}

} // namespace deluge::drum_synth
