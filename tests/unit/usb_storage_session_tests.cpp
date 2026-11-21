#include "CppUTest/TestHarness.h"
#include "io/usb_storage/storage_session.h"

using namespace deluge::usb_storage;

TEST_GROUP(UsbStorageSession){};

TEST(UsbStorageSession, startsOffWithTheCardOnTheDeluge) {
	StorageSession session;
	CHECK(session.state() == SessionState::OFF);
	CHECK_FALSE(session.hostOwnsCard());
}

TEST(UsbStorageSession, entryIsRefusedWithoutACardOrWhileRecording) {
	StorageSession session;
	CHECK(session.enter(false, false) == EntryRefusal::NO_CARD);
	CHECK(session.enter(true, true) == EntryRefusal::RECORDING);
	CHECK_FALSE(session.hostOwnsCard());
	CHECK(session.enter(true, false) == EntryRefusal::NONE);
	CHECK(session.state() == SessionState::WAITING_FOR_HOST);
	CHECK(session.hostOwnsCard());
}

TEST(UsbStorageSession, backLeavesBeforeAComputerIsThere) {
	StorageSession session;
	session.enter(true, false);
	CHECK(session.backPressed() == BackAnswer::LEAVE);
	session.leave();
	CHECK_FALSE(session.hostOwnsCard());
	CHECK_FALSE(session.wasCutOffWhileMounted());
}

TEST(UsbStorageSession, aComputerUsingTheCardMustEjectFirst) {
	StorageSession session;
	session.enter(true, false);
	session.hostConfigured();
	CHECK(session.state() == SessionState::CONNECTED);
	CHECK(session.backPressed() == BackAnswer::EJECT_FIRST);
	session.blocksMoved();
	CHECK(session.state() == SessionState::MOUNTED);
	session.diskReported(true, false);
	CHECK(session.state() == SessionState::MOUNTED);
	CHECK(session.backPressed() == BackAnswer::EJECT_FIRST);
}

TEST(UsbStorageSession, ejectMakesLeavingSafeAndIsFinal) {
	StorageSession session;
	session.enter(true, false);
	session.hostConfigured();
	session.diskReported(true, false);
	session.diskReported(false, true);
	CHECK(session.state() == SessionState::EJECTED);
	CHECK(session.backPressed() == BackAnswer::LEAVE);
	// Nothing the computer does afterwards brings the card back to it
	session.blocksMoved();
	session.hostConfigured();
	session.diskReported(true, false);
	CHECK(session.state() == SessionState::EJECTED);
	session.leave();
	CHECK_FALSE(session.wasCutOffWhileMounted());
}

TEST(UsbStorageSession, pullingTheCableWhileMountedIsRemembered) {
	StorageSession session;
	session.enter(true, false);
	session.hostConfigured();
	session.blocksMoved();
	session.hostGone();
	CHECK(session.state() == SessionState::DISCONNECTED);
	CHECK(session.backPressed() == BackAnswer::LEAVE);
	CHECK(session.wasCutOffWhileMounted());
	// The same session can take the computer back, e.g. after it wakes from sleep
	session.hostConfigured();
	CHECK(session.state() == SessionState::CONNECTED);
}

TEST(UsbStorageSession, aCableLossBeforeMountingIsHarmless) {
	StorageSession session;
	session.enter(true, false);
	session.hostConfigured();
	session.hostGone();
	CHECK(session.state() == SessionState::DISCONNECTED);
	CHECK_FALSE(session.wasCutOffWhileMounted());
}

TEST(UsbStorageSession, aForcedExitWhileMountedIsACutOff) {
	StorageSession session;
	session.enter(true, false);
	session.hostConfigured();
	session.blocksMoved();
	session.leave();
	CHECK(session.state() == SessionState::OFF);
	CHECK(session.wasCutOffWhileMounted());
	// The next session starts clean
	session.enter(true, false);
	CHECK_FALSE(session.wasCutOffWhileMounted());
}
