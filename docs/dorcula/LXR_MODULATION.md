# Drum synth modulation: diagnosis and design (Project Dorcula, task 03)

Status: implemented 2026-11-06 on `dorcula/lxr-lfo-control` (stacked on the drum machine, `6744b30`). Builds and
passes the host tests; **not yet run on hardware**. User guide: [DRUM_SYNTH.md](DRUM_SYNTH.md#modulation).

## 1. How the drum synth sits in the Deluge

The LXR-02 port is an oscillator type, `OscType::DRUM_SYNTH`, on OSC1 of an ordinary `Sound`. A kit row
(`SoundDrum`) or a synth track is that Sound; the drum machine (MOD7 + KIT) is a plain kit of eight such rows.

```
Sound (one per kit row)
 ├─ ParamManager: patched params, patch cables, automation      ← LFO/ENV/velocity act here (Patcher)
 ├─ LFO1, LFO3 (per row), lfoConfig[4]
 ├─ sources[0].drumSynthPatch: 34 bytes (32 LXR fields + 2 slot targets)
 └─ Voice (per note)          paramFinalValues[], LFO2, LFO4, ENV1-4
     └─ VoiceUnisonPartSource.drumSynthVoice: dsp::lxr::Voice
          every 64-sample block: effectivePatch(patch, paramFinalValues) → Patch + Modulation → Voice::apply
```

The engine reads the Deluge through only two channels: the voice's **phase increment** (note, transpose, pitch
bend, `Pitch` and `Osc1 pitch` params, so pitch modulation always worked) and the **final values of a few patched
params**. Everything else in the LXR patch is a plain byte array edited from menus.

## 2. Why LFO control didn't work

| # | Cause | Effect |
|---|---|---|
| 1 | `drum_synth::assignKnobs` moved the **LFO rate / LFO depth gold-knob pair** to Tone / FM | the knob-mode button for LFOs no longer controlled an LFO on drum-synth rows |
| 2 | Four of the six macros (Sweep, Tone, Click, Drive) borrowed **linear** params (FM feedback). The Patcher *multiplies* cables into linear params (`combineCablesLinear`) | an LFO on a macro at 0 did nothing; at low values it barely moved; depth depended on the knob position. Only FM and Decay (borrowed **hybrid** params: pulse width, wave index) took additive modulation |
| 3 | The other 26 LXR settings (resonance, noise pitch, FM2, decimation, click pitch, sweep time...) were `menu_item::Integer`s on the patch bytes, not params | no LFO, envelope, velocity, MIDI-learn or automation could reach them |
| 4 | The destinations were listed under the borrowed names ("Osc1 PW", "Mod1 feed", "Osc1 wave") | patching an LFO to "Tone" meant finding "Mod1 feedback" in the list |
| 5 | Voice offsets were 6 named floats, applied only to the macro fields; other fields were read as raw bytes | no smooth path to any other field even if a param had fed it |

Native Deluge modulation itself was fine: LFO1-4 menus (type, rate, sync) are on every kit row, and patch cables
are per Sound.

## 3. The LXR's own modulation, and why it isn't ported

The LXR has one LFO per voice (`lfo.c`: sine/tri/saw/rect/noise, free or tempo-synced, retrigger) and a small mod
matrix (`modulationNode.c`: LFO and velocity targets addressed by parameter number, applied at control rate). The
Deluge already has four LFOs per Sound (two per row, two per voice) with sync and retrigger, four envelopes,
velocity, note, random, MPE, sidechain and a 30+ cable patch matrix, all saved and automatable. Porting the LXR's
would duplicate that, cost CPU per voice and give a second, incompatible modulation UI. **Decision: reuse the
Deluge's modulation, and give it real destinations inside the drum synth.**

## 4. What changed

1. **Eight dedicated hybrid patched params** (`params::LOCAL_DRUM_FM` ... `LOCAL_DRUM_MOD_B`, saved as `drumFm`,
   `drumSweep`, `drumDecay`, `drumTone`, `drumClick`, `drumDrive`, `drumModA`, `drumModB`). Hybrid = cables add,
   so an LFO swings a macro around wherever it's set. They fill the patched-param masks exactly (56 → 64, the limit
   of `kMaxNumUnsignedIntegerstoRepAllParams = 2`; a `static_assert` guards it). Nothing is borrowed any more: OSC1
   pulse width, wave index and the FM feedback params are back to their own jobs.
