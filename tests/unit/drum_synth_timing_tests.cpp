// Trigger-timing tests for the drum-synth engine (dsp/lxr): sequenced notes on drum-synth kit rows, rendered the way
// the Deluge renders them. Each test checks that every note gives exactly one trigger, at its own sample, and that a
// retriggered hit is the same sound as an isolated one, with the previous hit fading out under its first block rather
// than being cut off (the cut was the doubled attack heard on adjacent steps).
#include "CppUTest/TestHarness.h"
#include "dsp/lxr/lxr_voice.h"
#include "processing/drum_synth/drum_machine_rows.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;

namespace {

constexpr int32_t kRate = 44100;
// AudioEngine::routine() renders at most SSI_TX_BUFFER_NUM_SAMPLES, and ends a window early at a sequencer tick
constexpr int32_t kMaxWindow = 128;
constexpr uint32_t kSeed = 1;

Patch rowPatch(const ds::DrumMachineRow& row) {
	return Patch{row.model, row.values};
}

/// Samples per step at `bpm`, for a step of 1/`division` of a whole note
double stepSamples(double bpm, int32_t division) {
	return 60.0 / bpm * 4.0 / division * kRate;
}

/// One drum-synth kit row: the LXR voice a MONO (or CHOKE) row keeps, and what it played
struct Row {
	Patch patch;
	std::vector<int32_t> noteAt; // samples where notes start
	Voice voice{};
	bool sounding = false;
	int32_t triggers = 0;
	std::vector<int32_t> triggeredAt;
};

/// Plays every row's notes and returns the mix. Windows end at the next note, as tickSongFinalizeWindows() makes
/// them, and are at most `window` samples; each window renders each sounding row in chunks of at most kBlockSize, as
/// Voice::renderBasicSource does. A note on a row that is still sounding restarts its voice, as
/// Sound::noteOnPostArpeggiator reuses a MONO row's voice. The noise generator is reseeded as each note starts (after
/// the previous hit's tail has been taken), so a hit can be compared with an isolated one sample for sample.
std::vector<int32_t> play(std::vector<Row>& rows, int32_t length, int32_t window = kMaxWindow) {
	std::vector<int32_t> mix(length, 0);
	std::vector<size_t> nextNote(rows.size(), 0);
	std::vector<int16_t> chunk(kBlockSize);
	int32_t pos = 0;
	while (pos < length) {
		int32_t windowEnd = std::min(length, pos + window);
		for (size_t r = 0; r < rows.size(); r++) {
			Row& row = rows[r];
			if (nextNote[r] < row.noteAt.size() && row.noteAt[nextNote[r]] <= pos) {
				row.voice.trigger(row.patch, 127);
				seedRandom(kSeed);
				row.sounding = true;
				row.triggers++;
				row.triggeredAt.push_back(pos);
				nextNote[r]++;
			}
			if (nextNote[r] < row.noteAt.size()) {
				windowEnd = std::min(windowEnd, row.noteAt[nextNote[r]]);
			}
		}
		for (Row& row : rows) {
			if (!row.sounding) {
				continue;
			}
			for (int32_t done = pos; done < windowEnd;) {
				const int32_t n = std::min<int32_t>(windowEnd - done, kBlockSize);
				row.voice.render(chunk.data(), n, row.patch, Modulation{}, 1.f);
				for (int32_t i = 0; i < n; i++) {
					mix[done + i] += chunk[i];
				}
				done += n;
			}
			if (row.voice.finished()) {
				row.sounding = false; // the Deluge voice is unassigned (instantUnassign)
			}
		}
		pos = windowEnd;
	}
	return mix;
}

std::vector<int32_t> notesEvery(double step, int32_t count, int32_t start = 0) {
	std::vector<int32_t> at;
	for (int32_t i = 0; i < count; i++) {
		at.push_back(start + static_cast<int32_t>(std::lround(i * step)));
	}
	return at;
}

/// An isolated hit of `p`, `length` samples long
std::vector<int32_t> isolatedHit(const Patch& p, int32_t length) {
	std::vector<Row> rows{{p, {0}}};
	return play(rows, length);
}

/// What a hit should sound like `i` samples in: the isolated hit, plus, over the first block, the previous hit (started
/// `sincePrevious` samples earlier) carrying on and fading out
int32_t expectedSample(const std::vector<int32_t>& ref, int32_t i, int32_t sincePrevious) {
	if (sincePrevious <= 0 || i >= kBlockSize) {
		return ref[i];
	}
	const int32_t tail = ref[sincePrevious + i] * (kBlockSize - i) / kBlockSize;
	return std::clamp(ref[i] + tail, -32768, 32767);
}

/// Checks each note's hit against an isolated hit for as long as the next note lets it play: every note started
/// exactly once, at its own sample, with nothing added but the previous hit fading out over its first block
void checkEveryHitIsolated(const Patch& p, const std::vector<int32_t>& noteAt, int32_t window = kMaxWindow) {
	std::vector<Row> rows{{p, noteAt}};
	const int32_t length = noteAt.back() + kRate / 4;
	const auto mix = play(rows, length, window);
	LONGS_EQUAL(static_cast<int32_t>(noteAt.size()), rows[0].triggers);
	const auto ref = isolatedHit(p, 2 * length);
	for (size_t k = 0; k < noteAt.size(); k++) {
		LONGS_EQUAL(noteAt[k], rows[0].triggeredAt[k]);
		const int32_t end = k + 1 < noteAt.size() ? noteAt[k + 1] : length;
		const int32_t sincePrevious = k > 0 ? noteAt[k] - noteAt[k - 1] : 0;
		for (int32_t i = noteAt[k]; i < end; i++) {
			if (mix[i] != expectedSample(ref, i - noteAt[k], sincePrevious)) {
				FAIL_TEST(("hit " + std::to_string(k) + " differs at sample " + std::to_string(i - noteAt[k])).c_str());
			}
		}
	}
}

} // namespace

