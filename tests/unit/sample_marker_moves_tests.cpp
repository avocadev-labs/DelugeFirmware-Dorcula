#include "CppUTest/TestHarness.h"
#include "gui/ui/sample_marker_moves.h"

TEST_GROUP(SampleMarkerMoves){};

TEST(SampleMarkerMoves, onlyStartAndEndAreBoundaries) {
	CHECK_TRUE(isBoundaryMarker(MarkerType::START));
	CHECK_TRUE(isBoundaryMarker(MarkerType::END));
	CHECK_FALSE(isBoundaryMarker(MarkerType::LOOP_START));
	CHECK_FALSE(isBoundaryMarker(MarkerType::LOOP_END));
	CHECK_FALSE(isBoundaryMarker(MarkerType::NONE));
}

TEST(SampleMarkerMoves, oppositeBoundarySwapsStartAndEnd) {
	CHECK_TRUE(oppositeBoundaryMarker(MarkerType::START) == MarkerType::END);
	CHECK_TRUE(oppositeBoundaryMarker(MarkerType::END) == MarkerType::START);
}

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

TEST(SampleMarkerMoves, turnReachingOppositeMarkerRunsIntoIt) {
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::START, 3, 5, 5));
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::END, 3, 5, 3));
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::START, 3, 5, 9));
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::END, 3, 5, -2));
}

TEST(SampleMarkerMoves, turnWithRoomLeftDoesNotRunIntoOppositeMarker) {
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::START, 3, 5, 4));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::END, 3, 5, 4));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::START, 3, 5, 2));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::END, 3, 5, 6));
}

TEST(SampleMarkerMoves, turnInsideSharedColumnOnlyRunsIntoWhenHeadingAcross) {
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::START, 4, 4, 5));
	CHECK_TRUE(runsIntoOppositeMarker(MarkerType::END, 4, 4, 3));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::START, 4, 4, 3));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::END, 4, 4, 5));
}

TEST(SampleMarkerMoves, loopMarkersNeverRunIntoStartOrEnd) {
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::LOOP_START, 3, 5, 5));
	CHECK_FALSE(runsIntoOppositeMarker(MarkerType::LOOP_END, 3, 5, 3));
}

TEST(SampleMarkerMoves, columnsCrossOnlyAtAMillisecondOrFiner) {
	CHECK_TRUE(isColumnFineEnoughToCross(1, 44100));
	CHECK_TRUE(isColumnFineEnoughToCross(32, 44100));
	CHECK_TRUE(isColumnFineEnoughToCross(48, 48000));
	CHECK_FALSE(isColumnFineEnoughToCross(64, 44100));
	CHECK_FALSE(isColumnFineEnoughToCross(8192, 44100));
}

TEST(SampleMarkerMoves, loopMarkersNeverCross) {
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::LOOP_START, 3, 5, 9));
	CHECK_FALSE(movesAcrossOppositeMarker(MarkerType::LOOP_END, 3, 5, 0));
}
