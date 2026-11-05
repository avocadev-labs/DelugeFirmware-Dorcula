# Drum synth (Project Dorcula, phase 1)

A new oscillator type for OSC1, **Drum synth**, that runs the drum voices of the Erica Synths LXR-02 inside an
ordinary Deluge Sound. It works on kit rows and synth tracks, with everything a Sound already has after it:
Deluge filters, envelopes, LFOs, patch cables, FX, sequencer automation, sidechain, choke and saving. The DSP is a
port of the LXR-02 firmware (GPL-3.0); see [Licensing](#licensing).

Nothing about existing sounds, kits, presets, the sequencer or USB audio changes: the engine only runs where OSC1
is set to Drum synth.

## Using it

1. On a kit row (or a synth), open the sound editor, go to **OSC1 > Type** and pick **Drum synth** (`DSYN` on
   7-segment Deluges). The row is set up for it: the six macros are loaded, ENV1 becomes a gate (attack 0, full
   sustain, longest release) and some gold knobs move to the macros (below).
2. Press **select** on the type to open the **Drum synth** menu:

| Page | Items |
|---|---|
| **Model** | Drum / tom (LXR drum 1-3), Snare, Cymbal, Hi-hat. Changing it loads that voice's LXR init settings |
| **Play** | The six macros: FM / mix, Pitch sweep, Drum decay, Tone, Click, Drive |
| **Oscillators** | Osc wave, Coarse, Fine, Mod wave, Mod coarse, Mod 2 wave, Mod 2 coarse, Mod 2 level, FM or mix, Noise pitch, PWM |
| **Envelopes** | Sweep time, Sweep curve, Attack, Decay curve, Repeat, Open decay, Hat (closed/open) |
| **Click and filter** | Transient, Click pitch, Filter type, Resonance, Filter drive, Decimation, Velocity to level |

Only the items a model uses are shown. Values are 0-127 like on the LXR (the macros are 0-50 like other Deluge
params, covering the same range). The drum synth is OSC1-only; a file that puts it on OSC2 loads a sine there.

3. The kit-row **Drum** page (phase 0) shows the drum synth's own FM, sweep, decay, tone, click and drive on drum-synth
   rows, in place of the envelope-based sweep and click it uses on other rows. **Actions > Init drum voice** resets
   a drum-synth row to its model's init settings.

### The six macros

They're patched params, so each can be learned to a gold knob, recorded as automation (per-step parameter locks
included), and be the destination of patch cables from velocity, LFOs, envelopes, random, MPE and so on.

| Macro | Plays | Borrowed param (what patch-cable and automation lists call it) |
|---|---|---|
| FM / mix | FM depth (drum, cymbal, hi-hat); noise/tone mix (snare) | OSC1 pulse width |
| Pitch sweep | pitch envelope depth | OSC1 feedback |
| Drum decay | amp envelope decay (both hat decays) | OSC1 wave index |
| Tone | the LXR filter's cutoff | Mod1 feedback |
| Click | transient level | Mod2 feedback |
| Drive | the LXR voice distortion | Osc2 feedback |

A drum-synth OSC1 has no pulse width or wave index, and the feedback params only do anything in FM synth mode, so
nothing else uses them. The catch is the borrowed names in the patch-cable and automation lists.

### Gold knobs

Selecting Drum synth moves knob pairs that are still at their defaults (switching away puts them back):

| Knob mode button | Becomes |
|---|---|
| Attack / Release (ENV1 is only a gate now) | **Sweep** / **Decay** |
| LFO rate / depth | **Tone** / **FM** |
| Portamento (custom) | **Click** |

Cutoff/resonance (Deluge filter), level/pan, delay, reverb, stutter and bitcrush keep their usual jobs. Drive is on
the Play page and the Drum page, or learn it to any knob.

### Switching back

Changing OSC1 from Drum synth to anything else (in the type menu, or by loading a sample or recording into it)
gives back what it borrowed: the six macro params go back to their defaults (pulse width and wave index centred, FM
feedback off), their automation and patch cables are removed, and the moved knobs return. ENV1 stays as it is. The
drum-synth patch itself is kept, so switching back to Drum synth picks it up again.

