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

/// Drum-synth presets: the factory library (factory_presets.h, generated from scripts/dorcula/drum_presets.py) and
/// user presets on the SD card, both per drum category.
///
/// A preset is only the drum-synth patch: model, the 32 patch values, and the six macros folded back into their
/// patch fields. Loading one leaves the rest of the Sound (Deluge filters, FX, polyphony, patch cables) as it is,
/// so it works the same on kit rows, drum-machine rows and synth tracks.
///
/// Factory presets are compiled into the firmware and can't be overwritten. User presets are files in
/// DRUMSYNTH/<category folder>/, and saving always makes a new file: nothing is ever saved over.

#include "definitions_cxx.hpp"
#include "dsp/lxr/lxr_voice.h"
#include <array>
#include <cstdint>
#include <span>

namespace deluge::drum_synth {

using dsp::lxr::Patch;

/// The drums a preset can be for. Order and names follow CATEGORIES in scripts/dorcula/drum_presets.py.
enum class Category : uint8_t { KICK, SNARE, CLAP, CLOSED_HAT, OPEN_HAT, TOM, PERC, CYMBAL, kNum };
constexpr int32_t kNumCategories = static_cast<int32_t>(Category::kNum);

struct FactoryPreset {
	const char* name;
	Category category;
	dsp::lxr::Model model;
	std::array<uint8_t, Patch::kNumParams> values;

	[[nodiscard]] Patch patch() const { return Patch{model, values}; }
};

/// Menu names: long for OLED, four letters for 7-segment
const char* categoryName(Category category);
const char* categoryShortName(Category category);
/// The category's user-preset folder, under kUserPresetFolder
const char* categoryFolder(Category category);

constexpr const char* kUserPresetFolder = "DRUMSYNTH";

/// The factory presets of a category, in library order
std::span<const FactoryPreset> factoryPresets(Category category);

/// Index of the factory preset in `category` that the patch is, or -1
int32_t findFactoryPreset(Category category, const Patch& patch);

/// The category to browse first for a patch: a factory preset's own category, otherwise a guess from the model
/// (and for a drum voice its pitch, for a snare voice whether it repeats like a clap)
Category guessCategory(const Patch& patch);

/// The patch as a preset saves it: `stored` with the six macro fields set from the macro params' preset values (the
/// macros play from params, so the patch's own copies of those fields can be stale). `macroPresetValues` holds the
/// params' values in drum_synth::Macro order.
Patch patchForSaving(const Patch& stored, std::span<const int32_t> macroPresetValues);

/// The most user presets a category's browser lists
constexpr int32_t kMaxUserPresets = 64;
/// Longest user-preset name kept for the browser (longer file names are cut short)
constexpr int32_t kMaxUserPresetNameLength = 24;
/// Saving numbers new user presets from 1 up to this
constexpr int32_t kMaxUserPresetNumber = 999;
using PresetName = std::array<char, kMaxUserPresetNameLength + 1>;

/// The name a new user preset gets: the category's short name and a three-digit number, e.g. SNAR001
PresetName userPresetName(Category category, int32_t number);

/// The user presets of one category, as found on the card (names without ".XML", sorted)
struct UserPresetList {
	Category category = Category::KICK;
	int32_t count = 0;
	std::array<PresetName, kMaxUserPresets> names{};

	void clear() { count = 0; }
	/// Adds a name, keeping the list sorted (case-insensitive, as the Deluge's browsers sort). When full, a name
	/// that sorts earlier replaces the last one; false if the name wasn't kept.
	bool add(const char* name);
};

/// Reads the category's folder into `list`. A missing folder is an empty list.
Error readUserPresetList(Category category, UserPresetList& list);
/// Loads a user preset file into `patch`
Error loadUserPreset(Category category, const char* name, Patch& patch);
/// Saves `patch` as a new user preset of the category, under the first userPresetName() not on the card. Never
/// replaces a file. `savedName` gets the name used.
Error saveUserPreset(Category category, const Patch& patch, PresetName& savedName);

} // namespace deluge::drum_synth
