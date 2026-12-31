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

// Template for your own settings: copy this module, rename it, and read
// values[] wherever your code needs a setting. The webapp lists and edits them.

#include QMK_KEYBOARD_H
#include "bk_user_settings.h"

static const char *const enum_options[] = {"Option A", "Option B", "Option C"};

enum { NUMBER, SIGNED, ORANGE, SLIDER, ENUM };

static const bk_user_settings_entry_t settings[] = {
    [NUMBER] = {.name = "Example number", .type = BK_USER_SETTINGS_NUMBER, .min = 0, .max = 1000, .def = 500, .step = 1},
    [SIGNED] = {.name = "Example signed", .type = BK_USER_SETTINGS_NUMBER, .is_signed = true, .min = -50, .max = 50, .def = 0, .step = 5},
    [ORANGE] = {.name = "Example orange LEDs", .type = BK_USER_SETTINGS_TOGGLE, .max = 1, .def = 0},
    [SLIDER] = {.name = "Example slider", .type = BK_USER_SETTINGS_SLIDER, .max = 100, .def = 50, .step = 10},
    [ENUM]   = {.name = "Example enum", .type = BK_USER_SETTINGS_ENUM, .options = enum_options, .max = ARRAY_SIZE(enum_options) - 1},
};

// Only catches this group alone: all modules together also share the limit.
_Static_assert(ARRAY_SIZE(settings) <= BK_USER_SETTINGS_MAX, "bk_user_example: too many user settings");

static uint32_t values[ARRAY_SIZE(settings)];

// Called before a value from the webapp is stored. Argos has already checked
// range and step. Change *value to clamp it, or return false to reject it.
static bool on_set(uint8_t index, uint32_t *value) {
    if (settings[index].is_signed) {
        uprintf("user example: %u %s = %ld\n", index, settings[index].name, (int32_t)*value);
    } else {
        uprintf("user example: %u %s = %lu\n", index, settings[index].name, *value);
    }
    return true;
}

#ifdef RGB_MATRIX_ENABLE
// Every LED orange, at the current brightness: full-value orange on every LED would
// ignore the brightness cap.
static bool orange_leds(uint8_t led_min, uint8_t led_max) {
    if (values[ORANGE]) {
        hsv_t hsv = {HSV_ORANGE};
        hsv.v     = rgb_matrix_get_val();
        rgb_t rgb = hsv_to_rgb(hsv);
        for (uint8_t i = led_min; i < led_max; i++) {
            rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
        }
    }
    return true;
}
#endif

// QMK hooks, called by bk_user_settings. Leave out the ones you don't use.
static const bk_user_settings_hooks_t hooks = {
#ifdef RGB_MATRIX_ENABLE
    .rgb_matrix_indicators_advanced = orange_leds,
#endif
};

static bk_user_settings_group_t group = {
    .name     = "Example module",
    .settings = settings,
    .values   = values,
    .count    = ARRAY_SIZE(settings),
    .on_set   = on_set,
    .hooks    = &hooks,
};

void keyboard_post_init_bk_user_example(void) {
    bk_user_settings_register(&group);
}
