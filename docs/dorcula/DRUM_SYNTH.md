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
| **Presets** | Category, Preset (104 factory presets per drum, then your own), Save preset. See [DRUM_PRESETS.md](DRUM_PRESETS.md) |
| **Model** | Drum / tom (LXR drum 1-3), Snare, Cymbal, Hi-hat. Changing it loads that voice's LXR init settings |
| **Play** | The six macros: FM / mix, Pitch sweep, Drum decay, Tone, Click, Drive |
| **Oscillators** | Osc wave, Coarse, Fine, Mod wave, Mod coarse, Mod 2 wave, Mod 2 coarse, Mod 2 level, FM or mix, Noise pitch, PWM |
| **Envelopes** | Sweep time, Sweep curve, Attack, Decay curve, Repeat, Open decay, Hat (closed/open) |
| **Click and filter** | Transient, Click pitch, Filter type, Resonance, Filter drive, Decimation, Velocity to level |
| **Modulation** | Mod A target, Mod A amount, Mod B target, Mod B amount (see [Modulation](#modulation)) |

Only the items a model uses are shown. Values are 0-127 like on the LXR (the macros are 0-50 like other Deluge
params, covering the same range). The drum synth is OSC1-only; a file that puts it on OSC2 loads a sine there.

3. The kit-row **Drum** page (phase 0) shows the drum synth's own osc wave (Sine, Triangle, Saw, Square, Noise, PWM;
   only for models that use it), FM, sweep, decay, tone, click and drive on drum-synth rows, in place of the envelope-based sweep and click it uses on other rows. **Actions > Init drum voice** resets
   a drum-synth row to its model's init settings.

### The six macros

They're patched params of their own, so each can be learned to a gold knob, recorded as automation (per-step
parameter locks included), and be the destination of patch cables from velocity, LFOs, envelopes, random, MPE and so
on. Cables add to them: an LFO swings a macro around wherever it's set, even at 0.

| Macro | Plays | Param (patch-cable and automation lists) |
|---|---|---|
| FM / mix | FM depth (drum, cymbal, hi-hat); noise/tone mix (snare) | Drum FM / mix |
| Pitch sweep | pitch envelope depth | Drum pitch sweep |
| Drum decay | amp envelope decay (both hat decays) | Drum decay |
| Tone | the LXR filter's cutoff | Drum tone |
| Click | transient level | Drum click |
| Drive | the LXR voice distortion | Drum drive |

### Gold knobs

Selecting Drum synth moves knob pairs that are still at their defaults (switching away puts them back):

| Knob mode button | Becomes |
|---|---|
| Attack / Release (ENV1 is only a gate now) | **Sweep** / **Decay** |
| Cutoff / Resonance | **Tone** / **FM** (as FM synth mode takes this pair for its modulators) |
| Portamento (custom) | **Click** |

LFO rate / depth, level/pan, delay, reverb, stutter and bitcrush keep their usual jobs. The Deluge filter's cutoff
and resonance are in the filter menus, or learn them to any knob. Drive is on the Play page and the Drum page.

### Switching back

Changing OSC1 from Drum synth to anything else (in the type menu, or by loading a sample or recording into it)
gives the moved knobs back. ENV1 stays as it is. The drum-synth patch and the drum params (with their cables and
automation) are kept but do nothing, so switching back to Drum synth picks everything up again.

### LXR behaviours on the Deluge

- **Retrigger:** set the row's polyphony to **Mono** and a new hit restarts the voice, as on the LXR (the example
  kit does this). The Deluge voice keeps its drum-synth voice across the restart (`unassignStuff(..., restarting)`),
  and a hit that is still sounding fades out under the new hit's first 64-sample block instead of being cut to zero
  in one sample. That cut, up to 27000 of 32767 on top of the new attack, was the flam-like double attack on
  adjacent steps (tests in `tests/unit/drum_synth_timing_tests.cpp`). A restarted voice is never delayed; a new one
  is silent for its first render window (at most 128 samples), as for every Deluge sound (`Voice::render`,
  `justCreated`).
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

## Modulation

Each row modulates on its own: a kit row is its own Sound, with its own LFO1 and LFO3, per-hit LFO2, LFO4 and
envelopes, and its own patch cables. Editing KICK's modulation never touches SNARE. The drum synth uses the
Deluge's LFOs and patch cables rather than the LXR's per-voice LFO and mod matrix (see
[LXR_MODULATION.md](LXR_MODULATION.md) for why, and the full diagnosis).

- **LFO shape, rate, sync:** the row's LFO1-4 menus, as for any sound. The LFO knob-mode button gives LFO1 rate and
  depth (LFO1 to pitch).
- **Destination and amount:** a patch cable. Open a macro or a modulation-slot amount in the Drum synth menu, press
  select (or a mod-source shortcut), pick the source (LFO, envelope, velocity, random...) and set the amount.
