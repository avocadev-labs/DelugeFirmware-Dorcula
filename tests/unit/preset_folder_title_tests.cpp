#include "CppUTest/TestHarness.h"
#include "gui/ui/browser/preset_folder_title.h"

using deluge::gui::browser::presetFolderTitle;

TEST_GROUP(PresetFolderTitle){};

TEST(PresetFolderTitle, subfolderGivesItsName) {
	STRCMP_EQUAL("Bass", presetFolderTitle("SYNTHS/Bass"));
	STRCMP_EQUAL("Drums", presetFolderTitle("KITS/Drums"));
}

TEST(PresetFolderTitle, nestedFolderGivesTheInnermostName) {
	STRCMP_EQUAL("Kick", presetFolderTitle("SYNTHS/Drums/Kick"));
}

TEST(PresetFolderTitle, topFolderGivesNone) {
	POINTERS_EQUAL(nullptr, presetFolderTitle("SYNTHS"));
	POINTERS_EQUAL(nullptr, presetFolderTitle("KITS"));
}

TEST(PresetFolderTitle, emptyPathGivesNone) {
	POINTERS_EQUAL(nullptr, presetFolderTitle(""));
}

TEST(PresetFolderTitle, pathWithoutAFolderNameGivesNone) {
	POINTERS_EQUAL(nullptr, presetFolderTitle("SYNTHS/"));
	POINTERS_EQUAL(nullptr, presetFolderTitle("/SYNTHS"));
}
