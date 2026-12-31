// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"

/* A sat-nav arrow that eases to a new heading every second or so, inside a
 * faint pulsing halo. Four samples a cell. */
void bklm_layer_anim_navarrow(RGB *pixels, RGB c, uint32_t t, uint32_t dt) {
    static int32_t  heading = 64 << 8, target = 64 << 8; /* 1/256 turn, Q8; starts pointing up */
    static uint32_t next_turn;
    if ((int32_t)(t - next_turn) >= 0) {
        static const int8_t turns[6] = {-64, -32, 32, 64, 96, -96};
        target += turns[bklm_rand() % 6] << 8;
        next_turn = t + 900 + bklm_rand() % 700;
    }
    heading += (target - heading) * (int32_t)dt / 220; /* ease in */
    const uint8_t a  = (uint8_t)(heading >> 8);
    const int32_t hx = bklm_cos8(a), hy = bklm_sin8(a);

    /* Halo: a thin ring breathing between 4.9 and 5.7 cells. */
    const int32_t halo = 1350 + (int32_t)(bklm_sin8((uint8_t)(t / 8)) * 110 / 127);
    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const int32_t dx0 = x * 256 + 128 - BKLM_COLS * 128, dy0 = y * 256 + 128 - BKLM_ROWS * 128;
            const int32_t r   = (int32_t)bklm_isqrt((uint32_t)(dx0 * dx0 + dy0 * dy0)) - halo;
            if (r > -160 && r < 160) *bklm_px(pixels, x, y) = bklm_scale(c, (uint32_t)(70 * (160 - (r < 0 ? -r : r)) / 160));

            uint8_t hits = 0;
            for (uint8_t q = 0; q < 4; q++) {
                const int32_t dx = x * 256 + 64 + (q & 1) * 128 - BKLM_COLS * 128;
                const int32_t dy = y * 256 + 64 + (q >> 1) * 128 - BKLM_ROWS * 128;
                const int32_t f  = (dx * hx + dy * hy) / 127, sd = (-dx * hy + dy * hx) / 127;
                const int32_t as = sd < 0 ? -sd : sd;
                /* Tip 4.5 cells ahead, back corners 3.25 cells behind and out,
                 * and a notch 1.75 cells deep in the back. */
                const bool in = f <= 1152 && as * (1152 + 832) <= (1152 - f) * 832 && f >= -832 + 448 - 448 * as / 832;
                hits += in;
            }
            if (hits) *bklm_px(pixels, x, y) = bklm_scale(c, 64 * hits - 1);
        }
    }
}
