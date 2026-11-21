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

#include "gui/ui/usb_storage_ui.h"
#include "gui/ui/audio_recorder.h"
#include "hid/display/display.h"
#include "hid/display/oled.h"
#include "io/usb_storage/storage_screen.h"
#include "io/usb_storage/usb_storage_mode.h"
#include "playback/playback_handler.h"
#include "processing/engines/audio_engine.h"
#include "storage/audio/audio_file_manager.h"

extern "C" {
#include "fatfs/diskio.h"
}

using namespace deluge::usb_storage;

UsbStorageUI usbStorageUI{};

bool UsbStorageUI::opened() {
	backHeld_ = false;
	show();
	return true;
}

void UsbStorageUI::show() {
	shown_ = storageSession().state();
	if (display->haveOLED()) {
		renderUIsForOled();
	}
	else {
		display->setText(screenLines(*shown_).sevenSegment);
	}
}

void UsbStorageUI::graphicsRoutine() {
	if (shown_ != storageSession().state()) {
		show();
	}
}

void UsbStorageUI::renderOLED(deluge::hid::display::oled_canvas::Canvas& canvas) {
	ScreenLines lines = screenLines(storageSession().state());
	int32_t top = OLED_MAIN_TOPMOST_PIXEL + 2;
	canvas.drawStringCentred("USB STORAGE", top, kTextSpacingX, kTextSpacingY);
	canvas.drawStringCentred(lines.status, top + 14, kTextSpacingX, kTextSpacingY);
	canvas.drawStringCentred(lines.hint, top + 26, kTextSpacingX, kTextSpacingY);
}

/// Hands the card to the computer. Everything that could be reading or writing it is stopped first.
void UsbStorageUI::start() {
	bool cardPresent = (disk_status(0) & STA_NODISK) == 0;
	bool recording =
	    (AudioEngine::firstRecorder != nullptr) || (audioRecorder.recordingSource > AudioInputChannel::NONE);

	if (!cardPresent) {
		display->displayPopup("NO SD CARD");
		return;
	}
	if (recording) {
		display->displayPopup("STOP RECORDING FIRST");
		return;
	}

	if (playbackHandler.isEitherClockActive()) {
		playbackHandler.endPlayback();
	}
	AudioEngine::killAllVoices();
	// The same state as a pulled card: sample streaming stops, and the reinsertion path runs when the card comes back
	audioFileManager.setCardEjected();
	enterStorageMode(cardPresent, recording);
	show();
}

/// Takes the card back. The slow routine then mounts it afresh and re-validates the loaded samples, as it does when a
/// card is put back in.
void UsbStorageUI::leave() {
	leaveStorageMode();
	if (storageSession().wasCutOffWhileMounted()) {
		display->displayPopup("CARD WAS IN USE - CHECK ITS FILES");
	}
	close();
}

ActionResult UsbStorageUI::buttonAction(deluge::hid::Button b, bool on, bool inCardRoutine) {
	using namespace deluge::hid::button;

	if (inCardRoutine) {
		return ActionResult::REMIND_ME_OUTSIDE_CARD_ROUTINE;
	}

	const StorageSession& session = storageSession();

	if (b == SELECT_ENC && on && !session.hostOwnsCard()) {
		start();
	}
	else if (b == BACK && on) {
		if (!session.hostOwnsCard()) {
			close(); // cancelled on the confirm screen: nothing was changed
		}
		else if (session.backPressed() == BackAnswer::LEAVE) {
			leave();
		}
		else {
			backPressedAt_ = AudioEngine::audioSampleTimer;
			backHeld_ = true;
			display->displayPopup("EJECT ON THE COMPUTER FIRST, OR HOLD BACK");
		}
	}
	else if (b == BACK && backHeld_) {
		backHeld_ = false;
		if ((AudioEngine::audioSampleTimer - backPressedAt_) >= kForcedExitHoldSeconds * kSampleRate) {
			leave();
		}
	}

	// Every button ends here: while the computer has the card nothing else may run
	return ActionResult::DEALT_WITH;
}
