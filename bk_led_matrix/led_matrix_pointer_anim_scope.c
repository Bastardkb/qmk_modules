// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_pointer_anims.h"
#include "led_matrix_draw.h"

/* Sniping: a scope tracking a target the ball moves. */

#define BKLM_SCOPE_Q8_PER_COUNT 5   /* target movement; sniping runs at a low DPI */
#define BKLM_SCOPE_RADIUS       900 /* Q8 cells, 3.5 */
#define BKLM_SCOPE_MARGIN       640 /* keeps the target, and most of the scope, on the panel */

void bklm_pointer_anim_scope(RGB *pixels, int32_t mx, int32_t my, uint32_t dt, bool fresh) {
    static int32_t tx, ty, sx, sy; /* Q8 cells from the top-left: target and scope centre */
    if (fresh) {
        tx = sx = BKLM_COLS * 128;
        ty = sy = BKLM_ROWS * 128;
    }
    tx = BKLM_CONSTRAIN(tx + mx * BKLM_SCOPE_Q8_PER_COUNT, BKLM_SCOPE_MARGIN, BKLM_COLS * 256 - BKLM_SCOPE_MARGIN);
    ty = BKLM_CONSTRAIN(ty + my * BKLM_SCOPE_Q8_PER_COUNT, BKLM_SCOPE_MARGIN, BKLM_ROWS * 256 - BKLM_SCOPE_MARGIN);
    sx += (tx - sx) * (int32_t)dt / 250;
    sy += (ty - sy) * (int32_t)dt / 250;

    /* Ring and crosshair, four samples a cell for a round ring. */
    for (int16_t row = 0; row < BKLM_ROWS; row++) {
        for (int16_t x = 0; x < BKLM_COLS; x++) {
            uint8_t ring = 0, cross = 0;
            for (uint8_t q = 0; q < 4; q++) {
                const int32_t dx = x * 256 + 64 + (q & 1) * 128 - sx;
                const int32_t dy = row * 256 + 64 + (q >> 1) * 128 - sy;
                const int32_t d  = (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy));
                ring += d > BKLM_SCOPE_RADIUS - 160 && d <= BKLM_SCOPE_RADIUS + 96;
                cross += d < BKLM_SCOPE_RADIUS - 160 && d > 240 && (abs(dx) < 128 || abs(dy) < 128);
            }
            if (ring) {
                bklm_put(pixels, x, row, (RGB){62 * ring / 4, 207 * ring / 4, 255 * ring / 4});
            } else if (cross) {
                bklm_put(pixels, x, row, (RGB){120 * cross / 4, 130 * cross / 4, 140 * cross / 4});
            }
        }
    }
    bklm_splat(pixels, tx, BKLM_ROWS * 256 - ty, (RGB){255, 40, 30}, 255, false);
}
