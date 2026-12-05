# Project Dorcula: LXR-02 drum synthesis port, audit

Status: audit for phase 1, written 2026-10-27 before any changes; the outcome is in section 5. Against:

- **Deluge fork:** `~/github/DelugeFirmware`, branch `dorcula/drum-macro-page` (one local commit, `285817b`
  "Add Drum page to kit-row sound editor (Project Dorcula phase 0)", on upstream `main` at `13c7aee`).
- **Second Deluge fork:** `~/github/DelugeFirmware-usbaudio`, branch `usb-audio-1.0` (origin
  `sticknobills/DelugeFirmware`), 8-out/4-in USB audio, based on an older upstream.
- **LXR source:** `erica-synths/lxr-desktop-app` (the attached `main` snapshot), LXR V2 firmware for the
  STM32F765, GPL-3.0-only with section 7 additional terms (see NOTICE.md there).

## 1. What the LXR-02 sound engine is

All of it lives in `Core/Src/Soundengine/DSPAudio/` and runs at 44.14 kHz in 64-sample blocks. Per block,
each voice runs an "async" control step (envelopes, pitch, phase increments: about 690 Hz control rate)
and then a "sync" audio step on int16 buffers with saturating adds. That control rate is part of the
sound: every envelope time constant in the firmware is "per 64-sample block".

### Six voices

| # | Voice (file) | Topology |
|---|---|---|
| 1-3 | Drum 1/2/3, used as BD, Tom 1, Tom 2 (`DrumVoice.c`) | main osc + mod osc. Either **FM** (mod osc phase-modulates main) or **mix** (both summed). Pitch decay EG adds to pitch *and* scales FM depth (`fmMod = fmAmount * pitchEg`). Transient generator, SVF, slope amp EG with repeat, velocity, shaper distortion |
| 4 | Snare (`Snare.c`) | tonal osc with pitch decay EG + **tuned S&H noise** through the SVF, mixed by `mix`, transient, slope amp EG with repeat, shaper |
| 5 | Cymbal (`CymbalVoice.c`) | 3-operator FM: two modulators (second usually noise) summed, phase-modulate a carrier; SVF, transient, slope amp EG with repeat, shaper |
| 6 | Hi-hat (`HiHat.c`) | same 3-op FM topology, plus separate open and closed decays chosen at trigger; open and closed share one voice (choke) |

### Building blocks

| Block | File | Notes |
|---|---|---|
| Oscillators: sine, tri, saw, rect, noise, PWM | `Oscillator.c`, `wavetable.c` | sine: 4096-point table, 12-bit index, 20-bit linear interpolation. Tri/saw/rect: **11 band-limited 1024-point tables, one per octave** (table picked from the frequency). PWM = difference of two phase-offset saws. Noise = random value held for one period of the osc frequency (pitched digital noise) |
| FM | `Oscillator.c` | phase modulation: `phase + (mod * fmMod) << 17` (sine) or `<< 19` (tables) |
| Pitch EG | `Decay.c` | linear decay per block, bent by a rational "slope" curve `(1+k)x/(1+k|x|)` |
| Amp EG | `SlopeEg2.c` | attack/decay with slope curve (inverted for attack) and a **repeat mode** that loops the first segment N times (claps, flams, rolls) |
| Snap EG | `snapEg.c` | quadratic pitch spike (up to 24x) on trigger when transient type 0 is selected |
| Transient generator | `transientGenerator.c`, `transientTables.c` | 12 one-shot 8-bit PCM clicks (2205 samples each) with pitch and volume. Type 0 = snap EG, type 1 = phase-offset click |
| Filter | `ResonantFilter.c` | ZDF state-variable filter with soft-clipped input and state: LP, HP, BP, unity BP, notch, peak, plus a naive 2-pole LP used for kicks |
| Voice distortion | `distortion.c` | the same rational shaper, per voice |
| Sample-rate reduction | `mixer.c` (`mixer_decimateBlock`) | per-voice fractional sample-and-hold, plus a global factor |
| Master FX | `FX/` | Tube, wavefold and RAT-style master distortion, ring mod, reverb, delay, compressor |
| Modulation | `lfo.c`, `modulationNode.c` | one LFO per voice and velocity mod targets, routed by parameter number |

## 2. What the Deluge fork already has

Nothing in either fork contains LXR code: `grep -ri lxr` over both trees finds nothing. What exists is
built from stock Deluge parts.

