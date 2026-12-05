// Drum machines (Project Dorcula): SHIFT + SELECT switching between the machines of machine_table.h on a drum-synth
// sound, each machine keeping its own patch, and how the machines are saved.

#include "CppUTest/TestHarness.h"
#include "dsp/lxr/lxr_voice.h"
#include "processing/drum_synth/machines.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;

namespace {

Patch edited(int32_t machine, uint8_t decay) {
	Patch p = ds::defaultMachinePatch(machine);
	p[Patch::DECAY] = decay;
	return p;
}

ds::MachineBank roundTrip(const ds::MachineBank& bank) {
	std::array<uint8_t, ds::kMachineBankMaxBytes> bytes{};
	const int32_t length = ds::writeMachineBank(bank, bytes);
	ds::MachineBank read;
	ds::readMachineBank({bytes.data(), static_cast<size_t>(length)}, read);
	return read;
}

int32_t firstMachineOf(const char* family) {
	for (int32_t i = 0; i < ds::kNumMachines; i++) {
		if (!std::strncmp(ds::machineDef(i).name, family, 2)) {
			return i;
		}
	}
	return -1;
}

/// What makes a machine's synthesis differ from another's, as opposed to its settings: model, the waveforms the
/// model uses, FM or mix, transient kind (snap, offset or PCM), filter type, repeat count and whether it's decimated
using Topology = std::tuple<int, int, int, int, int, int, int, int, bool>;
Topology topology(const Patch& p) {
	const auto used = [&](Patch::Id id) { return Patch::isUsed(p.model, id) ? p[id] : -1; };
	const int transient = p[Patch::TRANS_WAVE] < 2 ? p[Patch::TRANS_WAVE] : 2;
	return {static_cast<int>(p.model), p[Patch::OSC_WAVE],    used(Patch::MOD_WAVE),
	        used(Patch::MOD2_WAVE),    used(Patch::MIX_MODE), transient,
	        p[Patch::FILTER_TYPE],     p[Patch::REPEAT],      p[Patch::DECIMATION] < 127};
}

int32_t peakOfHit(const Patch& p, bool* ended) {
	seedRandom(1);
	Voice v;
	v.trigger(p, 127);
	std::array<int16_t, kBlockSize> buf{};
	int32_t peak = 0;
	for (int32_t done = 0; done < 44100 * 20 && !v.finished(); done += kBlockSize) {
		v.render(buf.data(), kBlockSize, p, Modulation{}, 1.f);
		for (int16_t s : buf) {
			peak = std::max(peak, std::abs(static_cast<int32_t>(s)));
		}
	}
	*ended = v.finished();
	return peak;
}

} // namespace

TEST_GROUP(DrumMachinesTest){};

TEST(DrumMachinesTest, tableIdsAndNamesAreUnique) {
	std::set<int> ids;
	std::set<std::string> names;
	std::set<std::string> shortNames;
	for (const ds::MachineDef& def : ds::kMachineTable) {
		ids.insert(def.id);
		names.insert(def.name);
		shortNames.insert(def.shortName);
		CHECK_TEXT(std::strlen(def.name) <= 16, def.name);
		LONGS_EQUAL_TEXT(4, std::strlen(def.shortName), def.name);
		CHECK_TEXT(!std::strncmp(def.name, def.shortName, 2), def.name);
	}
	LONGS_EQUAL(ds::kNumMachines, ids.size());
	LONGS_EQUAL(ds::kNumMachines, names.size());
	LONGS_EQUAL(ds::kNumMachines, shortNames.size());
}

TEST(DrumMachinesTest, familiesFollowTheCategories) {
	const std::array<const char*, ds::kNumCategories> family{"BD", "SD", "CP", "CH", "OH", "LT", "RS", "CY"};
	for (const ds::MachineDef& def : ds::kMachineTable) {
		CHECK_TEXT(!std::strncmp(def.name, family[static_cast<int32_t>(def.category)], 2), def.name);
		CHECK_TEXT(def.preset < ds::factoryPresets(def.category).size(), def.name);
	}
	for (const char* f : family) {
		CHECK_TEXT(firstMachineOf(f) >= 0, f); // every category has machines
	}
}

TEST(DrumMachinesTest, machinesOfAFamilyDifferInSynthesisNotJustSettings) {
	std::set<std::pair<std::string, Topology>> seen;
	for (int32_t i = 0; i < ds::kNumMachines; i++) {
		const std::string family(ds::machineDef(i).name, 2);
		CHECK_TEXT(seen.insert({family, topology(ds::defaultMachinePatch(i))}).second, ds::machineDef(i).name);
	}
}

TEST(DrumMachinesTest, everyMachinePlaysAndEnds) {
	for (int32_t i = 0; i < ds::kNumMachines; i++) {
		bool ended = false;
		CHECK_TEXT(peakOfHit(ds::defaultMachinePatch(i), &ended) > 1000, ds::machineDef(i).name);
		CHECK_TEXT(ended, ds::machineDef(i).name);
	}
}

TEST(DrumMachinesTest, machinesStartAsTheirFactoryPresets) {
	for (int32_t i = 0; i < ds::kNumMachines; i++) {
		const ds::MachineDef& def = ds::machineDef(i);
		CHECK(ds::defaultMachinePatch(i) == ds::factoryPresets(def.category)[def.preset].patch());
	}
}

