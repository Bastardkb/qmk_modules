// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_pointer_anims.h"
#include "led_matrix_draw.h"

/* Drag-scroll: a scroll wheel seen from above. */

#define BKLM_WHEEL_X0     4
#define BKLM_WHEEL_W      4
#define BKLM_WHEEL_R      1792 /* Q8 rows, the wheel's radius as seen from above */
#define BKLM_WHEEL_RIDGES 20   /* per turn */
#define BKLM_WHEEL_GAP    (65536 / BKLM_WHEEL_RIDGES) /* between ridges, Q8 angle */

/* The tread: ridges on a cylinder, so they bunch up towards both ends and are
 * lit brightest where the wheel faces up. One scroll step turns the wheel one
 * ridge, like a notch. Sideways steps light a chevron on that side. */
void bklm_pointer_anim_dragscroll(RGB *pixels, int32_t mx, int32_t my, uint32_t dt, bool fresh) {
    static int32_t  target, shown; /* Q8 angle the wheel has turned through */
    static int8_t   tilt;          /* last sideways step: -1 left, 1 right */
    static uint32_t tilt_ms;       /* time left to show it */
    if (fresh) {
        target = shown = 0;
        tilt_ms        = 0;
    }
    target += my * BKLM_WHEEL_GAP / BKLM_SCROLL_STEP;
    shown += (target - shown) * (int32_t)MIN(dt, 80) / 80;
    if (mx != 0) {
        tilt    = mx > 0 ? 1 : -1;
        tilt_ms = 400;
    }
    tilt_ms = tilt_ms > dt ? tilt_ms - dt : 0;

    for (int16_t row = 0; row < BKLM_ROWS; row++) {
        const int32_t dy = row * 256 + 128 - BKLM_ROWS * 128;
        if (dy <= -BKLM_WHEEL_R || dy >= BKLM_WHEEL_R) continue;
        const int32_t facing = (int32_t)bklm_isqrt((uint32_t)(BKLM_WHEEL_R * BKLM_WHEEL_R - dy * dy)); /* Q8, 0 at the ends */
        const int32_t angle  = (int32_t)(int8_t)bklm_atan2_8(dy, facing) * 256;
        int32_t       off    = (angle - shown) % BKLM_WHEEL_GAP;
        if (off < 0) off += BKLM_WHEEL_GAP;
        const int32_t near  = MIN(off, BKLM_WHEEL_GAP - off);
        const int32_t ridge = MAX(0, 255 - near * 255 / (BKLM_WHEEL_GAP / 3));    /* soft ridge edges */
        const int32_t light = 60 + 195 * facing / BKLM_WHEEL_R;
        const RGB     c     = {(uint8_t)((30 + 170 * ridge / 255) * light / 255), (uint8_t)((30 + 175 * ridge / 255) * light / 255),
                               (uint8_t)((40 + 180 * ridge / 255) * light / 255)};
        for (int16_t x = BKLM_WHEEL_X0; x < BKLM_WHEEL_X0 + BKLM_WHEEL_W; x++) bklm_put(pixels, x, row, c);
    }

    if (tilt_ms) {
        const uint8_t lv = (uint8_t)(255 * tilt_ms / 400);
        const RGB     c  = {(uint8_t)(62 * lv / 255), (uint8_t)(207 * lv / 255), (uint8_t)(255 * lv / 255)};
        const int16_t tip = tilt > 0 ? BKLM_COLS - 1 : 0, back = tilt > 0 ? BKLM_COLS - 2 : 1;
        for (int16_t k = 0; k < 2; k++) {
            bklm_put(pixels, tip, 7 + k, c);
            bklm_put(pixels, back, 6 + 3 * k, c);
            bklm_put(pixels, back, 7 + k, c);
        }
    }
}
