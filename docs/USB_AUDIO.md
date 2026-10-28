# USB Audio Feature Guide

## Controls

*Sending a track out* — open a synth, audio or kit clip, press SELECT, and choose `USB`. Each item is an on/off switch, and any number can be on at once.

| Item | What it does |
|---|---|
| `1` – `8` | Sends this track to that USB channel, mixed down to mono |
| `1-2`, `3-4`, `5-6`, `7-8` | Sends this track to that pair in stereo: left on the first channel, right on the second |
| `MAIN` | On by default. Off removes the track from the Deluge's own outputs, so it is heard only through USB |

Routing belongs to the track, so launching another clip on the same track keeps it. Several tracks sent to the same channel are mixed together there. A kit is routed as a whole. The routing is saved with the song.

*Taking audio in on a track* — on an audio track, open the input selector, choose `USB`, then press SELECT to pick:

| Item | What it does |
|---|---|
| `1` – `4` | That returning channel as the track's input, in mono on both sides |
| `1-2`, `3-4` | That returning pair as the track's input, in stereo |

The track then plays and records the returning audio like a line input, through its own filters, effects, volume and pan. A pair used by a track is not also added to the song mix by `RTN`.

*Routing the whole song from one place* — `SETTINGS > USB AUDIO`. The same per-track routing, without opening each clip: changes made here show up in the clip's `USB` menu and the other way round, because both edit the one setting the track carries.

| Item | What it does |
|---|---|
| `MAIN` (Main Mix on 1-2) | On reserves USB channels 1-2 for the complete Deluge main mix in stereo, exactly as the main outputs receive it, after the master filter, volume and compressor. Tracks routed to `1`, `2` or `1-2` are not sent while it is on, and the clip menu stops offering those. The main mix can be recorded alongside the individual tracks |
| `ROUT` (Routing) | A list of the main mix and every synth, kit and audio track of the song, in the order the arranger shows them, each with a checkbox and its USB destination. Turn SELECT to move; press it on a track to pick `OFF`, a channel or a pair, or on the main mix row to switch it. MIDI and CV tracks render no audio, so they are not listed or numbered |
| `AUTO` (Auto Route) | One press assigns tracks to consecutive channels in song order: after the main mix pair when that is on, from channel 1 otherwise. The tracks already sent over USB are the ones assigned; if none are, the first tracks of the song are, as many as fit. Each takes one mono channel, or one stereo pair in `STER` mode. Tracks that do not get a channel keep whatever routing they had. It runs once per press and nothing reassigns tracks afterwards, so manual changes and reordering stick until it is pressed again |
| `MODE` (Track Mode) | `MONO` or `STER`: what `AUTO` gives each track. Mono is the gain-compensated sum of left and right, so a centred track keeps its level. Any track can still be set to a pair or a channel by hand, whatever this says |
| `RSET` (Reset Routing) | Takes every track off USB. Whether a track stays in the Deluge's own outputs is kept |

Routing and the main-mix membership of tracks are saved in the song. `MAIN` and `MODE` are saved on the Deluge, with the settings below.

*Settings* — `SETTINGS > USB AUDIO`. These are saved on the Deluge, not in the song.

| Item | What it does |
|---|---|
| `RTN` | Which returning pair is mixed into the song: off, `1-2` or `3-4`. It joins before the song's effects, master filter, volume and compressor, so it is treated like the Deluge's own tracks |
| `RLVL` | Level of the `RTN` pair, 0–50 in 1.2 dB steps. 0 is silent, 40 is unchanged, 50 is +12 dB |
| `CMP` | Delay compensation, 0–100 ms. Holds the Deluge's own tracks back by this much so a track sent out to an external effect and returned lands in time with the rest. Set it to the round-trip delay of your external setup. 0 is off |

## How it works

- A track's USB copy is the difference its render makes to the mix, so nothing is rendered twice. Each routed destination costs about 0.2% of the processor.
- Returning audio passes through a 512-frame (~11.6 ms) buffer. Round trip on the Deluge's side is about 20 ms; the computer adds its own buffering on top.
- Delay compensation delays the Deluge's summed tracks and their reverb send. Audio arriving over USB is not delayed.
- 8 out and 4 in is the most a Full Speed USB connection carries at once at 16-bit, 44.1 kHz.

## Reading the routing from a computer

A computer can ask which tracks the loaded song has and where each one goes, over the existing JSON sysex
(`F0 00 21 7B 01 04 <seq> {json} F7`, the same channel the file commands use). Send

```json
{"song": {"offset": 0, "lines": 8}}
```

and the Deluge answers on the same MIDI port with `F0 00 21 7B 01 05 <seq> {json} F7`:

```json
{"^song": {"rev": 123456, "name": "SONG012", "dir": "SONGS", "mainMix": 0, "count": 11, "offset": 0,
  "tracks": [{"index": 0, "name": "KICKS", "type": "kit", "usb": 3}, ...]}}
```

- `tracks` lists routable tracks (MIDI and CV left out) in song order, at most 8 per reply. Ask again with `offset` 8, 16, … while `offset + 8 < count`.
- `usb` is the track's routing bits exactly as saved in the song: bit 0 = main outputs, bits 1–8 = mono on USB channel 1–8, bits 9–12 = stereo on pair 1-2, 3-4, 5-6, 7-8. A track can have several.
- `mainMix` 1 means channels 1-2 carry the main mix, so any track destination on them is silent.
- `rev` changes whenever the song, the main mix setting, or any track's name, type or routing changes. Poll page 0 and fetch the rest only when `rev` differs. The Deluge sends nothing unasked.
- `name` and `dir` are the song's own; a new song that was never saved has an empty `name`. Names are cut at 40 characters, and characters that cannot travel in sysex (quotes, backslashes, non-ASCII) show as `?`.

## Known limitations
- While connected as a USB audio device, the Deluge cannot host a USB MIDI controller. MIDI to and from the computer still works.
- Tracks are sent dry and before the master effects and volume.
- A track taken out of the main mix still sends its reverb tail to the main outputs.
- Kits route as a whole, not per drum. MIDI and CV tracks have no USB routing.
- On a dense song, routing costs about 1.5 voices.
- The return drops about one sample a second to stay in step with the computer's clock. This is inaudible.
- With CMP on, everything you play on the Deluge is heard that much later. Line inputs are delayed too.
