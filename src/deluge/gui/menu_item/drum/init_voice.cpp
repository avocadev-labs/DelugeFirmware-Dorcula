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
#include "init_voice.h"
#include "gui/l10n/l10n.h"
#include "gui/menu_item/drum/voice_defaults.h"
#include "gui/menu_item/drum_synth/drum_synth.h"
#include "gui/menu_item/value_scaling.h"
#include "gui/ui/sound_editor.h"
#include "hid/display/display.h"
#include "model/model_stack.h"
#include "modulation/params/param_collection.h"
#include "modulation/params/param_descriptor.h"
#include "modulation/params/param_manager.h"

namespace deluge::gui::menu_item::drum {

bool InitVoice::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return soundEditor.editingKitRow() && !SoundEditor::editingNonAudioDrumRow();
}

MenuItem* InitVoice::selectButtonPress() {
	// A drum-synth row has its own envelopes: reset its patch to the model's init values instead
	if (drum_synth::usesDrumSynth(soundEditor.currentModControllable)) {
		drum_synth::initSoundForDrumSynth(true);
		display->displayPopup(l10n::get(l10n::String::STRING_FOR_DRUM_INIT_VOICE));
		return NO_NAVIGATION;
	}

	char modelStackMemory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = soundEditor.getCurrentModelStack(modelStackMemory);
	for (PatchedDefault const& d : kPatchedDefaults) {
		setPatchedParam(modelStack, d.param, d.menuValue);
	}
	for (CableDefault const& c : kCableDefaults) {
		setCable(modelStack, c.source, c.param, c.percent);
	}
	soundEditor.markInstrumentAsEdited();
	display->displayPopup(l10n::get(l10n::String::STRING_FOR_DRUM_INIT_VOICE));
	return NO_NAVIGATION;
}

void InitVoice::setPatchedParam(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t menuValue) {
	ModelStackWithAutoParam* withParam = modelStack->getPatchedAutoParamFromId(param);
	if (withParam->autoParam != nullptr) {
		withParam->autoParam->setCurrentValueInResponseToUserInput(computeFinalValueForStandardMenuItem(menuValue),
		                                                           withParam);
	}
}

void InitVoice::setCable(ModelStackWithThreeMainThings* modelStack, PatchSource source, int32_t param,
                         int32_t percent) {
	ParamCollectionSummary* summary = modelStack->paramManager->getPatchCableSetSummary();
	ParamDescriptor destination;
	destination.setToHaveParamAndSource(param, source);
	ModelStackWithParamId* withId = modelStack->addParamCollectionSummary(summary)->addParamId(destination.data);
	ModelStackWithAutoParam* withParam = summary->paramCollection->getAutoParamFromId(withId, true);
	if (withParam->autoParam != nullptr) {
		withParam->autoParam->setCurrentValueInResponseToUserInput(cableAmountFromPercent(percent), withParam);
	}
}

} // namespace deluge::gui::menu_item::drum
