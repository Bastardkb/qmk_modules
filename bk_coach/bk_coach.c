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

#include <string.h>
#include "bk_coach.h"
#include "dynamic_keymap.h"
#include "argos.h"
#include "argos_combo.h"
#include "raw_hid.h"
#include "usb_descriptor.h"
#include "usb_main.h"
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
#    include "bk_pointing_modes.h"
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 3); // 1.1.3 for module datablocks

// Usage of one layer or pointer mode.
typedef struct {
    uint32_t seconds;  // active time
    uint16_t ms;       // active time, sub-second part (0-999)
    uint32_t triggers; // times it became active
} coach_usage_t;

// Recorded and saved to the module datablock on the USB half.
static struct {
    uint32_t      key_presses[MATRIX_ROWS][MATRIX_COLS]; // physical presses, both halves
    coach_usage_t layers[DYNAMIC_KEYMAP_LAYER_COUNT];
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
    coach_usage_t pointer_modes[MODE_LAST];
#endif
    uint16_t combo_triggers[ARGOS_COMBO_ENTRIES];
    uint16_t macro_triggers[DYNAMIC_KEYMAP_MACRO_COUNT];
    struct {
        uint32_t seconds;
        uint32_t count;
    } breaks;
} coach;

_Static_assert(sizeof(coach) <= EECONFIG_MODULE_BK_COACH_DATA_SIZE, "coach stats overflow their datablock");

static bool     coach_has_input;  // false until the first input, and again after suspend
static uint32_t coach_last_input; // time of the last key press or pointer motion
static uint32_t coach_last_save;
static bool     coach_idle_saved; // saved since the last input
static uint32_t coach_last_tick;
static uint8_t  coach_layer;      // highest layer on the previous tick
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
static uint8_t coach_pointer_mode; // pointer mode on the previous tick
#endif

// PiP: the host's Visualize window gets layer, mod and pointer mode changes
// pushed while it is open.
typedef struct {
    uint8_t sent;
    bool    pending; // first push after enabling goes out even if nothing changed
} pip_push_t;

static bool       pip_enabled;
static pip_push_t pip_layer;
static pip_push_t pip_mods;
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
static pip_push_t pip_pointer_mode;
#endif

// Records the gap since the last input as a break, if it is long enough to be
// one and short enough not to be the user going away.
static void bk_coach_end_break(void) {
    uint32_t gap = timer_elapsed32(coach_last_input);
    if (coach_has_input && gap >= COACH_BREAK_MIN_MS && gap < COACH_BREAK_MAX_MS) {
        coach.breaks.seconds += gap / 1000;
        coach.breaks.count++;
        uprintf("coach: break %lu s\n", gap / 1000);
    }
}

static void bk_coach_note_input(void) {
    bk_coach_end_break();
    coach_has_input  = true;
    coach_idle_saved = false;
    coach_last_input = timer_read32();
}

// QMK skips the write when nothing changed since the last save.
static void bk_coach_save(void) {
    uint32_t start = timer_read32();
    (void)start; // only uprintf reads it, and it compiles out without CONSOLE_ENABLE
    eeconfig_update_bk_coach_datablock(&coach, 0, sizeof(coach));
    coach_last_save = timer_read32();
    uprintf("coach: saved in %lu ms\n", TIMER_DIFF_32(coach_last_save, start));
}

void keyboard_post_init_bk_coach(void) {
    // An erased EEPROM reads as zeros, the right starting state.
    if (is_keyboard_master()) {
        eeconfig_read_bk_coach_datablock(&coach, 0, sizeof(coach));
    }
}

// ---------------------------------------------------------------------------
// Records
// ---------------------------------------------------------------------------

// Runs before combos and tap-hold resolution, so every physical press is counted
// exactly once, including keys that end up consumed by a combo.
bool pre_process_record_bk_coach(uint16_t keycode, keyrecord_t *record) {
    const keypos_t key = record->event.key;
    // The bounds check skips Argos' magic tap dance/combo position (240, 240).
    if (record->event.type == KEY_EVENT && record->event.pressed && key.row < MATRIX_ROWS && key.col < MATRIX_COLS) {
        coach.key_presses[key.row][key.col]++;
        bk_coach_note_input();
        uprintf("coach: key r%u c%u\n", key.row, key.col);
    }
    return true;
}

