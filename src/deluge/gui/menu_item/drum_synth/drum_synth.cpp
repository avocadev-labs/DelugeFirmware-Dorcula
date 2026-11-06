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
#include "gui/menu_item/drum_synth/drum_synth.h"
#include "gui/menu_item/value_scaling.h"
#include "gui/ui/sound_editor.h"
#include "hid/display/display.h"
#include "model/model_stack.h"
#include "model/song/song.h"
#include "modulation/params/param_collection.h"
#include "modulation/params/param_manager.h"
#include "modulation/patch/patch_cable_set.h"
#include "processing/sound/sound.h"
#include "processing/source.h"
#include <array>

namespace deluge::gui::menu_item::drum_synth {

using deluge::dsp::lxr::Model;
namespace params = deluge::modulation::params;

namespace {

// Names as the LXR-02's own menus show them (Core/Inc/menu/MenuText.h); they fit the 7-segment display too.
constexpr std::array<std::string_view, 6> kWaveShort{"Sin", "Tri", "Saw", "Rec", "Noi", "PWM"};
constexpr std::array<std::string_view, 6> kWaveLong{"Sine", "Triangle", "Saw", "Square", "Noise", "PWM"};
constexpr std::array<std::string_view, 8> kFilterShort{"LP", "HP", "BP", "UBP", "Nch", "Pek", "LP2", "off"};
constexpr std::array<std::string_view, 8> kFilterLong{"Lowpass", "Highpass", "Bandpass", "Unity BP",
                                                      "Notch",   "Peak",     "Kick LP2", "Off"};
constexpr std::array<std::string_view, 14> kTransShort{"Snp", "Ofs", "Clk", "Ck2", "Tik", "Kik", "Rim",
                                                       "Drp", "Hat", "Clp", "Kk2", "Snr", "Tom", "Sp2"};
constexpr std::array<std::string_view, 14> kTransLong{"Snap", "Offset", "Click", "Click 2", "Tick",  "Kick", "Rim",
                                                      "Drip", "Hat",    "Clap",  "Kick 2",  "Snare", "Tom",  "Snap 2"};
constexpr std::array<std::string_view, 2> kMix{"FM", "Mix"};
constexpr std::array<std::string_view, 2> kHat{"Clsd", "Open"};
constexpr std::array<std::string_view, 2> kOnOff{"Off", "On"};
constexpr std::array<std::string_view, 4> kModelShort{"DRUM", "SNAR", "CYMB", "HHAT"};
constexpr std::array<std::string_view, 4> kModelLong{"Drum / tom", "Snare", "Cymbal", "Hi-hat"};

// Names of the modulation-slot targets, as their own menu items call them
std::string_view targetName(Patch::Id id, bool longName) {
	switch (id) {
	case Patch::FM2_AMOUNT:
		return longName ? "Mod 2 level" : "M2LV";
	case Patch::FILTER_RESO:
		return longName ? "Resonance" : "RESO";
	case Patch::NOISE_FREQ:
		return longName ? "Noise pitch" : "NPIT";
	case Patch::DECIMATION:
		return longName ? "Decimation" : "DECI";
	case Patch::TRANS_PITCH:
		return longName ? "Click pitch" : "CPIT";
	case Patch::PITCH_DECAY:
		return longName ? "Sweep time" : "SWTM";
	case Patch::OSC_FINE:
		return longName ? "Fine" : "FINE";
	case Patch::FILTER_DRIVE:
		return longName ? "Filter drive" : "FDRV";
	case Patch::PWM_AMOUNT:
		return "PWM";
	case Patch::ATTACK:
		return longName ? "Attack" : "ATTK";
	case Patch::SLOPE:
		return longName ? "Decay curve" : "CURV";
	case Patch::PITCH_SLOPE:
		return longName ? "Sweep curve" : "SWCV";
	case Patch::OPEN_DECAY:
		return longName ? "Open decay" : "ODEC";
	default:
		return "?";
	}
}

// The targets offered for a model, in menu order after "Off"
deluge::vector<Patch::Id> targetsFor(Model model) {
	deluge::vector<Patch::Id> targets;
	for (Patch::Id id : deluge::drum_synth::kModTargets) {
		if (Patch::isUsed(model, id)) {
			targets.push_back(id);
		}
	}
	return targets;
}

template <size_t N>
deluge::vector<std::string_view> toVector(const std::array<std::string_view, N>& a) {
	return {a.begin(), a.end()};
}

bool isMacroField(const Patch& patch, Patch::Id id) {
	for (int32_t i = 0; i < deluge::drum_synth::kNumMacros; i++) {
		if (deluge::drum_synth::macroField(static_cast<Macro>(i), patch) == id) {
			return true;
		}
	}
	return false;
}

const Patch* patchOf(const ModControllableAudio* modControllable) {
	const auto* sound = static_cast<const Sound*>(modControllable);
	if (sound == nullptr || sound->getSynthMode() == SynthMode::FM) {
		return nullptr;
	}
	const Source& source = sound->sources[0];
	return source.oscType == OscType::DRUM_SYNTH ? source.drumSynthPatch : nullptr;
}

void setPatched(ModelStackWithThreeMainThings* modelStack, int32_t param, int32_t value) {
	ModelStackWithAutoParam* withParam = modelStack->getPatchedAutoParamFromId(param);
	if (withParam->autoParam != nullptr) {
		withParam->autoParam->setCurrentValueInResponseToUserInput(value, withParam);
	}
}

} // namespace

bool usesDrumSynth(const ModControllableAudio* modControllable) {
	return patchOf(modControllable) != nullptr;
}

Patch* currentPatch() {
	return const_cast<Patch*>(patchOf(soundEditor.currentModControllable));
}

void initSoundForDrumSynth(bool resetPatch) {
	Patch* patch = currentPatch();
	if (patch == nullptr) {
		return;
	}
	if (resetPatch) {
		*patch = deluge::drum_synth::reinitPatch(*patch, patch->model);
	}
	char modelStackMemory[MODEL_STACK_MAX_SIZE];
	ModelStackWithThreeMainThings* modelStack = soundEditor.getCurrentModelStack(modelStackMemory);
	for (int32_t i = 0; i < deluge::drum_synth::kNumMacros; i++) {
		const auto m = static_cast<Macro>(i);
		setPatched(modelStack, deluge::drum_synth::macroParam(m),
		           deluge::drum_synth::macroPresetValue((*patch)[deluge::drum_synth::macroField(m, *patch)]));
	}
	// ENV1 becomes a gate: the drum-synth envelope shapes the hit, and a shorter ENV1 release cuts it on note-off
	setPatched(modelStack, params::LOCAL_ENV_0_ATTACK, INT32_MIN);
	setPatched(modelStack, params::LOCAL_ENV_0_SUSTAIN, INT32_MAX);
	setPatched(modelStack, params::LOCAL_ENV_0_RELEASE, INT32_MAX);
	soundEditor.markInstrumentAsEdited();
}

void leaveDrumSynthIfActive(OscType newType) {
	Sound* sound = soundEditor.currentSound;
	if (sound == nullptr || newType == OscType::DRUM_SYNTH || soundEditor.currentSourceIndex != 0
	    || sound->sources[0].oscType != OscType::DRUM_SYNTH) {
		return;
	}
	deluge::drum_synth::unassignKnobs(*sound);
	sound->setupPatchingForAllParamManagers(currentSong); // cable acceptance depended on the drum synth
	soundEditor.markInstrumentAsEdited();
}

// ---------------------------------------------------------------------------------------------------------------

void Value::readCurrentValue() {
	const Patch* patch = currentPatch();
	setValue(patch ? (*patch)[id_] : 0);
}

void Value::writeCurrentValue() {
	if (Patch* patch = currentPatch()) {
		(*patch)[id_] = static_cast<uint8_t>(getValue()); // voices pick it up on their next 64-sample block
		soundEditor.markInstrumentAsEdited();
	}
}

bool Value::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	const Patch* patch = patchOf(modControllable);
	return patch != nullptr && Patch::isUsed(patch->model, id_) && !isMacroField(*patch, id_);
}