- **Pitch and tuning:** the Deluge's own Pitch and Osc1 pitch params.
- **Everything else:** two **modulation slots** per row, on the **Modulation** page. Set *Mod A target* to a
  setting (Mod 2 level, Resonance, Noise pitch, Decimation, Click pitch, Sweep time, Fine, Filter drive, PWM,
  Attack, Decay curve, Sweep curve, Open decay; only the ones the model uses are listed), then patch a source to
  *Mod A amount*. The amount itself is an offset, -25 to 25 (0 = none), and is automatable like any param; a
  cable at 50 swings the target over its whole range.
- **Per-step automation:** the macros and slot amounts are in the automation view's list on drum-synth rows, and
  respond to holding a step and turning a gold knob, as any param does.

Only settings that change continuously can be modulated. Waveforms, coarse tunings, filter type, transient type,
repeat count and the switches are never targets: switching them mid-hit would click.

## Example kit

`contrib/dorcula/KITS/DORCULA INDUSTRIAL.XML`, generated by `scripts/dorcula/make_drum_synth_kit.py` from twelve
presets of the factory library (`scripts/dorcula/drum_presets.py`): Iron Kick,
Furnace Kick, Girder Tom, Rust Snare, Shrapnel Clap, Foundry Hat and Foundry Open (a choke pair), Sheet Metal,
Static Zap, Bitgrinder, Anvil and Piston Rim. Copy it to the SD card's `KITS` folder. It hasn't been loaded on a
Deluge yet: loading it is one of the first things to check on hardware.

`tests/lxr_bench/demo.cpp` renders the same presets to WAV files (the raw engine, without Deluge filter, FX or
level).

## Drum machine

In clip view (or automation or keyboard view), hold **MOD7** (the STUTTER gold-knob mode button, knob mode 6) and
press **KIT**, as MOD7 + SYNTH makes an FM synth.
This makes a new kit with eight drum-synth rows, bottom to top: KICK, SNARE, CLAP, CL HAT, OP HAT (the hats choke
each other), TOM, RIM, CYMBAL. They are presets from the example kit, each row's Sound set up exactly as the kit saves
it (`Sound::setupAsDrumSynth`). As with any new kit, the clip must be empty when coming from another instrument type.

A drum machine is an ordinary kit: it is named `DRUM000`, `DRUM001`… and saved in `KITS`, rows can be swapped for
samples or synth presets, and older firmware loads it (minus the drum-synth oscillator). There is no separate
instrument type: around 380 places test for `OutputType::KIT`, and a drum machine wants every one of them to treat it
as a kit.

The rows come from `DRUM_MACHINE` in `scripts/dorcula/make_drum_synth_kit.py`, which writes
`src/deluge/processing/drum_synth/drum_machine_rows.h`; rerun it after changing a preset. Host tests check that every
row plays and ends, and that its values are in range.

## Machines (SHIFT + SELECT)

In clip or keyboard view, **hold SHIFT and turn SELECT** on a drum-synth sound to step through 45 machines in eight
families: BD (kick), SD (snare), CP (clap), CH (closed hat), OH (open hat), LT (tom), RS (rim / perc), CY (cymbal).
Clockwise goes to the next, counter-clockwise to the previous, wrapping round. The display shows the machine while
SHIFT is held (OLED: `BD CLASSIC` and `1 / 45`, 7-segment: `BDCL`).

