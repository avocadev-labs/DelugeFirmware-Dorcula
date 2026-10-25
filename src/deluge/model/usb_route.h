/*
 * Copyright © 2026 Synthstrom Audible Limited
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

#include <cstdint>

/// Which USB audio channels a track is copied to, and whether it stays in the Deluge's own outputs. A track may
/// feed several destinations, and several tracks may feed one channel.
namespace UsbRoute {
enum : uint16_t {
	MAIN = 1 << 0, ///< Stays in the Deluge's own outputs. Set by default; clearing it makes USB the only way out.
	CH1 = 1 << 1,
	CH2 = 1 << 2,
	CH3 = 1 << 3,
	CH4 = 1 << 4,
	CH5 = 1 << 5,
	CH6 = 1 << 6,
	CH7 = 1 << 7,
	CH8 = 1 << 8,
	/// A pair is stereo, left to the lower channel and right to the upper. A single channel gets the mono sum.
	PAIR12 = 1 << 9,
	PAIR34 = 1 << 10,
	PAIR56 = 1 << 11,
	PAIR78 = 1 << 12,

	FIRST_MONO = CH1,
	MONO_MASK = CH1 | CH2 | CH3 | CH4 | CH5 | CH6 | CH7 | CH8,
	PAIR_MASK = PAIR12 | PAIR34 | PAIR56 | PAIR78,
	ANY_USB = MONO_MASK | PAIR_MASK,
	ALL = MAIN | ANY_USB,
	DEFAULT = MAIN,
	/// The destinations that fall silent while the main mix is held on channels 1-2.
	MAIN_MIX_CHANNELS = CH1 | CH2 | PAIR12,
};

constexpr uint32_t kNumChannels = 8;
constexpr uint32_t kNumPairs = kNumChannels / 2;

/// The bit for one mono channel, 0-based.
constexpr uint16_t monoBit(uint32_t channel) {
	return (uint16_t)(CH1 << channel);
}

/// The bit for one stereo pair, 0-based: pair 0 is channels 1-2.
constexpr uint16_t pairBit(uint32_t pair) {
	return (uint16_t)(PAIR12 << pair);
}

/// The lowest USB destination a route names, mono channels before pairs, or zero when it names none.
constexpr uint16_t firstDestination(uint16_t route) {
	const uint16_t usb = route & ANY_USB;
	return (uint16_t)(usb & (uint16_t)(0u - usb));
}

/// The route with every USB destination replaced by one (or by none, for zero). Whether the track stays in the
/// Deluge's own outputs is kept.
constexpr uint16_t withSingleDestination(uint16_t route, uint16_t destination) {
	return (uint16_t)((route & ~ANY_USB) | (destination & ANY_USB));
}
} // namespace UsbRoute
