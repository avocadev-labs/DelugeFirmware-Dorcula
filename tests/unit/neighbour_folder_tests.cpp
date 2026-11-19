#include "CppUTest/TestHarness.h"
#include "gui/ui/browser/neighbour_folder.h"

using deluge::gui::browser::folderScrollTopFolder;
using deluge::gui::browser::isDirectSubfolderOf;
using deluge::gui::browser::NeighbourFolderPicker;

namespace {
char const* const kFolders[] = {"Pad", "Bass", "Lead", "Arp", "FM Keys + Bell"}; // Card order, not name order.

char const* neighbourOf(char const* current, int32_t direction) {
	static NeighbourFolderPicker* picker = nullptr;
	delete picker;
	picker = new NeighbourFolderPicker(current, direction);
	for (char const* folder : kFolders) {
		picker->consider(folder);
	}
	return picker->get();
}
} // namespace

TEST_GROUP(NeighbourFolder){};

TEST(NeighbourFolder, nextIsTheFollowingNameInOrder) {
	STRCMP_EQUAL("Bass", neighbourOf("Arp", 1));
	STRCMP_EQUAL("FM Keys + Bell", neighbourOf("Bass", 1));
	STRCMP_EQUAL("Pad", neighbourOf("Lead", 1));
}

TEST(NeighbourFolder, previousIsThePrecedingNameInOrder) {
	STRCMP_EQUAL("Lead", neighbourOf("Pad", -1));
	STRCMP_EQUAL("Arp", neighbourOf("Bass", -1));
}

TEST(NeighbourFolder, wrapsPastEitherEnd) {
	STRCMP_EQUAL("Arp", neighbourOf("Pad", 1));
	STRCMP_EQUAL("Pad", neighbourOf("Arp", -1));
}

TEST(NeighbourFolder, currentFolderIsMatchedWhateverItsCase) {
	STRCMP_EQUAL("FM Keys + Bell", neighbourOf("BASS", 1));
}

TEST(NeighbourFolder, onlyFolderHasNoNeighbour) {
	NeighbourFolderPicker picker("Bass", 1);
	picker.consider("Bass");
	POINTERS_EQUAL(nullptr, picker.get());
}

TEST(NeighbourFolder, directSubfolderOfTopFolder) {
	CHECK_TRUE(isDirectSubfolderOf("SYNTHS/Bass", "SYNTHS"));
	CHECK_TRUE(isDirectSubfolderOf("synths/Bass", "SYNTHS"));
}

TEST(NeighbourFolder, scrollingCrossesSynthAndKitFoldersOnly) {
	STRCMP_EQUAL("SYNTHS", folderScrollTopFolder("SYNTHS/Bass"));
	STRCMP_EQUAL("KITS", folderScrollTopFolder("KITS/Drum Machines"));
	POINTERS_EQUAL(nullptr, folderScrollTopFolder("KITS"));
	POINTERS_EQUAL(nullptr, folderScrollTopFolder("SAMPLES/Drums"));
	POINTERS_EQUAL(nullptr, folderScrollTopFolder("SONGS/Live"));
}

TEST(NeighbourFolder, topFolderNestedAndOtherFoldersAreNot) {
	CHECK_FALSE(isDirectSubfolderOf("SYNTHS", "SYNTHS"));
	CHECK_FALSE(isDirectSubfolderOf("SYNTHS/", "SYNTHS"));
	CHECK_FALSE(isDirectSubfolderOf("SYNTHS/Drums/Kick", "SYNTHS"));
	CHECK_FALSE(isDirectSubfolderOf("KITS/Bass", "SYNTHS"));
	CHECK_FALSE(isDirectSubfolderOf("SYNTHS2/Bass", "SYNTHS"));
}
