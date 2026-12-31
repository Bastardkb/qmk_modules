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

#include QMK_KEYBOARD_H
#include <stddef.h>
#include <string.h>
#include "argos.h"
#include "bk_user_settings.h"

// The name hash makes a reordered or renamed setting fall back to its default
// instead of picking up another setting's value.
typedef struct PACKED {
    uint16_t hash;
    uint32_t value;
} record_t;

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 3); // 1.1.3 for module datablocks
_Static_assert(BK_USER_SETTINGS_MAX * sizeof(record_t) <= EECONFIG_MODULE_BK_USER_SETTINGS_DATA_SIZE, "user settings overflow their datablock");

static bk_user_settings_group_t *groups;
static uint8_t                   count; // settings registered, may pass BK_USER_SETTINGS_MAX

// FNV-1a, folded to 16 bits.
static uint16_t name_hash(const char *name) {
    uint32_t h = 2166136261u;
    while (*name) {
        h = (h ^ (uint8_t)*name++) * 16777619u;
    }
    return h ^ h >> 16;
}

static uint32_t clamp(const bk_user_settings_entry_t *s, uint32_t v) {
    if (s->is_signed ? (int32_t)v < (int32_t)s->min : v < s->min) {
        return s->min;
    }
    if (s->is_signed ? (int32_t)v > (int32_t)s->max : v > s->max) {
        return s->max;
    }
    return v;
}

static uint16_t record_offset(uint8_t i) {
    return i * sizeof(record_t);
}

// In range and on step.
static bool valid(const bk_user_settings_entry_t *s, uint32_t v) {
    uint32_t step = s->step ? s->step : 1;
    return clamp(s, v) == v && (v - s->min) % step == 0;
}

// Past the 32nd setting, or on the slave, the value is kept but not saved.
static void store(bk_user_settings_group_t *g, uint8_t local, uint32_t v) {
    uint8_t i        = g->first + local;
    g->values[local] = v;
    if (i < BK_USER_SETTINGS_MAX && is_keyboard_master()) {
        eeconfig_update_bk_user_settings_datablock(&v, record_offset(i) + offsetof(record_t, value), sizeof(v));
    }
}

void bk_user_settings_register(bk_user_settings_group_t *group) {
    bk_user_settings_group_t **tail = &groups;
    while (*tail) {
        tail = &(*tail)->next;
    }
    *tail = group;

    group->first = count;
    for (uint8_t l = 0; l < group->count; l++, count++) {
        const bk_user_settings_entry_t *s = &group->settings[l];
        group->values[l]                  = s->def;
        if (count >= BK_USER_SETTINGS_MAX) {
            uprintf("user settings: %s not saved, more than %u settings\n", s->name, BK_USER_SETTINGS_MAX);
            continue;
        }
        // Only the master reads and saves settings.
        if (!is_keyboard_master()) {
            continue;
        }
        uint16_t hash = name_hash(s->name);
        record_t r;
        eeconfig_read_bk_user_settings_datablock(&r, record_offset(count), sizeof(r));
        if (r.hash == hash) {
            group->values[l] = clamp(s, r.value);
        } else {
            r = (record_t){hash, s->def};
            eeconfig_update_bk_user_settings_datablock(&r, record_offset(count), sizeof(r));
        }
    }
}

bool bk_user_settings_save(bk_user_settings_group_t *group, uint8_t index, uint32_t value) {
    if (index >= group->count || !valid(&group->settings[index], value)) {
        return false;
    }
    store(group, index, value);
    return true;
}

// Global index to its group, and the index within that group.
static bk_user_settings_group_t *find(uint8_t i, uint8_t *local) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (i < g->count) {
            *local = i;
            return g;
        }
        i -= g->count;
    }
    return NULL;
}

// NUL-padded, cut to size - 1 chars.
static void copy_name(uint8_t *out, const char *name, uint8_t size) {
    strncpy((char *)out, name, size - 1);
    out[size - 1] = 0;
}

