// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Campfire: a fire burning up from the bottom row, tall and yellow-white at
 * speed, down to a row of red coals when idle. Each press throws a spark.
 */

#define BKLM_CAMPFIRE_SPARKS 24 /* 17 presses/s x 1.2 s */

typedef struct {
    int16_t  x, y;   /* Q8 cells */
    int16_t  vx, vy; /* Q8 cells per second */
    uint16_t life;   /* ms left; 0 = free slot */
} bklm_ember_t;

void bklm_typing_campfire(RGB *pixels, const bklm_typing_t *t) {
    static uint8_t      heat[BKLM_ROWS][BKLM_COLS];
    static bklm_ember_t sparks[BKLM_CAMPFIRE_SPARKS];
    static uint16_t     level; /* t->heat eased, Q8, so the flames grow and shrink smoothly */
    static uint32_t     step_acc;

    if (t->fresh) {
        memset(heat, 0, sizeof(heat));
        memset(sparks, 0, sizeof(sparks));
        level    = 0;
        step_acc = 0;
    }
    /* Over about half a second: level += (heat - level) * dt * 2. */
    level = (uint16_t)(level + ((int32_t)t->heat * 256 - level) * (int32_t)t->dt / 500);

    const uint32_t lv    = level >> 8;
    const uint32_t decay = 184 + 61 * lv / 255;  /* Q8, 0.72 idle .. 0.96 full, per step */
    const uint32_t bed   = 77 + 178 * lv / 255;  /* 0.3 idle .. 1.0 full */
    /* Fixed 1/30 s steps: the rise per step sets the flame shape. */
    for (uint8_t n = bklm_steps(&step_acc, t->dt, 33); n > 0; n--) {
        /* Top-down, so each row rises from the row below as it was, cooling. */
        for (uint8_t y = BKLM_ROWS - 1; y > 0; y--) {
            const uint8_t *b = heat[y - 1];
            for (uint8_t x = 0; x < BKLM_COLS; x++) {
                const uint32_t sum = b[x ? x - 1 : 0] + 2 * b[x] + b[x < BKLM_COLS - 1 ? x + 1 : x];
                const int32_t  v   = (int32_t)(sum * decay / 1024) - (int32_t)(bklm_rand() % 11);
                heat[y][x]         = (uint8_t)MAX(v, 0);
            }
        }
        /* The bed, lower at the sides: edge = 1 - ((x - 5.5) / 6.5)^2. */
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const int32_t  d    = 2 * x - 11;
            const uint32_t edge = (uint32_t)(169 - d * d);
            heat[0][x]          = (uint8_t)(bed * edge / 169 * (128 + bklm_rand() % 129) / 256);
        }
    }
    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            *bklm_px(pixels, x, y) = bklm_fire(heat[y][x]);
        }
    }

    /* One spark per press; dropped when the pool is full. */
    for (uint8_t i = 0, k = 0; i < BKLM_CAMPFIRE_SPARKS && k < t->keys; i++) {
        if (sparks[i].life) continue;
        sparks[i] = (bklm_ember_t){
            .x    = (int16_t)(3 * 256 + bklm_rand() % 1537),       /* 3..9 */
            .y    = (int16_t)(256 + bklm_rand() % 769),            /* 1..4 */
            .vx   = (int16_t)((int32_t)(bklm_rand() % 769) - 384), /* -1.5..1.5 */
            .vy   = (int16_t)(5 * 256 + bklm_rand() % 1025),       /* 5..9 */
            .life = (uint16_t)(600 + bklm_rand() % 601),
        };
        k++;
    }
    for (uint8_t i = 0; i < BKLM_CAMPFIRE_SPARKS; i++) {
        bklm_ember_t *s = &sparks[i];
        if (!s->life) continue;
        s->x  = (int16_t)(s->x + s->vx * (int32_t)t->dt / 1000);
        s->y  = (int16_t)(s->y + s->vy * (int32_t)t->dt / 1000);
        s->vy = (int16_t)(s->vy - 512 * (int32_t)t->dt / 1000); /* gravity, 2 cells/s^2 */
        if ((uint32_t)s->life <= t->dt) {
            s->life = 0;
            continue;
        }
        s->life = (uint16_t)(s->life - t->dt);
        bklm_splat(pixels, s->x, s->y, (RGB){.r = 255, .g = 220, .b = 120}, (uint8_t)MIN(255, s->life * 255 / 500), false);
    }
}
