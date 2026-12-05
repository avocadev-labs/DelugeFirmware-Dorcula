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

#include <cstdint>

class Serializer;

/// INSTANT RESUME startup mode: a few seconds after the song stops changing, playing or stopped, the whole song is
/// written to RESUME/SLOT_A.XML or RESUME/SLOT_B.XML, never to the user's own song file. Each snapshot goes to the
/// slot that doesn't hold the last good one, so a power cut mid-write still leaves a complete snapshot. At power-on
/// the newest complete snapshot taken since the last song load or save is loaded, transport stopped, and SAVE goes
/// to the song it came from. A snapshot that crashed the boot is skipped the next time (a .BAD file beside it).
namespace deluge::instant_resume {

/// The song attribute holding a snapshot's number; Song reads it back so a restore can tell the snapshot loaded
constexpr const char* kSequenceAttribute = "resumeSequence";

/// The song changed since the last snapshot: a new one is due once it settles.
void noteSongChanged();

/// The snapshot routine, run by the task scheduler about once a second.
void snapshotRoutine();

/// Called from Song::writeToFile: adds the snapshot's sequence number and source song while a snapshot is written.
/// @param writer the song's serializer
void writeSnapshotAttributes(Serializer& writer);

/// At power-on in INSTANT RESUME mode. Holding BACK skips it.
/// @return true if a snapshot was loaded; false to load the last song instead
bool restoreSession();

/// Boot is over (the startup song loaded or not): snapshots may begin.
void startupFinished();

/// The sequence number the next snapshot gets. Saved as the resume floor whenever a song is loaded or saved, so only
/// later snapshots win over that song at the next power-on.
uint32_t nextSequence();

/// Deletes the snapshot files and their .BAD markers (RESUME/ only; songs are never touched).
void clearRecoveryData();

} // namespace deluge::instant_resume