// data is the 30 bytes after [ARGOS_CMD_PREFIX, argos_id_user].
bool bk_user_settings_dispatch_command(uint8_t *data) {
    const uint8_t               i = data[1]; // index, echoed back untouched
    uint8_t                     local;
    bk_user_settings_group_t         *g = i < BK_USER_SETTINGS_MAX ? find(i, &local) : NULL;
    const bk_user_settings_entry_t *s = g ? &g->settings[local] : NULL;

    uint32_t words[4] = {0}; // reply words, written big-endian after the switch
    uint8_t  n        = 1;
    uint8_t *out      = &data[2];

    switch (data[0]) {
        case argos_id_user_get_count: // no index: the count replaces it
            data[1] = MIN(count, BK_USER_SETTINGS_MAX);
            return true;
        case argos_id_user_get_info: // type, is_signed, min, max, def, step
            data[2] = s ? s->type : 0;
            data[3] = s ? s->is_signed : 0;
            if (s) {
                words[0] = s->min;
                words[1] = s->max;
                words[2] = s->def;
                words[3] = s->step;
            }
            n   = 4;
            out = &data[4];
            break;
        case argos_id_user_get_name: // name, up to 27 chars
            copy_name(&data[2], s ? s->name : "", 28);
            return true;
        case argos_id_user_get_group_name: // name of the module owning this setting, up to 27 chars
            copy_name(&data[2], g && g->name ? g->name : "", 28);
            return true;
        case argos_id_user_get_option_name: { // data[2] = option, echoed; name, up to 26 chars
            bool valid = s && s->type == BK_USER_SETTINGS_ENUM && s->options && data[2] <= s->max;
            copy_name(&data[3], valid ? s->options[data[2]] : "", 27);
            return true;
        }
        case argos_id_user_set_value:
        case argos_id_user_get_value: { // value; set rejects out of range, off step, or refused by on_set
            if (s && data[0] == argos_id_user_set_value) {
                uint32_t v = (uint32_t)data[2] << 24 | (uint32_t)data[3] << 16 | data[4] << 8 | data[5];
                if (valid(s, v) && (!g->on_set || g->on_set(local, &v))) {
                    store(g, local, v);
                }
            }
            words[0] = s ? g->values[local] : 0;
            break;
        }
        default:
            return false;
    }

    for (uint8_t b = 0; b < n * 4; b++) {
        out[b] = words[b / 4] >> (24 - 8 * (b % 4));
    }
    return true;
}

// QMK hooks, forwarded to each group's hooks in registration order. Each chains like QMK's
// module chain: bool hooks stop at the first false, state and report pass through each hook.

bool pre_process_record_bk_user_settings(uint16_t keycode, keyrecord_t *record) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->pre_process_record && !g->hooks->pre_process_record(keycode, record)) {
            return false;
        }
    }
    return true;
}

bool process_record_bk_user_settings(uint16_t keycode, keyrecord_t *record) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->process_record && !g->hooks->process_record(keycode, record)) {
            return false;
        }
    }
    return true;
}

void post_process_record_bk_user_settings(uint16_t keycode, keyrecord_t *record) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->post_process_record) {
            g->hooks->post_process_record(keycode, record);
        }
    }
}

void housekeeping_task_bk_user_settings(void) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->housekeeping_task) {
            g->hooks->housekeeping_task();
        }
    }
}

void suspend_power_down_bk_user_settings(void) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->suspend_power_down) {
            g->hooks->suspend_power_down();
        }
    }
}

void suspend_wakeup_init_bk_user_settings(void) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->suspend_wakeup_init) {
            g->hooks->suspend_wakeup_init();
        }
    }
}

bool shutdown_bk_user_settings(bool jump_to_bootloader) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->shutdown && !g->hooks->shutdown(jump_to_bootloader)) {
            return false;
        }
    }
    return true;
}

#ifdef OS_DETECTION_ENABLE
bool process_detected_host_os_bk_user_settings(os_variant_t os) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->process_detected_host_os && !g->hooks->process_detected_host_os(os)) {
            return false;
        }
    }
    return true;
}
#endif

layer_state_t default_layer_state_set_bk_user_settings(layer_state_t state) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->default_layer_state_set) {
            state = g->hooks->default_layer_state_set(state);
        }
    }
    return state;
}

layer_state_t layer_state_set_bk_user_settings(layer_state_t state) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->layer_state_set) {
            state = g->hooks->layer_state_set(state);
        }
    }
    return state;
}

#ifdef LED_MATRIX_ENABLE
bool led_matrix_indicators_bk_user_settings(void) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->led_matrix_indicators && !g->hooks->led_matrix_indicators()) {
            return false;
        }
    }
    return true;
}

bool led_matrix_indicators_advanced_bk_user_settings(uint8_t led_min, uint8_t led_max) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->led_matrix_indicators_advanced && !g->hooks->led_matrix_indicators_advanced(led_min, led_max)) {
            return false;
        }
    }
    return true;
}
#endif

#ifdef RGB_MATRIX_ENABLE
bool rgb_matrix_indicators_bk_user_settings(void) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->rgb_matrix_indicators && !g->hooks->rgb_matrix_indicators()) {
            return false;
        }
    }
    return true;
}

bool rgb_matrix_indicators_advanced_bk_user_settings(uint8_t led_min, uint8_t led_max) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->rgb_matrix_indicators_advanced && !g->hooks->rgb_matrix_indicators_advanced(led_min, led_max)) {
            return false;
        }
    }
    return true;
}
#endif

#ifdef POINTING_DEVICE_ENABLE
report_mouse_t pointing_device_task_bk_user_settings(report_mouse_t mouse_report) {
    for (bk_user_settings_group_t *g = groups; g; g = g->next) {
        if (g->hooks && g->hooks->pointing_device_task) {
            mouse_report = g->hooks->pointing_device_task(mouse_report);
        }
    }
    return mouse_report;
}
#endif