2. **Two modulation slots** (Mod A, Mod B). Each slot param is a bipolar offset (0 = none) added to a target field
   chosen per row and saved in the patch (`Patch::MOD_A_TARGET/MOD_B_TARGET`, appended fields: older files load
   with the slots off). Cable amount 50 swings the target over its full 0-127 range.
3. **Per-field float offsets in the engine.** `dsp::lxr::Modulation` is now one float per patch field, and
   `Voice::apply` adds it to every continuous field before use (`Patch::isContinuous`). With no modulation the
   engine output is **bit-identical** to before (checked over 400 random patches against `6744b30`), so the
   golden-test result (39/39 bit-exact against the LXR C code) carries over.
4. **Gold knobs:** LFO rate / depth stay on the LFO. Tone / FM take the Cutoff / Resonance pair instead (the drum
   synth has its own filter; FM synth mode takes the same pair). Sweep / Decay and Click are unchanged.
5. **Menus:** Drum synth > **Modulation** page: Mod A target, Mod A amount, Mod B target, Mod B amount. Targets
   list only fields the row's model uses. The amounts are patched-param items: select (or a mod-source shortcut)
   opens their cables as for any param.
6. **Automation view:** the eight params are in the per-sound list, shown only when OSC1 is a drum synth.
7. **Patch-cable acceptance:** the eight params accept cables only while OSC1 is a drum synth
   (`Sound::playsDrumSynth`). Switching OSC1 away keeps their values, cables and automation (inactive) and gives
   the knobs back; switching back restores everything. The old code had to wipe borrowed params instead.

## 5. Destinations

| Requested destination | How | Smooth? |
|---|---|---|
| Pitch | native `Pitch` param (LFO depth knob is LFO1 → Pitch) | yes, every sample block |
| Oscillator tuning | native `Osc1 pitch` param; or a slot on **Fine** | yes / 128 steps of fine tune |
| FM amount | **FM** macro (snare: tone/noise mix) | yes |
| FM2 amount | slot target **Mod 2 level** (cymbal, hi-hat) | yes |
| Filter cutoff | **Tone** macro (drum-synth filter); native LPF/HPF freq for the Deluge filters | yes |
| Resonance | slot target **Resonance** | yes |
| Decay | **Decay** macro (open decay on an open hat) | 128 steps, at block rate |
| Noise frequency | slot target **Noise pitch** (snare) | yes |
| Distortion | **Drive** macro; native wavefold | yes |
| Sample-rate reduction | slot target **Decimation** (per voice); native SRR is unpatched (automation only) | yes |
| Transient | **Click** macro (level); slot target **Click pitch** | yes / 128 steps |
| Also as slot targets | Filter drive, PWM, Sweep time, Sweep curve, Attack, Decay curve, Open decay | 128 steps for times/curves |

"Smooth" means a continuous float offset applied every 64-sample block (1.45 ms), the LXR's own control rate.
Envelope times and curves (Decay, Attack, Sweep time, curves, Click pitch, Fine) go through the LXR's integer
lookups, so they move in 128 steps per block; an LFO on them is stepped at fine resolution, not zippered by bytes.

**Never modulated:** waveforms, coarse tunings, filter type, transient type, repeat count, FM/mix switch, hat
open/closed, velocity switch, model. They aren't offered as targets and the voice ignores offsets on them
(`voiceIgnoresOffsetsOnDiscreteFields` test). Changing them needs a crossfade or retrigger to avoid clicks, which
this task doesn't add: they change on the next block, as from the menu.

## 6. Per-row independence

