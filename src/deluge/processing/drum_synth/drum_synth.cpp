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
#include "processing/drum_synth/drum_synth.h"
#include "memory/general_memory_allocator.h"
#include "memory/memory_allocator_interface.h"
#include "model/model_stack.h"
#include "modulation/automation/auto_param.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "processing/drum_synth/machines.h"
#include "processing/sound/sound.h"
#include "storage/storage_manager.h"
#include <algorithm>
#include <cstring>
#include <new>

namespace deluge::drum_synth {

namespace {
// Released voices are kept for reuse, up to this many; more are allocated as needed and freed when released
constexpr int32_t kPoolSize = 16;
void* freeVoices[kPoolSize];
int32_t freeCount = 0;

} // namespace

gsl::owner<Patch*> newPatch(Model model) {
	void* memory = GeneralMemoryAllocator::get().allocLowSpeed(sizeof(Patch));
	if (memory == nullptr) {
		return nullptr;
	}
	return new (memory) Patch(Patch::init(model));
}

void deletePatch(gsl::owner<Patch*> patch) {
	if (patch != nullptr) {
		patch->~Patch();
		delugeDealloc(patch);
	}
}

gsl::owner<MachineBank*> newMachineBank() {
	void* memory = GeneralMemoryAllocator::get().allocLowSpeed(sizeof(MachineBank));
	if (memory == nullptr) {
		return nullptr;
	}
	return new (memory) MachineBank();
}

void deleteMachineBank(gsl::owner<MachineBank*> bank) {
	if (bank != nullptr) {
		bank->~MachineBank();
		delugeDealloc(bank);
	}
}

Patch* drumSynthPatchOf(const Sound& sound) {
	if (sound.getSynthMode() == SynthMode::FM) {
		return nullptr;
	}
	const Source& source = sound.sources[0];
	return source.oscType == OscType::DRUM_SYNTH ? source.drumSynthPatch : nullptr;
}

void setMacrosFromPatch(ModelStackWithThreeMainThings* modelStack, const Patch& patch) {
	for (int32_t i = 0; i < kNumMacros; i++) {
		const auto m = static_cast<Macro>(i);
		ModelStackWithAutoParam* withParam = modelStack->getPatchedAutoParamFromId(macroParam(m));
		if (withParam->autoParam != nullptr) {
			// Not as user input: that records automation while recording, and with SHIFT held (the machine
			// shortcut) it deletes the macro's automation instead
			withParam->autoParam->setCurrentValueWithNoReversionOrRecording(
			    withParam, macroPresetValue(patch[macroField(m, patch)]));
		}
	}
}

void loadPatch(ModelStackWithThreeMainThings* modelStack, Patch& stored, const Patch& patch) {
	stored = withModSlotTargets(patch, stored);
	setMacrosFromPatch(modelStack, patch);
}

gsl::owner<Voice*> acquireVoice() {
	void* memory;
	if (freeCount > 0) {
		memory = freeVoices[--freeCount];
	}
	else {
		memory = GeneralMemoryAllocator::get().allocMaxSpeed(sizeof(Voice));
		if (memory == nullptr) {
			return nullptr;
		}
	}
	return new (memory) Voice();
}

void releaseVoice(gsl::owner<Voice*> voice) {
	if (voice == nullptr) {
		return;
	}
	voice->~Voice();
	if (freeCount < kPoolSize) {
		freeVoices[freeCount++] = voice;
	}
	else {
		delugeDealloc(voice);
	}
}

namespace {
bool isParam(const ModKnob& k, int32_t p) {
	return k.paramDescriptor.isSetToParamWithNoSource(p);
}
} // namespace

void assignKnobs(Sound& sound) {
	for (auto& pair : sound.modKnobs) {
		if (isParam(pair[1], params::LOCAL_ENV_0_ATTACK) && isParam(pair[0], params::LOCAL_ENV_0_RELEASE)) {
			pair[1].paramDescriptor.setToHaveParamOnly(macroParam(Macro::SWEEP));
			pair[0].paramDescriptor.setToHaveParamOnly(macroParam(Macro::DECAY));
		}
		else if (isParam(pair[1], params::LOCAL_LPF_FREQ) && isParam(pair[0], params::LOCAL_LPF_RESONANCE)) {
			pair[1].paramDescriptor.setToHaveParamOnly(macroParam(Macro::TONE));
			pair[0].paramDescriptor.setToHaveParamOnly(macroParam(Macro::FM));
		}
		else if (isParam(pair[0], params::UNPATCHED_START + params::UNPATCHED_PORTAMENTO)) {
			pair[0].paramDescriptor.setToHaveParamOnly(macroParam(Macro::CLICK));
		}
	}
}

void unassignKnobs(Sound& sound) {
	for (auto& pair : sound.modKnobs) {
		if (isParam(pair[1], macroParam(Macro::SWEEP)) && isParam(pair[0], macroParam(Macro::DECAY))) {
			pair[1].paramDescriptor.setToHaveParamOnly(params::LOCAL_ENV_0_ATTACK);
			pair[0].paramDescriptor.setToHaveParamOnly(params::LOCAL_ENV_0_RELEASE);
		}
		else if (isParam(pair[1], macroParam(Macro::TONE)) && isParam(pair[0], macroParam(Macro::FM))) {
			pair[1].paramDescriptor.setToHaveParamOnly(params::LOCAL_LPF_FREQ);
			pair[0].paramDescriptor.setToHaveParamOnly(params::LOCAL_LPF_RESONANCE);
		}
		else if (isParam(pair[0], macroParam(Macro::CLICK))) {
			pair[0].paramDescriptor.setToHaveParamOnly(params::UNPATCHED_START + params::UNPATCHED_PORTAMENTO);
		}
	}
}

void writePatch(Serializer& writer, const Patch& patch) {
	writer.writeAttribute("drumSynthModel", modelNameForFile(patch.model));
	// The fields in Patch::Id order. New fields are only ever appended, so older files stay readable.
	writer.writeAttributeHexBytes("drumSynthPatch", const_cast<uint8_t*>(patch.values.data()), Patch::kNumParams);
}

} // namespace deluge::drum_synth
