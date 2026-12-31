/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// WARNING: 100% vibecoded. This file was written entirely by an AI
// assistant. Review it before relying on it.

#pragma once

// Layer and pointer-mode timers stop accumulating once there has been no key
// press or pointer motion for this long. Suspend also pauses them.
#ifndef COACH_IDLE_TIMEOUT_MS
#    define COACH_IDLE_TIMEOUT_MS 30000
#endif

// A break is a gap between two inputs of at least COACH_BREAK_MIN_MS. Gaps of
// COACH_BREAK_MAX_MS or more mean the user was away, not on a break.
#ifndef COACH_BREAK_MIN_MS
#    define COACH_BREAK_MIN_MS 300000 // 5 minutes
#endif
#ifndef COACH_BREAK_MAX_MS
#    define COACH_BREAK_MAX_MS 7200000 // 2 hours
#endif

// Stats are saved once the keyboard has been idle this long...
#ifndef COACH_SAVE_IDLE_MS
#    define COACH_SAVE_IDLE_MS 300000 // 5 minutes
#endif
// ...or, during long sessions, this long after the last save, at the next
// pause in input of COACH_SAVE_PAUSE_MS, so the save stall isn't felt.
#ifndef COACH_SAVE_MAX_INTERVAL_MS
#    define COACH_SAVE_MAX_INTERVAL_MS 1800000 // 30 minutes
#endif
#ifndef COACH_SAVE_PAUSE_MS
#    define COACH_SAVE_PAUSE_MS 2000
#endif

// Stats (about 512 B, depends on the matrix), with room to grow.
#define EECONFIG_MODULE_BK_COACH_DATA_SIZE 1024
