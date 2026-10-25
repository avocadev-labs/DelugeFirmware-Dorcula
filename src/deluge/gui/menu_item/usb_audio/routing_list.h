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

#include "gui/menu_item/menu_item.h"
#include "gui/menu_item/selection.h"

class Output;

namespace deluge::gui::menu_item::usb_audio {

/// SETTINGS > USB AUDIO > ROUTING: the main mix and every audio track of the current song, in song order, each
/// with a checkbox and its USB destination. SELECT on the main mix row toggles it; SELECT on a track opens its
/// destination. The same UsbRoute bits the clip menu edits, so both views always agree.
class RoutingList final : public MenuItem {
public:
	using MenuItem::MenuItem;
	void beginSession(MenuItem* navigatedBackwardFrom = nullptr) override;
	void selectEncoderAction(int32_t offset) override;
	MenuItem* selectButtonPress() override;
	void drawPixelsForOled() override;

private:
	[[nodiscard]] int32_t numRows() const;
	[[nodiscard]] Output* outputForRow(int32_t row) const;
	void keepSelectionVisible();
	void drawValue();

	int32_t selectedRow_ = 0;
	int32_t scroll_ = 0;
};

/// The destination of the track RoutingList last opened: off, one mono channel or one stereo pair. A track with
/// several destinations shows its lowest; choosing here replaces them all. Destinations the main mix occupies are
/// not offered.
class TrackDestination final : public Selection {
public:
	using Selection::Selection;

	/// Set by RoutingList before it hands over.
	static Output* editing;

	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType = OptType::FULL) override;
	[[nodiscard]] std::string_view getTitle() const override;
};

/// The short label of one destination bit: "1" to "8", or "1-2" to "7-8".
char const* destinationLabel(uint16_t destination);

} // namespace deluge::gui::menu_item::usb_audio