### LXR behaviours on the Deluge

- **Retrigger:** set the row's polyphony to **Mono** and a new hit restarts the voice, as on the LXR (the example
  kit does this).
- **Open/closed hat choke:** put both hat rows in **Choke** polyphony. Choke rows cut each other, like the LXR's
  shared hat voice.
- **One-shot:** each hit plays to the end of its amp envelope. A shorter ENV1 release cuts it at note-off instead
  (a gate mode).
- On a hi-hat, the Decay macro plays whichever decay the hat uses: the open decay when Hat is set to Open. Switching
  Hat keeps each decay's value.
- **Repeat** retriggers the first part of the amp envelope (attack sets the repeat length): claps, flams, rolls.
- **Pitch** follows the Deluge: transpose, OSC1 cents, pitch bend, pitch params and keyboard notes all act on all
  of the voice's oscillators together. Note 60 untransposed plays the LXR's own tuning.
- Unison works: each unison voice is a separate drum-synth voice, detuned and spread.
- **Velocity to level** is the LXR's own switch. Deluge's velocity-to-volume patch cable still applies on top, so
  normally leave the LXR switch off.

## Example kit

`contrib/dorcula/KITS/DORCULA INDUSTRIAL.XML`, generated by `scripts/dorcula/make_drum_synth_kit.py`: Iron Kick,
Furnace Kick, Girder Tom, Rust Snare, Shrapnel Clap, Foundry Hat and Foundry Open (a choke pair), Sheet Metal,
Static Zap, Bitgrinder, Anvil and Piston Rim. Copy it to the SD card's `KITS` folder. It hasn't been loaded on a
Deluge yet: loading it is one of the first things to check on hardware.

`tests/lxr_bench/demo.cpp` renders the same presets to WAV files (the raw engine, without Deluge filter, FX or
level).

## How it's built

| Part | Where |
|---|---|
| DSP, ported from the LXR (oscillators, FM, envelopes, transients, filter, shaper, decimator, the four voice topologies) | `src/deluge/dsp/lxr/` |
| Lookup tables, extracted from the LXR sources by script | `dsp/lxr/lxr_tables.cpp`, `scripts/dorcula/gen_lxr_tables.py` |
| Glue: macros, voice pool, patch storage and files, gold knobs | `src/deluge/processing/drum_synth/` |
| Oscillator type, render path, voice lifecycle | `OscType::DRUM_SYNTH`; `Voice::renderBasicSource`, `VoiceUnisonPartSource`, `Source` |
| Saving | `Sound` reads/writes `drumSynthModel` and `drumSynthPatch` on the `osc1` tag |
| Menus | `src/deluge/gui/menu_item/drum_synth/`, `menus.cpp`, `osc/type.h` |

Details worth knowing:

- **Control rate.** The LXR updates envelopes and pitch once per 64-sample block, and its envelope times are
  defined per block. Each drum-synth voice keeps its own 64-sample block buffer, so timing is the LXR's whatever
  size the Deluge renders.
- **Int16 signal path.** The engine works in 16-bit integers with saturating adds, as the LXR does; that's part of
  its grit. Output is scaled to the level of a full-scale Deluge oscillator.
- **ARM float conversions.** The LXR computes FM offsets as `(uint32_t)(float)`, which ARM clamps to 0 for negative
  values, so the negative half of the modulator adds no phase (half-wave FM). This is written out explicitly (as a
  VCVT instruction on ARM builds), because the same C++ is undefined on other platforms.
- **Band-limited table quirk.** Below 440 Hz the LXR's integer log picks octave table 4 for tri/saw/square. Kept.
- **DC.** Some LXR settings (PWM especially) produce large DC offsets that the LXR's AC-coupled outputs remove.
  The voice output has a 5 Hz DC remover at block rate for the same effect. Apart from the 127 case above, this is the only
  place the drum synth departs from the LXR.
