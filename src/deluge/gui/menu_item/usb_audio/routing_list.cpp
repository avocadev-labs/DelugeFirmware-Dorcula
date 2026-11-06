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

#include "gui/menu_item/usb_audio/routing_list.h"
#include "gui/l10n/l10n.h"
#include "gui/ui/ui.h"
#include "hid/display/display.h"
#include "hid/display/oled.h"
#include "model/output.h"
#include "model/song/song.h"
#include "model/usb_route.h"
#include "model/usb_routing_plan.h"
#include "processing/engines/usb_audio_stream.h"
#include "storage/flash_storage.h"
#include <algorithm>
#include <cstdio>

extern deluge::gui::menu_item::usb_audio::TrackDestination usbTrackDestinationMenu;

namespace deluge::gui::menu_item::usb_audio {

namespace {

/// In bit order: the eight mono channels, then the four pairs.
constexpr char const* kDestinationLabels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "1-2", "3-4", "5-6", "7-8"};
constexpr uint32_t kNumDestinations = UsbRoute::kNumChannels + UsbRoute::kNumPairs;
static_assert(std::size(kDestinationLabels) == kNumDestinations, "one label per destination bit");

constexpr char const* kNoDestinationLabel = "-";

/// The destination bits in menu order, 0-based index to bit.
constexpr uint16_t destinationBit(uint32_t index) {
	return (uint16_t)(UsbRoute::CH1 << index);
}

/// The destinations a track may be given right now, in menu order. Returns how many.
uint32_t offeredDestinations(uint16_t* bits) {
	uint32_t count = 0;
	for (uint32_t index = 0; index < kNumDestinations; index++) {
		const uint16_t bit = destinationBit(index);
		if (!UsbRoutingPlan::destinationBlocked(bit)) {
			bits[count++] = bit;
		}
	}
	return count;
}

/// One row of the list as text: its name, its destination label, and whether it is sent anywhere.
struct RowText {
	char name[32];
	char const* destination;
	bool on;
};

RowText describeRow(int32_t row, Output* output) {
	RowText text = {};
	if (row == 0) {
		snprintf(text.name, sizeof(text.name), "%s", l10n::get(l10n::String::STRING_FOR_USB_MAIN));
		text.on = FlashStorage::usbAudioMainMixOnUsb;
		text.destination = text.on ? kDestinationLabels[UsbRoute::kNumChannels] : kNoDestinationLabel;
		return text;
	}
	const char* name = (output != nullptr && !output->name.isEmpty()) ? output->name.get() : "";
	snprintf(text.name, sizeof(text.name), "%ld %s", (long)row, name);
	const uint16_t destination =
	    output != nullptr ? UsbRoute::firstDestination(UsbRoutingPlan::activeDestinations(output->usbRouting)) : 0;
	text.on = destination != 0;
	text.destination = text.on ? destinationLabel(destination) : kNoDestinationLabel;
	return text;
}

constexpr int32_t kCheckboxX = 1;
constexpr int32_t kCheckboxSize = 7;
constexpr int32_t kNameX = kCheckboxX + kCheckboxSize + 4;
/// Room on the right for the widest destination label, "1-2".
constexpr int32_t kDestinationColumnX = OLED_MAIN_WIDTH_PIXELS - 3 * kTextSpacingX - 2;

void drawCheckbox(hid::display::oled_canvas::Canvas& image, int32_t x, int32_t y, bool checked) {
	image.drawRectangle(x, y, x + kCheckboxSize - 1, y + kCheckboxSize - 1);
	if (!checked) {
		return;
	}
	image.drawPixel(x + 1, y + 3);
	image.drawPixel(x + 2, y + 4);
	image.drawPixel(x + 3, y + 3);
	image.drawPixel(x + 4, y + 2);
	image.drawPixel(x + 5, y + 1);
}

} // namespace

char const* destinationLabel(uint16_t destination) {
	if (destination == 0) {
		return kNoDestinationLabel;
	}
	const uint32_t index = (uint32_t)__builtin_ctz(destination) - 1u;
	return index < kNumDestinations ? kDestinationLabels[index] : kNoDestinationLabel;
}

/* ---- RoutingList -------------------------------------------------------------------------------------------- */

int32_t RoutingList::numRows() const {
	return 1 + (int32_t)UsbRoutingPlan::countRoutable(currentSong);
}

Output* RoutingList::outputForRow(int32_t row) const {
	return row <= 0 ? nullptr : UsbRoutingPlan::routableAt(currentSong, (uint32_t)(row - 1));
}

void RoutingList::beginSession(MenuItem* navigatedBackwardFrom) {
	// Coming back from a track's destination lands on that track; a fresh visit starts at the top.
	if (navigatedBackwardFrom == nullptr) {
		selectedRow_ = 0;
	}
	selectedRow_ = std::clamp<int32_t>(selectedRow_, 0, numRows() - 1);
	keepSelectionVisible();
	if (!display->haveOLED()) {
		drawValue();
	}
}

