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
#include "storage/resume_position.h"
#include "gui/ui/audio_recorder.h"
#include "model/settings/runtime_feature_settings.h"
#include "model/song/song.h"
#include "playback/mode/arrangement.h"
#include "playback/mode/playback_mode.h"
#include "playback/playback_handler.h"
#include "processing/engines/audio_engine.h"
#include "processing/stem_export/stem_export.h"
#include "storage/resume_position_record.h"
#include "storage/storage_manager.h"
#include <array>

namespace deluge::resume_position {

namespace {

constexpr const char* kFolder = "RESUME";
constexpr const char* kSlotPaths[kNumSlots] = {"RESUME/POS_A.BIN", "RESUME/POS_B.BIN"};

// While playing, the position on the card is at most this old
constexpr uint32_t kWriteIntervalSamples = 2 * kSampleRate;
// After a failed write (no card, card full...)
constexpr uint32_t kRetrySamples = 5 * kSampleRate;

Record latest;             // the newest position known: read from the card, or noted since
bool haveLatest = false;   // `latest` holds a position
bool readFromCard = false; // the card's slots have been looked at
bool dirty = false;        // `latest` isn't on the card yet
uint32_t timesNoted = 0;   // to tell if a newer position was noted while one was being written
int32_t newestSlotOnCard = -1;
uint32_t sequenceOnCard = 0;
uint32_t lastWriteTime = 0;
uint32_t retryTime = 0;
bool retrying = false;
// Song mode: the position playback started from, so that plus the ticks played since is the position now
int64_t sessionStartPos = 0;

bool enabled() {
	return runtimeFeatureSettings.get(RuntimeFeatureSettingType::ResumePlayPosition) == RuntimeFeatureStateToggle::On;
}

uint32_t currentSongKey() {
	return songKey(currentSong->dirPath.get(), currentSong->name.get());
}

/// Notes the position playback is at right now. Only with the internal clock: an external clock decides the
/// position itself, and during a count-in or a tempoless record there isn't one yet.
void noteCurrentPosition() {
	if (currentSong == nullptr || !playbackHandler.isInternalClockActive() || playbackHandler.ticksLeftInCountIn != 0) {
		return;
	}
	const bool arrangementMode = currentPlaybackMode == &arrangement;
	const int64_t pos =
	    arrangementMode ? arrangement.getLivePos() : sessionStartPos + playbackHandler.getActualSwungTickCount();

	latest = Record{};
	latest.songKey = currentSongKey();
	latest.arrangement = arrangementMode ? 1 : 0;
	latest.pos = foldPosition(pos);
	seal(latest); // sealed again with its sequence number when written
	haveLatest = true;
	dirty = true;
	timesNoted++;
	// This position came from this very song object: it isn't one to resume from
	currentSong->resumePositionConsidered = true;
}

/// Reads both slots. @return false if the card couldn't be read at all (try again later)
bool readSlots() {
	if (StorageManager::initSD() != Error::NONE) {
		return false; // no card in
	}
	std::array<Record, kNumSlots> slots{};
	for (int32_t i = 0; i < kNumSlots; i++) {
		FIL file;
		const FRESULT opened = f_open(&file, kSlotPaths[i], FA_READ);
		if (opened == FR_NO_FILE || opened == FR_NO_PATH) {
			slots[i].magic = 0; // nothing there
			continue;
		}
		if (opened != FR_OK) {
			return false;
		}
		UINT read = 0;
		const FRESULT result = f_read(&file, &slots[i], sizeof(Record), &read);
		f_close(&file);
		if (result != FR_OK || read != sizeof(Record)) {
			slots[i].magic = 0;
		}
	}
	newestSlotOnCard = newestValidSlot(slots.data());
	if (newestSlotOnCard >= 0) {
		sequenceOnCard = slots[newestSlotOnCard].sequence;
		// Unless playback already got going before the card could be read
		if (!haveLatest) {
			latest = slots[newestSlotOnCard];
			haveLatest = true;
		}
	}
	return true;
}

bool writeLatest() {
	if (StorageManager::initSD() != Error::NONE) {
		return false;
	}
	const FRESULT folder = f_mkdir(kFolder);
	if (folder != FR_OK && folder != FR_EXIST) {
		return false;
	}
	const int32_t slot = slotToWrite(newestSlotOnCard);
	Record record = latest;
	record.sequence = sequenceOnCard + 1;
	seal(record);

	FIL file;
	// The file keeps its size, so this rewrites one sector of data and the directory entry, and no allocation tables
	if (f_open(&file, kSlotPaths[slot], FA_WRITE | FA_OPEN_ALWAYS) != FR_OK) {
		return false;
	}
	UINT written = 0;
	const FRESULT result = f_write(&file, &record, sizeof(Record), &written);
	const FRESULT closed = f_close(&file);
	if (result != FR_OK || closed != FR_OK || written != sizeof(Record)) {
		return false;
	}
	newestSlotOnCard = slot;
	sequenceOnCard = record.sequence;
	return true;
}

} // namespace

void playbackStarted(int32_t pos) {
	sessionStartPos = pos;
	if (currentSong != nullptr) {
		currentSong->resumePositionConsidered = true;
	}
}

void sessionRestarted() {
	sessionStartPos = -playbackHandler.getActualSwungTickCount();
}

void playbackEnding() {
	if (enabled()) {
		noteCurrentPosition();
	}
}

bool takeResumePosition(bool arrangementMode, int32_t* pos) {
	if (currentSong == nullptr || currentSong->resumePositionConsidered) {
		return false;
	}
	currentSong->resumePositionConsidered = true;
	// A song never saved has no name to know it by. One brought back by INSTANT RESUME is the song that was playing;
	// a new blank one isn't.
	if (currentSong->name.isEmpty() && currentSong->resumeSequence == 0) {
		return false;
	}
	if (!enabled() || !haveLatest || !appliesTo(latest, currentSongKey(), arrangementMode)) {
		return false;
	}
	*pos = latest.pos;
	return true;
}

void routine() {
	if (!readFromCard) {
		readFromCard = readSlots();
		return;
	}
	if (!enabled()) {
		dirty = false;
		return;
	}
	const uint32_t now = AudioEngine::audioSampleTimer;
	if (playbackHandler.isInternalClockActive() && static_cast<uint32_t>(now - lastWriteTime) >= kWriteIntervalSamples) {
		noteCurrentPosition();
	}
	if (!dirty || (retrying && static_cast<uint32_t>(now - retryTime) < kRetrySamples)) {
		return;
	}
	// Not into a recording being written to the card, or a stem export
	if (audioRecorder.recordingSource != AudioInputChannel::NONE || stemExport.processStarted) {
		return;
	}
	// Playback can stop while the card is being written: that position must not be taken for the one written
	const uint32_t writing = timesNoted;
	if (writeLatest()) {
		dirty = timesNoted != writing;
		retrying = false;
		lastWriteTime = now;
	}
	else {
		retrying = true;
		retryTime = now;
	}
}

void clear() {
	for (const char* path : kSlotPaths) {
		f_unlink(path);
	}
	haveLatest = false;
	dirty = false;
	newestSlotOnCard = -1;
	// sequenceOnCard stays: the next record still has to be newer than anything a failed delete left behind
}

} // namespace deluge::resume_position
