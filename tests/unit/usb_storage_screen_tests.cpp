#include "CppUTest/TestHarness.h"
#include "io/usb_storage/storage_screen.h"
#include <cstring>

using namespace deluge::usb_storage;

namespace {
constexpr SessionState kAllStates[] = {
    SessionState::OFF,     SessionState::WAITING_FOR_HOST, SessionState::CONNECTED,
    SessionState::MOUNTED, SessionState::EJECTED,          SessionState::DISCONNECTED,
};
} // namespace

TEST_GROUP(UsbStorageScreen){};

TEST(UsbStorageScreen, everyStateHasLinesThatFitTheDisplay) {
	for (SessionState state : kAllStates) {
		ScreenLines lines = screenLines(state);
		CHECK(std::strlen(lines.status) > 0);
		CHECK(std::strlen(lines.hint) > 0);
		CHECK(std::strlen(lines.status) <= kScreenLineChars);
		CHECK(std::strlen(lines.hint) <= kScreenLineChars);
		LONGS_EQUAL(4, std::strlen(lines.sevenSegment));
	}
}

TEST(UsbStorageScreen, theHintMatchesWhatBackDoes) {
	// Wherever BACK leaves at once the screen says so; wherever it does not, the screen points at the computer
	for (SessionState state : kAllStates) {
		if (state == SessionState::OFF) {
			continue; // the confirm screen: SELECT starts
		}
		StorageSession session;
		session.enter(true, false);
		if (state != SessionState::WAITING_FOR_HOST) {
			session.hostConfigured();
		}
		if (state == SessionState::MOUNTED) {
			session.blocksMoved();
		}
		if (state == SessionState::EJECTED) {
			session.diskReported(false, true);
		}
		if (state == SessionState::DISCONNECTED) {
			session.hostGone();
		}
		CHECK(session.state() == state);
		bool saysBackExits = std::strcmp(screenLines(state).hint, "BACK: EXIT") == 0;
		CHECK(saysBackExits == (session.backPressed() == BackAnswer::LEAVE));
	}
}
