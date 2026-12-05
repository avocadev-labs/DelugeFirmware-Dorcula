// Host tests for the drum-synth preset library (processing/drum_synth/presets, factory_presets.h). The audio checks
// per category (length, brightness, clipping, look-alike presets) are in scripts/dorcula/validate_presets.py.
#include "CppUTest/TestHarness.h"
#include "dsp/lxr/lxr_voice.h"
#include "processing/drum_synth/drum_synth.h"
#include "processing/drum_synth/factory_presets.h"
#include "processing/drum_synth/presets.h"
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;
using ds::Category;

namespace {

constexpr int32_t kMaxHit = 44100 * 8;

std::vector<int16_t> renderHit(const Patch& p, float pitch) {
	seedRandom(1);
	Voice v;
	v.trigger(p, 127);
	std::vector<int16_t> out;
	int16_t buf[kBlockSize];
	while (static_cast<int32_t>(out.size()) < kMaxHit && !v.finished()) {
		v.render(buf, kBlockSize, p, Modulation{}, pitch);
		out.insert(out.end(), buf, buf + kBlockSize);
	}
	return out;
}

int32_t peak(const std::vector<int16_t>& s) {
	int32_t m = 0;
	for (int16_t x : s) {
		m = std::max(m, std::abs(static_cast<int32_t>(x)));
	}
	return m;
}

std::array<int32_t, ds::kNumMacros> macroPresetValuesOf(const Patch& p) {
	std::array<int32_t, ds::kNumMacros> values{};
	for (int32_t i = 0; i < ds::kNumMacros; i++) {
		values[i] = ds::macroPresetValue(p[ds::macroField(static_cast<ds::Macro>(i), p)]);
	}
	return values;
}

} // namespace

TEST_GROUP(DrumPresetsTest){};

TEST(DrumPresetsTest, libraryHasTheTargetCountPerCategory) {
	constexpr int32_t kCounts[ds::kNumCategories] = {16, 16, 12, 12, 12, 12, 12, 12};
	int32_t total = 0;
	for (int32_t c = 0; c < ds::kNumCategories; c++) {
		LONGS_EQUAL(kCounts[c], ds::factoryPresets(static_cast<Category>(c)).size());
		total += kCounts[c];
	}
	LONGS_EQUAL(104, total);
	LONGS_EQUAL(104, std::size(ds::kFactoryPresets));
}

TEST(DrumPresetsTest, categoryListsHoldOnlyTheirCategory) {
	for (int32_t c = 0; c < ds::kNumCategories; c++) {
		for (const ds::FactoryPreset& p : ds::factoryPresets(static_cast<Category>(c))) {
			LONGS_EQUAL(c, static_cast<int32_t>(p.category));
		}
	}
}

TEST(DrumPresetsTest, namesAreUniqueAndFitTheDisplay) {
	std::set<std::string> names;
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		CHECK(strlen(p.name) > 0 && strlen(p.name) <= 16);
		CHECK(names.insert(p.name).second);
	}
}

TEST(DrumPresetsTest, valuesAreInRange) {
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		CHECK(static_cast<int32_t>(p.model) < 4);
		for (int32_t id = 0; id < Patch::kNumParams; id++) {
			CHECK_TEXT(p.values[id] <= Patch::maxValue(static_cast<Patch::Id>(id)), p.name);
		}
	}
}

TEST(DrumPresetsTest, presetsOnlySetWhatTheirModelUses) {
	// Anything else would be invisible in the menus, and differ from a fresh patch of that model for no reason
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		const Patch init = Patch::init(p.model);
		for (int32_t id = 0; id < Patch::kNumParams; id++) {
			if (!Patch::isUsed(p.model, static_cast<Patch::Id>(id))) {
				CHECK_TEXT(p.values[id] == init.values[id], p.name);
			}
		}
	}
}

TEST(DrumPresetsTest, noTwoPresetsAreTheSame) {
	for (size_t a = 0; a < std::size(ds::kFactoryPresets); a++) {
		for (size_t b = a + 1; b < std::size(ds::kFactoryPresets); b++) {
			CHECK(!(ds::kFactoryPresets[a].patch() == ds::kFactoryPresets[b].patch()));
		}
	}
}

TEST(DrumPresetsTest, hatsAreOpenOrClosedByCategory) {
	for (const ds::FactoryPreset& p : ds::factoryPresets(Category::CLOSED_HAT)) {
		LONGS_EQUAL(0, p.values[Patch::HAT_OPEN]);
	}
	for (const ds::FactoryPreset& p : ds::factoryPresets(Category::OPEN_HAT)) {
		LONGS_EQUAL(1, p.values[Patch::HAT_OPEN]);
	}
}

TEST(DrumPresetsTest, everyPresetPlaysAndEndsAtThreePitches) {
	// A kit row or synth track transposed an octave down or up must still end and be audible
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		for (float pitch : {0.5f, 1.f, 2.f}) {
			const std::vector<int16_t> hit = renderHit(p.patch(), pitch);
			CHECK_TEXT(static_cast<int32_t>(hit.size()) < kMaxHit, p.name);
			CHECK_TEXT(peak(hit) > 3000, p.name);
		}
	}
}

TEST(DrumPresetsTest, aFactoryPatchIsFoundInItsCategory) {
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		LONGS_EQUAL(static_cast<int32_t>(p.category), static_cast<int32_t>(ds::guessCategory(p.patch())));
		const auto list = ds::factoryPresets(p.category);
		const int32_t index = ds::findFactoryPreset(p.category, p.patch());
		CHECK(index >= 0);
		STRCMP_EQUAL(p.name, list[index].name);
	}
}

