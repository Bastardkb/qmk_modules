// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Pixel scatter: each press lights a random cell in a random colour that fades
 * out, so typing speed sets how dense the panel looks.
 */

#define BKLM_SCATTER_FADE_MS 1200
#define BKLM_SCATTER_DOTS 24 /* 17 presses/s (200 WPM) for 1.2 s */

typedef struct {
    uint8_t  cell; /* index into pixels; random, so the row order doesn't matter */
    uint8_t  hue;
    uint16_t left; /* ms until gone, 0 = free */
} bklm_dot_t;

void bklm_typing_scatter(RGB *pixels, const bklm_typing_t *t) {
    static bklm_dot_t dots[BKLM_SCATTER_DOTS];

    if (t->fresh) memset(dots, 0, sizeof(dots));

    for (uint8_t k = 0; k < t->keys; k++) {
        /* A free slot, or else the dot closest to gone. */
        bklm_dot_t *d = &dots[0];
        for (uint8_t i = 1; i < BKLM_SCATTER_DOTS; i++) {
            if (dots[i].left < d->left) d = &dots[i];
        }
        d->cell = (uint8_t)(bklm_rand() % (BKLM_COLS * BKLM_ROWS));
        d->hue  = (uint8_t)bklm_rand();
        d->left = BKLM_SCATTER_FADE_MS;
    }

    for (uint8_t i = 0; i < BKLM_SCATTER_DOTS; i++) {
        bklm_dot_t *d = &dots[i];
        d->left       = d->left > t->dt ? (uint16_t)(d->left - t->dt) : 0;
        if (!d->left) continue;
        /* Level (1 - age/FADE)^2. */
        const uint32_t l = (uint32_t)d->left * 255 / BKLM_SCATTER_FADE_MS;
        bklm_add(&pixels[d->cell], hsv_to_rgb((HSV){.h = d->hue, .s = 179, .v = 255}), (uint8_t)(l * l / 255));
    }
}