- **Listening:** while stopped, each turn plays one short hit of a kit row (0.3 s, the kit's default velocity). While
  playing there's no extra hit: the row's next step plays the new machine, the other rows carry on, and the sequencer
  doesn't restart. The row's audition pad works as usual either way.
- **Keep or go back:** releasing SHIFT keeps the machine. **SHIFT + BACK** (still holding SHIFT) goes back to the
  machine the sound had at the first turn, as it was. Without a browse under way SHIFT + BACK is redo as ever.

| Family | Machines |
|---|---|
| BD | CLASSIC, PUNCH, HARD, FM, SUB, METAL, NOISE, CRUSH |
| SD | ANALOG, PCM, NOISE, METAL, INDUST, GLITCH |
| CP | ANALOG, SNAP, MULTI, DIGITAL, METAL |
| CH / OH | ANALOG, METAL, FM, NOISE, DIGITAL |
| LT | ANALOG, PERC, METAL, NOISE, DIGITAL |
| RS | ANALOG, WOOD, CLICK, METAL, BELL |
| CY | METAL, ANALOG, FM, NOISE, CHINA, DIGITAL |

A machine is a factory preset chosen because its synthesis differs from the rest of its family, not just its
settings: model, the waveforms the model uses, FM or mix, transient kind (snap, offset or PCM), filter type, repeat
count or decimation. `tests/unit/drum_machines_tests.cpp` fails if two machines of a family share all of these.
Machines that would need DSP the engine doesn't have (acoustic models, resonators, an FM snare) aren't in the list.
The list is `MACHINES` in `scripts/dorcula/drum_presets.py`, generated into `machine_table.h` by
`make_drum_synth_kit.py`; ids are saved in files, so only ever append.

- **Which sound:** a synth track whose OSC1 is the drum synth, or a kit's **selected row** when the kit isn't in
  affect-entire. Other rows and tracks are untouched. Anywhere else, SHIFT + SELECT browses presets as it always did.
- **Each machine keeps its own patch:** leaving a machine stores its patch with the macros' current settings, so going
  back gives it back as it was. A machine not visited yet starts as its factory preset. On the first change, the
  sound as it was is kept as the patch of the machine whose preset it is, or otherwise the first machine of the
  category it most likely belongs to. Switching loads the patch the way the Presets page does (`drum_synth::loadPatch`): the Mod
  A/B routing, Deluge filters, FX, polyphony and patch cables stay as they are.
- **Switching** fades the sound's sounding hits out quickly (no click) and clears the undo history, as preset browsing
  does. The macros are set without recording automation, so switching while recording (with SHIFT held) no longer
  deletes their automation; an automated macro takes over again at its next automation point.
- **Saving:** a sound whose machine was changed saves its machines as one more `osc1` attribute,
  `drumSynthMachines` (hex: patch size, current machine id, count, then id, model and values of each visited machine;
  about 1.5 KB of memory per such sound). Other sounds save as before; older builds ignore the attribute. Damaged or cut-short data falls back to the
  defaults.

Code: `processing/drum_synth/machines.{h,cpp}` (host-tested in `tests/unit/drum_machines_tests.cpp`) and
`machine_switch.{h,cpp}` (finding the sound, switching, display), called from `InstrumentClipMinder::selectEncoderAction`.

## Drum piano

The **Drum Piano** kit keyboard layout plays one kit row per pad row: PITCH pads play a drum chromatically (chords on
Poly rows), PRESET pads load the presets above into a drum-synth row. See [DRUM_PIANO.md](DRUM_PIANO.md).

## How it's built

| Part | Where |
|---|---|
| DSP, ported from the LXR (oscillators, FM, envelopes, transients, filter, shaper, decimator, the four voice topologies) | `src/deluge/dsp/lxr/` |
| Lookup tables, extracted from the LXR sources by script | `dsp/lxr/lxr_tables.cpp`, `scripts/dorcula/gen_lxr_tables.py` |
| Glue: macros, modulation slots, voice pool, patch storage and files, gold knobs | `src/deluge/processing/drum_synth/` |
| Drum-synth params (macros, slots) | `params::LOCAL_DRUM_*` in `modulation/params/param.h`, hybrid |
| Presets: factory table (generated), categories, user-preset files | `processing/drum_synth/presets.*`, `preset_files.cpp`, `factory_presets.h`; menus in `gui/menu_item/drum_synth/presets.*` |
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

Per-voice LFOs and the LXR's mod matrix (Deluge LFOs, envelopes and patch cables do this, through the macros and
modulation slots); the LXR mixer, pan and
volume; the master FX (tube/fold/RAT distortion, ring mod, reverb, delay, compressor); user-sample oscillators
(disabled in the LXR source too). Ring-mod synth mode doesn't offer the drum synth (like DX7 and samples).

## Verification

| Check | Result |
|---|---|
| **Golden test** (`tests/lxr_golden`): the unmodified LXR C code, driven through its own MIDI CC handler, against the port, both on an emulated Cortex-A9 | 39 cases (every model, waveform, filter mode, transient, FM/mix, repeat, slopes, velocity, drive, decimation): **bit-identical** with strict math; with the Deluge's release flags (-ffast-math, no FMA), max 9 LSB difference (-71 dBFS), 60-111 dB SNR |
| **Unit tests** (`tests/unit/drum_synth_tests.cpp`, host) | 16 new tests (all models play and end, render size doesn't change output, pitch tracking, ARM conversion semantics, table selection, repeat, extreme settings stay finite, macro mapping against the Deluge param formulas, macro substitution, file compatibility, model names). Whole suite: 297/297 pass |
| **Modulation tests** (`tests/unit/drum_synth_modulation_tests.cpp`, host) | 15 tests: cables on macros add (an LFO on a macro at 0 works), slot targets and depth, discrete fields never modulated, continuity, per-row independence, simultaneous voices, no stuck values, slot targets saved and loaded. Whole suite: 315/315 pass. Unmodulated output bit-identical to the build before modulation (400 random patches), so the golden result stands |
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
oscillator and transient tables), firmware image +129 KB. Per voice: 656 bytes in fast RAM (544 before the modulation slots), allocated when first needed;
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

Not flashed. When you decide to try it, back up the SD card, copy `deluge.bin` to it as you would any community
firmware build, and keep the current firmware on hand to roll back. First things to check: the type menu, a
drum-synth row playing and saving/reloading, the example kit loading, LFOs and slots on a row (the plan in
[LXR_MODULATION.md](LXR_MODULATION.md#8-hardware-test-plan)), MOD7 + KIT making a drum machine (eight rows,
named, playing, saving as `DRUMnnn`), and Voice usage with a busy kit.