bool process_record_bk_coach(uint16_t keycode, keyrecord_t *record) {
    if (!record->event.pressed) {
        return true;
    }
    if (record->event.type == COMBO_EVENT) {
        // Argos combos always carry a keycode, so QMK never tells us the combo
        // index. QMK marks the combo active before processing its press and
        // clears it after the release, so the one that fired is the active one
        // with this keycode (the first, if two such combos are held at once).
        for (uint8_t i = 0; i < ARGOS_COMBO_ENTRIES; i++) {
            combo_t combo = argos_combo_get(i);
            if (combo.active && combo.keycode == keycode) {
                coach.combo_triggers[i]++;
                uprintf("coach: combo %u\n", i);
                break;
            }
        }
    }
    if (keycode >= QK_MACRO && keycode < QK_MACRO + DYNAMIC_KEYMAP_MACRO_COUNT) {
        coach.macro_triggers[keycode - QK_MACRO]++;
        uprintf("coach: macro %u\n", keycode - QK_MACRO);
    }
    return true;
}

#ifdef POINTING_DEVICE_ENABLE
report_mouse_t pointing_device_task_bk_coach(report_mouse_t mouse_report) {
    if (mouse_report.x || mouse_report.y || mouse_report.h || mouse_report.v) {
        bk_coach_note_input();
    }
    return mouse_report;
}
#endif

// ---------------------------------------------------------------------------
// Timers
// ---------------------------------------------------------------------------

// Adds active_ms to the previous layer/mode, then counts an entry into the new
// one. Index 0 (base layer, normal pointer mode) is never timed or counted.
static void bk_coach_track(const char *name, coach_usage_t *usage, uint8_t count, uint8_t *last, uint8_t now, uint32_t active_ms) {
    if (*last > 0 && *last < count) {
        uint32_t ms = usage[*last].ms + active_ms;
        if (ms >= 1000) { // keeps the usual 1-2 ms tick free of divisions
            usage[*last].seconds += ms / 1000;
            ms %= 1000;
        }
        usage[*last].ms = ms;
    }
    if (now != *last) {
        if (now > 0 && now < count) {
            usage[now].triggers++;
        }
        uprintf("coach: %s %u -> %u\n", name, *last, now);
        *last = now;
    }
}

// Runs from housekeeping, after every layer hook has returned, so it sends the
// final state and collapses bursts. A skipped push is retried on the next tick.
static void bk_coach_push(uint8_t sub, uint8_t now, pip_push_t *push) {
    if (!pip_enabled || (!push->pending && now == push->sent)) {
        return;
    }
    // Skip while the host hasn't collected the previous report: raw_hid_send
    // would otherwise block the main loop for up to 100 ms once the queue fills.
    if (usbGetTransmitStatusI(&USB_DRIVER, RAW_IN_EPNUM)) {
        return;
    }
    // Only layer, modifier and pointer mode state ever leave the keyboard, never other keys:
    // no keylogging over raw HID.
    uint8_t report[RAW_EPSIZE] = {ARGOS_CMD_PREFIX, argos_id_coach, sub, now};
    raw_hid_send(report, sizeof(report));
    push->sent    = now;
    push->pending = false;
}

void housekeeping_task_bk_coach(void) {
    // Layer state and pointer mode only exist on the USB half.
    if (!is_keyboard_master()) {
        return;
    }
    uint32_t elapsed = timer_elapsed32(coach_last_tick);
    coach_last_tick += elapsed;

    // Time only counts while the user is active.
    uint32_t active_ms = coach_has_input && timer_elapsed32(coach_last_input) < COACH_IDLE_TIMEOUT_MS ? elapsed : 0;

    bk_coach_track("layer", coach.layers, DYNAMIC_KEYMAP_LAYER_COUNT, &coach_layer, get_highest_layer(layer_state | default_layer_state), active_ms);
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
    bk_coach_track("pointer mode", coach.pointer_modes, MODE_LAST, &coach_pointer_mode, bkpd_mode_get_active_id(), active_ms);
#endif

    // Save once per idle period, and during long sessions at a short pause.
    uint32_t quiet = timer_elapsed32(coach_last_input);
    if ((!coach_idle_saved && quiet >= COACH_SAVE_IDLE_MS) || (quiet >= COACH_SAVE_PAUSE_MS && timer_elapsed32(coach_last_save) >= COACH_SAVE_MAX_INTERVAL_MS)) {
        bk_coach_save();
        coach_idle_saved = quiet >= COACH_SAVE_IDLE_MS;
    }

    // If several change on one tick, the endpoint is busy after the first: the
    // others go on the following ticks.
    bk_coach_push(argos_id_coach_layer_changed, coach_layer, &pip_layer);
    bk_coach_push(argos_id_coach_mods_changed, get_mods(), &pip_mods);
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
    bk_coach_push(argos_id_coach_pointer_mode_changed, coach_pointer_mode, &pip_pointer_mode);
#endif
}

