// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Raindrops on glass: each press lands a drop that clings for a moment, then
 * runs down faster and faster, leaving a streak that dries over a few seconds.
 * Enter sends a wiper across that clears the glass.
 */

#define BKLM_DROPS 48 /* 17 presses/s x ~2.8 s of life */

typedef struct {
    int16_t  x, y; /* Q8 cells */
    uint16_t vy;   /* Q8 cells per second, downwards */
    uint16_t hold; /* ms left clinging */
    uint8_t  size; /* level; 0 = free slot */
} bklm_drop_t;

void bklm_typing_raindrops(RGB *pixels, const bklm_typing_t *t) {
    static bklm_drop_t drops[BKLM_DROPS];
    static uint8_t     wet[BKLM_ROWS][BKLM_COLS]; /* streak level per cell */
    static uint16_t    wiper;                     /* Q8 x of the sweeping wiper, 0 = parked */

    if (t->fresh) {
        memset(drops, 0, sizeof(drops));
        memset(wet, 0, sizeof(wet));
        wiper = 0;
    }

    for (uint8_t k = 0; k < t->keys; k++) {
        if (t->presses[k].kind == BKLM_KEY_ENTER) {
            wiper = 1;
            continue;
        }
        for (uint8_t i = 0; i < BKLM_DROPS; i++) {
            bklm_drop_t *d = &drops[i];
            if (d->size) continue;
            d->x    = (int16_t)(128 + bklm_rand() % (11 * 256));    /* 0.5..11.5 */
            d->y    = (int16_t)(4 * 256 + bklm_rand() % (23 * 128)); /* 4..15.5 */
            d->vy   = 0;
            d->hold = (uint16_t)(200 + bklm_rand() % 2301);
            d->size = (uint8_t)(153 + bklm_rand() % 103); /* 0.6..1 */
            break;
        }
    }

    /* The wiper sweeps at 30 cells/s, taking drops and streaks with it. */
    if (wiper) wiper += (uint16_t)(30 * 256 * t->dt / 1000);
    const uint8_t wiped = (uint8_t)MIN((wiper + 255) / 256, BKLM_COLS);

    for (uint8_t i = 0; i < BKLM_DROPS; i++) {
        bklm_drop_t *d = &drops[i];
        if (!d->size) continue;
        if ((uint32_t)d->hold > t->dt) {
            d->hold -= (uint16_t)t->dt;
        } else {
            d->hold = 0;
            d->vy   = (uint16_t)MIN(d->vy + 12 * 256 * t->dt / 1000, 8u * 256); /* runs down, speeding up */
            d->y    = (int16_t)(d->y - (int32_t)(d->vy * t->dt / 1000));
            /* Wanders up to 1 cell/s sideways. */
            const int32_t x = d->x + ((int32_t)(bklm_rand() % 513) - 256) * (int32_t)t->dt / 1000;
            d->x            = (int16_t)MIN(MAX(x, 0), BKLM_COLS * 256 - 3);
        }
        if (d->y < 0 || d->x < wiper) {
            d->size = 0;
            continue;
        }
        if (!d->hold) {
            uint8_t *w = &wet[d->y >> 8][d->x >> 8];
            *w         = MAX(*w, d->size / 2);
        }
        bklm_splat(pixels, d->x, d->y, (RGB){.r = 60, .g = 140, .b = 255}, d->size, false);
    }

    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            uint8_t *w = &wet[y][x];
            if (x < wiped) {
                *w = 0;
            } else if (*w) {
                /* Dries as exp(-dt / 2.5 s); rounded at random so faint streaks still reach 0. */
                *w -= (uint8_t)((*w * t->dt + bklm_rand() % 2500) / 2500);
            }
            bklm_add(bklm_px(pixels, x, y), (RGB){.r = 20, .g = 60, .b = 200}, *w);
        }
    }

    if (wiper > (BKLM_COLS + 1) * 256) {
        wiper = 0;
    } else if (wiper) {
        bklm_line(pixels, wiper, 0, wiper, BKLM_ROWS * 256, (RGB){.r = 70, .g = 130, .b = 230}, 255);
    }
}
