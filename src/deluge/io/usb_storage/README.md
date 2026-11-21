# USB storage mode

The Deluge's SD card as a USB drive on a computer, in a separate mode the user enters and leaves. While the computer
has the card, nothing on the Deluge may touch the file system, not even to read.

This folder is the class layer. It has no USB or SD code in it and is tested on the host
(`tests/unit/usb_storage_tests.cpp`, against a RAM disk).

| File | What it is |
|---|---|
| `block_device.h` | `BlockDevice`: the medium, in 512-byte blocks (count, write-protect, read, write, flush) |
| `scsi_disk.h/.cpp` | `ScsiDisk`: the SCSI commands a USB stick answers, sense data, eject. After the host ejects, the medium stays gone |
| `storage_session.h/.cpp` | `StorageSession`: one session's life (waiting, connected, mounted, ejected, disconnected), when entering is refused, and what BACK does. Leaving while mounted is only possible by force and is remembered |
| `storage_screen.h` | `screenLines`: the two OLED lines and the 7-segment word for each session state; the forced-exit hold time |
| `sd_card_block_device.h` | `SdCardBlockDevice`: the SD card as the `BlockDevice`, through the host-only sector calls of `storage/card_ownership.h`; a read-only switch for the first hardware tests |
| `bulk_only_transport.h/.cpp` | `BulkOnlyTransport`: Bulk-Only Transport as a state machine. The USB layer performs each returned `TransportStep` and reports back |

Rules the layer keeps:

- Block data moves through one staging buffer, a chunk at a time.
- A command that fails, or that needs less data than the host announced, ends its data stage before the status goes
  out: the IN endpoint is halted, OUT data is taken and dropped.
- A broken command wrapper halts both endpoints until a Bulk-Only Mass Storage Reset.

Card ownership itself is in `RZA1/diskio.c` (`storage/card_ownership.h`): while the computer has the card, FatFS and
sample streaming get "not ready" from the disk layer, and taking the card back forces a fresh mount.

The mode is entered from SETTINGS > USB STORAGE (`gui/menu_item/usb_storage/enter.h`), which opens
`gui/ui/usb_storage_ui.h`: a confirm screen, then SELECT stops playback, kills the voices, marks the card ejected for
the audio file manager and hands it over; BACK takes it back, and the audio file manager's slow routine mounts it
afresh and re-validates the loaded samples, as after a real reinsertion. Every other button is swallowed in between.

## On the hardware

| File | What it is |
|---|---|
| `storage_descriptors.h/.cpp` | The descriptor set: one Bulk-Only SCSI interface, bulk OUT 0x02 then bulk IN 0x82. The order and the even IN number are forced by the Renesas driver (see the header) |
| `storage_device.h/.cpp` | `StorageDevice`: turns USB events into transport calls and transport steps into `StoragePort` calls; a fresh disk per session |
| `usb_storage_hooks.h` | The C interface the Renesas driver calls while `usbStorageActive` is set |
| `usb_storage_mode.h/.cpp` | `enterStorageMode` / `leaveStorageMode` / `storageRoutine`: the device wired to the SD card (read-only for now) and to the driver's generic transfer path on pipes 4 and 3 |

Entering swaps the descriptor set (`switchUSBPeripheralDescriptors` in `RZA1/usb/USBConnection.c`): the D+ pull-up is
dropped for 300 ms, the peripheral is closed, its interrupt queue emptied, and it is reopened with the storage
descriptors. `g_usb_peri_connected` stays clear in storage mode, which is what keeps MIDI and USB audio off.

The driver was changed in five gated places (`r_usb_pdriver.c`, `r_usb_pstdrequest.c`): endpoint events go to its
generic handlers; configured, detach, suspend and resume go to the hooks; Get Max LUN is answered; a Mass Storage Reset
is passed on; and CLEAR_FEATURE(HALT) leaves the halt in place while a reset is owed.

The hooks only note events. `storageRoutine`, a scheduler task, acts on them, because acting means reading the card.

Speed: storage mode opens the port at High Speed (MIDI and audio stay at Full Speed) and offers a 512-byte-packet
configuration, with the 64-byte one as the Full Speed fallback. While the host keeps transfers coming, `storageRoutine`
runs the driver's task itself, back to back, for up to 10 ms per pass; reads move in 64 KB chunks. The reason: a
computer gives up mounting after about 20 s, and at the first version's 0.24 MB/s the file allocation table of a 256 GB
card (about 31 MB) did not arrive in time.

Not here yet: writing (the card is offered read-only), the unsaved-song check, closing the sysex file API's open
files, and refreshing the browser and favourites on exit. The Full Speed version ran on a Deluge (enumeration and
reads correct); the High Speed one has not yet.