// ---------------------------------------------------------------------------------------------------------------

void Choice::readCurrentValue() {
	const Patch* patch = currentPatch();
	setValue(patch ? (*patch)[id_] : 0);
}

void Choice::writeCurrentValue() {
	if (Patch* patch = currentPatch()) {
		if (id_ == Patch::HAT_OPEN) {
			// The Decay macro plays whichever decay the hat uses: keep the one it played, load the other
			char modelStackMemory[MODEL_STACK_MAX_SIZE];
			ModelStackWithThreeMainThings* modelStack = soundEditor.getCurrentModelStack(modelStackMemory);
			const int32_t param = deluge::drum_synth::macroParam(Macro::DECAY);
			const int32_t preset = modelStack->paramManager->getPatchedParamSet()->getValue(param);
			(*patch)[deluge::drum_synth::macroField(Macro::DECAY, *patch)] = deluge::drum_synth::macroValue127(preset);
			(*patch)[id_] = static_cast<uint8_t>(getValue());
			setPatched(
			    modelStack, param,
			    deluge::drum_synth::macroPresetValue((*patch)[deluge::drum_synth::macroField(Macro::DECAY, *patch)]));
		}
		else {
			(*patch)[id_] = static_cast<uint8_t>(getValue());
		}
		soundEditor.markInstrumentAsEdited();
	}
}

