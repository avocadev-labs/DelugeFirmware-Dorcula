/*
 * Lookup tables of the drum-synth engine (ported from the LXR-02 firmware).
 *
 * Copyright (C) 2012-2026 Erica Synths
 * Copyright (C) 2026 Synthstrom Audible Limited (Deluge port)
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Derived from the LXR firmware's wavetable.h and transientTables.h, licensed under the GNU General Public License
 * version 3 with the additional terms in the LXR repository's NOTICE.md (see docs/dorcula/NOTICE_LXR.md).
 * Modified 2026: C++ declarations for the Deluge; data is unchanged.
 */
#pragma once
#include <cstdint>

namespace deluge::dsp::lxr {

constexpr int32_t kSineTableSize = 4096;   // TABLESIZE
constexpr int32_t kOscTableSize = 1024;    // points per band-limited table
constexpr int32_t kNumOctaveTables = 11;   // one table per octave
constexpr int32_t kNumOscTables = 3;       // saw, rect, tri
constexpr int32_t kNumTransients = 12;     // NUM_TRANSIENTS
constexpr int32_t kTransientLength = 2205; // TRANSIENT_SAMPLE_LENGTH

/// Order of the band-limited tables inside kOscTables.
enum class OscTable : uint8_t { SAW = 0, REC = 1, TRI = 2 };

extern const int16_t kSineTable[kSineTableSize + 1];
extern const int16_t kOscTables[kNumOscTables * kNumOctaveTables * kOscTableSize + 1];
extern const int8_t kTransientData[kNumTransients][kTransientLength];
extern const float kMidiNoteFrequencies[128];

/// The 11 octave tables of one waveform, as one flat run of 11 * 1024 samples. The LXR indexes
/// `table[octave][i + 1]` for interpolation, which at i = 1023 reads the next row's first sample; the flat layout
/// keeps that behaviour.
inline const int16_t* oscTable(OscTable t) {
	return &kOscTables[static_cast<int32_t>(t) * kNumOctaveTables * kOscTableSize];
}

} // namespace deluge::dsp::lxr