TEST_GROUP(DrumSynthTimingTest){};

TEST(DrumSynthTimingTest, isolatedNoteStartsOnItsSample) {
	for (const auto& row : ds::kDrumMachineRows) {
		const Patch p = rowPatch(row);
		std::vector<Row> rows{{p, {1001}}}; // not on a window or block boundary
		const auto mix = play(rows, 1001 + kRate / 2);
		LONGS_EQUAL(1, rows[0].triggers);
		for (int32_t i = 0; i < 1001; i++) {
			LONGS_EQUAL(0, mix[i]);
		}
		CHECK(mix[1001] != 0 || mix[1002] != 0);
		checkEveryHitIsolated(p, {1001});
	}
}

TEST(DrumSynthTimingTest, adjacentSixteenthsEveryRowAndTempo) {
	for (const auto& row : ds::kDrumMachineRows) {
		for (double bpm : {130.0, 133.0, 137.5, 140.0, 142.0, 145.0}) {
			checkEveryHitIsolated(rowPatch(row), notesEvery(stepSamples(bpm, 16), 2));
		}
	}
}

TEST(DrumSynthTimingTest, continuousSixteenths) {
	for (const auto& row : ds::kDrumMachineRows) {
		checkEveryHitIsolated(rowPatch(row), notesEvery(stepSamples(140, 16), 16));
	}
}

TEST(DrumSynthTimingTest, thirtySeconds) {
	for (const auto& row : ds::kDrumMachineRows) {
		for (double bpm : {130.0, 140.0, 145.0}) {
			checkEveryHitIsolated(rowPatch(row), notesEvery(stepSamples(bpm, 32), 8));
		}
	}
}

