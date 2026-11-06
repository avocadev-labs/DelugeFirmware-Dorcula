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

/// A drum machine is a Kit whose rows are all drum-synth voices (drum_machine_rows.h), so it saves, loads and plays
/// as any kit does.

#include "definitions_cxx.hpp"

class Clip;
class Kit;

namespace deluge::drum_synth {

/// The name prefix of new drum machines, which are saved in KITS like any kit
constexpr char const* kDrumMachineThingName = "DRUM";

/// Adds the drum machine's rows to a new, empty kit that isn't attached to a clip yet: one drum-synth SoundDrum per
/// row, its ParamManager backed up for `clip`, so attaching the kit to `clip` gives each drum its NoteRow.
/// @param kit the new kit
/// @param clip the clip the kit is about to be attached to
/// @return INSUFFICIENT_RAM if a row couldn't be made; the rows made before it stay in the kit
Error addDrumMachineRows(Kit& kit, Clip* clip);

} // namespace deluge::drum_synth
