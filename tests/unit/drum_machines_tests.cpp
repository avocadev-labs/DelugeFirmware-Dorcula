// Drum machines (Project Dorcula): SHIFT + SELECT switching between BD, SD, CP, CH, OH, LT, RS and CY on a drum-synth
// sound, each machine keeping its own patch, and how the machines are saved.

#include "CppUTest/TestHarness.h"
#include "processing/drum_synth/drum_machine_rows.h"
#include "processing/drum_synth/machines.h"
#include <array>
#include <cstring>
#include <vector>

using namespace deluge::dsp::lxr;
namespace ds = deluge::drum_synth;
using ds::Category;

namespace {

Patch edited(Category machine, uint8_t decay) {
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

} // namespace

TEST_GROUP(DrumMachinesTest){};

TEST(DrumMachinesTest, codesFollowTheCategories) {
	const std::array<const char*, ds::kNumCategories> expected{"BD", "SD", "CP", "CH", "OH", "LT", "RS", "CY"};
	for (int32_t i = 0; i < ds::kNumCategories; i++) {
		STRCMP_EQUAL(expected[i], ds::machineCode(static_cast<Category>(i)));
	}
}

TEST(DrumMachinesTest, machinesStartAsTheDrumMachineRows) {
	for (int32_t i = 0; i < ds::kNumCategories; i++) {
		const Patch p = ds::defaultMachinePatch(static_cast<Category>(i));
		CHECK(p.model == ds::kDrumMachineRows[i].model);
		CHECK(p.values == ds::kDrumMachineRows[i].values);
	}
	CHECK(ds::defaultMachinePatch(Category::KICK).model == Model::DRUM);
	CHECK(ds::defaultMachinePatch(Category::CLOSED_HAT).model == Model::HIHAT);
	CHECK(ds::defaultMachinePatch(Category::CYMBAL).model == Model::CYMBAL);
}

TEST(DrumMachinesTest, forwardAndBackwardWrapAround) {
	ds::MachineBank bank;
	bank.current = Category::CYMBAL;
	ds::switchMachine(bank, ds::defaultMachinePatch(Category::CYMBAL), 1);
	CHECK(bank.current == Category::KICK);
	ds::switchMachine(bank, ds::defaultMachinePatch(Category::KICK), -1);
	CHECK(bank.current == Category::CYMBAL);
	ds::switchMachine(bank, ds::defaultMachinePatch(Category::CYMBAL), -3);
	CHECK(bank.current == Category::OPEN_HAT);
}

TEST(DrumMachinesTest, fastTurnsMoveSeveralMachinesAndStayInRange) {
	ds::MachineBank bank;
	for (int32_t offset : {5, -13, 40, -1, 7, -64, 3}) {
		ds::switchMachine(bank, ds::defaultMachinePatch(bank.current), offset);
		CHECK(static_cast<int32_t>(bank.current) >= 0 && static_cast<int32_t>(bank.current) < ds::kNumCategories);
	}
	ds::MachineBank bank2;
	ds::switchMachine(bank2, ds::defaultMachinePatch(Category::KICK), 10); // 10 = 8 + 2
	CHECK(bank2.current == Category::CLAP);
}

TEST(DrumMachinesTest, eachMachineKeepsItsOwnPatch) {
	ds::MachineBank bank;                                                // on BD
	Patch next = ds::switchMachine(bank, edited(Category::KICK, 99), 1); // leave an edited BD for SD
	CHECK(next == ds::defaultMachinePatch(Category::SNARE));             // SD not visited yet: its default

	next = ds::switchMachine(bank, edited(Category::SNARE, 11), -1); // back to BD, leaving an edited SD
	CHECK(next == edited(Category::KICK, 99));

	next = ds::switchMachine(bank, next, 1);
	CHECK(next == edited(Category::SNARE, 11));
}

TEST(DrumMachinesTest, switchingToTheSameMachineKeepsTheLivePatch) {
	ds::MachineBank bank;
	const Patch live = edited(Category::KICK, 77);
	CHECK(ds::switchMachine(bank, live, ds::kNumCategories) == live);
	CHECK(bank.current == Category::KICK);
}

TEST(DrumMachinesTest, bankSurvivesSaving) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(Category::KICK, 99), 3);      // BD kept, now CH
	ds::switchMachine(bank, edited(Category::CLOSED_HAT, 3), 4); // CH kept, now CY
	const ds::MachineBank read = roundTrip(bank);
	CHECK(read.current == Category::CYMBAL);
	LONGS_EQUAL(bank.visited, read.visited);
	CHECK(read.patches[0] == edited(Category::KICK, 99));
	CHECK(read.patches[3] == edited(Category::CLOSED_HAT, 3));
}

TEST(DrumMachinesTest, onlyVisitedMachinesAreSaved) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(Category::KICK, 1), 1);
	std::array<uint8_t, ds::kMachineBankMaxBytes> bytes{};
	LONGS_EQUAL(3 + 1 + Patch::kNumParams, ds::writeMachineBank(bank, bytes));
}

TEST(DrumMachinesTest, damagedFilesFallBackToDefaults) {
	ds::MachineBank bank;
	ds::switchMachine(bank, edited(Category::KICK, 99), 1);
	ds::switchMachine(bank, edited(Category::SNARE, 11), 1);
	std::array<uint8_t, ds::kMachineBankMaxBytes> bytes{};
	const int32_t length = ds::writeMachineBank(bank, bytes);

	// Cut short inside the second machine: the first is kept, the second isn't
	ds::MachineBank read;
	ds::readMachineBank({bytes.data(), static_cast<size_t>(length - 1)}, read);
	LONGS_EQUAL(1, read.visited);
	CHECK(read.current == Category::CLAP);

	// Invalid model and current machine: ignored
	bytes[1] = 200;
	bytes[3] = 99;
	ds::readMachineBank({bytes.data(), static_cast<size_t>(length)}, read);
	CHECK(read.current == Category::KICK);
	LONGS_EQUAL(2, read.visited);

	// Nothing at all
	ds::readMachineBank({}, read);
	LONGS_EQUAL(0, read.visited);
}

TEST(DrumMachinesTest, olderShorterPatchesKeepInitValues) {
	std::vector<uint8_t> bytes{4, 0, 1, static_cast<uint8_t>(Model::SNARE), 9, 9, 9, 9};
	ds::MachineBank read;
	ds::readMachineBank(bytes, read);
	LONGS_EQUAL(1, read.visited);
	const Patch init = Patch::init(Model::SNARE);
	CHECK(read.patches[0].model == Model::SNARE);
	LONGS_EQUAL(Patch::maxValue(Patch::OSC_WAVE), read.patches[0][Patch::OSC_WAVE]); // out of range: clamped
	LONGS_EQUAL(9, read.patches[0][Patch::OSC_COARSE]);
	LONGS_EQUAL(init[Patch::DECAY], read.patches[0][Patch::DECAY]); // not in the file: the model's init value
}
