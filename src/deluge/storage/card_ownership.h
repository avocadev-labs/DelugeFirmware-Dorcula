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

#include <stdint.h>

// Who has the SD card. In USB storage mode a computer owns it: FatFS, sample streaming and every other user on the
// Deluge then get "not ready" from the disk layer instead of sectors, because two file systems on one card corrupt it.
// Implemented in RZA1/diskio.c, next to the FatFS disk functions it gates.

#ifdef __cplusplus
extern "C" {
#endif

/// Hands the card to a computer. From here only the hostCard functions reach it.
void cardGiveToHost(void);

/// Takes the card back and marks it uninitialised, so FatFS mounts it afresh on its next access: whatever the
/// computer changed, nothing the Deluge remembered about the file system is trusted.
void cardTakeBackFromHost(void);

/// @return Non-zero while a computer owns the card.
int cardIsOwnedByHost(void);

/// Reads sectors for the computer.
/// @return 0 on success; non-zero when the card is not the computer's, is busy, or failed.
int hostCardRead(uint8_t* buffer, uint32_t sector, uint32_t count);

/// Writes sectors for the computer.
/// @return 0 on success; non-zero when the card is not the computer's, is busy, or failed.
int hostCardWrite(const uint8_t* buffer, uint32_t sector, uint32_t count);

/// @return The card's size in 512-byte sectors; 0 when it cannot be read.
uint32_t hostCardSectorCount(void);

/// @return Non-zero when the card's write-protect switch is set.
int hostCardIsWriteProtected(void);

#ifdef __cplusplus
}
#endif
