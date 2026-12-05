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
#include "processing/drum_synth/drum_machine.h"
#include "memory/general_memory_allocator.h"
#include "model/instrument/kit.h"
#include "model/song/song.h"
#include "modulation/params/param_manager.h"
#include "processing/drum_synth/drum_machine_rows.h"
#include "processing/sound/sound_drum.h"
#include <new>

namespace deluge::drum_synth {

namespace {

// Voices per row, as the example drum-synth kit saves them
constexpr uint8_t kRowMaxVoices = 4;

Error addRow(Kit& kit, Clip* clip, const DrumMachineRow& row) {
	ParamManagerForTimeline paramManager;
	Error error = paramManager.setupWithPatching();
	if (error != Error::NONE) {
		return error;
	}

	void* drumMemory = GeneralMemoryAllocator::get().allocMaxSpeed(sizeof(SoundDrum));
	if (drumMemory == nullptr) {
		return Error::INSUFFICIENT_RAM;
	}
	auto* drum = new (drumMemory) SoundDrum();

	Sound::initParams(&paramManager);
	error = drum->setupAsDrumSynth(&paramManager, dsp::lxr::Patch{row.model, row.values});
	if (error != Error::NONE) {
		drum->~SoundDrum();
		delugeDealloc(drumMemory);
		return error;
	}
	// Mono: a new hit restarts the voice, as on the LXR. Choke: the hats cut each other.
	drum->polyphonic = row.choke ? PolyphonyMode::CHOKE : PolyphonyMode::MONO;
	drum->maxVoiceCount = kRowMaxVoices;
	drum->drumName = row.name;

	kit.addDrum(drum);
	currentSong->backUpParamManager(drum, clip, &paramManager, true);
	return Error::NONE;
}

} // namespace

Error addDrumMachineRows(Kit& kit, Clip* clip) {
	for (const DrumMachineRow& row : kDrumMachineRows) {
		Error error = addRow(kit, clip, row);
		if (error != Error::NONE) {
			return error;
		}
	}
	return Error::NONE;
}

} // namespace deluge::drum_synth
