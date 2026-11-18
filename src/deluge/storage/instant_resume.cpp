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
#include "storage/instant_resume.h"
#include "gui/l10n/l10n.h"
#include "gui/ui/audio_recorder.h"
#include "gui/ui/load/load_song_ui.h"
#include "gui/ui/ui.h"
#include "hid/buttons.h"
#include "hid/display/display.h"
#include "model/settings/runtime_feature_settings.h"
#include "model/song/song.h"
#include "processing/engines/audio_engine.h"
#include "storage/flash_storage.h"
#include "storage/resume_position.h"
#include "storage/storage_manager.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace deluge::instant_resume {

namespace {

constexpr int32_t kNumSlots = 2;
constexpr const char* kFolder = "RESUME";
constexpr const char* kSlotPaths[kNumSlots] = {"RESUME/SLOT_A.XML", "RESUME/SLOT_B.XML"};
// Left beside a slot while it loads at power-on; still there at the next power-on means that load crashed
constexpr const char* kBadPaths[kNumSlots] = {"RESUME/SLOT_A.BAD", "RESUME/SLOT_B.BAD"};
constexpr const char* kSongBeginning = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<song\n";
constexpr const char* kSongEnd = "\n</song>\n";
constexpr const char* kOriginAttribute = "resumeOrigin";

// Wait this long after the last change, so a snapshot doesn't land in the middle of a burst of edits
constexpr uint32_t kSettleSamples = 5 * kSampleRate;
// Both attributes come right after the firmware versions, well inside this
constexpr int32_t kHeaderBytes = 512;

struct Slot {
	uint32_t sequence = 0; // 0: no complete snapshot
	bool crashed = false;  // its .BAD marker is there
};

std::array<Slot, kNumSlots> slots;
bool scanned = false;
bool bootOver = false;
bool changed = false;
uint32_t changeTime = 0;
int32_t lastGoodSlot = -1;

// While a snapshot is being written, for writeSnapshotAttributes()
bool writingSnapshot = false;
uint32_t sequenceBeingWritten = 0;

/// Finds `attribute="` in `header` and returns where its value starts, or nullptr
const char* attributeValue(const char* header, const char* attribute) {
	for (const char* at = strstr(header, attribute); at != nullptr; at = strstr(at + 1, attribute)) {
		const size_t length = strlen(attribute);
		if (at[length] == '=' && at[length + 1] == '"') {
			return at + length + 2;
		}
	}
	return nullptr;
}

/// A slot's snapshot if its file is complete (ends like a song file), or none
uint32_t readCompleteSequence(const char* path, String* origin) {
	FIL file;
	if (f_open(&file, path, FA_READ) != FR_OK) {
		return 0;
	}
	char header[kHeaderBytes + 1]{};
	char tail[16]{};
	UINT read = 0;
	const FSIZE_t size = f_size(&file);
	bool complete = size > kHeaderBytes && f_read(&file, header, kHeaderBytes, &read) == FR_OK
	                && f_lseek(&file, size - strlen(kSongEnd)) == FR_OK
	                && f_read(&file, tail, strlen(kSongEnd), &read) == FR_OK && !strcmp(tail, kSongEnd);
	f_close(&file);

	const char* sequence = complete ? attributeValue(header, kSequenceAttribute) : nullptr;
	if (sequence == nullptr) {
		return 0;
	}
	if (origin != nullptr) {
		const char* value = attributeValue(header, kOriginAttribute);
		const char* end = value != nullptr ? strchr(value, '"') : nullptr;
		origin->clear();
		if (end != nullptr) {
			origin->set(value, static_cast<int32_t>(end - value));
		}
	}
	return strtoul(sequence, nullptr, 10);
}

void scanSlots() {
	if (scanned) {
		return;
	}
	scanned = true;
	for (int32_t i = 0; i < kNumSlots; i++) {
		slots[i] = {readCompleteSequence(kSlotPaths[i], nullptr), StorageManager::fileExists(kBadPaths[i])};
		if (slots[i].sequence != 0 && !slots[i].crashed
		    && (lastGoodSlot < 0 || slots[i].sequence > slots[lastGoodSlot].sequence)) {
			lastGoodSlot = i;
		}
	}
}

/// Puts the song's name and folder back to those of the song the snapshot came from, so SAVE goes there (asking
/// before overwriting it, as ever); a snapshot of a song never saved stays without a name
void restoreOrigin(const String& origin) {
	const char* path = origin.get();
	const char* slash = strrchr(path, '/');
	currentSong->name.clear();
	if (slash == nullptr) {
		currentSong->dirPath.set("SONGS");
		return;
	}
	currentSong->dirPath.set(path, static_cast<int32_t>(slash - path));
	const char* name = slash + 1;
	const char* extension = strrchr(name, '.');
	const int32_t nameLength = static_cast<int32_t>(
	    (extension != nullptr && !strcasecmp(extension, ".XML")) ? extension - name : strlen(name));
	if (nameLength > 0) {
		currentSong->name.set(name, nameLength);
	}
}

/// Loads one slot, guarded by its .BAD marker. @return true if the song is now the snapshot
bool loadSlot(int32_t slot) {
	String origin;
	const uint32_t sequence = readCompleteSequence(kSlotPaths[slot], &origin);
	if (sequence == 0) {
		return false;
	}
	FIL marker;
	if (f_open(&marker, kBadPaths[slot], FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) {
		return false; // without the marker a crash here could repeat at every power-on
	}
	f_close(&marker);

	currentSong->setSongFullPath(kSlotPaths[slot]);
	if (openUI(&loadSongUI)) {
		loadSongUI.performLoad();
	}
	// Not by comparing song pointers: the loaded song (or the blank one after a failure) can reuse the old one's memory
	const bool loaded = currentSong->resumeSequence == sequence;
	if (loaded) {
		restoreOrigin(origin);
	}
	// It didn't crash. If it failed anyway, it's left out until a new snapshot replaces it
	f_unlink(kBadPaths[slot]);
	slots[slot].crashed = !loaded;
	return loaded;
}

bool mayWriteNow() {
	return bootOver && changed && FlashStorage::defaultStartupSongMode == StartupSongMode::INSTANT_RESUME
	       && static_cast<uint32_t>(AudioEngine::audioSampleTimer - changeTime) >= kSettleSamples
	       && currentUIMode == UI_MODE_NONE && getCurrentUI() == getRootUI()
	       && audioRecorder.recordingSource == AudioInputChannel::NONE && currentSong != nullptr;
}

void writeSnapshot() {
	scanSlots();
	const int32_t slot = lastGoodSlot == 0 ? 1 : 0;
	const FRESULT folder = f_mkdir(kFolder);
	if (folder != FR_OK && folder != FR_EXIST) {
		changeTime = AudioEngine::audioSampleTimer; // try again once it settles again
		return;
	}
	if (StorageManager::createXMLFile(kSlotPaths[slot], smSerializer, true, false) != Error::NONE) {
		changeTime = AudioEngine::audioSampleTimer;
		return;
	}
	sequenceBeingWritten = nextSequence();
	writingSnapshot = true;
	currentSong->writeToFile();
	writingSnapshot = false;
	if (GetSerializer().closeFileAfterWriting(kSlotPaths[slot], kSongBeginning, kSongEnd) != Error::NONE) {
		slots[slot] = {};
		changeTime = AudioEngine::audioSampleTimer;
		return;
	}
	f_unlink(kBadPaths[slot]); // that marker was about the snapshot just replaced
	slots[slot] = {sequenceBeingWritten, false};
	lastGoodSlot = slot;
	changed = false;
}

} // namespace

void noteSongChanged() {
	changed = true;
	changeTime = AudioEngine::audioSampleTimer;
}

void snapshotRoutine() {
	// The playback position is kept in every startup mode, and is far too small a write to wait for the song to settle
	resume_position::routine();
	if (mayWriteNow()) {
		writeSnapshot();
	}
}

void writeSnapshotAttributes(Serializer& writer) {
	if (!writingSnapshot) {
		return;
	}
	writer.writeAttribute(kSequenceAttribute, static_cast<int32_t>(sequenceBeingWritten));
	writer.writeAttribute(kOriginAttribute, currentSong->name.isEmpty() ? "" : currentSong->getSongFullPath().get());
}

bool restoreSession() {
	scanSlots();
	if (Buttons::isButtonPressed(deluge::hid::button::BACK)) {
		display->consoleText(l10n::get(l10n::String::STRING_FOR_RESUME_SKIPPED));
		return false;
	}
	const uint32_t floor = runtimeFeatureSettings.getResumeFloor();
	std::array<int32_t, kNumSlots> order{0, 1};
	std::ranges::sort(order, [](int32_t a, int32_t b) { return slots[a].sequence > slots[b].sequence; });
	for (int32_t slot : order) {
		if (slots[slot].sequence == 0 || slots[slot].sequence < floor) {
			continue;
		}
		if (slots[slot].crashed) {
			display->consoleText(l10n::get(l10n::String::STRING_FOR_RESUME_FAILED));
			continue;
		}
		if (loadSlot(slot)) {
			lastGoodSlot = slot;
			changed = false;
			display->consoleText(l10n::get(l10n::String::STRING_FOR_RESUMED));
			return true;
		}
		display->consoleText(l10n::get(l10n::String::STRING_FOR_RESUME_FAILED));
	}
	return false;
}

void startupFinished() {
	bootOver = true;
	// Reads the kept playback position now, so it's there by the time PLAY can be pressed
	resume_position::routine();
}

uint32_t nextSequence() {
	scanSlots();
	uint32_t newest = runtimeFeatureSettings.getResumeFloor();
	for (const Slot& slot : slots) {
		newest = std::max(newest, slot.sequence);
	}
	return newest + 1;
}

void clearRecoveryData() {
	for (int32_t i = 0; i < kNumSlots; i++) {
		f_unlink(kSlotPaths[i]);
		f_unlink(kBadPaths[i]);
		slots[i] = {};
	}
	lastGoodSlot = -1;
	resume_position::clear();
}

} // namespace deluge::instant_resume
