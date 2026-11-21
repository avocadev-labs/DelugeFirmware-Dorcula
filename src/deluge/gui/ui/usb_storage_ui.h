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

#include "definitions_cxx.hpp"
#include "gui/ui/ui.h"
#include "hid/button.h"
#include "io/usb_storage/storage_session.h"
#include <optional>

/// The full-screen USB storage mode (SETTINGS > USB STORAGE). It opens on a confirm screen; SELECT hands the SD card to
/// the computer and BACK takes it back. While the computer has the card every other button is swallowed, so nothing on
/// the Deluge can reach for the file system. The rules are in io/usb_storage/storage_session.h.
class UsbStorageUI final : public UI {
public:
	bool opened() override;
	ActionResult buttonAction(deluge::hid::Button b, bool on, bool inCardRoutine) override;
	void renderOLED(deluge::hid::display::oled_canvas::Canvas& canvas) override;
	void graphicsRoutine() override;
	UIType getUIType() override { return UIType::USB_STORAGE; }

private:
	void start();
	void leave();
	void show();

	/// The session state on the display; the computer changes the state without any button being pressed.
	std::optional<deluge::usb_storage::SessionState> shown_;
	uint32_t backPressedAt_ = 0; ///< audio sample time of a BACK press that was answered with "eject first"
	bool backHeld_ = false;
};

extern UsbStorageUI usbStorageUI;
