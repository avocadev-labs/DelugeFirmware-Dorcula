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

#include <cstddef>
#include <cstdint>

class JsonSerializer;
class Song;

/// Describes the loaded song's tracks and their USB routing to a computer, for the `song` JSON sysex request.
///
/// Read-only: it reports the same per-track UsbRoute bits the menus edit and the song saves, so the computer never
/// keeps its own copy of routing. Nothing is sent unasked; a client polls and compares `rev`, which changes whenever
/// the song, a track name or a track's routing changes, so a song swap needs no hook in the load path.
namespace UsbSongReport {

/// Tracks per reply. Eight names at the longest still keep one reply well inside the 1 KB sysex buffers.
constexpr uint32_t kMaxTracksPerPage = 8;

/// Longest name sent, in characters. Longer names are cut, never replaced.
constexpr size_t kMaxNameChars = 40;

/// Copies a name into `out` so it can sit inside a JSON string in a sysex message: quotes, backslashes, control
/// characters and anything outside 7-bit ASCII become '?', and the copy stops at kMaxNameChars or the buffer size.
/// @param in    the name; nullptr counts as empty
/// @param out   destination, always terminated
/// @param outSize size of `out` in bytes, at least 1
inline void copyJsonSafe(const char* in, char* out, size_t outSize) {
	size_t limit = outSize - 1 < kMaxNameChars ? outSize - 1 : kMaxNameChars;
	size_t i = 0;
	for (; in != nullptr && in[i] != 0 && i < limit; i++) {
		auto c = static_cast<unsigned char>(in[i]);
		out[i] = (c < 0x20 || c >= 0x7F || c == '"' || c == '\\') ? '?' : static_cast<char>(c);
	}
	out[i] = 0;
}

/// Folds bytes into a 32-bit FNV-1a hash.
/// @param hash the running hash; start from kHashSeed
/// @param data the bytes
/// @param length how many
/// @return the new running hash
inline uint32_t hashBytes(uint32_t hash, const void* data, size_t length) {
	auto bytes = static_cast<const uint8_t*>(data);
	for (size_t i = 0; i < length; i++) {
		hash = (hash ^ bytes[i]) * 16777619u;
	}
	return hash;
}

constexpr uint32_t kHashSeed = 2166136261u;

/// A value that changes whenever anything this report describes changes: the song's path and name, the main mix
/// reservation, and every routable track's name, type and routing, in order.
/// @param song the song, or nullptr
/// @param mainMixOnUsb whether channels 1-2 carry the main mix
/// @return the signature, folded to 31 bits so it stays a positive JSON integer
uint32_t signature(Song* song, bool mainMixOnUsb);

/// Writes the `^song` reply body: song name and path, `rev`, the main mix flag, the routable track count, and the
/// tracks from `offset`, at most `lines` (capped at kMaxTracksPerPage). Each track is {index, name, type, usb}, where
/// `usb` is its raw UsbRoute bits and `index` its place among routable tracks in song order.
/// @param writer a JSON writer already holding the reply header
/// @param song the song, or nullptr for an empty report
/// @param offset first track to list
/// @param lines how many tracks to list
void writeReply(JsonSerializer& writer, Song* song, uint32_t offset, uint32_t lines);

} // namespace UsbSongReport
