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

#include "io/usb_storage/usb_storage_mode.h"
#include "OSLikeStuff/scheduler_api.h"
#include "io/usb_storage/sd_card_block_device.h"
#include "io/usb_storage/storage_device.h"
#include "io/usb_storage/usb_storage_hooks.h"
#include "processing/engines/usb_audio_stream.h"
#include "storage/card_ownership.h"

extern "C" {
#include "RZA1/usb/r_usb_basic/r_usb_basic_if.h"
#include "drivers/usb/userdef/r_usb_pmidi_config.h"

extern volatile uint32_t usbLock;
extern uint16_t g_usb_peri_connected;

usb_er_t usb_pstd_transfer_start(usb_utr_t* ptr);
void usb_cstd_usb_task(void);
void usb_pstd_set_stall(uint16_t pipe);
void usb_cstd_clr_stall(usb_utr_t* ptr, uint16_t pipe);
void hw_usb_set_sqclr(usb_utr_t* ptr, uint16_t pipeno);
void detachedAsPeripheral(int32_t ip);

volatile uint8_t usbStorageActive = 0;
}

namespace deluge::usb_storage {

namespace {

// The driver gives its first two pipe rows to the first two endpoint descriptors: bulk OUT, then bulk IN. The names
// are the MIDI ones and read backwards: "BULK_IN" is the pipe the device receives on.
constexpr uint16_t kOutPipe = USB_CFG_PMIDI_BULK_IN;
constexpr uint16_t kInPipe = USB_CFG_PMIDI_BULK_OUT;

/// 64 KB per chunk: a read of any size moves through this. Each chunk costs one card command and one USB transfer, so
/// small chunks cap the throughput.
constexpr uint32_t kStagingSize = 128 * kBlockSize;

// How long one pass of the storage task may keep serving a busy host before the other tasks get their turn, and how
// long it waits for the host's next move before it counts the host as idle.
constexpr double kBusyPassSeconds = 0.010;
constexpr double kHostIdleSeconds = 0.002;
alignas(32) uint8_t staging[kStagingSize];

// What the driver noted since the storage task last ran. Both run as scheduler tasks, never as interrupts, so plain
// variables are enough.
enum Event : uint32_t {
	HOST_GONE = 1 << 0,
	CONFIGURED = 1 << 1,
	RESET = 1 << 2,
	RECEIVED = 1 << 3,
	SENT = 1 << 4,
	IN_HALT_CLEARED = 1 << 5,
	RESUMED = 1 << 6,
};
uint32_t pendingEvents = 0;
uint32_t requestedLength = 0;
uint32_t receivedLength = 0;
bool inHalted = false;

usb_utr_t outRequest;
usb_utr_t inRequest;

void outComplete(usb_utr_t* request, uint16_t, uint16_t) {
	// The driver leaves the bytes that did NOT arrive in tranlen. A short packet ends a transfer normally.
	if (request->status == USB_DATA_OK || request->status == USB_DATA_SHT) {
		receivedLength = requestedLength - request->tranlen;
		pendingEvents |= RECEIVED;
	}
}

void inComplete(usb_utr_t* request, uint16_t, uint16_t) {
	if (request->status == USB_DATA_NONE) {
		pendingEvents |= SENT;
	}
}

/// Runs a driver call with the USB lock held, as every user of the driver outside the USB task must.
template <typename Call>
void withUsbLock(Call call) {
	uint32_t wasLocked = usbLock;
	usbLock = 1;
	call();
	usbLock = wasLocked;
}

/// The storage interface's endpoints on the Renesas peripheral driver's generic transfer path.
class HardwarePort final : public StoragePort {
public:
	void receive(uint8_t* data, uint32_t length) override {
		requestedLength = length;
		outRequest.keyword = kOutPipe;
		outRequest.p_tranadr = data;
		outRequest.tranlen = length;
		outRequest.complete = outComplete;
		withUsbLock([] { usb_pstd_transfer_start(&outRequest); });
	}

	void send(const uint8_t* data, uint32_t length) override {
		inRequest.keyword = kInPipe;
		inRequest.p_tranadr = const_cast<uint8_t*>(data);
		inRequest.tranlen = length;
		inRequest.complete = inComplete;
		withUsbLock([] { usb_pstd_transfer_start(&inRequest); });
	}

	void stallIn() override {
		inHalted = true;
		withUsbLock([] { usb_pstd_set_stall(kInPipe); });
	}

