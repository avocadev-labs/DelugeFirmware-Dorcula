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

/// The drum synth's Presets page: pick a drum category, browse its presets (factory first, then the user's own),
/// save the current patch as a new user preset. See processing/drum_synth/presets.h.

#include "gui/menu_item/menu_item.h"
#include "gui/menu_item/selection.h"

namespace deluge::gui::menu_item::drum_synth {

/// Which drum the Preset list shows. Starts at the category of the sound being edited.
class PresetCategory final : public Selection {
public:
	using Selection::Selection;
	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType) override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;
};

/// The category's factory presets, then its user presets. Turning to one loads it straight away, so tapping the
/// row's pad auditions it.
class PresetBrowse final : public Selection {
public:
	using Selection::Selection;
	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType) override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;
};

/// Saves the drum-synth patch, macros included, as a new user preset in the browsed category. Never overwrites.
class SavePreset final : public MenuItem {
public:
	using MenuItem::MenuItem;
	MenuItem* selectButtonPress() override;
	bool shouldEnterSubmenu() override { return false; }
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;
};

} // namespace deluge::gui::menu_item::drum_synth