TEST(DrumPresetsTest, otherPatchesAreGuessedFromTheModel) {
	Patch kick = Patch::init(Model::DRUM);
	kick[Patch::OSC_COARSE] = 30;
	LONGS_EQUAL(static_cast<int32_t>(Category::KICK), static_cast<int32_t>(ds::guessCategory(kick)));
	kick[Patch::OSC_COARSE] = 50;
	LONGS_EQUAL(static_cast<int32_t>(Category::TOM), static_cast<int32_t>(ds::guessCategory(kick)));
	kick[Patch::OSC_COARSE] = 90;
	LONGS_EQUAL(static_cast<int32_t>(Category::PERC), static_cast<int32_t>(ds::guessCategory(kick)));

	Patch snare = Patch::init(Model::SNARE);
	LONGS_EQUAL(static_cast<int32_t>(Category::SNARE), static_cast<int32_t>(ds::guessCategory(snare)));
	snare[Patch::REPEAT] = 3;
	LONGS_EQUAL(static_cast<int32_t>(Category::CLAP), static_cast<int32_t>(ds::guessCategory(snare)));

	Patch hat = Patch::init(Model::HIHAT);
	LONGS_EQUAL(static_cast<int32_t>(Category::CLOSED_HAT), static_cast<int32_t>(ds::guessCategory(hat)));
	hat[Patch::HAT_OPEN] = 1;
	LONGS_EQUAL(static_cast<int32_t>(Category::OPEN_HAT), static_cast<int32_t>(ds::guessCategory(hat)));
	LONGS_EQUAL(static_cast<int32_t>(Category::CYMBAL),
	            static_cast<int32_t>(ds::guessCategory(Patch::init(Model::CYMBAL))));
}

TEST(DrumPresetsTest, aLoadedPresetSavesBackUnchanged) {
	// Loading puts the six macro fields into params; saving reads them back. Nothing may drift on the way.
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		const Patch patch = p.patch();
		CHECK_TEXT(ds::patchForSaving(patch, macroPresetValuesOf(patch)) == patch, p.name);
	}
}

TEST(DrumPresetsTest, savingTakesTheMacrosCurrentValues) {
	const Patch stored = ds::factoryPresets(Category::OPEN_HAT)[0].patch();
	std::array<int32_t, ds::kNumMacros> macros = macroPresetValuesOf(stored);
	macros[static_cast<int32_t>(ds::Macro::DECAY)] = ds::macroPresetValue(77);
	macros[static_cast<int32_t>(ds::Macro::DRIVE)] = ds::macroPresetValue(5);
	const Patch saved = ds::patchForSaving(stored, macros);
	LONGS_EQUAL(77, saved[Patch::OPEN_DECAY]); // an open hat's Decay macro is its open decay
	LONGS_EQUAL(stored[Patch::DECAY], saved[Patch::DECAY]);
	LONGS_EQUAL(5, saved[Patch::DRIVE]);
	for (int32_t id = 0; id < Patch::kNumParams; id++) {
		if (id != Patch::OPEN_DECAY && id != Patch::DRIVE) {
			LONGS_EQUAL(stored.values[id], saved.values[id]);
		}
	}
}

TEST(DrumPresetsTest, presetsSurviveTheFileFormat) {
	// User preset files, kits and songs all store the patch as drumSynthModel + the drumSynthPatch bytes
	for (const ds::FactoryPreset& p : ds::kFactoryPresets) {
		Patch read = Patch::init(ds::modelFromFileName(ds::modelNameForFile(p.model)));
		ds::readPatchBytes(p.values.data(), Patch::kNumParams, read);
		CHECK_TEXT(read == p.patch(), p.name);
	}
}

TEST(DrumPresetsTest, userPresetNamesAreShortNameAndNumber) {
	STRCMP_EQUAL("KICK001", ds::userPresetName(Category::KICK, 1).data());
	STRCMP_EQUAL("CHAT042", ds::userPresetName(Category::CLOSED_HAT, 42).data());
	STRCMP_EQUAL("CYMB999", ds::userPresetName(Category::CYMBAL, ds::kMaxUserPresetNumber).data());
}

TEST(DrumPresetsTest, userPresetListIsSortedAndCapped) {
	auto* list = new ds::UserPresetList;
	CHECK(list->add("snar002"));
	CHECK(list->add("Big one"));
	CHECK(list->add("SNAR001"));
	STRCMP_EQUAL("Big one", list->names[0].data());
	STRCMP_EQUAL("SNAR001", list->names[1].data());
	STRCMP_EQUAL("snar002", list->names[2].data());

	CHECK(list->add("a name far too long to keep in full"));
	LONGS_EQUAL(ds::kMaxUserPresetNameLength, strlen(list->names[0].data()));

	while (list->count < ds::kMaxUserPresets) {
		CHECK(list->add("x"));
	}
	// Full: a name sorting after everything is left out, an earlier one pushes the last out
	CHECK(!list->add("zz last"));
	CHECK(list->add("Aardvark"));
	LONGS_EQUAL(ds::kMaxUserPresets, list->count);
	STRCMP_EQUAL("Aardvark", list->names[1].data()); // after "a name far...": space sorts first
	STRCMP_EQUAL("x", list->names[ds::kMaxUserPresets - 1].data());
	delete list;
}
