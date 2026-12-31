// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"

/* Four bars chasing random levels (mostly low, with spikes; bass louder), with
 * falling peak dots. */
void bklm_layer_anim_equalizer(RGB *pixels, RGB c, uint32_t now, uint32_t dt) {
    static int32_t  level[4], target[4], peak[4]; /* Q8 rows */
    static uint32_t retarget;
    retarget += dt;
    if (retarget >= 110) {
        retarget = 0;
        for (uint8_t b = 0; b < 4; b++) {
            const uint32_t r = bklm_rand() % 256;
            target[b]        = (int32_t)(r * r / 256 * (16 - b) / 256) * 256 + 256 * (2 + (bklm_rand() & 1)); /* r^2: spiky */
        }
    }
    for (uint8_t b = 0; b < 4; b++) {
        level[b] += (target[b] - level[b]) * (int32_t)dt / 120;
        level[b] = BKLM_CONSTRAIN(level[b], 0, BKLM_ROWS * 256);
        peak[b]  = MAX(peak[b] - (int32_t)dt * 6 * 256 / 1000, level[b]); /* peaks fall 6 rows/s */
        const int16_t h  = (int16_t)(level[b] >> 8);
        const int16_t pk = (int16_t)MIN(peak[b] >> 8, BKLM_ROWS - 1);
        for (int16_t y = 0; y < BKLM_ROWS; y++) {
            RGB bar = y < 8 ? (RGB){.r = 20, .g = 220, .b = 40} : (y < 12 ? (RGB){.r = 230, .g = 200, .b = 0} : (RGB){.r = 255, .g = 30, .b = 0});
            if (y < h || y == pk) {
                if (y == pk && y >= h) bar = bklm_scale(bar, 170);
                *bklm_px(pixels, (uint8_t)(b * 3), (uint8_t)y)     = bar;
                *bklm_px(pixels, (uint8_t)(b * 3 + 1), (uint8_t)y) = bar;
            }
        }
    }
}
