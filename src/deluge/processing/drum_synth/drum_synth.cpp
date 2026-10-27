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
#include "memory/fast_allocator.h"
#include "memory/general_memory_allocator.h"
#include "memory/memory_allocator_interface.h"
#include "memory/object_pool.h"
#include "modulation/params/param_manager.h"
#include "modulation/params/param_set.h"
#include "processing/sound/sound.h"
#include "storage/storage_manager.h"
#include "util/exceptions.h"
#include <algorithm>
#include <cstring>
#include <new>

namespace deluge::drum_synth {

namespace {
using VoicePool = memory::ObjectPool<Voice, memory::fast_allocator>;
constexpr size_t kPoolSize = 16; // kept ready; more are allocated as needed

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

gsl::owner<Voice*> acquireVoice() {
	try {
		VoicePool& pool = VoicePool::get();
		if (pool.capacity() != kPoolSize) {
			pool.resize(kPoolSize);
		}
		return pool.acquire().release();
	} catch (deluge::exception e) {
		return nullptr;
	}
}

void releaseVoice(gsl::owner<Voice*> voice) {
	if (voice != nullptr) {
		VoicePool::recycle(voice);
	}
}

void setMacrosFromPatch(ParamManager& paramManager, const Patch& patch) {
	PatchedParamSet* patched = paramManager.getPatchedParamSet();
	for (int32_t i = 0; i < kNumMacros; i++) {
		const Patch::Id field = macroField(static_cast<Macro>(i), patch.model);
		patched->params[kMacroSlots[i].param].setCurrentValueBasicForSetup(macroPresetValue(patch[field]));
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
		else if (isParam(pair[1], params::GLOBAL_LFO_FREQ_1)
		         && pair[0].paramDescriptor.isSetToParamAndSource(params::LOCAL_PITCH_ADJUST,
		                                                          PatchSource::LFO_GLOBAL_1)) {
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
			pair[1].paramDescriptor.setToHaveParamOnly(params::GLOBAL_LFO_FREQ_1);
			pair[0].paramDescriptor.setToHaveParamAndSource(params::LOCAL_PITCH_ADJUST, PatchSource::LFO_GLOBAL_1);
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
