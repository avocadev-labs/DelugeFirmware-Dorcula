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

// User drum-synth presets on the SD card: DRUMSYNTH/<category folder>/<name>.XML, each a single tag
//   <drumSynthPreset firmwareVersion="..." drumSynthModel="drum" drumSynthPatch="0x..." />
// with the same two attributes a drum-synth oscillator saves in kits, songs and synth presets.

#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/presets.h"
#include "storage/storage_manager.h"
#include "util/d_string.h"
#include "util/functions.h"
#include <algorithm>
#include <cstring>
#include <strings.h>

namespace deluge::drum_synth {

namespace {

constexpr const char* kTag = "drumSynthPreset";
constexpr const char* kExtension = ".XML";

Error folderPath(Category category, String& path) {
	Error error = path.set(kUserPresetFolder);
	if (error == Error::NONE) {
		error = path.concatenate("/");
	}
	if (error == Error::NONE) {
		error = path.concatenate(categoryFolder(category));
	}
	return error;
}

Error filePath(Category category, const char* name, String& path) {
	Error error = folderPath(category, path);
	if (error == Error::NONE) {
		error = path.concatenate("/");
	}
	if (error == Error::NONE) {
		error = path.concatenate(name);
	}
	if (error == Error::NONE) {
		error = path.concatenate(kExtension);
	}
	return error;
}

/// The name a directory entry lists as a preset (no extension), or false for folders, hidden files, other files and
/// names too long to keep (the browser loads a preset by its name, so a shortened one wouldn't open)
bool presetNameOf(const FatFS::FileInfo& info, PresetName& name) {
	const char* file = info.fname;
	const size_t length = strlen(file);
	const size_t extensionLength = strlen(kExtension);
	if ((info.fattrib & (AM_DIR | AM_HID | AM_SYS)) != 0 || file[0] == '.' || file[0] == '_'
	    || length <= extensionLength || strcasecmp(file + length - extensionLength, kExtension) != 0) {
		return false;
	}
	const size_t nameLength = length - extensionLength;
	if (nameLength > static_cast<size_t>(kMaxUserPresetNameLength)) {
		return false;
	}
	memcpy(name.data(), file, nameLength);
	name[nameLength] = 0;
	return true;
}

} // namespace

Error readUserPresetList(Category category, UserPresetList& list) {
	list.clear();
	list.category = category;
	String path;
	Error error = folderPath(category, path);
	if (error != Error::NONE) {
		return error;
	}
	error = StorageManager::initSD(); // as the file browsers do: the card may have been swapped
	if (error != Error::NONE) {
		return error;
	}
	auto directory = FatFS::Directory::open(path.get());
	if (!directory) {
		// No folder yet: nothing saved in this category
		const bool missing = directory.error() == FatFS::Error::NO_PATH || directory.error() == FatFS::Error::NO_FILE;
		return missing ? Error::NONE : fatfsErrorToDelugeError(directory.error());
	}
	while (true) {
		auto info = directory->read();
		if (!info) {
			return fatfsErrorToDelugeError(info.error());
		}
		if (info->fname[0] == 0) {
			return Error::NONE; // end of the folder
		}
		PresetName name;
		if (presetNameOf(*info, name)) {
			list.add(name.data()); // keeps the first kMaxUserPresets in sorted order, whatever order the card lists
		}
	}
}

Error loadUserPreset(Category category, const char* name, Patch& patch) {
	String path;
	Error error = filePath(category, name, path);
	if (error != Error::NONE) {
		return error;
	}
	FilePointer filePointer;
	if (!StorageManager::fileExists(path.get(), &filePointer)) {
		return Error::FILE_NOT_FOUND;
	}
	error = StorageManager::openXMLFile(&filePointer, smDeserializer, kTag);
	if (error != Error::NONE) {
		return error;
	}

	Deserializer& reader = *activeDeserializer;
	Patch loaded = Patch::init(dsp::lxr::Model::DRUM);
	bool haveModel = false;
	char const* tagName;
	while (*(tagName = reader.readNextTagOrAttributeName())) {
		// The model comes first in the file: missing patch values take that model's init values
		if (!strcmp(tagName, "drumSynthModel")) {
			loaded = Patch::init(modelFromFileName(reader.readTagOrAttributeValue()));
			haveModel = true;
		}
		else if (!strcmp(tagName, "drumSynthPatch")) {
			uint8_t bytes[Patch::kNumParams];
			const int32_t length = reader.readTagOrAttributeValueHexBytes(bytes, sizeof bytes);
			readPatchBytes(bytes, length, loaded);
		}
		reader.exitTag();
	}
	activeDeserializer->closeWriter();

	if (!haveModel) {
		return Error::FILE_CORRUPTED;
	}
	patch = loaded;
	return Error::NONE;
}

Error saveUserPreset(Category category, const Patch& patch, PresetName& savedName) {
	for (int32_t number = 1; number <= kMaxUserPresetNumber; number++) {
		const PresetName name = userPresetName(category, number);
		String path;
		Error error = filePath(category, name.data(), path);
		if (error != Error::NONE) {
			return error;
		}
		if (StorageManager::fileExists(path.get())) {
			continue;
		}
		// No overwriting, even if the file appeared since the check
		error = StorageManager::createXMLFile(path.get(), smSerializer, false, false);
		if (error == Error::FILE_ALREADY_EXISTS) {
			continue;
		}
		if (error != Error::NONE) {
			return error;
		}
		Serializer& writer = GetSerializer();
		writer.writeOpeningTagBeginning(kTag);
		writer.writeFirmwareVersion();
		writePatch(writer, patch);
		writer.closeTag();
		error = writer.closeFileAfterWriting();
		if (error == Error::NONE) {
			savedName = name;
		}
		return error;
	}
	return Error::FILE_ALREADY_EXISTS; // all 999 numbers taken
}

} // namespace deluge::drum_synth
