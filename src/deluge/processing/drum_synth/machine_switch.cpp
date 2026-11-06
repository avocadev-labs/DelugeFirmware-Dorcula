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
#include "processing/drum_synth/machine_switch.h"
#include "hid/display/display.h"
#include "model/action/action_logger.h"
#include "model/clip/instrument_clip.h"
#include "model/instrument/kit.h"
#include "model/model_stack.h"
#include "model/note/note_row.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/machines.h"
#include "processing/sound/sound.h"
#include "processing/sound/sound_drum.h"
#include "processing/sound/sound_instrument.h"
#include <array>
#include <cstdio>

namespace deluge::drum_synth {

namespace {

struct DrumSynthSound {
	Sound* sound = nullptr;
	ModelStackWithThreeMainThings* modelStack = nullptr;
};

/// The clip's drum-synth sound and its param context, or no sound
DrumSynthSound findDrumSynthSound(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack) {
	DrumSynthSound found;
	if (clip.output->type == OutputType::SYNTH) {
		found.sound = static_cast<SoundInstrument*>(clip.output);
		found.modelStack = modelStack->addOtherTwoThingsButNoNoteRow(found.sound, &clip.paramManager);
	}
	else if (clip.output->type == OutputType::KIT && !clip.affectEntire) {
		Kit* kit = static_cast<Kit*>(clip.output);
		if (kit->selectedDrum == nullptr || kit->selectedDrum->type != DrumType::SOUND) {
			return {};
		}
		ModelStackWithNoteRow* withRow = clip.getNoteRowForSelectedDrum(modelStack);
		NoteRow* noteRow = withRow->getNoteRowAllowNull();
		if (noteRow == nullptr) {
			return {};
		}
		found.sound = static_cast<SoundDrum*>(kit->selectedDrum);
		found.modelStack = withRow->addOtherTwoThings(found.sound, &noteRow->paramManager);
	}
	if (found.sound == nullptr || drumSynthPatchOf(*found.sound) == nullptr) {
		return {};
	}
	return found;
}

/// The sound's patch as it plays now: the stored patch with the macros' current settings folded in
Patch livePatch(const Patch& stored, ModelStackWithThreeMainThings* modelStack) {
	PatchedParamSet* params = modelStack->paramManager->getPatchedParamSet();
	std::array<int32_t, kNumMacros> macros{};
	for (int32_t i = 0; i < kNumMacros; i++) {
		macros[i] = params->getValue(macroParam(static_cast<Macro>(i)));
	}
	return patchForSaving(stored, macros);
}

void showMachine(Category machine) {
	if (display->haveOLED()) {
		char text[32];
		snprintf(text, sizeof text, "%s %s", machineCode(machine), categoryName(machine));
		display->displayPopup(text);
	}
	else {
		display->displayPopup(machineCode(machine));
	}
}

} // namespace

bool switchMachineOfClip(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack, int32_t offset) {
	const DrumSynthSound target = findDrumSynthSound(clip, modelStack);
	if (target.sound == nullptr) {
		return false;
	}
	Patch* stored = drumSynthPatchOf(*target.sound);
	const Patch live = livePatch(*stored, target.modelStack);

	Source& osc1 = target.sound->sources[0];
	const bool firstChange = osc1.drumMachineBank == nullptr;
	MachineBank* bank = osc1.ensureDrumMachineBank();
	if (bank == nullptr) {
		display->displayError(Error::INSUFFICIENT_RAM);
		return true; // still the drum synth's shortcut: don't fall back to browsing presets
	}
	if (firstChange) {
		bank->current = guessCategory(live);
	}
	const Patch next = switchMachine(*bank, live, offset);

	// A hit of the old machine mustn't carry on as the new one: its envelopes and oscillators don't match it
	target.sound->killAllVoices();
	actionLogger.deleteAllLogs(); // the patch change can't be undone, so neither can the macro moves that go with it
	loadPatch(target.modelStack, *stored, next);
	static_cast<Instrument*>(clip.output)->beenEdited();
	showMachine(bank->current);
	return true;
}

} // namespace deluge::drum_synth
