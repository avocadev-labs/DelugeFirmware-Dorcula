# USB storage mode

The Deluge's SD card as a USB drive on a computer, in a separate mode the user enters and leaves. While the computer
has the card, nothing on the Deluge may touch the file system, not even to read.

This folder is the class layer. It has no USB or SD code in it and is tested on the host
(`tests/unit/usb_storage_tests.cpp`, against a RAM disk).

| File | What it is |
|---|---|
| `block_device.h` | `BlockDevice`: the medium, in 512-byte blocks (count, write-protect, read, write, flush) |
| `scsi_disk.h/.cpp` | `ScsiDisk`: the SCSI commands a USB stick answers, sense data, eject. After the host ejects, the medium stays gone |
| `bulk_only_transport.h/.cpp` | `BulkOnlyTransport`: Bulk-Only Transport as a state machine. The USB layer performs each returned `TransportStep` and reports back |

Rules the layer keeps:

- Block data moves through one staging buffer, a chunk at a time.
- A command that fails, or that needs less data than the host announced, ends its data stage before the status goes
  out: the IN endpoint is halted, OUT data is taken and dropped.
- A broken command wrapper halts both endpoints until a Bulk-Only Mass Storage Reset.

Not here yet: the SD card as a `BlockDevice`, the USB descriptors and endpoint handling, card ownership, and the UI.
