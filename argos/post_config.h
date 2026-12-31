/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Publicw License as published by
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

#pragma once

// #include "bk_pointing_device.h"
// #include "argos_combo.h"
// #include "argos_tapdance.h"
// #include "argos.h"

// for rgb mostly
#define SPLIT_LAYER_STATE_ENABLE

// increase layer amount
#ifdef DYNAMIC_KEYMAP_LAYER_COUNT
#    undef DYNAMIC_KEYMAP_LAYER_COUNT
#endif
#define DYNAMIC_KEYMAP_LAYER_COUNT 8

// Argos data lives in its own QMK module datablock; offsets below are
// relative to it. Other modules have their own datablocks.
// Sizes are literals because QMK tests the datablock size in #if, where
// sizeof doesn't work. argos.c asserts each one against its struct.

// Layer names: 16 bytes per layer, zero-padded, no terminator.
#define ARGOS_SIZE_LAYER_NAME 16
#define ARGOS_SIZE_LAYER_NAMES (DYNAMIC_KEYMAP_LAYER_COUNT * ARGOS_SIZE_LAYER_NAME)
#define ARGOS_OFFSET_LAYER_NAMES 0

#define ARGOS_OFFSET_CONFIG (ARGOS_OFFSET_LAYER_NAMES + ARGOS_SIZE_LAYER_NAMES)
#define ARGOS_SIZE_CONFIG 11

#define ARGOS_OFFSET_COMBO (ARGOS_OFFSET_CONFIG + ARGOS_SIZE_CONFIG)
#define ARGOS_COMBO_ENTRIES 24 // this was already defined in argos.h, TODO fix this hardcoding...
#define ARGOS_SIZE_COMBO 12
#define ARGOS_SIZE_COMBOS (ARGOS_COMBO_ENTRIES * ARGOS_SIZE_COMBO)

#define ARGOS_OFFSET_TAP_DANCE (ARGOS_OFFSET_COMBO + ARGOS_SIZE_COMBOS)
#define ARGOS_TAP_DANCE_ENTRIES 50 // should be enough for anyone
#define ARGOS_SIZE_TAP_DANCE 11
#define ARGOS_SIZE_TAP_DANCES (ARGOS_TAP_DANCE_ENTRIES * ARGOS_SIZE_TAP_DANCE)

#define ARGOS_OFFSET_RGB_MATRIX (ARGOS_OFFSET_TAP_DANCE + ARGOS_SIZE_TAP_DANCES)

#ifndef RGBLIGHT_LED_COUNT
// fail compilation
#    error "RGBLIGHT_LED_COUNT is not defined"
#endif

// TODO remove hardcoded 10 layers max value
#define ARGOS_RGB_MATRIX_ENTRIES RGBLIGHT_LED_COUNT * 10 // up to 10 layers supported
#define ARGOS_SIZE_RGB_MATRIX_KEY_DATA 4
#define ARGOS_SIZE_RGB_MATRIX_ENTRIES (ARGOS_RGB_MATRIX_ENTRIES * ARGOS_SIZE_RGB_MATRIX_KEY_DATA)

#define EECONFIG_MODULE_ARGOS_DATA_SIZE (ARGOS_OFFSET_RGB_MATRIX + ARGOS_SIZE_RGB_MATRIX_ENTRIES)

// By default, macro space takes all the rest of the available space.
// This is made with AVR in mind, as that space will be very small.
// Here, it will be very big. This could cause issues with wear, since re-writing a macro
//    actually re-writes the whole macro space.
// So instead we define a smaller space manually.
#define DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE DYNAMIC_KEYMAP_MACRO_COUNT * 512