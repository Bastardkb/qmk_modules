// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_pointer_anims.h"

#ifdef COMMUNITY_MODULE_BK_POINTING_DEVICE_ENABLE
#    include "bk_pointing_modes.h"

static int32_t bklm_pa_x, bklm_pa_y; /* motion since the last frame, report coords */

void bklm_pointer_anim_feed(int16_t dx, int16_t dy) {
    bklm_pa_x += dx;
    bklm_pa_y += dy;
}

bool bklm_pointer_anim_active(uint8_t mode) {
    return mode == MODE_DRAGSCROLL || mode == MODE_SNIPING;
}

bool bklm_pointer_anim_paint(RGB *pixels, uint8_t mode) {
    static uint32_t last;
    static uint8_t  last_mode;
    const uint32_t  dt    = MIN(timer_elapsed32(last), 200);
    const bool      fresh = mode != last_mode || timer_elapsed32(last) > 500;
    const int32_t   mx = fresh ? 0 : bklm_pa_x, my = fresh ? 0 : bklm_pa_y; /* drop motion from before the mode */
    bklm_pa_x = bklm_pa_y = 0;
    last      = timer_read32();
    last_mode = mode;

    switch (mode) {
        case MODE_DRAGSCROLL:
            bklm_pointer_anim_dragscroll(pixels, mx, my, dt, fresh);
            return true;
        case MODE_SNIPING:
            bklm_pointer_anim_scope(pixels, mx, my, dt, fresh);
            return true;
        default:
            return false;
    }
}
#else
void bklm_pointer_anim_feed(int16_t dx, int16_t dy) {}

bool bklm_pointer_anim_active(uint8_t mode) {
    return false;
}
#endif
