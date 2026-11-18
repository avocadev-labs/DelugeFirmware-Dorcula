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

/// Keeps the playback position across power-offs. While the song plays (internal clock), and when it stops, the
/// position is written to RESUME/POS_A.BIN or RESUME/POS_B.BIN on the card, with the song it belongs to. The first
/// PLAY after that song is opened again - at power-on or from the song browser - starts from there instead of from
/// the beginning. Later PLAYs start where they always did.
///
/// The Deluge gets no warning before its power goes, so the position is written every couple of seconds rather than
/// at power-off. Community feature RESUME PLAY POSITION turns all of it off.
namespace deluge::resume_position {

/// From PlaybackHandler::setupPlayback(): playback is starting at `pos` (also after a song swap, at 0).
void playbackStarted(int32_t pos);

/// Playback carries on but song-mode positions now count from here (switch from arranger to song mode).
void sessionRestarted();

/// From PlaybackHandler::endPlayback(), while the position can still be read: notes where playback stopped.
void playbackEnding();

/// From PlaybackHandler, when PLAY starts playback with nothing else deciding where from. True only for the first
/// PLAY of a song since it was loaded, if the position kept on the card is for that song and that mode.
/// @param arrangementMode whether playback is about to start in the arrangement
/// @param[out] pos where to start
bool takeResumePosition(bool arrangementMode, int32_t* pos);

/// Run from the INSTANT RESUME task, with the card free: reads the kept position once, then writes when due.
void routine();

/// Deletes the position files (RESUME/ only).
void clear();

} // namespace deluge::resume_position
