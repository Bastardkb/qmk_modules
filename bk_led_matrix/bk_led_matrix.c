/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
*  Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
*  Copyright 2026 Henrik Pejer <mrpejer@gmail.com>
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

#include QMK_KEYBOARD_H

#include "led_matrix.h"
#include "led_matrix_typing.h"
#include "led_matrix_layers.h"
#include "led_matrix_mods.h"
#include "led_matrix_pointer.h"
#include "led_matrix_motion.h"
#include "led_matrix_config.h"
#include "led_matrix_layer_anims.h"
#include "led_matrix_pointer_anims.h"
#include "transactions.h"
#include "introspection.h"

#ifdef COMMUNITY_MODULE_BK_SPLIT_FLASH_ENABLE
#    include "bk_split_flash.h"
#endif

#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
#    include "bk_pointing_modes.h"
#endif

#ifdef COMMUNITY_MODULE_BK_RADIMENU_ENABLE
#    include "bk_radimenu.h"
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 3); // 1.1.3 for module datablocks

static uint32_t bklm_last_input_ms;

/* Bumped on every key event and trackball move on the USB half and sent to the
 * panel half, whose own key processing never runs when it isn't the USB half. */
static uint8_t bklm_activity;

/* Any key event resets the idle clock used by housekeeping_task_bk_led_matrix. */
void process_records_bk_led_matrix_note_last_input(uint16_t keycode, keyrecord_t *record) {
    // unused(keycode);
    // unused(record);
    bklm_last_input_ms = timer_read32();
    bklm_activity++;
}

bool process_record_bk_led_matrix(uint16_t keycode, keyrecord_t *record) {
    process_records_bk_led_matrix_note_last_input(keycode, record);
    const bool backwards = get_mods() & MOD_MASK_SHIFT;
    if (keycode == LED_MATRIX_ANIMATION_NEXT) {
        if (record->event.pressed) {
            bklm_motion_style_set(bklm_motion_cycle_next(bklm_motion_style, backwards), true);
        }
        return false;
    }
    if (keycode == LED_MATRIX_TYPING_NEXT) {
        if (record->event.pressed) {
            bklm_typing_style_set((bklm_typing_style + (backwards ? BKLM_TYPING_STYLE_COUNT - 1 : 1)) % BKLM_TYPING_STYLE_COUNT, true);
        }
        return false;
    }
    if (record->event.pressed) {
        bklm_typing_capture(keycode, record);
    }
    return true;
}

/* bk_pointing_device keeps its mode on the USB half only, so that half sends it
 * to the panel half, along with activity, trackball motion, the animation and
 * the timeouts (bklm_sync_t, in led_matrix.h). */
static uint8_t bklm_synced_pointer_mode;

static int32_t bklm_motion_x, bklm_motion_y; /* USB half: not yet delivered */

static void bklm_feed(int16_t dx, int16_t dy) {
    bklm_motion_feed(dx, dy);
    bklm_pointer_anim_feed(dx, dy);
}

/* Only the USB half sees pointer reports. Feed the animation directly when that is
 * also the panel half, otherwise batch the motion for the sync. */
report_mouse_t pointing_device_task_bk_led_matrix(report_mouse_t mouse_report) {
    int16_t dx = mouse_report.x, dy = mouse_report.y;
    if (dx == 0 && dy == 0) { /* drag-scroll: the motion arrives as scroll steps */
        dx = (int16_t)(mouse_report.h * BKLM_SCROLL_STEP);
        dy = (int16_t)(mouse_report.v * BKLM_SCROLL_STEP);
    }
    if (dx != 0 || dy != 0) {
        bklm_last_input_ms = timer_read32();
        bklm_activity++;
        if (is_keyboard_left() == (LED_MATRIX_MODULE_ON_LEFT != 0)) {
            bklm_feed(dx, dy);
        } else {
            bklm_motion_x += dx;
            bklm_motion_y += dy;
        }
    }
    return mouse_report;
}

uint8_t bklm_pointer_mode(void) {
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
    if (is_keyboard_master()) {
        return bkpd_mode_get_active_id();
    }
#endif
    return bklm_synced_pointer_mode;
}

