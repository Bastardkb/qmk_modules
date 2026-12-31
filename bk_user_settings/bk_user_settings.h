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

#include "quantum.h"

// User settings: a module registers its own 32-bit settings, Argos saves them
// and lets the webapp list, read and edit them. See bk_user_example for a template.
// A toggle uses max = 1. An enum uses min = 0 and max = last option index.
// Values live on the master; the slave half registers too but runs on defaults.

// Settings saved across all modules: the Argos EEPROM block holds this many records.
#define BK_USER_SETTINGS_MAX 32

enum bk_user_settings_type { BK_USER_SETTINGS_NUMBER, BK_USER_SETTINGS_TOGGLE, BK_USER_SETTINGS_SLIDER, BK_USER_SETTINGS_ENUM };

typedef struct {
    const char        *name;            // up to 27 chars reach the webapp
    const char *const *options;         // enum only: option names (up to 26 chars), value = option index
    uint32_t           min, max, def, step; // read as int32_t when is_signed; step 0 = 1
    uint8_t            type;
    bool               is_signed;
} bk_user_settings_entry_t;

// QMK hooks a module hands over with its group, same signatures as QMK's. Every field is
// optional. bk_user_settings calls them for each group in registration order, at its own
// place in the keymap's modules list. keyboard_pre_init, keyboard_post_init and
// pointing_device_init stay native hooks of the module: they run before it registers.
typedef struct {
    bool (*pre_process_record)(uint16_t keycode, keyrecord_t *record);
    bool (*process_record)(uint16_t keycode, keyrecord_t *record);
    void (*post_process_record)(uint16_t keycode, keyrecord_t *record);
    void (*housekeeping_task)(void);
    void (*suspend_power_down)(void);
    void (*suspend_wakeup_init)(void);
    bool (*shutdown)(bool jump_to_bootloader);
#ifdef OS_DETECTION_ENABLE
    bool (*process_detected_host_os)(os_variant_t os);
#endif
    layer_state_t (*default_layer_state_set)(layer_state_t state);
    layer_state_t (*layer_state_set)(layer_state_t state);
#ifdef LED_MATRIX_ENABLE
    bool (*led_matrix_indicators)(void);
    bool (*led_matrix_indicators_advanced)(uint8_t led_min, uint8_t led_max);
#endif
#ifdef RGB_MATRIX_ENABLE
    bool (*rgb_matrix_indicators)(void);
    bool (*rgb_matrix_indicators_advanced)(uint8_t led_min, uint8_t led_max);
#endif
#ifdef POINTING_DEVICE_ENABLE
    report_mouse_t (*pointing_device_task)(report_mouse_t mouse_report);
#endif
} bk_user_settings_hooks_t;

typedef struct bk_user_settings_group {
    const char                     *name;   // module name, the webapp's heading: up to 27 chars, keep it unique
    const bk_user_settings_entry_t *settings;
    uint32_t                       *values; // filled by bk_user_settings_register, then kept up to date
    uint8_t                         count;  // may be 0 for a group with hooks only
    uint8_t                         first;  // set by bk_user_settings: global index of settings[0]
    bool (*on_set)(uint8_t index, uint32_t *value); // optional: may clamp *value, or return false to reject
    const bk_user_settings_hooks_t *hooks;          // optional
    struct bk_user_settings_group  *next;           // set by bk_user_settings
} bk_user_settings_group_t;

// Call once from the module's keyboard_post_init_*. The group must stay alive (static).
// Settings past the 32nd keep their default and are not shown in the webapp.
void bk_user_settings_register(bk_user_settings_group_t *group);

// For a module changing its own setting. Checks range and step like a webapp set, then
// stores and saves it (on_set is not called). Returns false, values[] unchanged, when the
// value is rejected. Writes EEPROM on every change: don't call it every tick.
bool bk_user_settings_save(bk_user_settings_group_t *group, uint8_t index, uint32_t value);

// Argos sub-commands, sent as [ARGOS_CMD_PREFIX, argos_id_user, sub, index, ...].
// The index is echoed, values are big-endian. An out-of-range index replies zeros.
enum argos_user_command_id {
    argos_id_user_get_count       = 0x01,
    argos_id_user_get_info        = 0x02,
    argos_id_user_get_name        = 0x03,
    argos_id_user_get_option_name = 0x04,
    argos_id_user_get_value       = 0x05,
    argos_id_user_set_value       = 0x06,
    argos_id_user_get_group_name  = 0x07,
};

// data[0] is the sub-command. Returns true when the reply should be sent.
bool bk_user_settings_dispatch_command(uint8_t *data);
