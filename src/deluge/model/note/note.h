/*
 * Copyright © 2014-2023 Synthstrom Audible Limited
 *
 * This file is part of The Synthstrom Audible Deluge Firmware.
 *
 * The Synthstrom Audible Deluge Firmware is free software: you can redistribute it and/or modify it under the
 * terms of the GNU General Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "model/iterance/iterance.h"
#include "model/positionable.h"
#include <cstdint>

class Note : public Positionable {
public:
	Note() = default;

	inline void setLength(int32_t newLength) { length = newLength; }

	inline int32_t getLength() { return length; }

	inline void setVelocity(int32_t newVelocity) { velocity = newVelocity; }

	inline int32_t getVelocity() { return velocity; }

	/// Sets the note-off velocity. Overwrites the whole byte, so it also clears the gate flag: new notes are made
	/// in uninitialised memory and must start ungated.
	inline void setLift(int32_t newLift) { lift = newLift; }

	inline int32_t getLift() { return lift & kLiftVelocityMask; }

	/// A gated note's length is an explicit gate: even a kit row that ignores note-off (one-shot sample) stops
	/// sounding when the note ends.
	inline bool isGated() { return (lift & kGateFlag) != 0; }

	inline void setGated(bool gated) { lift = gated ? (lift | kGateFlag) : (lift & kLiftVelocityMask); }

	/// Lift and gate flag together, exactly as stored in song files - for copying or saving a note.
	inline uint8_t getLiftAndGate() { return lift; }

	inline void setLiftAndGate(uint8_t liftAndGate) { lift = liftAndGate; }

	/// The lift-and-gate byte as read from a file, with a missing lift velocity replaced by defaultLift.
	static constexpr uint8_t liftAndGateFromFile(uint8_t fileByte, uint8_t defaultLift) {
		return (fileByte & kLiftVelocityMask) ? fileByte : ((fileByte & kGateFlag) | defaultLift);
	}

	inline void setProbability(int32_t newProbability) { probability = newProbability; }

	inline int32_t getProbability() { return probability; }

	inline void setIterance(Iterance newIterance) { iterance = newIterance; }

	inline Iterance getIterance() { return iterance; }

	inline void setFill(int32_t newFill) { fill = newFill; }

	inline int32_t getFill() { return fill; }

	inline bool isDrone(int32_t effectiveLength) { return (pos == 0 && length == effectiveLength); }

	//	void writeToFile();
	int32_t length;
	uint8_t velocity;
	uint8_t probability;
	Iterance iterance;
	uint8_t fill;
	/// Lift is noteOff velocity (low 7 bits). The top bit is the gate flag - see isGated().
	uint8_t lift;

	static constexpr uint8_t kGateFlag = 0x80;
	static constexpr uint8_t kLiftVelocityMask = 0x7F;

	// Understanding the probability field: the first bit says whether it's based on a previous one.
	// So take the rightmost 7 bits. If that's greater than kNumProbabilityValues (20),
};
