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

/// Glue between the drum-synth engine (dsp/lxr, ported from the LXR-02) and Deluge Sounds: patch storage, voice
/// pool, pitch, and the six "macro" controls that are played from patched params.
///
/// An oscillator set to OscType::DRUM_SYNTH renders one dsp::lxr::Voice per Deluge voice (and unison part). The
/// voice runs its own amp envelope, so ENV1 only gates it: the voice ends when the drum-synth envelope finishes, or
/// earlier if ENV1 is set to release on note-off.

#include "dsp/lxr/lxr_voice.h"
#include "modulation/params/param.h"
#include <array>
#include <cstdint>
#include <gsl/gsl>

class Serializer;
class ParamManager;
class Sound;
class ModelStackWithThreeMainThings;

namespace deluge::drum_synth {

using dsp::lxr::Model;
using dsp::lxr::Modulation;
using dsp::lxr::Patch;
using dsp::lxr::Voice;
namespace params = deluge::modulation::params;

/// Six patch settings are taken from patched params instead of the patch, so they can be learned to the gold knobs,
/// automated per step and modulated by patch cables. Each borrows a param that a drum-synth OSC1 leaves unused: the
/// pulse width and wave index of OSC1 (hybrid params: cables add) and four feedback params that only FM synth mode
/// uses (linear params: cables scale). Menu value 0-50 covers the patch's whole 0-127 range.
enum class Macro : uint8_t { FM, SWEEP, DECAY, TONE, CLICK, DRIVE, kNum };
constexpr int32_t kNumMacros = static_cast<int32_t>(Macro::kNum);

struct MacroSlot {
	params::Local param;
	bool hybrid; // hybrid params add cables; linear ones multiply
};

constexpr std::array<MacroSlot, kNumMacros> kMacroSlots{{
    {params::LOCAL_OSC_A_PHASE_WIDTH, true},     // FM
    {params::LOCAL_CARRIER_0_FEEDBACK, false},   // SWEEP
    {params::LOCAL_OSC_A_WAVE_INDEX, true},      // DECAY
    {params::LOCAL_MODULATOR_0_FEEDBACK, false}, // TONE
    {params::LOCAL_MODULATOR_1_FEEDBACK, false}, // CLICK
    {params::LOCAL_CARRIER_1_FEEDBACK, false},   // DRIVE
}};

constexpr params::Local macroParam(Macro m) {
	return kMacroSlots[static_cast<int32_t>(m)].param;
}

constexpr bool isMacroParam(int32_t p) {
	for (const MacroSlot& slot : kMacroSlots) {
		if (slot.param == p) {
			return true;
		}
	}
	return false;
}

/// The patch field a macro plays. FM is the snare's tone/noise mix, since the snare has no FM; Decay is an open
/// hi-hat's open decay.
Patch::Id macroField(Macro m, const Patch& patch);

/// Converts a macro param's final (patched) value to a position on the 0-1 range of the patch field
float macroValue01(Macro m, int32_t finalValue);

/// The param preset value that puts a macro at `value127` on the patch field's scale (inverse of macroValue01, with
/// no patch cables)
int32_t macroPresetValue(uint8_t value127);
/// The patch-field value (0-127) of a macro param's preset value: the inverse of macroPresetValue
uint8_t macroValue127(int32_t presetValue);

/// The patch and modulation a voice plays: `stored` with the six macro fields replaced by the params' final values.
void effectivePatch(const Patch& stored, const int32_t* paramFinalValues, Patch& out, Modulation& mod);

/// @return the Sound's drum-synth patch, or nullptr if OSC1 isn't a drum synth (FM synth mode has no OSC1 type)
Patch* drumSynthPatchOf(const Sound& sound);

/// Sets the six macro params to the values `patch` has for their fields, as a user knob move would (so it can be
/// undone and recorded as automation).
/// @param modelStack the drum-synth Sound and its ParamManager
/// @param patch the patch whose macro fields to copy
void setMacrosFromPatch(ModelStackWithThreeMainThings* modelStack, const Patch& patch);

/// Loads `patch` into a drum-synth Sound: the stored patch and the macro params that play part of it. The Sound's own
/// filter, envelopes, LFOs, cables and FX stay.
/// @param modelStack the drum-synth Sound and its ParamManager
/// @param stored the Sound's patch (Source::drumSynthPatch)
/// @param patch the patch to load
void loadPatch(ModelStackWithThreeMainThings* modelStack, Patch& stored, const Patch& patch);

/// Frequency factor for the drum-synth oscillators. 1 at note 60 with no transpose, where the LXR's coarse tune
/// values are absolute.
inline float pitchFactor(uint32_t phaseIncrement) {
	constexpr float kNote60PhaseIncrement = 25480118.f; // noteFrequencyTable[8] >> 6
	return static_cast<float>(phaseIncrement) * (1.f / kNote60PhaseIncrement);
}

/// Patches live outside the Sound, allocated on first use
gsl::owner<Patch*> newPatch(Model model);
void deletePatch(gsl::owner<Patch*> patch);

/// Voices come from fast memory, and released ones are kept for reuse. Returns nullptr if memory ran out.
gsl::owner<Voice*> acquireVoice();
void releaseVoice(gsl::owner<Voice*> voice);

/// Puts the macros on the gold knobs, as FM synth mode does with its modulator levels. Only knob pairs still at their
/// defaults move: Attack/Release becomes Sweep/Decay (ENV1 is only a gate for a drum synth), the LFO rate/depth pair
/// becomes Tone/FM, and the portamento knob becomes Click. unassignKnobs() puts them back.
void assignKnobs(Sound& sound);
void unassignKnobs(Sound& sound);

/// Model names, for the menu and for files
const char* modelName(Model model);
const char* modelNameForFile(Model model);
Model modelFromFileName(const char* name);

/// Writes the patch as attributes of the oscillator's tag
void writePatch(Serializer& writer, const Patch& patch);
/// Reads a "drumSynthPatch" hex attribute. Missing trailing fields (files from an older version) keep the model's
/// init values.
void readPatchBytes(const uint8_t* bytes, int32_t length, Patch& patch);

} // namespace deluge::drum_synth
