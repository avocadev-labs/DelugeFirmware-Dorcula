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
| `sd_card_block_device.h` | `SdCardBlockDevice`: the SD card as the `BlockDevice`, through the host-only sector calls of `storage/card_ownership.h`; a read-only switch for the first hardware tests |
| `bulk_only_transport.h/.cpp` | `BulkOnlyTransport`: Bulk-Only Transport as a state machine. The USB layer performs each returned `TransportStep` and reports back |

Rules the layer keeps:

- Block data moves through one staging buffer, a chunk at a time.
- A command that fails, or that needs less data than the host announced, ends its data stage before the status goes
  out: the IN endpoint is halted, OUT data is taken and dropped.
- A broken command wrapper halts both endpoints until a Bulk-Only Mass Storage Reset.

Card ownership itself is in `RZA1/diskio.c` (`storage/card_ownership.h`): while the computer has the card, FatFS and
sample streaming get "not ready" from the disk layer, and taking the card back forces a fresh mount.

Not here yet: the USB descriptors and endpoint handling, the task that runs the transport, stopping playback and
recording on entry, refreshing browsers and samples on exit, and the UI. Nothing calls this code so far.