static void bklm_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    static uint8_t last_activity;
    static uint8_t last_save_seq;
    static bool    first = true;
    if (in_len == sizeof(bklm_sync_t)) {
        const bklm_sync_t *msg   = (const bklm_sync_t *)in_data;
        bklm_synced_pointer_mode = msg->mode;
        // Adopt the USB half's animation; preview it unless this is just the
        // first message after power-on.
        if (msg->style != bklm_motion_style) {
            bklm_motion_style_set(msg->style, !first);
        }
        if (msg->typing_style != bklm_typing_style) {
            bklm_typing_style_set(msg->typing_style, !first);
        }
        for (uint8_t i = 0; i < MIN(msg->n_presses, ARRAY_SIZE(msg->presses)); i++) {
            bklm_typing_press(msg->presses[i]);
        }
        // Follow the settings at once; save them only when the USB half saved,
        // not because this half just powered on next to different values.
        bklm_config_adopt(msg->off_s, msg->dim_s, msg->idle_cfg, msg->brightness_cfg);
        if (!first && msg->save_seq != last_save_seq) {
            bklm_config_save();
        }
        last_save_seq = msg->save_seq;
        first         = false;
        if (msg->activity != last_activity) {
            last_activity      = msg->activity;
            bklm_last_input_ms = timer_read32();
        }
        bklm_feed(msg->dx, msg->dy);
    }
}

static void bklm_sync_task(void) {
    static bool        failed = true; // nothing delivered yet, so sent is never compared
    static bklm_sync_t sent;
    static uint32_t    last_sent;
    const uint32_t     elapsed = timer_elapsed32(last_sent);
    bklm_sync_t        msg     = {
#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
        .mode = bkpd_mode_get_active_id(),
#endif
        .activity     = bklm_activity,
        .style        = bklm_motion_style,
        .typing_style = bklm_typing_style,
        .off_s        = bklm_off_s,
        .dim_s        = bklm_dim_s,
        .save_seq     = bklm_save_seq,
        .idle_cfg     = bklm_idle_cfg,
        .brightness_cfg = bklm_brightness_cfg,
        .dx           = (int16_t)BKLM_CONSTRAIN(bklm_motion_x, INT16_MIN, INT16_MAX),
        .dy           = (int16_t)BKLM_CONSTRAIN(bklm_motion_y, INT16_MIN, INT16_MAX),
    };
    // Presses wait here until delivered, so a failed send loses none. They
    // can't count on the memcmp: two identical batches would compare equal.
    static bklm_press_t outbox[ARRAY_SIZE(msg.presses)];
    static uint8_t      n_out;
    if (n_out == 0) {
        n_out = bklm_typing_take(outbox, ARRAY_SIZE(outbox));
    }
    msg.n_presses = n_out;
    memcpy(msg.presses, outbox, sizeof(outbox));

    const bool changed = memcmp(&msg, &sent, offsetof(bklm_sync_t, dx)) != 0 || n_out;
    const bool moving  = bklm_motion_x != 0 || bklm_motion_y != 0;

    // Changes go out at once, motion in batches, a refresh every SYNC_MS;
    // failed sends retry every 100 ms, not every loop.
    const bool due = failed ? elapsed >= 100
                            : (changed && !moving) || (moving && elapsed >= LED_MATRIX_MODULE_MOTION_SYNC_MS) || elapsed >= LED_MATRIX_MODULE_SYNC_MS;
    if (!due) {
        return;
    }
    failed    = !transaction_rpc_send(RPC_ID_LED_MATRIX_SYNC, sizeof(msg), &msg);
    last_sent = timer_read32();
    if (!failed) {
        sent  = msg;
        n_out = 0;
        bklm_motion_x -= msg.dx;
        bklm_motion_y -= msg.dy;
    }
}

static bool bklm_on_panel_half(void) {
    return is_keyboard_left() == (LED_MATRIX_MODULE_ON_LEFT != 0);
}

/* Reset the strip so the first painted frame starts from a known-off pin. */
void keyboard_post_init_bk_led_matrix(void) {
    bklm_last_input_ms = timer_read32();
    bklm_motion_style_load();
    bklm_typing_style_load();
    bklm_config_load();
    transaction_register_rpc(RPC_ID_LED_MATRIX_SYNC, bklm_sync_handler);
    if (bklm_on_panel_half()) {
        bklm_init();
    }
}

