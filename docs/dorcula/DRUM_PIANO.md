# Drum piano (Project Dorcula)

A kit keyboard layout for playing several drums at once, each row of pads with its own mode. It works on any kit;
PRESET mode needs drum-synth rows (see [DRUM_SYNTH.md](DRUM_SYNTH.md)).

## Using it

In a kit clip, open keyboard view and turn SELECT while holding KEYBOARD (as for any layout) until **Drum Piano**
(`DPNO`) shows. Velocity Drums is still the first kit layout; Drum Piano comes after it.

- **Rows:** each of the 8 pad rows is one kit row, the bottom pad row being the bottom kit row. The vertical encoder
  scrolls through the kit one row at a time.
- **Mode pad:** the first sidebar column. Blue = PITCH, orange = PRESET, white while held. Tap it to switch that
  row's mode. A row whose sound isn't a drum synth stays in PITCH ("Presets need a drum synth").
- Press pads in several rows at once to play several drums together (up to 10 pads, the keyboard's limit).

### PITCH

The 16 pads play the drum chromatically, one semitone apart, left to right. The drum's own pitch is the brightest pad
(octaves of it are half bright), in the middle by default (7 pads below, 8 above).

- **Shift a row's pitch:** hold its mode pad and turn the horizontal encoder. One semitone per detent, an octave with
  SHIFT. Releasing the mode pad after turning doesn't switch the mode. With no mode pad held, the encoder shifts the
  selected drum's row (the last drum played). The popup shows the lowest pad's pitch in semitones. The range is
  -48 to +48 semitones around the drum's pitch.
- **Chords** play when the row's polyphony allows them. A **Poly** row plays each pitch as its own voice, up to its
  MAX VOICES. A **Mono** row plays one note: each new pad restarts the voice at the new pitch, as on the LXR. A
  **Choke** row (the hats) is mono too, and still cuts the other choke rows, so open/closed hats work as before.
- **Recording:** only the pad at the drum's own pitch records into the clip. It auditions the row exactly as
  Velocity Drums does: it selects the drum, records, and goes through the kit arpeggiator. The other pitches play live
  only, because a kit row has no per-note pitch to record. They bypass the kit arpeggiator, but the row's own
  arpeggiator still applies.
- A MIDI or gate row only has its own pitch's pad.

### PRESET

The pads load the factory presets of the row's category into the row (`processing/drum_synth/presets.h`: a kick
row shows the 16 kicks, a clap row the 12 claps, and so on; the category is the one the Drum synth > Presets page
would open on). They are coloured by model: red drum/tom, yellow snare/clap, cyan cymbal, green hi-hat. The loaded
preset's pad is lit, the others are dim, and a popup names the preset. To reach another category, pick a preset from
it on the Presets page once; the row's pads then follow.

**Pads select, they don't trigger.** Pressing a pad loads that preset into the row and plays it once at the drum's
own pitch, so you hear what you picked. The row then keeps that preset: steps, MIDI input and the root pitch pad all
play it, and it saves with the kit or song. Pressing the lit pad again only plays it, keeping macro tweaks.

The other option was direct triggering, where each pad plays its preset without changing the row. It was rejected:
a kit row can't store a sound per note, so a recorded take or sequenced steps would play the row's own preset, not
what was heard. Selection keeps "what you hear is what the row plays".

Loading changes only the drum-synth part: the patch and the six macro params (written as knob moves, so recording
automation while loading records them, as the Drum synth menu does). The row's filter, envelopes, LFOs, patch
cables, FX, level, polyphony, name and Mod A/B targets stay. PRESET pads never record notes.

### Per-row independence

Each kit row is its own Sound, so it already has its own preset, sound parameters, modulation and voices. The drum
piano adds a mode and a pitch shift per row, stored on the drum: `pianoMode="preset"` and `pianoPitch` attributes on
its `<sound>`, written only when changed. Kits that never used the drum piano save exactly as before. Older firmware
ignores the attributes.

The layout itself is saved per clip as `keyboardLayout` = Velocity Drums plus `drumPiano="1"`, and its scroll as
`drumPianoScrollOffset`. Older firmware opens the clip in Velocity Drums instead of reading a layout number it
doesn't have.

## What stays the same

Native kit note editing, SYNTH keyboard layouts (Piano, Isomorphic, In-Key, chords), step sequencing, MIDI input,
velocity, song saving and clip launching don't go through the new code. In the keyboard screen, kit layouts now
translate a pressed note into a kit row (`KeyboardLayout::kitRowForNote`) and may sound it themselves
(`soundKitNote`). Velocity Drums keeps the defaults: identity and "audition the row", so its path is unchanged.
Sequenced and MIDI notes still play drums at their own pitch (`SoundDrum::noteOn`). Only the drum piano's pitch pads
use `SoundDrum::noteOnAtPitch`, which runs the same choke and polyphony code with another note code.

Pads play at the clip's default velocity (the instrument's DEFAULT VELOCITY). The Deluge's pads have no velocity
sensing. Velocity Drums' position-based velocity isn't offered here, since every pad is a pitch or preset.

## Polyphony and CPU

- **Voices:** a pitched chord uses one voice per note on a Poly row, capped by the row's MAX VOICES (new drum
  machines use 4). Mono and Choke rows never use more than one voice per row, however many pads are held.
- **CPU:** one drum-synth voice is an estimated 3-7 % of the CPU (table in DRUM_SYNTH.md), so 10-20 drum-synth
  voices can sound at once before the Deluge starts culling the oldest. The keyboard caps held pads at 10. In
  practice the limit is decay tails: fast repeated chords on Poly rows with long decays pile up voices.
  Mono/Choke rows (the drum machine default) can't. Sample rows cost far less per voice.
- **Culling:** under overload the Deluge fades out the oldest voices across the whole song, as for any engine. There
  is no per-row voice reservation, so one busy Poly row can take voices from others when the CPU is full. Keep rows
  Mono when that matters. **SETTINGS > Voice usage** shows live numbers.
- Loading a preset is a 32-byte copy plus six param writes, with no allocation, so it is safe during playback.

## Tests

Host tests (`./dbt test`, 309 tests pass):

- `tests/unit/drum_piano_tests.cpp`: pads one semitone apart, default root pad mid-row, every pad a valid note
  (12-108), shift clamping including bad file values, root pad missing when shifted past, and only changed settings
  saved.
- `tests/unit/drum_synth_tests.cpp`: every preset fits one pad row and is in range, the drum machine's rows are among
  the presets (so their pad lights), and every preset plays and ends at the lowest pad, its own pitch and the highest
  pad.

**Not yet run on hardware.** To check on a Deluge: simultaneous pads across rows; chords on Poly, Mono and Choke rows;
open/closed hat choke from pitch pads; repeated triggers on one pad; held notes while scrolling or shifting (they
must still release); preset loading during playback; recording from the root pad; save/reload of mode and pitch;
the song in older firmware (it should open in Velocity Drums); mixed rows (drum synth, sample, MIDI, gate); voice
usage with a 10-pad chord on Poly rows.