TEST(DrumMachinesTest, aSoundStartsOnItsOwnMachine) {
	for (int32_t i = 0; i < ds::kNumMachines; i++) {
		LONGS_EQUAL_TEXT(i, ds::machineForPatch(ds::defaultMachinePatch(i)), ds::machineDef(i).name);
	}
	// Not a machine's preset: the first machine of its category
	Patch tweaked = ds::defaultMachinePatch(firstMachineOf("SD"));
	tweaked[Patch::DECAY] = tweaked[Patch::DECAY] == 1 ? 2 : 1;
	LONGS_EQUAL(firstMachineOf("SD"), ds::machineForPatch(tweaked));
}

TEST(DrumMachinesTest, forwardAndBackwardWrapAround) {
	ds::MachineBank bank;
	bank.current = ds::kNumMachines - 1;
	ds::switchMachine(bank, ds::defaultMachinePatch(bank.current), 1);
	LONGS_EQUAL(0, bank.current);
	ds::switchMachine(bank, ds::defaultMachinePatch(0), -1);
	LONGS_EQUAL(ds::kNumMachines - 1, bank.current);
	ds::switchMachine(bank, ds::defaultMachinePatch(bank.current), -3);
	LONGS_EQUAL(ds::kNumMachines - 4, bank.current);
}

TEST(DrumMachinesTest, fastTurnsMoveSeveralMachinesAndStayInRange) {
	ds::MachineBank bank;
	for (int32_t offset : {5, -13, 400, -1, 7, -640, 3}) {
		ds::switchMachine(bank, ds::defaultMachinePatch(bank.current), offset);
		CHECK(bank.current >= 0 && bank.current < ds::kNumMachines);
	}
	ds::MachineBank bank2;
	ds::switchMachine(bank2, ds::defaultMachinePatch(0), ds::kNumMachines + 2);
	LONGS_EQUAL(2, bank2.current);
}

TEST(DrumMachinesTest, eachMachineKeepsItsOwnPatch) {
	ds::MachineBank bank;                                   // on the first machine
	Patch next = ds::switchMachine(bank, edited(0, 99), 1); // leave it edited
	CHECK(next == ds::defaultMachinePatch(1));              // not visited yet: its preset

	next = ds::switchMachine(bank, edited(1, 11), -1); // back, leaving the second one edited
	CHECK(next == edited(0, 99));

	next = ds::switchMachine(bank, next, 1);
	CHECK(next == edited(1, 11));
}

TEST(DrumMachinesTest, switchingAWholeTurnKeepsTheLivePatch) {
	ds::MachineBank bank;
	const Patch live = edited(0, 77);
	CHECK(ds::switchMachine(bank, live, ds::kNumMachines) == live);
	LONGS_EQUAL(0, bank.current);
}

TEST(DrumMachinesTest, bankSurvivesSaving) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(0, 99), 20);
	ds::switchMachine(bank, edited(20, 3), 15);
	const ds::MachineBank read = roundTrip(bank);
	LONGS_EQUAL(35, read.current);
	CHECK(bank.visited == read.visited);
	CHECK(read.patches[0] == edited(0, 99));
	CHECK(read.patches[20] == edited(20, 3));
}

TEST(DrumMachinesTest, onlyVisitedMachinesAreSaved) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(0, 1), 1);
	std::array<uint8_t, ds::kMachineBankMaxBytes> bytes{};
	LONGS_EQUAL(3 + 2 + Patch::kNumParams, ds::writeMachineBank(bank, bytes));
}

TEST(DrumMachinesTest, damagedFilesFallBackToPresets) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(0, 99), 1);
	ds::switchMachine(bank, edited(1, 11), 1);
	std::array<uint8_t, ds::kMachineBankMaxBytes> bytes{};
	const int32_t length = ds::writeMachineBank(bank, bytes);

	// Cut short inside the second machine: the first is kept, the second isn't
	ds::MachineBank read;
	ds::readMachineBank({bytes.data(), static_cast<size_t>(length - 1)}, read);
	CHECK(read.visited == 1);
	LONGS_EQUAL(2, read.current);

	// An unknown machine id (from a later build) and an invalid model are skipped; an unknown current machine is
	// the first one
	bytes[1] = 250;
	bytes[3] = 250;
	bytes[3 + 2 + Patch::kNumParams + 1] = 99;
	ds::readMachineBank({bytes.data(), static_cast<size_t>(length)}, read);
	LONGS_EQUAL(0, read.current);
	CHECK(read.visited == 0);

	ds::readMachineBank({}, read);
	CHECK(read.visited == 0);
}

TEST(DrumMachinesTest, olderShorterPatchesKeepInitValues) {
	std::vector<uint8_t> bytes{4, 8, 1, 8, static_cast<uint8_t>(Model::SNARE), 9, 9, 9, 9};
	ds::MachineBank read;
	ds::readMachineBank(bytes, read);
	const int32_t machine = 8; // id 8 is at position 8
	CHECK(read.visited == (uint64_t{1} << machine));
	LONGS_EQUAL(machine, read.current);
	const Patch init = Patch::init(Model::SNARE);
	CHECK(read.patches[machine].model == Model::SNARE);
	LONGS_EQUAL(Patch::maxValue(Patch::OSC_WAVE), read.patches[machine][Patch::OSC_WAVE]); // out of range: clamped
	LONGS_EQUAL(9, read.patches[machine][Patch::OSC_COARSE]);
	LONGS_EQUAL(init[Patch::DECAY], read.patches[machine][Patch::DECAY]); // not in the file: the model's init value
}
