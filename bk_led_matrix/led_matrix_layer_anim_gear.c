// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"

/* A six-toothed gear with a hub hole, turning a sixth of a turn a second;
 * four samples a cell for smooth teeth. */
void bklm_layer_anim_gear(RGB *pixels, RGB c, uint32_t t, uint32_t dt) {
    const uint8_t rot = (uint8_t)(t * 43 / 1000);
    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            uint8_t hits = 0;
            for (uint8_t q = 0; q < 4; q++) {
                const int32_t dx = x * 256 + 64 + (q & 1) * 128 - BKLM_COLS * 128;
                const int32_t dy = y * 256 + 64 + (q >> 1) * 128 - BKLM_ROWS * 128;
                const int32_t r  = (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy)); /* Q8 cells */
                const uint8_t a  = (uint8_t)(bklm_atan2_8(dy, dx) - rot);
                const bool    tooth = ((uint8_t)(a * 6) & 255) < 128;
                const int32_t outer = tooth ? 1450 : 1000; /* 5.7 / 3.9 cells */
                hits += r <= outer && r >= 400;             /* hub hole 1.6 cells */
            }
            if (hits) *bklm_px(pixels, x, y) = bklm_scale(c, 64 * hits - 1);
        }
    }
}