deluge::vector<std::string_view> Choice::getOptions(OptType optType) {
	const bool longNames = display->haveOLED() && optType == OptType::FULL;
	switch (id_) {
	case Patch::OSC_WAVE:
	case Patch::MOD_WAVE:
	case Patch::MOD2_WAVE:
		return longNames ? toVector(kWaveLong) : toVector(kWaveShort);
	case Patch::FILTER_TYPE:
		return longNames ? toVector(kFilterLong) : toVector(kFilterShort);
	case Patch::TRANS_WAVE:
		return longNames ? toVector(kTransLong) : toVector(kTransShort);
	case Patch::MIX_MODE:
		return toVector(kMix);
	case Patch::HAT_OPEN:
		return toVector(kHat);
	default:
		return toVector(kOnOff);
	}
}

bool Choice::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	const Patch* patch = patchOf(modControllable);
	return patch != nullptr && Patch::isUsed(patch->model, id_);
}

// ---------------------------------------------------------------------------------------------------------------

void ModelSelect::readCurrentValue() {
	const Patch* patch = currentPatch();
	setValue(patch ? static_cast<int32_t>(patch->model) : 0);
}

void ModelSelect::writeCurrentValue() {
	Patch* patch = currentPatch();
	if (patch == nullptr) {
		return;
	}
	const auto model = static_cast<Model>(getValue());
	if (model != patch->model) {
		*patch = deluge::drum_synth::reinitPatch(*patch, model);
		initSoundForDrumSynth(false);
	}
}

deluge::vector<std::string_view> ModelSelect::getOptions(OptType optType) {
	return (display->haveOLED() && optType == OptType::FULL) ? toVector(kModelLong) : toVector(kModelShort);
}

bool ModelSelect::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return usesDrumSynth(modControllable);
}

// ---------------------------------------------------------------------------------------------------------------

bool MacroParam::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	const Patch* patch = patchOf(modControllable);
	return patch != nullptr && Patch::isUsed(patch->model, deluge::drum_synth::macroField(macro_, *patch));
}

// ---------------------------------------------------------------------------------------------------------------

void ModSlotTarget::readCurrentValue() {
	const Patch* patch = currentPatch();
	int32_t value = 0;
	if (patch != nullptr) {
		const Patch::Id target = deluge::drum_synth::modSlotTarget(*patch, slot_);
		const deluge::vector<Patch::Id> targets = targetsFor(patch->model);
		for (size_t i = 0; i < targets.size(); i++) {
			if (targets[i] == target) {
				value = static_cast<int32_t>(i) + 1;
			}
		}
	}
	setValue(value);
}

void ModSlotTarget::writeCurrentValue() {
	Patch* patch = currentPatch();
	if (patch == nullptr) {
		return;
	}
	const deluge::vector<Patch::Id> targets = targetsFor(patch->model);
	const int32_t value = getValue();
	const auto target = (value > 0 && value <= static_cast<int32_t>(targets.size()))
	                        ? targets[value - 1]
	                        : static_cast<Patch::Id>(Patch::kNumParams);
	deluge::drum_synth::setModSlotTarget(*patch, slot_, target);
	soundEditor.markInstrumentAsEdited();
}

deluge::vector<std::string_view> ModSlotTarget::getOptions(OptType optType) {
	const bool longNames = display->haveOLED() && optType == OptType::FULL;
	deluge::vector<std::string_view> options{"Off"};
	if (const Patch* patch = currentPatch()) {
		for (Patch::Id id : targetsFor(patch->model)) {
			options.push_back(targetName(id, longNames));
		}
	}
	return options;
}

bool ModSlotTarget::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	return usesDrumSynth(modControllable);
}

// ---------------------------------------------------------------------------------------------------------------

bool ModSlotAmount::isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const {
	const Patch* patch = patchOf(modControllable);
	return patch != nullptr && deluge::drum_synth::modSlotTarget(*patch, slot_) < Patch::kNumParams;
}

int32_t ModSlotAmount::getFinalValue() {
	return computeFinalValueForPan(getValue());
}

void ModSlotAmount::readCurrentValue() {
	setValue(computeCurrentValueForPan(soundEditor.currentParamManager->getPatchedParamSet()->getValue(getP())));
}

} // namespace deluge::gui::menu_item::drum_synth
