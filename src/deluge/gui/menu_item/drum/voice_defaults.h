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
#include "definitions_cxx.hpp"
#include "modulation/params/param.h"
#include <array>
#include <cstdint>

/// Pure data describing how "Init drum voice" wires an ordinary kit-row Sound into a drum voice:
/// envelope 2 becomes the pitch sweep, envelope 3 the noise click. Kept free of UI/engine
/// dependencies so the mapping can be unit-tested on the host.
namespace deluge::gui::menu_item::drum {

namespace params = deluge::modulation::params;

/// Envelope indices used by the drum page (0-based; the UI shows them as ENV 2 and ENV 3).
constexpr uint8_t kSweepEnvelope = 1;
constexpr uint8_t kClickEnvelope = 2;

/// A patched parameter and the value it is set to, on the 0..50 scale the menus use.
struct PatchedDefault {
	int32_t param;
	int32_t menuValue;
};

/// A patch cable to create, with its depth as a percentage of full modulation (-100..100).
struct CableDefault {
	PatchSource source;
	int32_t param;
	int32_t percent;
};

constexpr int32_t envParam(int32_t base, uint8_t envelope) {
	return base + envelope;
}

constexpr std::array<PatchedDefault, 11> kPatchedDefaults{{
    // Amp envelope: no sustain, so every hit is a one-shot with a tail set by Decay.
    {params::LOCAL_ENV_0_ATTACK, 0},
    {params::LOCAL_ENV_0_SUSTAIN, 0},
    {params::LOCAL_ENV_0_RELEASE, 5},
    // Sweep envelope: instant attack, short decay (Sweep time), nothing else.
    {envParam(params::LOCAL_ENV_0_ATTACK, kSweepEnvelope), 0},
    {envParam(params::LOCAL_ENV_0_DECAY, kSweepEnvelope), 12},
    {envParam(params::LOCAL_ENV_0_SUSTAIN, kSweepEnvelope), 0},
    {envParam(params::LOCAL_ENV_0_RELEASE, kSweepEnvelope), 0},
    // Click envelope: a few milliseconds of noise on the transient.
    {envParam(params::LOCAL_ENV_0_ATTACK, kClickEnvelope), 0},
    {envParam(params::LOCAL_ENV_0_DECAY, kClickEnvelope), 3},
    {envParam(params::LOCAL_ENV_0_SUSTAIN, kClickEnvelope), 0},
    // A cable into noise volume only takes effect once the noise level is above minimum.
    {params::LOCAL_NOISE_VOLUME, 8},
}};

static_assert(static_cast<int>(PatchSource::ENVELOPE_1) == static_cast<int>(PatchSource::ENVELOPE_0) + kSweepEnvelope);
static_assert(static_cast<int>(PatchSource::ENVELOPE_2) == static_cast<int>(PatchSource::ENVELOPE_0) + kClickEnvelope);

constexpr std::array<CableDefault, 2> kCableDefaults{{
    {PatchSource::ENVELOPE_1, params::LOCAL_PITCH_ADJUST, 25},
    {PatchSource::ENVELOPE_2, params::LOCAL_NOISE_VOLUME, 60},
}};

/// Patch cable depth in the engine's fixed-point form, where 2^30 is full modulation.
constexpr int32_t cableAmountFromPercent(int32_t percent) {
	return static_cast<int32_t>((static_cast<int64_t>(percent) * (1 << 30)) / 100);
}

} // namespace deluge::gui::menu_item::drum
