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

/// The record kept on the card for the playback position (resume_position.h), and the rules for reading it back.
/// Nothing here touches the card or the song, so the unit tests can run it on a computer.
namespace deluge::resume_position {

constexpr uint32_t kRecordMagic = 0x534F5044; // "DPOS" in the file
constexpr uint32_t kRecordVersion = 1;
constexpr int32_t kNumSlots = 2;

struct Record {
	uint32_t magic = kRecordMagic;
	uint32_t version = kRecordVersion;
	uint32_t sequence = 0;   // goes up with every write: the higher of the two slots is the newer
	uint32_t songKey = 0;    // which song, see songKey()
	int32_t arrangement = 0; // 1: a position in the arrangement; 0: ticks played in song (session) mode
	int32_t pos = 0;
	uint32_t checksum = 0; // of everything above
};
static_assert(sizeof(Record) == 28, "the record is written to the card as it is");

[[nodiscard]] constexpr uint32_t fnv1a(const char* data, size_t length, uint32_t hash = 2166136261u) {
	for (size_t i = 0; i < length; i++) {
		hash = (hash ^ static_cast<uint8_t>(data[i])) * 16777619u;
	}
	return hash;
}

/// Identifies a song by its folder and name. Case doesn't count, as it doesn't on the card.
[[nodiscard]] constexpr uint32_t songKey(const char* dirPath, const char* name) {
	uint32_t hash = 2166136261u;
	for (const char* part : {dirPath, "/", name}) {
		for (; *part != 0; part++) {
			const char c = (*part >= 'a' && *part <= 'z') ? static_cast<char>(*part - 'a' + 'A') : *part;
			hash = fnv1a(&c, 1, hash);
		}
	}
	return hash;
}

[[nodiscard]] inline uint32_t checksumOf(const Record& record) {
	return fnv1a(reinterpret_cast<const char*>(&record), offsetof(Record, checksum));
}

inline void seal(Record& record) {
	record.checksum = checksumOf(record);
}

/// False for a slot that was never written, half written when the power went, or written by something else
[[nodiscard]] inline bool isValid(const Record& record) {
	return record.magic == kRecordMagic && record.version == kRecordVersion && record.pos >= 0
	       && (record.arrangement == 0 || record.arrangement == 1) && record.checksum == checksumOf(record);
}

/// @return the slot holding the newest valid record, or -1 if neither does
[[nodiscard]] inline int32_t newestValidSlot(const Record* slots) {
	int32_t newest = -1;
	for (int32_t i = 0; i < kNumSlots; i++) {
		if (isValid(slots[i]) && (newest < 0 || slots[i].sequence > slots[newest].sequence)) {
			newest = i;
		}
	}
	return newest;
}

/// The slot the next record goes to: never the one holding the newest valid record, so a power cut during the write
/// leaves that one intact.
[[nodiscard]] inline int32_t slotToWrite(int32_t newestValid) {
	return newestValid == 0 ? 1 : 0;
}

/// Ticks played in song mode only ever count up. Clips take the position modulo their length, so folding it at a
/// large power of two keeps it in range without moving any clip whose length divides that (all but odd lengths, and
/// those only after some 100,000 bars).
[[nodiscard]] constexpr int32_t foldPosition(int64_t pos) {
	constexpr int64_t kFold = int64_t{1} << 30;
	if (pos < 0) {
		return 0;
	}
	return static_cast<int32_t>(pos % kFold);
}

/// Whether PLAY should start from `record`: it has to be for this song and for the mode about to play.
[[nodiscard]] inline bool appliesTo(const Record& record, uint32_t currentSongKey, bool arrangementMode) {
	return isValid(record) && record.pos > 0 && record.songKey == currentSongKey
	       && (record.arrangement != 0) == arrangementMode;
}

} // namespace deluge::resume_position