void suspend_power_down_bk_coach(void) {
    // The PC going to sleep ends the break. Called repeatedly while asleep:
    // clearing coach_has_input makes the break count once. Stop counting until
    // the next input after wake-up.
    bk_coach_end_break();
    coach_has_input = false;
    // Housekeeping doesn't run while asleep. Later calls find nothing to write.
    if (is_keyboard_master()) {
        bk_coach_save();
    }
}

void suspend_wakeup_init_bk_coach(void) {
    // Do not attribute the time spent asleep to the next tick.
    coach_last_tick = timer_read32();
}

void bk_coach_stop_pip(void) {
    pip_enabled = false;
}

// ---------------------------------------------------------------------------
// Argos command
// ---------------------------------------------------------------------------

bool bk_coach_dispatch_command(uint8_t *data) {
    const uint8_t i     = data[1];  // index, echoed back untouched
    uint64_t      value = 0;        // reply value, written big-endian after the index
    uint8_t       size  = 4;        // reply value size in bytes
    uint8_t      *out   = &data[2]; // where the reply value goes

    switch (data[0]) {
        case argos_id_coach_get_key_presses: // data[1] = row, data[2] = col
            if (data[1] < MATRIX_ROWS && data[2] < MATRIX_COLS) {
                value = coach.key_presses[data[1]][data[2]];
            }
            out = &data[3];
            break;
        case argos_id_coach_get_layer_time:
            if (i < DYNAMIC_KEYMAP_LAYER_COUNT) {
                value = coach.layers[i].seconds;
            }
            break;
        case argos_id_coach_get_layer_trigger:
            if (i < DYNAMIC_KEYMAP_LAYER_COUNT) {
                value = coach.layers[i].triggers;
            }
            break;
        case argos_id_coach_get_pointer_mode_time:
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
            if (i < MODE_LAST) {
                value = coach.pointer_modes[i].seconds;
            }
#endif
            break;
        case argos_id_coach_get_pointer_mode_trigger:
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
            if (i < MODE_LAST) {
                value = coach.pointer_modes[i].triggers;
            }
#endif
            break;
        case argos_id_coach_get_combo_trigger:
            if (i < ARGOS_COMBO_ENTRIES) {
                value = coach.combo_triggers[i];
            }
            size = 2;
            break;
        case argos_id_coach_get_macro_trigger:
            if (i < DYNAMIC_KEYMAP_MACRO_COUNT) {
                value = coach.macro_triggers[i];
            }
            size = 2;
            break;
        case argos_id_coach_get_breaks: // no index: two u32 right after the sub-command
            value = (uint64_t)(coach.breaks.seconds / 60) << 32 | coach.breaks.count;
            size  = 8;
            out   = &data[1];
            break;
        case argos_id_coach_set_pip_mode: // data[1] = enable, echoed back
            pip_enabled       = data[1];
            pip_layer.pending = pip_enabled;
            pip_mods.pending  = pip_enabled;
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
            pip_pointer_mode.pending = pip_enabled;
#endif
            uprintf("coach: pip %u\n", pip_enabled);
            return true;
        case argos_id_coach_reset:
            memset(&coach, 0, sizeof(coach));
            bk_coach_save(); // or a reboot would bring the stats back
            uprintf("coach: reset\n");
            return true;
        default:
            return false;
    }

    for (uint8_t b = 0; b < size; b++) {
        out[b] = value >> (8 * (size - 1 - b));
    }
    return true;
}
