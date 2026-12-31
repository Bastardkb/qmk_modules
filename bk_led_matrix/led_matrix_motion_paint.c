// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_motion.h"

/*
 * Paint trail: the ball moves a brush, a pulsing white dot, which draws a
 * rainbow stroke; strokes fade out over about 3 seconds.
 */

#define BKLM_PAINT_COUNTS 200  /* counts per cell */
#define BKLM_PAINT_FADE_MS 3000 /* until a stroke is about gone */

/* Q8 cells from counts. */
static int32_t bklm_paint_q8(int32_t counts) {
    return counts * 256 / BKLM_PAINT_COUNTS;
}

bool bklm_motion_paint(RGB *pixels, const bklm_motion_t *m) {
    static RGB      canvas[BKLM_COLS * BKLM_ROWS]; /* the paint, kept between frames */
    static int32_t  x = BKLM_COLS / 2 * BKLM_PAINT_COUNTS, y = BKLM_ROWS / 2 * BKLM_PAINT_COUNTS; /* brush, in counts: no fraction lost */
    static uint16_t hue; /* Q8, so slow strokes still shift it */

    /* Counts are y down. Half a cell from the edges. */
    const int32_t nx = MIN(MAX(x + m->mx, BKLM_PAINT_COUNTS / 2), BKLM_COLS * BKLM_PAINT_COUNTS - BKLM_PAINT_COUNTS / 2);
    const int32_t ny = MIN(MAX(y - m->my, BKLM_PAINT_COUNTS / 2), BKLM_ROWS * BKLM_PAINT_COUNTS - BKLM_PAINT_COUNTS / 2);

    /* exp(-3 dt / FADE) as 1 - dt/1000 per frame: 5% left after FADE. Truncating
     * bklm_dim takes every channel down to 0. */
    bklm_dim(canvas, (uint8_t)(255 - m->dt * 255 * 3 / BKLM_PAINT_FADE_MS));
    if (nx != x || ny != y) {
        bklm_line(canvas, bklm_paint_q8(x), bklm_paint_q8(y), bklm_paint_q8(nx), bklm_paint_q8(ny), hsv_to_rgb((HSV){.h = (uint8_t)(hue >> 8), .s = 255, .v = 255}), 255);
        /* 0.03 turns per cell drawn: 0.03 * 256 * 256 / COUNTS per count. */
        hue += (uint16_t)(bklm_isqrt((uint32_t)((nx - x) * (nx - x) + (ny - y) * (ny - y))) * 983 / 100);
        bklm_motion_linger(BKLM_PAINT_FADE_MS);
    }
    x = nx;
    y = ny;

    memcpy(pixels, canvas, sizeof(canvas));
    bklm_dim(pixels, m->fade);
    /* The brush pulses 0.4 +- 0.3 at sin(8 rad/s): 83/256 angle units per ms.
     * Only bits 8..15 of the product count, so its overflow doesn't jump. */
    const uint32_t pulse = (uint32_t)(102 + 77 * bklm_sin8((uint8_t)(m->now * 83 >> 8)) / 127);
    bklm_splat(pixels, bklm_paint_q8(x), bklm_paint_q8(y), (RGB){.r = 255, .g = 255, .b = 255}, (uint8_t)(pulse * m->fade / 255), false);
    return true;
}
