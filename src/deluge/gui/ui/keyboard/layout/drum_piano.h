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

#include "gui/ui/keyboard/layout.h"
#include "model/drum/drum_piano.h"
#include <array>

class Drum;
class SoundDrum;

namespace deluge::gui::ui::keyboard::layout {

/// Kit layout where each row of pads plays one kit row, so several drums can be played at once and each row has its
/// own mode (model/drum/drum_piano.h). The first sidebar column holds each row's mode pad: tap it to switch between
/// PITCH and PRESET, hold it and turn the horizontal encoder to shift the row's pitch.
///
/// A PITCH pad at the drum's own pitch auditions the row as velocity drums does (records, selects the drum); the
/// other pitches and the PRESET pads are played live only, since a kit row has no per-note pitch or sound to record.
class KeyboardLayoutDrumPiano : public KeyboardLayout {
public:
	KeyboardLayoutDrumPiano() = default;
	~KeyboardLayoutDrumPiano() override = default;
	void precalculate() override {}

	void evaluatePads(PressedPad presses[kMaxNumKeyboardPadPresses]) override;
	void handleVerticalEncoder(int32_t offset) override;
	void handleHorizontalEncoder(int32_t offset, bool shiftEnabled, PressedPad presses[kMaxNumKeyboardPadPresses],
	                             bool encoderPressed = false) override;

	void renderPads(RGB image[][kDisplayWidth + kSideBarWidth]) override;
	void renderSidebarPads(RGB image[][kDisplayWidth + kSideBarWidth]) override;

	l10n::String name() override { return l10n::String::STRING_FOR_KEYBOARD_LAYOUT_DRUM_PIANO; }
	bool supportsInstrument() override { return false; }
	bool supportsKit() override { return true; }

	int32_t kitRowForNote(uint8_t note) override { return held_[note].row; }
	bool soundKitNote(uint8_t note, uint8_t velocity) override;

private:
	/// What a held pad plays, fixed when it's pressed so scrolling or shifting can't leave a note hanging
	struct HeldPad {
		int16_t row = 0;
		int16_t noteCode = drum_piano::kRootNoteCode;
		int8_t preset = -1;        // the preset it loads, or -1 for a pitch pad
		bool auditionsRow = false; // played by auditioning the kit row as usual
	};

	/// A note per main-grid pad, so a note is its pad's position
	static constexpr uint8_t noteForPad(int32_t x, int32_t y) { return y * drum_piano::kPadsPerRow + x; }

	Drum* drumForRow(int32_t row);
	/// @return whether pad `x` of kit row `row` plays anything; if so, `held` says what
	bool padPlays(int32_t row, int32_t x, HeldPad& held);
	void toggleMode(int32_t row);
	void shiftPitch(int32_t row, int32_t semitones);
	void loadPreset(SoundDrum& drum, int32_t preset);
	void playAtPitch(SoundDrum& drum, int32_t noteCode, uint8_t velocity);

	std::array<HeldPad, kHighestKeyboardNote> held_{};
	uint8_t modePadsHeld_ = 0;    // bit y: the mode pad of pad row y is held
	uint8_t modePadsShifted_ = 0; // bit y: the encoder turned while that mode pad was held, so its release won't toggle
};

}; // namespace deluge::gui::ui::keyboard::layout
