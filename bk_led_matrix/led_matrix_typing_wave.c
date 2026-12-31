// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"
#include "led_matrix_layers.h"

/* Wave: a sine line in the layer colour whose height and pace follow typing
 * speed; idle, it lies flat across the middle. */

void bklm_typing_wave(RGB *pixels, const bklm_typing_t *t) {
    static int32_t  amp;   /* Q16 cells, so the ease settles fully flat */
    static uint16_t phase; /* Q8 angle units: wraps once a turn */

    if (t->fresh) {
        amp   = 0;
        phase = 0;
    }
    /* Eases at 2/s toward 6.5 cells at full heat. */
    amp += ((int32_t)t->heat * 425984 / 255 - amp) * (int32_t)t->dt / 500;
    /* 1.5 rad/s idle to 6.5 rad/s at full heat (1 rad = 40.74 angle units). */
    phase += (uint16_t)(t->dt * (15646 + 52152 * (uint32_t)t->heat / 255) / 1000);

    const RGB c    = bklm_get_active_layer_color();
    int32_t   prev = 0;
    for (uint8_t x = 0; x < BKLM_COLS; x++) {
        /* 0.6 rad per column; 7.5 is the middle of row 7, so flat is one crisp row. */
        const int32_t y = 1920 + (amp >> 8) * bklm_sin8((uint8_t)((uint16_t)(x * 6258u - phase) >> 8)) / 127;
        if (x) bklm_line(pixels, x * 256 - 128, prev, x * 256 + 128, y, c, 255);
        prev = y;
    }
}