/* The sender holds interrupts for ~6 ms, so frames are paced.
 * Clear first: any cell no indicator claims must stay dark.
 *
 * The indicators are mutually exclusive, most urgent first: each returns false
 * when it has nothing to say and the next one gets the frame. A pointer mode,
 * a held modifier and the layer stack each fill the panel on their own, so
 * layering them would only cut holes in one another. The typing animation (the
 * cell colony by default) is last because it is the resting state, not an indicator.
 *
 * The trackball animation goes behind the layer animation or stack, so a held
 * layer keeps showing while the ball moves, and takes the typing animation's
 * place. The exception is the auto-mouse layer, which rolling the ball
 * switches on. Once the ball has stopped, the last input wins the resting
 * slot: typing after the ball stopped puts the typing style in front of the
 * idle trackball animation until the ball moves again. A newly
 * picked style previews over all of these, and an open radial menu goes over
 * everything, previews included. */

static bool strip_powered = true;

static bool bklm_rolling_on_mouse_layer(void) {
#ifdef AUTO_MOUSE_DEFAULT_LAYER
    return bklm_motion_moving() && get_highest_layer(layer_state) == AUTO_MOUSE_DEFAULT_LAYER;
#else
    return false;
#endif
}

void housekeeping_task_bk_led_matrix(void) {
    static uint32_t last_update = 0;
    static RGB      frame[LED_MATRIX_MODULE_LED_COUNT];

    // The USB half feeds the panel half; only the panel half draws.
    if (is_keyboard_master() && !bklm_on_panel_half()) {
        bklm_sync_task();
    }
    if (!bklm_on_panel_half()) {
        return;
    }

#ifdef COMMUNITY_MODULE_BK_SPLIT_FLASH_ENABLE
    if (bk_split_flash_receiving()) {
        return;
    }
#endif

    bool menu_open = false;
#ifdef COMMUNITY_MODULE_BK_RADIMENU_ENABLE
    // bk_radimenu swallows the menu key and the ball's motion, so the open menu
    // itself has to count as activity.
    menu_open = bk_radimenu_led().state != RADIAL_LED_OFF;
    if (menu_open) {
        bklm_last_input_ms = timer_read32();
    }
#endif

    const uint32_t idle_ms = timer_elapsed32(bklm_last_input_ms);

    if (idle_ms >= bklm_off_ms()) {
        // Paced like any frame: a short off timeout can land right after one.
        if (strip_powered && timer_elapsed32(last_update) >= LED_MATRIX_MODULE_MOTION_REFRESH_MS) {
            last_update = timer_read32();
            memset(frame, 0, sizeof(frame));
            bklm_set_idle_brightness_divisor(1);
            bklm_show(frame);
            strip_powered = false;
        }
        return;
    }

    strip_powered = true;
    bklm_set_idle_brightness_divisor(idle_ms >= bklm_dim_ms() ? 2 : 1);

    // Typing styles other than the duck animate at the motion rate.
    const bool fast = menu_open || bklm_motion_active() || bklm_typing_style != BKLM_TYPING_DUCK || bklm_pointer_anim_active(bklm_pointer_mode());
    if (timer_elapsed32(last_update) < (fast ? LED_MATRIX_MODULE_MOTION_REFRESH_MS : LED_MATRIX_MODULE_REFRESH_MS)) {
        return;
    }
    last_update = timer_read32();

    memset(frame, 0, sizeof(frame));
    if (menu_open) {
        bklm_draw_radial(frame);
    } else if (bklm_motion_previewing()) {
        bklm_draw_motion(frame);
    } else if (bklm_typing_previewing()) {
        bklm_draw_typing(frame);
    } else if (!bklm_pointer_paint(frame) && !bklm_draw_active_modifier_names(frame)) {
        if (bklm_rolling_on_mouse_layer()) {
            bklm_draw_motion(frame);
        } else if (!bklm_draw_layer_anim(frame) && !bklm_draw_layer_stack(frame)) {
            const bool typing_first = !bklm_motion_moving() && bklm_typing_after_motion();
            if (typing_first || (!bklm_draw_motion(frame) && !bklm_motion_moving())) {
                bklm_draw_typing(frame);
            }
        }
    }
    bklm_show(frame);
}

void suspend_power_down_bk_led_matrix(void) {
    static RGB      frame[LED_MATRIX_MODULE_LED_COUNT];
    if (!bklm_on_panel_half() || !strip_powered) {
        return;
    }
    memset(frame, 0, sizeof(frame));
    bklm_set_idle_brightness_divisor(1);
    bklm_show(frame);
    strip_powered = false;
}