### Already implemented (Deluge-native equivalents)

| LXR feature | Deluge equivalent today | Reachable in the kit-row UI? |
|---|---|---|
| Pitch decay EG | ENV2 -> pitch cable ("Pitch sweep", "Sweep time" on the Dorcula Drum page) | Yes, Drum page. ADSR-shaped, no slope curve |
| Snap / click | ENV3 -> noise cable ("Click") | Yes, Drum page. Noise burst only, no PCM transients, no pitch spike |
| One-shot amp decay | ENV1 with sustain 0 ("Drum decay") | Yes. No slope curve, no repeat |
| Voice distortion | Saturation (clipping), wavefold | Yes, Drum page |
| 2-op FM | FM synth mode (2 modulators, feedback) | Yes (synth mode menu) |
| Noise | Noise volume | Yes |
| Resonant filters | Ladder LPF/HPF, SVF band/notch, drive, morph | Yes |
| Sample-rate reduction, bit crush | `UNPATCHED_SAMPLE_RATE_REDUCTION`, `UNPATCHED_BITCRUSHING` | Yes, FX menu (not on the Drum page) |
| Ring mod | Ringmod synth mode | Yes |
| Velocity, pan, level, LFOs, mod matrix | Native | Yes |

### Missing (no Deluge equivalent)

1. The six LXR voice topologies themselves, especially FM-amount-follows-pitch-EG on the drum voices and
   the 3-operator noise-modulated FM of the cymbal and hat.
2. Band-limited per-octave tri/saw/rect wavetables and dual-saw PWM in the LXR form.
3. Pitched sample-and-hold noise (the snare's "noise frequency", the hats' noise modulator).
4. The PCM transient generator (12 transients), snap EG and phase-offset click.
5. Slope-curved decay EGs, and the amp EG **repeat** mode.
6. The LXR ZDF SVF (soft-clipped, 6 modes + naive 2-pole LP) with per-voice drive.
7. The LXR per-voice decimator curve and the int16 saturating signal path, which is part of the grit.
8. Master FX (tube/fold/RAT distortion, ring mod, reverb, delay, compressor). Deluge has its own FX; not
   ported in phase 1.
9. Per-voice LFO and the LXR mod matrix. Not ported: Deluge's LFOs and patch cables replace them.

### Implemented but not reachable (or only partly)

1. **DX7 is blocked in kits.** `osc::Type::mayUseDx()` returns false whenever a kit is being edited, so
   the 6-op FM engine cannot be used on kit rows.
2. **The Drum page exists only for kit rows** (`soundEditorRootMenuDrum`); a synth track has no Drum page.
3. **Sweep and Click do nothing until "Init drum voice" has run** on that row: they are strengths of
   ENV2/ENV3 cables whose envelopes still have default (sustained) shapes.
