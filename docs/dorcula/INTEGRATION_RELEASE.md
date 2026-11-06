# Integration build: drum machine + USB-Audio-1.0 multichannel

Branch `dorcula/integration`. Test binary `1.3.0-dev-6a97694f`. Built 2026-11-06. **Not flashed. Not hardware-tested.**

| | |
|---|---|
| Binary | `Hardware/DELUGE Backup CARD/_Firmware 2026-11-06/integration-6a97694f/Dorcula-USB-integration-6a97694f.bin` |
| Size / SHA-256 | 1,913,840 B / `d99b0b21937e81c92d039fc10d7de4bf59b01da6003710ff4a3c287c1e24bb71` |
| Build | `./dbt configure -DENABLE_SYSEX_LOAD=YES && ./dbt build release` (same sysex-load flag as the USB builds flashed before) |

## Sources

| Feature set | Branch | Commits | Base |
|---|---|---|---|
| LXR-02 drum engine + drum machine | `dorcula/drum-output-type` (PR #3) | 285817b7 drum page, 82d513bf LXR voices, fedd823e review fixes, 6744b30a MOD7+KIT drum machine | upstream main 13c7aee9 (2026-10-25) |
| USB multichannel | `dorcula/usb-song-report` | cef09150 USB-Audio-1.0 (sticknobills), dd5f367a docs, bc2f774a routing menu, 45eba5c2 song-report sysex | upstream bfd4a0b5 (2026-10-13) |
| OLED snapshot fix | `dorcula/oled-flicker` (PR #4) | ec3be95c | 6744b30a |

The `lxr-trigger-timing`, `lxr-lfo-control`, `lxr-presets` and `lxr-piano-mode` branches had no commits beyond 6744b30a
when this was built, so nothing from them is in it.

## Change log (on top of `dorcula/drum-output-type`)

1. **9ad0d43a: revert of upstream's stereo USB audio (#5055) and its options (#5061).** Both engines claim PIPE1/PIPE2
   (the only isochronous pipes, with opposite directions), the configuration descriptor, DMA channels 0/1 and the
   SOF/BRDY interrupt hooks, so only one can ship. The multichannel engine stays because it is verified on the OLED
   Deluge and songs already store per-track `usbRouting`. Every other upstream commit since bfd4a0b5 is kept, including
   the SampleRecorder, looper, stem-export, SD-performance and #4517 monitoring fixes.
2. **6a633bcf: merge of `usb-song-report`.** Three conflicts, each resolved as a union:
   - `audio_output.cpp`: the USB-return input branch runs first, and line-in monitoring keeps upstream's power-on
     fade-in.
   - `audio_input_selector.cpp`: track-name rendering also covers USB returns.
   - `tests/unit/CMakeLists.txt`: both test suites build.

   The `cpu_specific.h` DMA map now records channels 0/1 as USB audio.
3. **95384880:** a song saved on an upstream #5055 build (e.g. a246bb9) with an audio track input of `"usb"` now loads
   as USB return 1-2 instead of silently becoming NONE.
4. **6a97694f: merge of the OLED snapshot fix (PR #4).**

### What was checked statically

- **Drum engine untouched:** no drum/LXR file differs from `dorcula/drum-output-type`. In the shared files (menus,
  strings, definitions), the only lines removed are upstream-USB ones.
- **USB stack untouched:** all USB code is byte-identical to `usb-song-report`. The one exception is 8 lines in the
  USB-MIDI host driver, from upstream #5029 (release-build guards).
- **Resource map:**
  - DMA 0/1 = USB audio, 2 = SD, 4 = OLED, 6/7 = I2S. No overlap.
  - Flash setting bytes 199-203 are written once each; upstream's 198-200 are gone with the revert.
  - Interrupt priorities are unchanged by #5049.

## USB audio as implemented (read from code, not from earlier proposals)

| | |
|---|---|
| Device to host | 8 channels, 16-bit, 44.1 kHz, isochronous PIPE1, max 46 frames/packet (`USB_CFG_PAUDIO_CHANNELS`) |
| Host to device (return) | 4 channels, 16-bit, PIPE2, max 45 frames/packet (`USB_CFG_PAUDIO_RX_CHANNELS`) |
| Speed / sync | USB Full Speed, no feedback endpoint (both iso pipes are taken), so the return drops about 1 frame/s |
| Per-track route (`usbRouting`, per Output) | MAIN (stays in Deluge outputs, default), CH1-CH8 mono, PAIR12/34/56/78 stereo |
| Audio-track inputs | `usb1`-`usb4` mono, `usb12`/`usb34` stereo (`"usb"` read as `usb12`) |
| SETTINGS > USB AUDIO | MAIN (main mix on 1-2), ROUT, AUTO, MODE (mono/stereo), RSET, RTN, RLVL, CMP |

10 or more outgoing channels are **not** supported. That would need a smaller return and a different DMA granularity;
see `docs/USB_AUDIO.md`.

## Test results (host, 2026-11-06)

| Check | Result |
|---|---|
| `./dbt build release` | OK. No compiler warnings; one linker note (RWX LOAD segment) from the unchanged upstream linker script |
| `./dbt test` | 9/9 CTest suites passed. UnitTests: 307 tests, 571,186 checks, 0 failed (19 DrumSynth, 4 DrumVoiceDefaults, 7 UsbSongReport) |
| Internal SRAM, static | 2,050,772 B (+4,640 vs drum-only build). Internal heap left: 1,062,188 B |
| SDRAM bss | 399,536 B (+311,696 vs drum-only, mostly USB stream buffers; SDRAM is 64 MB) |
| CPU (estimate only) | The LXR oscillator alone costs 3.0-6.8 % of the 400 MHz CPU per voice (qemu instruction counts, `tests/lxr_bench`, 2026-10-27; the DSP is unchanged since). An 8-row drum machine is about 24-54 % before filters, FX and USB. **Not measured on hardware.** |

There are no unit tests for the USB stream engine or `usb_routing_plan`; neither source branch had any.

## Known limitations

- **Upstream's USB audio feature is gone:** 24-bit stereo, the OUTPUT = MAIN MIX/LINE IN option, the INPUT monitoring
  toggle, adaptive alternate setting for Windows, and the SETTINGS > USB AUDIO > ENABLED switch. The multichannel engine
  is 16-bit and always enumerates. `website/.../usb_audio.mdx` was reverted with it; `docs/USB_AUDIO.md` describes this
  build.
- A drum-machine Kit routes to USB as **one** track; rows cannot go to separate USB channels.
- USB-Audio-1.0 was untested by its author on OLED. It is verified here only for capture on ch 1-2 (2026-10-24). The
  routing menu, song report, return path and CMP have never been run on hardware.
- Nothing in the drum engine has run on hardware: timing, flam, LFO, polyphony, presets, sequencing.
- The OLED fix (PR #4) is unconfirmed on hardware.
- CPU headroom with 8 drum rows plus USB streaming is unknown, and voice culling is likely.
- Songs saved by this build do not load correctly on 1.2.1 (#5004). On older firmware, drum-synth rows play as triangle
  oscillators.

## Hardware test checklist

Run after flashing, with the card backed up first. Tick each item, and note the firmware shown under SETTINGS > FIRMWARE
VERSION (`6a97694f`).

**Boot and system**
- [ ] Boots to the last song; OLED shows no artefacts; SETTINGS > Voice usage readable
- [ ] Mac sees the Deluge with 8 in / 4 out at 44.1 kHz in Audio MIDI Setup; USB MIDI Ports 1-3 still enumerate
- [ ] Unplug and replug USB 5 times while a song plays: no freeze, and audio and MIDI come back each time
- [ ] Load, save and re-load a song with audio tracks: `usbRouting` and audio-track inputs survive
- [ ] Save and re-load a KIT with drum-synth rows, and a normal sample KIT
- [ ] Load an older song with sample kits, synths and audio clips; it plays as before
- [ ] SD: browse, load and save on the 256 GB FAT32 card; record a 1-minute audio clip with no "card too slow"

**USB audio**
- [ ] Track SELECT > USB > CH3: signal on USB input 3 only. Repeat for PAIR 5-6
- [ ] SETTINGS > USB AUDIO > MAIN on: main mix on 1-2, routed stems skip 1-2
- [ ] ROUT list shows every audio-producing track; AUTO / MODE / RSET act as documented in `docs/USB_AUDIO.md`
- [ ] RTN return: DAW output 1-2 is audible through the Deluge; RLVL changes its level
- [ ] Audio track with input `usb12` records the return; CMP compensates latency (measure a click round-trip)
- [ ] 30-minute capture of 8 channels while the drum machine plays: no dropouts or clicks (cap.swift gap check)
- [ ] Song report: DLG panel lists the song's tracks and routing, and changes within 1 s after loading another song

**Drum engine**
- [ ] Hold MOD7 + KIT: creates `DRUMnnn` with 8 drum-synth rows; every row sounds
- [ ] Trigger timing: 16 straight steps at 120 and 180 BPM recorded over USB; onsets on the grid (±1 ms)
- [ ] No flam: kick + snare on the same step recorded together, onsets within 1 sample-block
- [ ] OLED stays stable while editing drum params during playback (PR #4)
- [ ] LFO 1/2 routed to a drum macro modulate audibly; no zipper noise
- [ ] Polyphony: all 8 rows on 16ths plus a synth track. Note voice usage and CPU-load symptoms (culling, crackle)
- [ ] Edit one row's drum page: the other rows don't change
- [ ] Save a drum-synth row as a preset, load it in another kit; values are identical
- [ ] Sequencer: probability, iterance, fill, nudge and automation on drum rows

**MIDI**
- [ ] MIDI clock in from the DAW: tempo follows; start, stop and continue work; no drift over 5 minutes
- [ ] MIDI clock out to an external device; transport follows the Deluge
- [ ] DIN MIDI in and out unaffected

## Rollback

Deluge firmware is installed by putting a single `.bin` at the card root, then holding SHIFT at power-on. A power loss
during the update is harmless. Delete any `._*.bin` macOS sidecar first.

1. Copy any songs or kits saved with this build somewhere safe. Drum-synth rows play as triangles on older firmware.
2. Remove `Dorcula-USB-integration-6a97694f.bin` from the card root.
3. Put **one** previous build at the root, then update with SHIFT at power-on:

| Build | File (under `Hardware/DELUGE Backup CARD/`) | SHA-256 |
|---|---|---|
| USB-Audio-1.0 + routing menu (staged 10-26, likely what runs now) | `_Firmware 2026-10-26/USB-Audio-1.0-routing-menu.bin` | see `SHA256SUMS.txt` there (verified OK 2026-11-06) |
| USB-Audio-1.0, sysex-load build | `_Firmware 2026-10-26/from-card-root/deluge-usbaudio-1.0-sysexload.bin` | `2e97ef28ee94500781cee0a3613c78793b28f976319ba54bc67ed052f257cfde` |
| USB-Audio-1.0 (author's bin) | `_Firmware 2026-10-24/USB-Audio-1.0.bin` | `24a392eb362aed69c23e216cf101a222409260a1d16cb94ff9f51d853a0a37f0` |
| Upstream stereo USB, 1.3.0-dev-a246bb9 | `_Firmware 2026-10-24/deluge-v1_3_0-dev+2026_10_23-a246bb9.bin` | see `SHA256SUMS.txt` there |

The full card snapshot from 2026-10-24 evening, with a SHA-256 manifest, is in `CARD SNAPSHOT 2026-10-24 evening/`.
