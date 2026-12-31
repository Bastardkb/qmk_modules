// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Pulse: each press sends a ring out from the centre; Enter's is wider. Every
 * cell has one fixed hue, set by its distance from the centre, and a passing
 * ring only lights it up from off to that colour. The centre glows, brighter
 * while typing fast.
 */

#define BKLM_PULSE_RINGS 24         /* 17 presses/s x 1.2 s */
#define BKLM_PULSE_MAX   (11 * 256) /* Q8 radius where a ring is gone */

typedef struct {
    uint16_t r; /* Q8 cells */
    uint16_t w; /* Q8 cells; 0 = free slot */
} bklm_ring_t;

void bklm_typing_pulse(RGB *pixels, const bklm_typing_t *t) {
    static bklm_ring_t rings[BKLM_PULSE_RINGS];

    if (t->fresh) memset(rings, 0, sizeof(rings));

    /* A full pool drops the press. */
    for (uint8_t k = 0, i = 0; k < t->keys; k++) {
        while (i < BKLM_PULSE_RINGS && rings[i].w) i++;
        if (i == BKLM_PULSE_RINGS) break;
        rings[i].r = 0;
        rings[i].w = t->presses[k].kind == BKLM_KEY_ENTER ? 384 : 205; /* 1.5 / 0.8 cells */
    }
    for (uint8_t i = 0; i < BKLM_PULSE_RINGS; i++) {
        if (!rings[i].w) continue;
        rings[i].r += (uint16_t)(9 * 256 * t->dt / 1000); /* 9 cells/s */
        if (rings[i].r > BKLM_PULSE_MAX) rings[i].w = 0;
    }

    const int32_t glow = 77 + 178 * (int32_t)t->heat / 255; /* 0.3 + 0.7 * heat */
    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const int32_t dx = x * 256 + 128 - BKLM_COLS * 128;
            const int32_t dy = y * 256 + 128 - BKLM_ROWS * 128;
            const int32_t d  = (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy)); /* Q8 cells */
            int32_t       lv = d < 384 ? glow * (384 - d) / 384 : 0;               /* 1.5 cells */
            for (uint8_t i = 0; i < BKLM_PULSE_RINGS; i++) {
                const int32_t r = rings[i].r, w = rings[i].w;
                const int32_t off = d > r ? d - r : r - d;
                if (off < w) lv += 255 * (w - off) / w * (BKLM_PULSE_MAX - r) / BKLM_PULSE_MAX;
            }
            if (lv > 0) *bklm_px(pixels, x, y) = bklm_scale(hsv_to_rgb((HSV){.h = bklm_centre_hue(x, y), .s = 255, .v = 255}), (uint32_t)MIN(lv, 255));
        }
    }
}
