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

/// Menu items for the drum-synth oscillator type (OscType::DRUM_SYNTH, see processing/drum_synth). Settings of the
/// patch are 0-127 values, as on the LXR-02 they come from; the six macros are ordinary patched params (0-50), so
/// they can be learned to gold knobs, automated per step and given patch cables.

#include "gui/menu_item/integer.h"
#include "gui/menu_item/patched_param/integer.h"
#include "gui/menu_item/selection.h"
#include "processing/drum_synth/drum_synth.h"

class Sound;
class ModControllableAudio;

namespace deluge::gui::menu_item::drum_synth {

using deluge::drum_synth::Macro;
using deluge::dsp::lxr::Patch;

/// Whether the sound's OSC1 is a drum synth
bool usesDrumSynth(const ModControllableAudio* modControllable);
/// The patch of the sound being edited, or nullptr
Patch* currentPatch();

/// Sets the sound up for the drum synth: macros from the patch, and ENV1 as a gate (attack 0, full sustain, longest
/// release) so the drum-synth envelope shapes every hit. Used when OSC1 becomes a drum synth and by "Init drum voice".
void initSoundForDrumSynth(bool resetPatch);

/// Call before changing the type of the source being edited. If it's a drum-synth OSC1 becoming something else, the
/// gold knobs it moved go back. The drum-synth params keep their values, automation and cables, which do nothing
/// until OSC1 is a drum synth again. ENV1 is left as it is.
void leaveDrumSynthIfActive(OscType newType);

/// One 0-127 setting of the patch
class Value final : public Integer {
public:
	Value(l10n::String name, Patch::Id id) : Integer(name), id_(id) {}
	void readCurrentValue() override;
	void writeCurrentValue() override;
	[[nodiscard]] int32_t getMaxValue() const override { return Patch::maxValue(id_); }
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;

private:
	Patch::Id id_;
};

/// A setting of the patch with named values: waveforms, filter type, transient, on/off switches
class Choice final : public Selection {
public:
	Choice(l10n::String name, Patch::Id id) : Selection(name), id_(id) {}
	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType) override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;

private:
	Patch::Id id_;
};

/// Which LXR voice to run. Changing it loads that voice's init settings.
class ModelSelect final : public Selection {
public:
	using Selection::Selection;
	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType) override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;
};

/// A macro: a patched param that plays one patch setting (see drum_synth::Macro)
class MacroParam final : public patched_param::Integer {
public:
	MacroParam(l10n::String name, Macro macro)
	    : patched_param::Integer(name, name, deluge::drum_synth::macroParam(macro), RenderingStyle::BAR),
	      macro_(macro) {}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;

private:
	Macro macro_;
};

/// Which patch field a modulation slot plays: Off, or one of the continuous fields the model uses
/// (drum_synth::kModTargets)
class ModSlotTarget final : public Selection {
public:
	ModSlotTarget(l10n::String name, int32_t slot) : Selection(name), slot_(slot) {}
	void readCurrentValue() override;
	void writeCurrentValue() override;
	deluge::vector<std::string_view> getOptions(OptType optType) override;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;

private:
	int32_t slot_;
};

/// A modulation slot's amount: an offset (-25 to 25, 0 = none) on its target field. Patch an LFO or envelope to it
/// for modulation; shown once the slot has a target.
class ModSlotAmount final : public patched_param::Integer {
public:
	ModSlotAmount(l10n::String name, int32_t slot)
	    : patched_param::Integer(name, name, deluge::drum_synth::kModSlotParams[slot], RenderingStyle::PAN),
	      slot_(slot) {}
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override;

protected:
	[[nodiscard]] int32_t getMaxValue() const override { return kMaxMenuRelativeValue; }
	[[nodiscard]] int32_t getMinValue() const override { return kMinMenuRelativeValue; }
	int32_t getFinalValue() override;
	void readCurrentValue() override;

private:
	int32_t slot_;
};

/// Wraps a menu item so it only shows when OSC1 is *not* a drum synth: the Drum page's envelope-based sweep and
/// click do nothing for a drum synth, which has its own.
template <typename T>
class UnlessDrumSynth final : public T {
public:
	using T::T;
	bool isRelevant(ModControllableAudio* modControllable, int32_t whichThing) const override {
		return T::isRelevant(modControllable, whichThing) && !usesDrumSynth(modControllable);
	}
};

} // namespace deluge::gui::menu_item::drum_synth