TEST(DrumSynthTimingTest, everyModelAtInit) {
	for (int32_t m = 0; m < static_cast<int32_t>(Model::kNumModels); m++) {
		checkEveryHitIsolated(Patch::init(static_cast<Model>(m)), notesEvery(stepSamples(140, 16), 4));
	}
}

TEST(DrumSynthTimingTest, renderWindowSizeDoesNotMoveHits) {
	const Patch p = rowPatch(ds::kDrumMachineRows[0]);
	for (int32_t window : {1, 37, 63, 64, 65, 100, 127, 128}) {
		checkEveryHitIsolated(p, notesEvery(stepSamples(143, 16), 4, 17), window);
	}
}

TEST(DrumSynthTimingTest, shortAndLongDecay) {
	for (Model model : {Model::DRUM, Model::SNARE, Model::CYMBAL, Model::HIHAT}) {
		for (uint8_t decay : {2, 30, 90, 126}) {
			Patch p = Patch::init(model);
			p[Patch::DECAY] = decay;
			p[Patch::OPEN_DECAY] = decay;
			checkEveryHitIsolated(p, notesEvery(stepSamples(140, 16), 4));
		}
	}
}

TEST(DrumSynthTimingTest, repeatIsOnlyPlayedWhenSet) {
	// The clap row's flam comes from its REPEAT setting; with it off the same patch has a single attack. Either way
	// every note is one trigger.
	Patch clap = rowPatch(ds::kDrumMachineRows[2]);
	CHECK(clap[Patch::REPEAT] > 0);
	checkEveryHitIsolated(clap, notesEvery(stepSamples(140, 16), 4));
	clap[Patch::REPEAT] = 0;
	checkEveryHitIsolated(clap, notesEvery(stepSamples(140, 16), 4));
}

TEST(DrumSynthTimingTest, simultaneousRowsAreIndependent) {
	// Rows that don't use the noise generator, so their sum doesn't depend on which row draws noise first
	const std::vector<int32_t> rowIndexes{0, 5, 7}; // kick, tom, cymbal
	const auto at = notesEvery(stepSamples(140, 16), 8);
	const int32_t length = at.back() + kRate / 4;
	std::vector<Row> together;
	for (int32_t r : rowIndexes) {
		together.push_back({rowPatch(ds::kDrumMachineRows[r]), at});
	}
	const auto mix = play(together, length);
	std::vector<int32_t> sum(length, 0);
	for (int32_t r : rowIndexes) {
		std::vector<Row> alone{{rowPatch(ds::kDrumMachineRows[r]), at}};
		const auto one = play(alone, length);
		for (int32_t i = 0; i < length; i++) {
			sum[i] += one[i];
		}
	}
	for (const Row& row : together) {
		LONGS_EQUAL(static_cast<int32_t>(at.size()), row.triggers);
	}
	for (int32_t i = 0; i < length; i++) {
		LONGS_EQUAL(sum[i], mix[i]);
	}
}

TEST(DrumSynthTimingTest, retriggerDoesNotCutThePreviousHit) {
	// At the second of two adjacent steps the output may only jump by the new hit's own first sample plus the old
	// hit's own slope. Cutting the old hit to zero jumped by up to 27000 (snare, rim) on top of the new attack.
	for (const auto& row : ds::kDrumMachineRows) {
		const Patch p = rowPatch(row);
		const int32_t step = static_cast<int32_t>(std::lround(stepSamples(140, 16)));
		std::vector<Row> rows{{p, {0, step}}};
		const auto mix = play(rows, step + kRate / 8);
		const auto ref = isolatedHit(p, 2 * step);
		const int32_t jump = std::abs(mix[step] - mix[step - 1]);
		const int32_t allowed = std::abs(ref[0]) + std::abs(ref[step] - ref[step - 1]);
		if (jump > allowed) {
			FAIL_TEST(
			    (std::string(row.name) + ": jump " + std::to_string(jump) + " > " + std::to_string(allowed)).c_str());
		}
	}
}
