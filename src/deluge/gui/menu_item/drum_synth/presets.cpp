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
#include "gui/menu_item/drum_synth/presets.h"
#include "definitions.h"
#include "gui/menu_item/drum_synth/drum_synth.h"
#include "gui/ui/sound_editor.h"
#include "hid/display/display.h"
#include "model/model_stack.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "processing/drum_synth/presets.h"
#include <algorithm>
#include <cstring>

namespace deluge::gui::menu_item::drum_synth {

namespace ds = deluge::drum_synth;
using ds::Category;

namespace {

/// What the Presets page is browsing. It follows the sound being edited: opening another sound starts again from
/// that sound's category.
struct BrowserState {
	const Sound* sound = nullptr;
	Category category = Category::KICK;
	int32_t index = 0; // last preset loaded from the list
	ds::UserPresetList user;
};
PLACE_SDRAM_BSS BrowserState state;

void reloadUserPresets() {
	const Error error = ds::readUserPresetList(state.category, state.user);
	if (error != Error::NONE) {
		state.user.clear();
		display->displayError(error);
	}
}

/// The current patch as a preset would save it: with the macros' current settings
Patch currentPatchForSaving() {
	const Patch* patch = currentPatch();
	char modelStackMemory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = soundEditor.getCurrentModelStack(modelStackMemory);
	PatchedParamSet* params = modelStack->paramManager->getPatchedParamSet();
	std::array<int32_t, ds::kNumMacros> macros{};
	for (int32_t i = 0; i < ds::kNumMacros; i++) {
		macros[i] = params->getValue(ds::macroParam(static_cast<ds::Macro>(i)));
	}
	return ds::patchForSaving(*patch, macros);
}

void followCurrentSound() {
	if (soundEditor.currentSound == state.sound || currentPatch() == nullptr) {
		return;
	}
	state.sound = soundEditor.currentSound;
	const Patch patch = currentPatchForSaving();
	state.category = ds::guessCategory(patch);
	const int32_t factoryIndex = ds::findFactoryPreset(state.category, patch);
	state.index = std::max<int32_t>(factoryIndex, 0);
	reloadUserPresets();
}

int32_t numFactory() {
	return static_cast<int32_t>(ds::factoryPresets(state.category).size());
}

int32_t numPresets() {
	return numFactory() + state.user.count;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------

void PresetCategory::readCurrentValue() {
	followCurrentSound();
	setValue(static_cast<int32_t>(state.category));
}

void PresetCategory::writeCurrentValue() {
	const auto category = static_cast<Category>(getValue());
	if (category != state.category) {
		// Choosing a category doesn't change the sound: the Preset list starts at its top
		state.category = category;
		state.index = 0;
		reloadUserPresets();
	}
}

deluge::vector<std::string_view> PresetCategory::getOptions(OptType optType) {
	const bool longNames = display->haveOLED() && optType == OptType::FULL;
	deluge::vector<std::string_view> options;
	for (int32_t i = 0; i < ds::kNumCategories; i++) {
		const auto category = static_cast<Category>(i);
		options.push_back(longNames ? ds::categoryName(category) : ds::categoryShortName(category));
	}
	return options;
}

bool PresetCategory::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return usesDrumSynth(modControllable);
}

// ---------------------------------------------------------------------------------------------------------------

void PresetBrowse::readCurrentValue() {
	followCurrentSound();
	setValue(std::clamp<int32_t>(state.index, 0, numPresets() - 1));
}

void PresetBrowse::writeCurrentValue() {
	Patch* patch = currentPatch();
	if (patch == nullptr) {
		return;
	}
	const int32_t index = getValue();
	Patch loaded;
	if (index < numFactory()) {
		loaded = ds::factoryPresets(state.category)[index].patch();
	}
	else {
		const Error error = ds::loadUserPreset(state.category, state.user.names[index - numFactory()].data(), loaded);
		if (error != Error::NONE) {
			display->displayError(error);
			return;
		}
	}
	state.index = index;
	*patch = ds::withModSlotTargets(loaded, *patch); // voices pick it up on their next 64-sample block
	initSoundForDrumSynth(false);
}

deluge::vector<std::string_view> PresetBrowse::getOptions(OptType optType) {
	deluge::vector<std::string_view> options;
	for (const ds::FactoryPreset& preset : ds::factoryPresets(state.category)) {
		options.push_back(preset.name);
	}
	for (int32_t i = 0; i < state.user.count; i++) {
		options.push_back(state.user.names[i].data());
	}
	return options;
}

bool PresetBrowse::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return usesDrumSynth(modControllable);
}

// ---------------------------------------------------------------------------------------------------------------

MenuItem* SavePreset::selectButtonPress() {
	if (currentPatch() == nullptr) {
		return NO_NAVIGATION;
	}
	followCurrentSound();
	ds::PresetName name{};
	const Error error = ds::saveUserPreset(state.category, currentPatchForSaving(), name);
	if (error != Error::NONE) {
		display->displayError(error);
		return NO_NAVIGATION;
	}
	reloadUserPresets();
	for (int32_t i = 0; i < state.user.count; i++) {
		if (strcmp(state.user.names[i].data(), name.data()) == 0) {
			state.index = numFactory() + i;
		}
	}
	display->displayPopup(name.data());
	return NO_NAVIGATION;
}

bool SavePreset::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return usesDrumSynth(modControllable);
}

} // namespace deluge::gui::menu_item::drum_synth
