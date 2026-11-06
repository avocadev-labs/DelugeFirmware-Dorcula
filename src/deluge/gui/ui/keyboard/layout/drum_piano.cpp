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

#include "gui/ui/keyboard/layout/drum_piano.h"
#include "gui/colour/palette.h"
#include "gui/views/instrument_clip_view.h"
#include "hid/buttons.h"
#include "hid/display/display.h"
#include "model/instrument/kit.h"
#include "model/model_stack.h"
#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/presets.h"
#include "processing/sound/sound_drum.h"
#include "util/d_string.h"

namespace deluge::gui::ui::keyboard::layout {

using drum_synth::FactoryPreset;
using drum_synth::Patch;

namespace {

static_assert(drum_piano::kPadsPerRow == kDisplayWidth);
static_assert(kDisplayHeight * drum_piano::kPadsPerRow <= kHighestKeyboardNote, "a note per pad");

constexpr int32_t kModePadColumn = kDisplayWidth;

/// The factory presets a row's PRESET pads offer: those of the loaded patch's category, one per pad (each category
/// fits a row, checked by the unit tests)
std::span<const FactoryPreset> rowPresets(const Patch& loaded) {
	return drum_synth::factoryPresets(drum_synth::guessCategory(loaded));
}

/// Which of rowPresets(loaded) is loaded, or -1
int32_t loadedPreset(const Patch& loaded) {
	return drum_synth::findFactoryPreset(drum_synth::guessCategory(loaded), loaded);
}

/// The drum-synth patch of a drum that shows presets, or nullptr if it shows pitches
Patch* presetTarget(Drum& drum) {
	if (drum.piano.mode != drum_piano::Mode::PRESET || drum.type != DrumType::SOUND) {
		return nullptr;
	}
	return drum_synth::drumSynthPatchOf(static_cast<SoundDrum&>(drum));
}

RGB modelColour(dsp::lxr::Model model) {
	switch (model) {
	case dsp::lxr::Model::DRUM:
		return colours::red;
	case dsp::lxr::Model::SNARE:
		return colours::yellow;
	case dsp::lxr::Model::CYMBAL:
		return colours::cyan_full;
	default:
		return colours::green;
	}
}

/// The drum's sound and its ParamManager on the instrument's active clip, as auditioning uses; nullptr if the active
/// clip has no row for it
ModelStackWithThreeMainThings* drumModelStack(char* memory, SoundDrum& drum) {
	auto* clip = static_cast<InstrumentClip*>(getCurrentInstrument()->getActiveClip());
	if (clip == nullptr) {
		return nullptr;
	}
	ModelStackWithNoteRow* withRow =
	    clip->getNoteRowForDrum(setupModelStackWithSong(memory, currentSong)->addTimelineCounter(clip), &drum);
	NoteRow* noteRow = withRow->getNoteRowAllowNull();
	if (noteRow == nullptr) {
		return nullptr;
	}
	return withRow->addOtherTwoThings(drum.toModControllable(), &noteRow->paramManager);
}

} // namespace

Drum* KeyboardLayoutDrumPiano::drumForRow(int32_t row) {
	InstrumentClip* clip = getCurrentInstrumentClip();
	if (row < 0 || row >= clip->noteRows.getNumElements()) {
		return nullptr;
	}
	return clip->noteRows.getElement(row)->drum;
}

bool KeyboardLayoutDrumPiano::padPlays(int32_t row, int32_t x, HeldPad& held) {
	Drum* drum = drumForRow(row);
	if (drum == nullptr) {
		return false;
	}
	held = HeldPad{.row = static_cast<int16_t>(row)};
	if (const Patch* loaded = presetTarget(*drum); loaded != nullptr) {
		held.preset = static_cast<int8_t>(x);
		return x < static_cast<int32_t>(rowPresets(*loaded).size());
	}
	held.noteCode = static_cast<int16_t>(drum_piano::noteCodeForPad(drum->piano.pitch, x));
	held.auditionsRow = held.noteCode == drum_piano::kRootNoteCode;
	// Only a Sound can change pitch: a MIDI or gate row has just its own pitch's pad
	return held.auditionsRow || drum->type == DrumType::SOUND;
}

void KeyboardLayoutDrumPiano::evaluatePads(PressedPad presses[kMaxNumKeyboardPadPresses]) {
	const auto wasHeld = currentNotesState.states;
	currentNotesState = NotesState{};
	const int32_t scroll = getState().drumPiano.scrollOffset;
	uint8_t modePads = 0;

	for (int32_t i = 0; i < kMaxNumKeyboardPadPresses; ++i) {
		const PressedPad& press = presses[i];
		if (!press.active || press.x > kModePadColumn) {
			continue;
		}
		if (press.x == kModePadColumn) {
			modePads |= 1 << press.y;
			continue;
		}
		const uint8_t note = noteForPad(press.x, press.y);
		// What a pad plays is decided when it goes down; a held pad keeps playing that
		if (!wasHeld[note] && !padPlays(scroll + press.y, press.x, held_[note])) {
			continue;
		}
		currentNotesState.enableNote(note, getDefaultVelocity());
	}

	// A mode pad switches its row's mode on release, unless it was held to shift the pitch
	const uint8_t toggled = modePadsHeld_ & ~modePads & ~modePadsShifted_;
	for (int32_t y = 0; y < kDisplayHeight; ++y) {
		if (toggled & (1 << y)) {
			toggleMode(scroll + y);
		}
	}
	modePadsShifted_ &= modePads;
	modePadsHeld_ = modePads;
}

bool KeyboardLayoutDrumPiano::soundKitNote(uint8_t note, uint8_t velocity) {
	const HeldPad& held = held_[note];
	if (held.auditionsRow) {
		return false;
	}
	Drum* drum = drumForRow(held.row);
	if (drum == nullptr || drum->type != DrumType::SOUND) {
		return true;
	}
	auto& sound = static_cast<SoundDrum&>(*drum);
	if (velocity != 0 && held.preset >= 0) {
		loadPreset(sound, held.preset);
	}
	playAtPitch(sound, held.noteCode, velocity);
	if (velocity != 0) {
		instrumentClipView.setSelectedDrum(drum, true, nullptr, false);
	}
	return true;
}

void KeyboardLayoutDrumPiano::playAtPitch(SoundDrum& drum, int32_t noteCode, uint8_t velocity) {
	char memory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = drumModelStack(memory, drum);
	if (modelStack == nullptr) {
		return;
	}
	if (velocity != 0) {
		drum.noteOnAtPitch(modelStack, noteCode, velocity);
	}
	else {
		drum.noteOffAtPitch(modelStack, noteCode);
	}
}

void KeyboardLayoutDrumPiano::loadPreset(SoundDrum& drum, int32_t preset) {
	Patch* stored = drum_synth::drumSynthPatchOf(drum);
	if (stored == nullptr) {
		return;
	}
	const std::span<const FactoryPreset> presets = rowPresets(*stored);
	if (preset >= static_cast<int32_t>(presets.size())) {
		return;
	}
	char memory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = drumModelStack(memory, drum);
	display->displayPopup(presets[preset].name);
	// Pressing the loaded preset again just plays it, keeping any macro tweaks
	if (modelStack == nullptr || loadedPreset(*stored) == preset) {
		return;
	}
	drum_synth::loadPatch(modelStack, *stored, presets[preset].patch());
	getCurrentInstrument()->beenEdited();
	keyboardScreen.requestRendering();
}

void KeyboardLayoutDrumPiano::toggleMode(int32_t row) {
	Drum* drum = drumForRow(row);
	if (drum == nullptr) {
		return;
	}
	drum_piano::Mode& mode = drum->piano.mode;
	if (mode == drum_piano::Mode::PRESET) {
		mode = drum_piano::Mode::PITCH;
	}
	else {
		mode = drum_piano::Mode::PRESET;
		if (presetTarget(*drum) == nullptr) {
			mode = drum_piano::Mode::PITCH;
			display->displayPopup(l10n::get(l10n::String::STRING_FOR_DRUM_PIANO_NO_PRESETS));
			return;
		}
	}
	display->displayPopup(l10n::get(mode == drum_piano::Mode::PRESET ? l10n::String::STRING_FOR_DRUM_PIANO_PRESET
	                                                                 : l10n::String::STRING_FOR_DRUM_PIANO_PITCH));
	getCurrentInstrument()->beenEdited();
	keyboardScreen.requestRendering();
}

void KeyboardLayoutDrumPiano::shiftPitch(int32_t row, int32_t semitones) {
	Drum* drum = drumForRow(row);
	if (drum == nullptr || presetTarget(*drum) != nullptr) {
		return;
	}
	drum->piano.pitch = static_cast<int8_t>(drum_piano::shiftedPitch(drum->piano.pitch, semitones));

	DEF_STACK_STRING_BUF(buffer, 24);
	if (display->haveOLED()) {
		buffer.append("Lowest pad: ");
	}
	if (drum->piano.pitch > 0) {
		buffer.append("+");
	}
	buffer.appendInt(drum->piano.pitch);
	display->displayPopup(buffer.c_str());
	getCurrentInstrument()->beenEdited();
}

void KeyboardLayoutDrumPiano::handleVerticalEncoder(int32_t offset) {
	const int32_t highestScroll = std::max<int32_t>(0, getHighestClipNote() + 1 - kDisplayHeight);
	int32_t& scroll = getState().drumPiano.scrollOffset;
	scroll = std::clamp<int32_t>(scroll + offset, 0, highestScroll);
}

void KeyboardLayoutDrumPiano::handleHorizontalEncoder(int32_t offset, bool shiftEnabled,
                                                      PressedPad presses[kMaxNumKeyboardPadPresses],
                                                      bool encoderPressed) {
	handleVerticalEncoder(0); // keeps the scroll in range when the clip changes
	if (offset == 0) {
		return;
	}
	const int32_t semitones = offset * (Buttons::isShiftButtonPressed() ? kOctaveSize : 1);
	const int32_t scroll = getState().drumPiano.scrollOffset;

	// Shift the rows whose mode pads are held, or else the selected drum's row
	if (modePadsHeld_ != 0) {
		for (int32_t y = 0; y < kDisplayHeight; ++y) {
			if (modePadsHeld_ & (1 << y)) {
				shiftPitch(scroll + y, semitones);
			}
		}
		modePadsShifted_ |= modePadsHeld_;
	}
	else if (Drum* selected = static_cast<Kit*>(getCurrentOutput())->selectedDrum; selected != nullptr) {
		int32_t row = -1;
		getCurrentInstrumentClip()->getNoteRowForDrum(selected, &row);
		shiftPitch(row, semitones);
	}
	keyboardScreen.requestRendering();
}

void KeyboardLayoutDrumPiano::renderPads(RGB image[][kDisplayWidth + kSideBarWidth]) {
	const int32_t scroll = getState().drumPiano.scrollOffset;
	for (int32_t y = 0; y < kDisplayHeight; ++y) {
		const int32_t row = scroll + y;
		Drum* drum = drumForRow(row);
		const Patch* loaded = (drum != nullptr) ? presetTarget(*drum) : nullptr;
		// Looked up once per row: finding a patch's category scans the whole factory library
		std::span<const FactoryPreset> presets;
		int32_t loadedIndex = -1;
		if (loaded != nullptr) {
			presets = rowPresets(*loaded);
			loadedIndex = loadedPreset(*loaded);
		}
		const RGB rowColour = getNoteColour(row);
		for (int32_t x = 0; x < kDisplayWidth; ++x) {
			HeldPad pad;
			RGB& out = image[y][x];
			if (loaded != nullptr) {
				if (x >= static_cast<int32_t>(presets.size())) {
					out = colours::black;
				}
				else if (currentNotesState.noteEnabled(noteForPad(x, y))) {
					out = colours::white_full;
				}
				else {
					// The loaded preset is lit, the others dim, coloured by drum model
					const RGB colour = modelColour(presets[x].model);
					out = (x == loadedIndex) ? colour : colour.dim(3);
				}
			}
			else if (!padPlays(row, x, pad)) {
				out = colours::black;
			}
			else if (currentNotesState.noteEnabled(noteForPad(x, y))) {
				out = colours::white_full;
			}
			else {
				// The drum's own pitch is brightest, its octaves half bright
				const int32_t fromRoot = pad.noteCode - drum_piano::kRootNoteCode;
				out = (fromRoot == 0) ? rowColour : rowColour.dim((fromRoot % kOctaveSize == 0) ? 1 : 3);
			}
		}
	}
}

void KeyboardLayoutDrumPiano::renderSidebarPads(RGB image[][kDisplayWidth + kSideBarWidth]) {
	const int32_t scroll = getState().drumPiano.scrollOffset;
	for (int32_t y = 0; y < kDisplayHeight; ++y) {
		Drum* drum = drumForRow(scroll + y);
		RGB colour = colours::black;
		if (drum != nullptr) {
			colour = (presetTarget(*drum) != nullptr) ? colours::orange : colours::darkblue;
			if (modePadsHeld_ & (1 << y)) {
				colour = colours::white_full;
			}
		}
		image[y][kModePadColumn] = colour;
		image[y][kModePadColumn + 1] = colours::black;
	}
}

}; // namespace deluge::gui::ui::keyboard::layout