void RoutingList::keepSelectionVisible() {
	scroll_ = std::min(scroll_, selectedRow_);
	scroll_ = std::max(scroll_, selectedRow_ - (kOLEDMenuNumOptionsVisible - 1));
	scroll_ = std::max<int32_t>(scroll_, 0);
}

void RoutingList::selectEncoderAction(int32_t offset) {
	selectedRow_ = std::clamp<int32_t>(selectedRow_ + std::clamp<int32_t>(offset, -1, 1), 0, numRows() - 1);
	keepSelectionVisible();
	drawValue();
}

MenuItem* RoutingList::selectButtonPress() {
	if (selectedRow_ == 0) {
		FlashStorage::usbAudioMainMixOnUsb = !FlashStorage::usbAudioMainMixOnUsb;
		processing::engines::USBAudioStream::setMainMixOnUsb(FlashStorage::usbAudioMainMixOnUsb);
		drawValue();
		return NO_NAVIGATION;
	}
	Output* output = outputForRow(selectedRow_);
	if (output == nullptr) {
		return NO_NAVIGATION;
	}
	TrackDestination::editing = output;
	return &usbTrackDestinationMenu;
}

void RoutingList::drawValue() {
	if (display->haveOLED()) {
		renderUIsForOled();
		return;
	}
	const RowText text = describeRow(selectedRow_, outputForRow(selectedRow_));
	char line[48];
	snprintf(line, sizeof(line), "%s %s", text.name,
	         text.on ? text.destination : l10n::get(l10n::String::STRING_FOR_OFF));
	display->setScrollingText(line);
}

void RoutingList::drawPixelsForOled() {
	hid::display::oled_canvas::Canvas& image = hid::display::OLED::main;

	int32_t baseY = (OLED_MAIN_HEIGHT_PIXELS == 64) ? 15 : 14;
	baseY += OLED_MAIN_TOPMOST_PIXEL;

	const int32_t rows = numRows();
	for (int32_t visible = 0; visible < kOLEDMenuNumOptionsVisible && scroll_ + visible < rows; visible++) {
		const int32_t row = scroll_ + visible;
		const int32_t y = baseY + visible * kTextSpacingY;
		const RowText text = describeRow(row, outputForRow(row));

		drawCheckbox(image, kCheckboxX, y, text.on);
		image.drawString(text.name, kNameX, y, kTextSpacingX, kTextSpacingY, 0, kDestinationColumnX - kTextSpacingX);
		image.drawStringAlignRight(text.destination, y, kTextSpacingX, kTextSpacingY, OLED_MAIN_WIDTH_PIXELS - 1);

		if (row == selectedRow_) {
			image.invertLeftEdgeForMenuHighlighting(0, OLED_MAIN_WIDTH_PIXELS, y, y + 8);
		}
	}
}

/* ---- TrackDestination --------------------------------------------------------------------------------------- */

Output* TrackDestination::editing = nullptr;

void TrackDestination::readCurrentValue() {
	uint16_t bits[kNumDestinations];
	const uint32_t count = offeredDestinations(bits);
	const uint16_t current =
	    editing != nullptr ? UsbRoute::firstDestination(UsbRoutingPlan::activeDestinations(editing->usbRouting)) : 0;
	int32_t value = 0;
	for (uint32_t i = 0; i < count; i++) {
		if (bits[i] == current) {
			value = (int32_t)i + 1;
			break;
		}
	}
	this->setValue(value);
}

void TrackDestination::writeCurrentValue() {
	if (editing == nullptr) {
		return;
	}
	uint16_t bits[kNumDestinations];
	const uint32_t count = offeredDestinations(bits);
	const int32_t value = this->getValue();
	const uint16_t destination = (value >= 1 && (uint32_t)value <= count) ? bits[value - 1] : 0;
	editing->usbRouting = UsbRoute::withSingleDestination(editing->usbRouting, destination);
}

deluge::vector<std::string_view> TrackDestination::getOptions(OptType optType) {
	deluge::vector<std::string_view> options;
	options.push_back(l10n::getView(l10n::String::STRING_FOR_OFF));
	uint16_t bits[kNumDestinations];
	const uint32_t count = offeredDestinations(bits);
	for (uint32_t i = 0; i < count; i++) {
		options.push_back(destinationLabel(bits[i]));
	}
	return options;
}

std::string_view TrackDestination::getTitle() const {
	if (editing != nullptr && !editing->name.isEmpty()) {
		return editing->name.get();
	}
	return Selection::getTitle();
}

} // namespace deluge::gui::menu_item::usb_audio