	void stallBoth() override {
		withUsbLock([] {
			usb_pstd_set_stall(kInPipe);
			usb_pstd_set_stall(kOutPipe);
		});
	}
};

/// Runs the driver's own task: it moves the packets of the transfer in flight and calls the hooks.
void runUsbDriver() {
	withUsbLock([] { usb_cstd_usb_task(); });
}

SdCardBlockDevice medium{true}; // read-only until writing is proven on hardware
HardwarePort port;
StorageDevice device{medium, port, staging, kStagingSize};

/// Makes the host see a disconnect and then the other descriptor set.
void switchDescriptors(bool storage) {
	withUsbLock([storage] {
		// MIDI and USB audio key off this flag; one audio pass with it clear lets the stream tear itself down
		g_usb_peri_connected = 0;
		usbAudioStreamRoutine();
		detachedAsPeripheral(0);
		usbStorageActive = storage ? 1 : 0;
		switchUSBPeripheralDescriptors(storage ? 1 : 0);
	});
}

} // namespace

EntryRefusal enterStorageMode(bool cardPresent, bool recording) {
	EntryRefusal refusal = device.begin(cardPresent, recording);
	if (refusal != EntryRefusal::NONE) {
		return refusal;
	}
	pendingEvents = 0;
	inHalted = false;
	cardGiveToHost();
	switchDescriptors(true);
	return EntryRefusal::NONE;
}

void leaveStorageMode() {
	switchDescriptors(false);
	pendingEvents = 0;
	device.end();
	cardTakeBackFromHost();
}

const StorageSession& storageSession() {
	return device.session();
}

namespace {

/// Acts on what the driver noted since the last call.
void handleEvents(uint32_t events) {
	if (events & HOST_GONE) {
		device.hostGone();
	}
	if (events & RESUMED) {
		device.resumed();
	}
	if (events & CONFIGURED) {
		inHalted = false;
		device.configured();
	}
	else if (events & RESET) {
		// Reset recovery: the device ends the halts itself and starts both endpoints on DATA0; the host's own
		// CLEAR_FEATURE requests that follow then find nothing left to do.
		inHalted = false;
		withUsbLock([] {
			usb_cstd_clr_stall(nullptr, kInPipe);
			hw_usb_set_sqclr(nullptr, kInPipe);
			usb_cstd_clr_stall(nullptr, kOutPipe);
			hw_usb_set_sqclr(nullptr, kOutPipe);
		});
		device.massStorageReset();
	}
	else {
		if (events & RECEIVED) {
			device.received(receivedLength);
		}
		if (events & SENT) {
			device.sent();
		}
		if (events & IN_HALT_CLEARED) {
			device.inHaltCleared();
		}
	}
}

} // namespace

void storageRoutine() {
	static bool running = false;
	// Reading the card yields to the scheduler, which must not start a second pass over the same events
	if (running || !usbStorageActive || pendingEvents == 0) {
		return;
	}
	running = true;

	// The driver moves one packet per run of its task, and the scheduler runs that task every half millisecond: far
	// too slow for a computer mounting the card. So while the host keeps the transfers coming, this pass runs the
	// driver itself, back to back.
	double passStart = getSystemTime();
	double lastEvent = passStart;
	while (usbStorageActive) {
		double now = getSystemTime();
		if (pendingEvents != 0) {
			uint32_t events = pendingEvents;
			pendingEvents = 0;
			handleEvents(events);
			lastEvent = getSystemTime();
		}
		else if (now - lastEvent > kHostIdleSeconds || now - passStart > kBusyPassSeconds) {
			break;
		}
		else {
			runUsbDriver();
		}
	}
	running = false;
}

} // namespace deluge::usb_storage

extern "C" {

void usbStorageHookConfigured(void) {
	deluge::usb_storage::pendingEvents |= deluge::usb_storage::CONFIGURED;
}

void usbStorageHookHostGone(void) {
	// Whatever was in flight died with the bus
	deluge::usb_storage::pendingEvents = deluge::usb_storage::HOST_GONE;
}

void usbStorageHookResumed(void) {
	deluge::usb_storage::pendingEvents |= deluge::usb_storage::RESUMED;
}

void usbStorageHookMassStorageReset(void) {
	deluge::usb_storage::pendingEvents = deluge::usb_storage::RESET;
}

int usbStorageHookMayClearHalt(void) {
	return deluge::usb_storage::device.haltMayBeCleared() ? 1 : 0;
}

void usbStorageHookHaltCleared(uint16_t pipe) {
	// Only a halt this device set for a failed data stage is followed by the status; any other clear is the host
	// being thorough.
	if (pipe == deluge::usb_storage::kInPipe && deluge::usb_storage::inHalted) {
		deluge::usb_storage::inHalted = false;
		deluge::usb_storage::pendingEvents |= deluge::usb_storage::IN_HALT_CLEARED;
	}
}

} // extern "C"
