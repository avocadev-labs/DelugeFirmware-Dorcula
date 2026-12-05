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
#include "OSLikeStuff/scheduler_api.h"
#include "extern.h"
#include "hid/display/display.h"
#include "model/action/action_logger.h"
#include "model/clip/instrument_clip.h"
#include "model/instrument/kit.h"
#include "model/model_stack.h"
#include "model/note/note_row.h"
#include "model/song/song.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "playback/playback_handler.h"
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

/// One SHIFT + SELECT browse: from the first turn until SHIFT is released
struct BrowseSession {
	bool active = false;
	const Sound* sound = nullptr; // compared only, never dereferenced: the sound may be gone by the next event
	int32_t startMachine = 0;
};
BrowseSession session;

/// The preview hit sounding while stopped, ended by a scheduled task
struct PreviewHit {
	Kit* kit = nullptr;
	Drum* drum = nullptr;
};
PreviewHit previewHit;

constexpr double kPreviewHitSeconds = 0.3;

/// Shows the machine until SHIFT is released (endMachineBrowse)
void showMachine(int32_t machine) {
	const MachineDef& def = machineDef(machine);
	if (display->haveOLED()) {
		char text[48];
		snprintf(text, sizeof(text), "%s\n%d / %d", def.name, static_cast<int>(machine + 1),
		         static_cast<int>(kNumMachines));
		display->popupText(text);
	}
	else {
		display->displayPopup(def.shortName);
	}
}

void endPreviewHit() {
	PreviewHit hit = previewHit;
	previewHit = {};
	// The kit may have been swapped out since the hit began: only touch it if it's still the current clip's output
	if (hit.kit == nullptr || getCurrentOutput() != hit.kit) {
		return;
	}
	auto* clip = static_cast<InstrumentClip*>(hit.kit->getActiveClip());
	if (clip == nullptr) {
		return;
	}
	char modelStackMemory[MODEL_STACK_MAX_SIZE];
	ModelStackWithTimelineCounter* modelStack =
	    setupModelStackWithSong(modelStackMemory, currentSong)->addTimelineCounter(clip);
	ModelStackWithNoteRow* withRow = clip->getNoteRowForDrum(modelStack, hit.drum);
	if (withRow->getNoteRowAllowNull() != nullptr) {
		hit.kit->endAuditioningForDrum(withRow, hit.drum);
	}
}

/// While stopped, plays one short hit of the selected kit row so each machine can be heard as it's chosen. Never
/// while playing: the row's next sequenced step plays the new machine, and an extra hit would double it.
void playPreviewHit(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack) {
	endPreviewHit();
	if (playbackHandler.isEitherClockActive() || clip.output->type != OutputType::KIT
	    || clip.output->getActiveClip() != &clip) {
		return;
	}
	Kit* kit = static_cast<Kit*>(clip.output);
	Drum* drum = kit->selectedDrum;
	ModelStackWithNoteRow* withRow = clip.getNoteRowForSelectedDrum(modelStack);
	if (drum == nullptr || withRow->getNoteRowAllowNull() == nullptr) {
		return;
	}
	// No free task slot means no note-off: don't start a hit that couldn't end
	if (addOnceTask(endPreviewHit, 10, kPreviewHitSeconds, "drum machine preview", RESOURCE_SD_ROUTINE) < 0) {
		return;
	}
	previewHit = {kit, drum};
	kit->beginAuditioningforDrum(withRow, drum, kit->defaultVelocity, zeroMPEValues);
}

/// Changes the sound's machine by `offset` positions in browse order
void moveMachine(const DrumSynthSound& target, InstrumentClip& clip, MachineBank& bank, int32_t offset) {
	Patch* stored = drumSynthPatchOf(*target.sound);
	const Patch next = switchMachine(bank, livePatch(*stored, target.modelStack), offset);

	// Hits of the old machine fade out quickly rather than stop dead, which would click
	target.sound->fastReleaseAllVoices(nullptr);
	loadPatch(target.modelStack, *stored, next);
	// Undo would put the old macros back on the new machine, so the history before the change goes
	actionLogger.deleteAllLogs();
	static_cast<Instrument*>(clip.output)->beenEdited();
	showMachine(bank.current);
}

} // namespace

bool switchMachineOfClip(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack, int32_t offset) {
	const DrumSynthSound target = findDrumSynthSound(clip, modelStack);
	if (target.sound == nullptr) {
		return false;
	}
	Source& osc1 = target.sound->sources[0];
	const bool firstChange = osc1.drumMachineBank == nullptr;
	MachineBank* bank = osc1.ensureDrumMachineBank();
	if (bank == nullptr) {
		display->displayError(Error::INSUFFICIENT_RAM);
		return true; // still the drum synth's shortcut: don't fall back to browsing presets
	}
	if (firstChange) {
		// The sound as it is becomes the patch of the machine it's closest to, so nothing is lost
		bank->current = machineForPatch(livePatch(*drumSynthPatchOf(*target.sound), target.modelStack));
	}
	if (!session.active || session.sound != target.sound) {
		session = {true, target.sound, bank->current};
	}
	moveMachine(target, clip, *bank, offset);
	playPreviewHit(clip, modelStack);
	return true;
}

bool revertMachineBrowse(InstrumentClip& clip, ModelStackWithTimelineCounter* modelStack) {
	if (!session.active) {
		return false;
	}
	const DrumSynthSound target = findDrumSynthSound(clip, modelStack);
	MachineBank* bank = target.sound != nullptr ? target.sound->sources[0].drumMachineBank : nullptr;
	if (target.sound != session.sound || bank == nullptr) {
		endMachineBrowse();
		return false;
	}
	moveMachine(target, clip, *bank, session.startMachine - bank->current);
	playPreviewHit(clip, modelStack);
	return true;
}

void endMachineBrowse() {
	if (session.active) {
		session = {};
		display->cancelPopup();
	}
}

} // namespace deluge::drum_synth
