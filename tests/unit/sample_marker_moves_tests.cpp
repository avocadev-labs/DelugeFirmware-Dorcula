#include "CppUTest/TestHarness.h"
#include "gui/ui/sample_marker_moves.h"

TEST_GROUP(SampleMarkerMoves){};

TEST(SampleMarkerMoves, startPlacedRightOfEndCrosses) {
	CHECK_TRUE(movesAcrossOppositeMarker(MarkerType::START, 3, 5, 6));
}

TEST(SampleMarkerMoves, endPlacedLeftOfStartCrosses) {
	CHECK_TRUE(movesAcrossOppositeMarker(MarkerType::END, 3, 5, 2));
}

TEST(SampleMarkerMoves, movesThatStayOnTheirOwnSideDoNotCross) {
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::START, 3, 5, 0));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::START, 3, 5, 4));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::END, 3, 5, 4));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::END, 3, 5, 15));
}

TEST(SampleMarkerMoves, sliceInsideOneColumnCrossesOnEitherSide) {
	CHECK_TRUE(movesAcrossOppositeMarker(MarkerType::START, 4, 4, 5));
	CHECK_TRUE(movesAcrossOppositeMarker(MarkerType::END, 4, 4, 3));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::START, 4, 4, 3));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::END, 4, 4, 5));
}

TEST(SampleMarkerMoves, oppositeMarkerOffScreenIsNeverCrossed) {
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::END, -7, 5, 0));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::START, 3, 40, 15));
}

TEST(SampleMarkerMoves, loopMarkersNeverCross) {
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::LOOP_START, 3, 5, 9));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::LOOP_END, 3, 5, 0));
}
