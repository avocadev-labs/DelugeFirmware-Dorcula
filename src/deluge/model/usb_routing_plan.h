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

class Output;
class Song;

/// Song-wide operations on the per-track UsbRoute bits, for SETTINGS > USB AUDIO. The bits themselves stay on each
/// Output and are saved with the song as before; nothing here adds a second place routing lives.
///
/// "Song order" is the song's own list of tracks, which is the order the arranger shows them in. MIDI and CV tracks
/// render no audio, so they are left out of the order and never numbered.
namespace UsbRoutingPlan {

/// Whether a track renders audio and so can be sent over USB.
bool isRoutable(const Output* output);

/// How many routable tracks the song has.
uint32_t countRoutable(const Song* song);

/// The index-th routable track in song order, or nullptr past the end.
Output* routableAt(const Song* song, uint32_t index);

/// The track's USB destinations that are actually heard: with the main mix held on channels 1-2, a destination on
/// those channels is silent and so does not count as sending the track anywhere.
uint16_t activeDestinations(uint16_t route);

/// Whether the main mix reservation hides this destination.
bool destinationBlocked(uint16_t destination);

struct AutoRouteResult {
	uint32_t routed;  ///< Tracks given a channel.
	uint32_t skipped; ///< Tracks that wanted one after the channels ran out. Their routing is left as it was.
};

/// Assigns tracks to consecutive USB channels, in song order, one run at a time.
///
/// The tracks already sent over USB are the ones assigned; if none are, the first tracks in the song are, as many as
/// fit. Channels start after the main mix pair when that is reserved. Each track takes one channel, or one stereo
/// pair when stereo is set; any other destination it had is replaced. Tracks that do not get a channel, and MIDI
/// and CV tracks, are not touched. Running it again recomputes from the current order, and nothing keeps
/// reassigning afterwards.
AutoRouteResult autoRoute(Song* song, bool mainMixReserved, bool stereo);

/// Takes every track off USB. Whether a track stays in the Deluge's own outputs is kept. Returns how many changed.
uint32_t resetAll(Song* song);

} // namespace UsbRoutingPlan
