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

#include "model/usb_song_report.h"
#include "model/output.h"
#include "model/song/song.h"
#include "model/usb_routing_plan.h"
#include "storage/flash_storage.h"
#include "storage/storage_manager.h"
#include <cstring>

namespace UsbSongReport {

namespace {

uint32_t hashString(uint32_t hash, const char* text) {
	// The terminator goes in too, so "AB"+"C" and "A"+"BC" differ.
	return hashBytes(hash, text, strlen(text) + 1);
}

void writeSafeAttribute(JsonSerializer& writer, const char* name, const char* value) {
	char safe[kMaxNameChars + 1];
	copyJsonSafe(value, safe, sizeof(safe));
	writer.writeAttribute(name, safe, false);
}

} // namespace

uint32_t signature(Song* song, bool mainMixOnUsb) {
	uint32_t hash = hashBytes(kHashSeed, &mainMixOnUsb, sizeof(mainMixOnUsb));
	if (song == nullptr) {
		return hash & 0x7FFFFFFF;
	}
	hash = hashString(hash, song->dirPath.get());
	hash = hashString(hash, song->name.get());
	for (Output* output = song->firstOutput; output; output = output->next) {
		if (!UsbRoutingPlan::isRoutable(output)) {
			continue;
		}
		auto type = static_cast<uint8_t>(output->type);
		hash = hashBytes(hash, &type, sizeof(type));
		hash = hashBytes(hash, &output->usbRouting, sizeof(output->usbRouting));
		hash = hashString(hash, output->name.get());
	}
	return hash & 0x7FFFFFFF;
}

void writeReply(JsonSerializer& writer, Song* song, uint32_t offset, uint32_t lines) {
	bool mainMixOnUsb = FlashStorage::usbAudioMainMixOnUsb;
	uint32_t count = UsbRoutingPlan::countRoutable(song);
	if (lines > kMaxTracksPerPage) {
		lines = kMaxTracksPerPage;
	}

	writer.writeOpeningTag("^song", false, true);
	writer.writeAttribute("rev", static_cast<int32_t>(signature(song, mainMixOnUsb)), false);
	writeSafeAttribute(writer, "name", song ? song->name.get() : nullptr);
	writeSafeAttribute(writer, "dir", song ? song->dirPath.get() : nullptr);
	writer.writeAttribute("mainMix", mainMixOnUsb ? 1 : 0, false);
	writer.writeAttribute("count", static_cast<int32_t>(count), false);
	writer.writeAttribute("offset", static_cast<int32_t>(offset), false);
	writer.writeArrayStart("tracks", false, false);
	for (uint32_t index = offset; index < count && index < offset + lines; index++) {
		Output* output = UsbRoutingPlan::routableAt(song, index);
		writer.writeOpeningTag(nullptr, false, true);
		writer.writeAttribute("index", static_cast<int32_t>(index), false);
		writeSafeAttribute(writer, "name", output->name.get());
		writer.writeAttribute("type", outputTypeToString(output->type), false);
		writer.writeAttribute("usb", static_cast<int32_t>(output->usbRouting), false);
		writer.closeTag();
	}
	writer.writeArrayEnding("tracks", false, false);
	writer.closeTag(true);
}

} // namespace UsbSongReport