| Resource | Scope | Independent per row? |
|---|---|---|
| The eight drum params, their values, cables and automation | each row's ParamManager | yes |
| Slot targets | each row's drum-synth patch | yes |
| LFO1, LFO3 (rate, type, sync, phase) | per Sound (row) | yes; shared by that row's voices |
| LFO2, LFO4 | per voice | yes, retriggered per note |
| ENV1-4, velocity, note, random | per voice | yes |
| Gold knobs (affect entire off) | the selected row | yes |
| Random generator in the engine (pitched noise, S&H) | one global generator, as on the LXR | values differ, not settings: noise sequences interleave between voices |

Limitations, all native Deluge behaviour: **affect entire** (kit level) has no patched params, so kit-wide knobs
can't reach the drum params; LFO1/LFO3 of a silent row are caught up rather than run sample by sample; a row has two
slots, so at most two of the slot-only destinations at once (plus the six macros and native params).

## 7. Tests

Host (`./dbt test`): 315/315 pass. New in `tests/unit/drum_synth_modulation_tests.cpp` (15 tests, with the
Patcher's hybrid arithmetic written out):

| Requirement | Test |
|---|---|
| LFO effective on a macro at 0 (the bug) | `lfoMovesAMacroSetToZero`, `lfoSwingsAMacroBothWays` |
| Correct destination | `modSlotOffsetsItsTargetOnly`, `fullCableSwingsTheWholeRange`, `offsetPlaysLikeTheStoredValue`, `slotOffOrUnusedTargetModulatesNothing` |
| No fake smoothness on discrete params | `discreteFieldsAreNeverTargets`, `voiceIgnoresOffsetsOnDiscreteFields` |
| Continuous modulation | `offsetsAreContinuous` |
| Independent modulation per row | `perRowSettingsAreIndependent` |
| Simultaneous drum playback | `modulationOnOneVoiceLeavesOthersAlone` |
| No stuck values | `noStuckValuesWhenModulationStops`, `effectivePatchKeepsNoState` |
| Preset/song save and reload (patch side), old files | `slotTargetsSaveAndLoad`, `slotTargetsSurviveModelChangeAndInit` |

The param side of saving (names, read/write) is covered at compile time by `static_assert(validateParams())` in
`param.cpp`, which checks every param name round-trips. There's no host harness for a whole `Sound`, so Sound-level
save/reload, automation playback and kit-row independence are in the hardware plan below.

Firmware: `./dbt build release` clean. Against `6744b30`: text +3.8 KB, data +0.3 KB, bss +0.3 KB. Per drum-synth
voice 544 → 656 bytes (the per-field offsets); per Sound, eight more patched params.

## 8. Hardware test plan

1. MOD7 + KIT. On KICK: Drum synth > Modulation, Mod A target = Resonance. On Mod A amount press select, choose
   LFO1, amount 30; LFO1 rate/type in the LFO1 menu. Resonance should sweep; SNARE unchanged.
2. LFO knob-mode button on KICK: rate and depth move LFO1 (vibrato). Cutoff/Resonance button: Tone / FM.
3. LFO1 → Tone with Tone at 0: the filter opens and closes (this was silent before).
4. Sync LFO1 to 1/16: modulation locks to tempo.
5. ENV2 → Mod B (target Click pitch): per-hit click sweep.
6. Automation view on KICK: scroll to "Drum tone", draw steps; play back. Hold a step in clip view and turn the Tone
   knob: per-step lock plays back.
7. Same patch on SNARE: KICK unaffected. Play all eight rows with modulation on two: no glitches, Voice usage sane.
8. Save the kit, reload: targets, amounts, cables, automation return. Save song, reload: same.
9. Change KICK's model to Snare and back, Init drum voice, load another kit then this one: no leftover modulation.
10. Load the regenerated example kit (`contrib/dorcula/KITS/DORCULA INDUSTRIAL.XML`): plays as before, slots off.

**File compatibility.** Kits written by the previous, never-flashed builds stored the macros in the borrowed params
(`oscAPulseWidth`, `carrier1Feedback`...). They still load, with the macros centred (63 of 127) and those values on
OSC1 pulse width and the FM feedback params, where a drum synth ignores them. No such files are known to exist
(nothing was flashed), so there's no migration. The example kit and the drum-machine rows are regenerated by
`scripts/dorcula/make_drum_synth_kit.py`.