- **Attack or decay at 127.** On the LXR the curve gives a step of exactly 0 there, so the stage never ends (a
  drone, on a monophonic machine). Here 127 uses 126's step, still minutes long, so a hit can't hold a Deluge voice
  forever.
- **Sample rate.** 44.1 kHz instead of the LXR's 44.14 kHz: 1.6 cents lower, inaudible.
- **Files.** The 32 patch values are one hex attribute, in a fixed order that's only ever appended to; files from
  older versions fill missing values with the model's init values. Older firmware reads `type="drumSynth"` as a
  triangle and ignores the rest. Sounds without a drum synth save exactly as before.

### Not ported (Deluge equivalents used instead)

Per-voice LFOs and the LXR's mod matrix (Deluge LFOs, envelopes and patch cables do this); the LXR mixer, pan and
volume; the master FX (tube/fold/RAT distortion, ring mod, reverb, delay, compressor); user-sample oscillators
(disabled in the LXR source too). Ring-mod synth mode doesn't offer the drum synth (like DX7 and samples).

## Verification

| Check | Result |
|---|---|
| **Golden test** (`tests/lxr_golden`): the unmodified LXR C code, driven through its own MIDI CC handler, against the port, both on an emulated Cortex-A9 | 39 cases (every model, waveform, filter mode, transient, FM/mix, repeat, slopes, velocity, drive, decimation): **bit-identical** with strict math; with the Deluge's release flags (-ffast-math, no FMA), max 9 LSB difference (-71 dBFS), 60-111 dB SNR |
| **Unit tests** (`tests/unit/drum_synth_tests.cpp`, host) | 16 new tests (all models play and end, render size doesn't change output, pitch tracking, ARM conversion semantics, table selection, repeat, extreme settings stay finite, macro mapping against the Deluge param formulas, macro substitution, file compatibility, model names). Whole suite: 297/297 pass |
| **Firmware build** | `./dbt build release` clean |
| **Independent code review** of the integration (voice lifecycle, render path, files, menus, patching) | No crash or memory-safety defects found. Fixed after review: borrowed params left set when OSC1 stopped being a drum synth; attack/decay 127 never ending; pool memory leaked if allocation failed; drum synth on OSC2 from a file; open-hat decay macro |
| **On hardware** | **not done yet**: nothing has been flashed |

## Performance

Measured by counting executed Cortex-A9 instructions (qemu's built-in tracing, `tests/lxr_bench/run.sh`), built with
the firmware's release flags. qemu doesn't model timing, so cycles are an estimate (1.2 to 2 cycles per instruction
for this float-heavy code on the A9, which has no FMA and slow division).

| Voice | Instructions / sample | Est. share of the 400 MHz CPU per voice |
|---|---|---|
| Drum, FM kick | 226 | 3.0 - 5.0 % |
| Drum, worst case (PWM, noise FM, PCM click, resonant HP, decimator) | 308 | 4.1 - 6.8 % |
| Snare | 199 | 2.6 - 4.4 % |
| Cymbal / hi-hat (3-op FM) | 256 | 3.4 - 5.6 % |
| *Deluge DX7 voice, init patch / all 6 operators (same method)* | *41 / 86* | *0.5 - 1.9 %* |

So a drum-synth voice costs about 3-6 DX7 voices: it's scalar float code written for the LXR's Cortex-M7, while
the DX7 engine is fixed-point NEON. Rough polyphony: 10-20 drum-synth voices sounding at once before the Deluge
starts culling, fewer alongside other heavy tracks. A 16-row kit with Mono rows and choked hats rarely has more than
about 8 sounding. The Deluge culls the oldest voices under overload, as it does for any engine. **SETTINGS > Voice usage** (live/average/max) shows the real numbers on hardware.

Speed-ups so far keep the output bit-identical (26 % off the first version): ARM VCVT for conversions, skipping
re-application of unchanged settings, and exact shortcuts for a settled drive smoother and a full-rate decimator.
Going further means changing the arithmetic (NEON, fixed point), which would no longer be bit-exact to the LXR.

Memory, against the same build without the drum synth: internal RAM +33 KB (code and menus), SDRAM +97 KB (the
oscillator and transient tables), firmware image +129 KB. Per voice: 544 bytes in fast RAM, allocated when first needed;
up to 16 released voices are kept for reuse. Per drum-synth oscillator: 33 bytes.

## Licensing

- The LXR-02 firmware is GPL-3.0-only, with additional terms under GPL section 7; the Deluge firmware is
  GPL-3.0-or-later. The combined firmware is distributable under GPL-3.0. Files ported from the LXR keep Erica
  Synths' copyright line and `SPDX-License-Identifier: GPL-3.0-only`, name the LXR files they come from, and say
  how they were modified. See [NOTICE_LXR.md](NOTICE_LXR.md).
- The LXR's section 7(e) term doesn't allow "Erica Synths", "LXR" or "LXR-02" to be used in a way that suggests
  this firmware comes from or is approved by Erica Synths. Truthful statements of origin are allowed. So the
  engine is called **Drum synth** on the Deluge, and the docs say where its DSP came from.
- Several of the 12 transients are labelled in the LXR source as recordings of other sources (freesound.org
  uploads, a Mattel drum, "md"/"808" captures). Erica Synths publishes them under GPL-3.0, and that's the licence
  we have; their underlying provenance isn't documented. They're all in one table (`kTransientData`) if they ever
  need replacing.

## Installing (only when approved)

Not flashed yet. The firmware is a normal community-firmware `.bin`; one file runs on both OLED and 7SEG units.

### Getting the file

Every push to a `dorcula/**` branch and every PR builds it. On the run's page under **Artifacts**, download
`dev_Release_build_bundle` and take the `deluge-*.bin` out of it (the `.elf`, `.hex`, `.map` and `.nmdump` are debug
aids, not for the SD card). From a terminal:

```sh
gh run list --branch dorcula/drum-synth --workflow "Pull Request Build" --limit 1
gh run download <run-id> -n dev_Release_build_bundle -D firmware/
```

Check the size before every install: a `.bin` of 0 bytes or of about 3.5 MB and larger can make a 7SEG Deluge
inoperable (Synthstrom's warning). This build is about 1.9 MB.

### Before the first install

- Back up the whole SD card. `SONGS`, `KITS`, `SYNTHS` and `SAMPLES` stay untouched by the update, but a backup is the
  only way back if a bug corrupts a save.
- Note the current firmware: hold **SHIFT**, press the **SELECT** knob, scroll to **Firmware Version**.
- 7SEG units: hold the bottom-left pad while powering on to read the bootloader number. 0006 to 0008 need nothing;
  0003 to 0005, or no number at all, need Synthstrom's bootloader precautions first. OLED units: the logo must animate
  at boot with no static; otherwise the bootloader needs updating via Synthstrom support.
- Keep the current firmware's `.bin` (official or community) somewhere safe to roll back with.

### Installing

1. Remove the SD card and put it in the computer.
2. Move any existing `.bin` off the card's root. The updater refuses to work with two or more `.bin` files.
3. Copy the new `deluge-*.bin` into the card's root folder. Optionally also copy
   `contrib/dorcula/KITS/DORCULA INDUSTRIAL.XML` into `KITS`.
4. Eject safely, reinsert, and with the Deluge **off** hold **SHIFT** while powering on. A 7SEG shows `UPDA` with a
   spinner, then `DONE`; an OLED shows an updating screen. It takes about a minute.
5. Recheck **Firmware Version**; it should read the `v1_3_0-dev+<date>-<sha>` from the file name.

If the update doesn't start, the usual causes are macOS dotfiles on the card root (delete them), a card the Deluge
can't read (`CArd` on screen: reseat or swap the card), or a bootloader that needs updating. A power loss mid-update
is recoverable by repeating the procedure.

### Rolling back

Copy the saved previous `.bin` to the card root (alone), hold **SHIFT** while powering on.

### First things to check

The type menu, a drum-synth row playing and saving/reloading, the example kit loading, and Voice usage with a busy kit.