4. **Bitcrush and sample-rate reduction are not on the Drum page**, only in the FX submenu.
5. **USB multichannel audio is not in the Dorcula branch.** The Dorcula branch has upstream's stereo USB
   audio (#5055, already in its base). The 8-out/4-in version is only in `DelugeFirmware-usbaudio`, which
   no longer applies cleanly on current upstream: `git am -3` conflicts in 10 files, including the USB
   descriptors, `audio_engine.cpp` and `menus.cpp`. Merging those two USB implementations is a separate
   job; the LXR work below doesn't touch the audio engine, USB or output paths, so it doesn't add to it.
6. Phase 0 is a local branch only (no fork remote on GitHub yet).

## 3. Port plan

### Can be ported directly (pure DSP, no Deluge coupling)

All of section 1 except master FX and modulation: oscillators and tables, FM, the three EGs, the transient
generator and its tables, SVF, shaper, decimator and the six voice compositions. These go into a new,
self-contained module `src/deluge/dsp/lxr/` with no Deluge or HAL dependencies, so it can be unit-tested
on the host and compared sample by sample with the original C code. Only three things need replacing:

- `HAL_RNG_GetRandomNumber` -> a deterministic 32-bit generator (seedable for tests)
- `__QADD16`, `__SSAT` -> portable saturating helpers (the RZ/A1L's Cortex-A9 has the same instructions)
- `IN_ITCM_RAM`/`INDTCM` placement -> Deluge placement macros

### Requires architectural changes

| Change | Why | Approach |
|---|---|---|
| New oscillator type | the engine has to live inside a Deluge `Sound` to get kits, presets, sequencer, FX and patching | `OscType::DRUM_SYNTH`, appended **after** `INPUT_STEREO` so no existing value moves; saved as the string `"drumSynth"`, which older firmware reads as the default (triangle) instead of failing |
| Patch storage | LXR settings per sound | `Source::drumSynthPatch`, allocated on demand like `DxPatch`, saved as attributes on the `<osc1>` tag |
| Voice | one LXR voice per Deluge voice | pooled `DrumSynthVoice` per unison part, as DX7 does with `DxVoice` |
| Control rate | LXR EG constants assume 64-sample blocks; Deluge renders 1-128-sample windows | the voice keeps its own 64-sample block buffer, so timing matches the LXR exactly |
| Pitch | LXR tunes absolutely from note 60; Deluge hands the render a phase increment | frequency multiplier = Deluge phase increment / phase increment of note 60. Deluge's note 60 is the LXR's `SEQ_DEFAULT_NOTE` (60), so an untransposed kit row plays exactly the LXR pitch, and transpose, pitch bend and keyboard play track on top |
| Envelopes | the LXR voice owns its amp EG | ENV1 acts as a gate (sustain full), and the voice frees itself when the LXR EG finishes, the way DX7 voices return inactive |
| Kit permission | DX7 is excluded from kits for cost | the drum engine is offered in kits as well as synths, on oscillator 1 |
| Modulation | Deluge LFOs, envelopes, velocity and gold knobs act on patched params | the most played macros read existing source-1 params that a drum-synth oscillator doesn't otherwise use, so they're patchable and automatable with no new param IDs and no change to file format for other sounds |
| Hat choke | LXR open/closed hats share one voice; Deluge kit rows are independent | already possible: kit rows in **Choke** polyphony cut each other; open and closed hats are two rows in Choke mode |
| Sample rate | 44.14 kHz on the LXR, 44.1 kHz on the Deluge | run at 44.1 kHz; 0.09 % (1.6 cents) lower, below audibility |
| Memory | tables are about 100 KB (three 11x1024 int16 wavetables = 67.6 KB, sine 8 KB, transients 26.5 KB) | measured against the RAM budget of the release build before deciding placement |

## 4. Licensing and naming

- LXR code is **GPL-3.0-only**; the Deluge is GPL-3.0-or-later. The combination is distributable under
  GPL-3.0 (only). Each ported file keeps the Erica Synths copyright line and SPDX tag, says it was modified
  and when, and names the original file.
- The LXR's section 7(e) term forbids using "Erica Synths", "LXR" or "LXR-02" in a way that suggests the
  firmware comes from or is approved by Erica Synths, while allowing truthful statements such as "ported
  from the LXR-02 firmware". So the **UI name is "Drum synth"**, not "LXR", and the credits say where the
  DSP came from. Internal code uses the namespace `lxr` (a truthful description of origin).
- **Transient samples:** `transientTables.c` is published under GPL-3.0 by Erica Synths, but several of its
  12 transients are labelled as recordings of other sources (freesound.org uploads, a Mattel drum, "md"
  and "808" captures). Erica Synths' GPL grant is the licence we have for them; their underlying
  provenance is not documented. They are kept behind one table so they can be swapped if that matters for
  distribution.

## 5. Outcome (phase 1, 2026-10-27)

Implemented as planned; user guide, design notes and measurements in [DRUM_SYNTH.md](DRUM_SYNTH.md).

| Audit item | Result |
|---|---|
| Six LXR voices | Ported as four models (Drum covers the LXR's drum 1-3: kick and toms) |
| Oscillators, FM, PWM, pitched noise | Ported |
| Pitch EG, amp EG with slope and repeat, snap EG | Ported |
| PCM transients (12) and phase-offset click | Ported |
| ZDF SVF (6 modes + 2-pole LP), filter drive | Ported |
| Voice distortion, per-voice decimator | Ported |
| Bit-exactness against the original | 39/39 test cases bit-identical (strict math); within 9 LSB with release flags |
| Reachable from the UI | OSC1 type menu (kits and synths), Drum synth menu, the Drum page, Init drum voice, gold knobs, patch cables, automation |
| Hat choke | Kit Choke polyphony (no new code) |
| Master FX, per-voice LFO, mod matrix | Not ported; Deluge equivalents |
| Not touched | Other oscillator types, presets and kits, sequencer, audio engine, USB audio |
| USB multichannel fork | Unchanged; still needs reconciling with upstream's USB audio separately |
| Flashed | No |
