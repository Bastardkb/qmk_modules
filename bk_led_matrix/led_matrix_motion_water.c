// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_motion.h"
#include "led_matrix_layers.h"

/*
 * Water level: rolling left or right tilts the surface that way. Each column
 * is a spring pulled towards the tilted level and coupled to its neighbours,
 * so the water sloshes after the ball stops and settles flat. Both forces sum
 * to 0 over the columns, so the volume stays the same.
 */

#define BKLM_WATER_ONE 65536                                 /* one row, Q16 */
#define BKLM_WATER_BASE (BKLM_ROWS * BKLM_WATER_ONE * 2 / 5) /* rest level: 0.4 of the panel */

bool bklm_motion_water(RGB *pixels, const bklm_motion_t *m) {
    /* Q16 rows above BASE and Q16 rows/s: the extra fraction bits keep a slow
     * slosh moving until it settles. Zero is flat at rest, so no init. */
    static int32_t  h[BKLM_COLS], v[BKLM_COLS];
    static uint32_t acc; /* 1/3 ms, so a step is exactly 1/120 s */

    const int32_t tilt = m->idle || m->speed < LED_MATRIX_MODULE_MOTION_MIN_SPEED ? 0 : (int32_t)m->dir_x * m->norm;
    /* The target rises 0.9 rows per column at full tilt (127 * 255): 0.45 rows
     * (29491 in Q16) per half column, measured from the middle (x = 5.5). */
    const int32_t k = tilt * 29491 / 32385;

    for (uint8_t n = bklm_steps(&acc, m->dt * 3, 25); n; n--) {
        /* a = PULL 6 * (target - h) + COUPLE 60 * (left + right - 2h) - DAMP 1.2 * v,
         * times the 1/120 s step (hence /20, /2, /100); walls reflect.
         * Accelerations first, then apply. */
        int32_t dv[BKLM_COLS];
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const int32_t left  = h[x ? x - 1 : 0];
            const int32_t right = h[x < BKLM_COLS - 1 ? x + 1 : x];
            dv[x]               = (k * (2 * x - (BKLM_COLS - 1)) - h[x]) / 20 + (left + right - 2 * h[x]) / 2 - v[x] / 100;
        }
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            v[x] += dv[x];
            h[x] += v[x] / 120;
        }
    }

    bool moving = tilt != 0;
    for (uint8_t x = 0; x < BKLM_COLS; x++) {
        moving |= v[x] > BKLM_WATER_ONE / 5 || v[x] < -BKLM_WATER_ONE / 5;
    }
    if (moving) bklm_motion_linger(1500);

    const RGB color = bklm_get_active_layer_color();
    for (uint8_t x = 0; x < BKLM_COLS; x++) {
        /* Fast surface cells turn white like foam: fully at 3.3 rows/s. */
        const uint8_t foam = bklm_sat8((uint32_t)(v[x] < 0 ? -v[x] : v[x]) / 857);
        const RGB     top  = bklm_towards_white(color, foam);
        const int32_t level = BKLM_WATER_BASE + h[x];
        for (uint8_t y = 0; y < BKLM_ROWS; y++) {
            const int32_t above = level - (int32_t)y * BKLM_WATER_ONE; /* water from this cell's bottom up */
            if (above <= 0) break;
            const uint32_t fill = (uint32_t)MIN(above, BKLM_WATER_ONE) * 255 / BKLM_WATER_ONE * m->fade / 255;
            if (above < BKLM_WATER_ONE) {
                *bklm_px(pixels, x, y) = bklm_scale(top, fill);
            } else {
                /* Darker with depth: 0.8 - 0.08 per row below the surface, at least 0.25. */
                const int32_t depth = above - BKLM_WATER_ONE;
                *bklm_px(pixels, x, y) = bklm_scale(color, fill * (uint32_t)MAX(64, 204 - depth * 204 / (10 * BKLM_WATER_ONE)) / 255);
            }
        }
    }
    return true;
}
