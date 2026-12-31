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

// Argos provides argos_keycode_tap and routes the radial HID command.
#ifndef COMMUNITY_MODULE_ARGOS_ENABLE
#    error "bk_radimenu module requires the bastardkb/argos module"
#endif

// Settings and the 8 menus (1256 B), with room to grow.
#define EECONFIG_MODULE_BK_RADIMENU_DATA_SIZE 1536

// Distances are in mouse report units, so they scale with DPI and sniping.
// They are the starting global geometry, used by every menu that isn't
// customized, and each menu's own starting geometry. The webapp can change both.
// On a trackpad, finger motion (100 per mm) is divided by RADIAL_DIGITIZER_DIVISOR
// and not scaled by DPI: one unit is 0.06 mm with the default of 6.
#ifdef POINTING_DEVICE_DRIVER_digitizer
#    ifndef RADIAL_DIGITIZER_DIVISOR
#        define RADIAL_DIGITIZER_DIVISOR 6
#    endif
#    ifndef RADIAL_DEAD_ZONE
#        define RADIAL_DEAD_ZONE 200
#    endif
#    ifndef RADIAL_RING_DISTANCE
#        define RADIAL_RING_DISTANCE 270
#    endif
#endif

// Below this distance from the centre no slot is selected; releasing there cancels.
#ifndef RADIAL_DEAD_ZONE
#    define RADIAL_DEAD_ZONE 40
#endif

// Width of each ring: ring 0 runs from the dead zone's edge to the outer ring
// (2-ring menus). The ball is clamped at the outer edge of the last ring, so
// moving back responds right away.
#ifndef RADIAL_RING_DISTANCE
#    define RADIAL_RING_DISTANCE 40
#endif

// On release, fire the slot that was selected this long ago, not the one the
// still-rolling ball has overshot to.
#ifndef RADIAL_RELEASE_WINDOW_MS
#    define RADIAL_RELEASE_WINDOW_MS 150
#endif

// LED compass: a 3x3 block of keys on each half, centred on this key (row
// within a half). Defaults to the home-row middle finger on Charybdis and Dilemma.
#ifndef RADIAL_COMPASS_ROW
#    define RADIAL_COMPASS_ROW (MATRIX_ROWS / 2 - 3)
#endif
#ifndef RADIAL_COMPASS_COL
#    define RADIAL_COMPASS_COL (MATRIX_COLS - 3)
#endif

#ifndef RADIAL_RING0_HSV
#    define RADIAL_RING0_HSV HSV_CYAN
#endif
#ifndef RADIAL_RING1_HSV
#    define RADIAL_RING1_HSV HSV_MAGENTA
#endif

// How long the fired key stays lit, in white.
#ifndef RADIAL_FLASH_MS
#    define RADIAL_FLASH_MS 300
#endif
