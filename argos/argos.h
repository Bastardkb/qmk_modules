// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "action.h"
#include "util.h"

// Argos protocol version
#define ARGOS_PROTOCOL_VERSION 0x0008
#define ARGOS_CMD_PREFIX 0x90 // hopefully something that won't conflict with VIA
#define QMK_KEYCODES_VERSION_COMPATIBLE_0 0
#define QMK_KEYCODES_VERSION_COMPATIBLE_1 0
#define QMK_KEYCODES_VERSION_COMPATIBLE_2 8

// Used to capture keys (for combos and tap dances)
uint32_t last_activity_time;

enum argos_command_id {
    argos_id_get_kb_info                               = 0x01,
    argos_id_get_combo                                 = 0x02,
    argos_id_delete_combo_key                          = 0x03, // legacy, not used anymore
    argos_id_capture_combo_key                         = 0x04, // legacy, not used anymore
    argos_id_get_theme_id                              = 0x05, // legacy, not used anymore
    argos_id_set_theme_id                              = 0x06,
    argos_id_get_tap_dance                             = 0x07,
    argos_id_set_tap_dance                             = 0x08,
    argos_id_capture_tap_dance_key                     = 0x09, // legacy, not used anymore
    argos_id_delete_tap_dance_key                      = 0x0A, // legacy, not used anymore
    argos_id_set_dpi                                   = 0x0B,
    argos_id_pointer                                   = 0x0C,
    argos_id_set_sniping_dpi                           = 0x0D,
    argos_id_set_combo                                 = 0x0E,
    argos_id_capture_all_keycodes                      = 0x0F,
    argos_id_set_welcome_message_displayed             = 0x10,
    argos_id_set_global_tapping_term                   = 0x11,
    argos_id_set_global_combo_term                     = 0x12,
    argos_id_set_tap_dance_keycode                     = 0x13,
    argos_id_get_rgb_matrix_led_at_position            = 0x14,
    argos_id_set_rgb_matrix_led_at_position            = 0x15,
    argos_id_set_auto_mouse_layer_enabled              = 0x16, // legacy
    argos_id_set_auto_precision_on_mouse_layer_enabled = 0x17, // legacy
    argos_id_set_axis_invert                           = 0x18, // legacy
    argos_id_set_dragscroll_dpi                        = 0x19, // legacy
    argos_id_term_config                           = 0x1A, // sub-command
    argos_id_led_matrix                                = 0x1B, // sub-command, see led_matrix_config.h
    argos_id_coach                                     = 0x1C, // sub-command, see bk_coach.h
    // 0x1D skipped: it was planned for PiP and the webapp may still route it
    argos_id_radial                                    = 0x1E, // sub-command, see bk_radimenu.h
    argos_id_user                                      = 0x1F, // sub-command, see bk_user_settings.h
    argos_id_layer_name                                = 0x20, // sub-command, see argos.c
    argos_id_keycodes                                  = 0x21, // keycode discovery, see argos.c
    argos_id_rgb_indicators                            = 0x22, // sub-command, see argos.c
};

// Keycode discovery: the batch numbers each module fills. 0x00-0x0F is Argos core.
enum argos_keycode_batch_range {
    argos_keycode_batch_pointing = 0x10,
    argos_keycode_batch_radial   = 0x30,
    argos_keycode_batch_end      = 0x40,
};

enum argos_command_layer_name_id {
    argos_id_layer_name_get = 0x01,
    argos_id_layer_name_set = 0x02,
};

enum argos_command_rgb_indicators_id {
    argos_id_rgb_indicators_caps_lock_get = 0x01,
    argos_id_rgb_indicators_caps_lock_set = 0x02,
};

enum argos_command_term_id {
    argos_id_term_flow_tap_get = 0x01,
    argos_id_term_flow_tap_set = 0x02,
    argos_id_term_quick_tap_get = 0x03,
    argos_id_term_quick_tap_set = 0x04,
};

// At the moment, we only support trackpads and trackballs (for Bastard Keyboards)
enum pointing_device_type {
    pointing_device_type_unknown          = 0,
    pointing_device_type_trackpad_procyon = 1,
    pointing_device_type_trackball        = 2,
    pointing_device_type_trackpad_cirque  = 3,
};

#define ARGOS_COMBO_ENTRIES 24
#define ARGOS_KEYS_PER_COMBO 4

// We define our own structure, with the keys NOT const
typedef struct PACKED {
    uint16_t keys[ARGOS_KEYS_PER_COMBO];
    uint16_t keycode;
    uint8_t  state;
    bool     disabled : 1;
    bool     active : 1;
    bool     valid : 1;
} argos_combo_t;

typedef struct PACKED {
    bool     has_copied_qmk_config : 1;
    bool     caps_lock_indicator_off : 1; // inverted: existing configs read 0 and keep the indicator
    uint8_t  themeId;
    bool     has_displayed_welcome_message : 1;
    uint16_t global_tapping_term; // in ms
    uint16_t global_combo_term;   // in ms
    uint16_t flow_tap_term;
    uint16_t quick_tap_term;
} argos_config_t;

extern argos_config_t argos_config;

typedef struct PACKED {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    bool    passthrough : 1;
    bool    on : 1;
    bool    custom : 1;
} argos_rgb_t;

#define ARGOS_TAPPING_TERM 175
#define ARGOS_TAP_CODE_DELAY 10

// TODO get rid of custom tapping term, and use a global one
typedef struct __attribute__((packed)) {
    uint16_t on_tap;
    uint16_t on_hold;
    uint16_t on_double_tap;
    uint16_t on_tap_hold;
    uint16_t custom_tapping_term; // bit 15 = enabled, bits 0-14 = timing (ms)
    bool     enabled : 1;
} argos_td_entry_t;

// -------------------------------

void                       keyboard_post_init_argos(void);
bool                       argos_handle_command(uint8_t *data, uint8_t length);
void                       argos_raw_hid_send_captured_key(void);
void                       argos_keycode_down(uint16_t keycode);
void                       argos_keycode_up(uint16_t keycode);
void                       argos_keycode_tap(uint16_t keycode);
bool                       argos_tap_dance_read_eeprom(uint8_t index, argos_td_entry_t *entry);
bool                       argos_tap_dance_write_eeprom(uint8_t index, const argos_td_entry_t *entry);
bool argos_dispatch_command_terms(uint8_t* command_id, uint8_t* command_data);
// Fills data = [count, first keycode u16, names] with batch number `batch` of
// names[] (names[i] is keycode first + i).
void argos_pack_keycode_names(uint8_t batch, uint16_t first, const char *const names[], uint8_t count, uint8_t *data);