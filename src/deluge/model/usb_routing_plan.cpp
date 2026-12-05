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

#include "model/usb_routing_plan.h"
#include "model/output.h"
#include "model/song/song.h"
#include "model/usb_route.h"
#include "storage/flash_storage.h"

namespace UsbRoutingPlan {

bool isRoutable(const Output* output) {
	return output != nullptr && output->type != OutputType::MIDI_OUT && output->type != OutputType::CV;
}

uint32_t countRoutable(const Song* song) {
	uint32_t count = 0;
	for (const Output* output = song ? song->firstOutput : nullptr; output; output = output->next) {
		if (isRoutable(output)) {
			count++;
		}
	}
	return count;
}

Output* routableAt(const Song* song, uint32_t index) {
	for (Output* output = song ? song->firstOutput : nullptr; output; output = output->next) {
		if (!isRoutable(output)) {
			continue;
		}
		if (index == 0) {
			return output;
		}
		index--;
	}
	return nullptr;
}

uint16_t activeDestinations(uint16_t route) {
	uint16_t destinations = route & UsbRoute::ANY_USB;
	if (FlashStorage::usbAudioMainMixOnUsb) {
		destinations &= (uint16_t)~UsbRoute::MAIN_MIX_CHANNELS;
	}
	return destinations;
}

bool destinationBlocked(uint16_t destination) {
	return FlashStorage::usbAudioMainMixOnUsb && (destination & UsbRoute::MAIN_MIX_CHANNELS) != 0;
}

AutoRouteResult autoRoute(Song* song, bool mainMixReserved, bool stereo) {
	AutoRouteResult result = {0, 0};
	if (song == nullptr) {
		return result;
	}

	const uint32_t firstChannel = mainMixReserved ? 2 : 0;
	const uint32_t width = stereo ? 2 : 1;
	const uint32_t capacity = (UsbRoute::kNumChannels - firstChannel) / width;

	bool anySelected = false;
	for (const Output* output = song->firstOutput; output; output = output->next) {
		if (isRoutable(output) && activeDestinations(output->usbRouting) != 0) {
			anySelected = true;
			break;
		}
	}

	for (Output* output = song->firstOutput; output; output = output->next) {
		if (!isRoutable(output)) {
			continue;
		}
		if (anySelected && activeDestinations(output->usbRouting) == 0) {
			continue;
		}
		if (result.routed >= capacity) {
			result.skipped++;
			continue;
		}
		const uint32_t channel = firstChannel + result.routed * width;
		const uint16_t destination = stereo ? UsbRoute::pairBit(channel / 2) : UsbRoute::monoBit(channel);
		output->usbRouting = UsbRoute::withSingleDestination(output->usbRouting, destination);
		result.routed++;
	}
	return result;
}

uint32_t resetAll(Song* song) {
	uint32_t changed = 0;
	for (Output* output = song ? song->firstOutput : nullptr; output; output = output->next) {
		if ((output->usbRouting & UsbRoute::ANY_USB) != 0) {
			output->usbRouting &= (uint16_t)~UsbRoute::ANY_USB;
			changed++;
		}
	}
	return changed;
}

} // namespace UsbRoutingPlan
