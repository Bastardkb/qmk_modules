// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_motion.h"

/*
 * Lava lamp tilt: wax blobs heat at the bottom and rise, cool at the top and
 * sink. Rolling pushes them the way you roll; blobs that touch merge, and a
 * big one splits again once the lamp is left alone.
 */

#define BKLM_LAVA_BLOBS 5

typedef struct {
    int32_t  x, y;   /* Q16 cells: Q8 would round away the slow wobble */
    int16_t  vx, vy; /* Q8 cells per second */
    uint16_t r;      /* Q8 cells */
    uint16_t heat;   /* 0..65535 */
    uint8_t  seed;   /* wobble phase, 0..255 per turn */
} bklm_blob_t;

static bklm_blob_t blobs[BKLM_LAVA_BLOBS];
static uint8_t     count; /* 0 only before the first frame after boot */

/* Area-weighted average; weights are Q6 areas so x * w stays in 32 bits. */
static int32_t lava_mix(int32_t a, int32_t b, int32_t wa, int32_t wb) {
    return (a * wa + b * wb) / (wa + wb);
}

/* The first pair closer than 0.6 of their radii sum becomes one blob. */
static void lava_merge(void) {
    for (uint8_t i = 0; i < count; i++) {
        for (uint8_t j = i + 1; j < count; j++) {
            bklm_blob_t  *a = &blobs[i], *b = &blobs[j];
            const int32_t dx = (a->x - b->x) / 256, dy = (a->y - b->y) / 256;
            const int32_t reach = (a->r + b->r) * 3 / 5;
            if (dx * dx + dy * dy > reach * reach) continue;
            const int32_t wa = a->r * a->r / 1024, wb = b->r * b->r / 1024;
            a->x    = lava_mix(a->x, b->x, wa, wb);
            a->y    = lava_mix(a->y, b->y, wa, wb);
            a->vx   = (int16_t)lava_mix(a->vx, b->vx, wa, wb);
            a->vy   = (int16_t)lava_mix(a->vy, b->vy, wa, wb);
            a->heat = (uint16_t)lava_mix(a->heat, b->heat, wa, wb);
            a->r    = (uint16_t)bklm_isqrt((uint32_t)a->r * a->r + (uint32_t)b->r * b->r);
            *b      = blobs[--count];
            return;
        }
    }
}

/* With chance 0.4 a second, the first blob over 2.2 cells splits into two
 * of the same area, 0.6 cells either side of it, moving apart at 1.2 cells/s. */
static void lava_split(uint32_t dt) {
    if (count >= BKLM_LAVA_BLOBS || bklm_rand() % 10000 >= dt * 4) return;
    for (uint8_t i = 0; i < count; i++) {
        if (blobs[i].r <= 563) continue;
        bklm_blob_t  *big = &blobs[i], *twin = &blobs[count++];
        const uint8_t angle = (uint8_t)bklm_rand();
        const int32_t dx = bklm_cos8(angle) * 154 / 127, dy = bklm_sin8(angle) * 154 / 127; /* Q8 */
        big->r     = (uint16_t)(big->r * 181 / 256); /* / sqrt(2) */
        *twin      = *big;
        twin->seed = (uint8_t)bklm_rand();
        twin->x += dx * 256;
        twin->y += dy * 256;
        big->x -= dx * 256;
        big->y -= dy * 256;
        twin->vx = (int16_t)(dx * 2);
        twin->vy = (int16_t)(dy * 2);
        big->vx  = (int16_t)(-dx * 2);
        big->vy  = (int16_t)(-dy * 2);
        return;
    }
}

bool bklm_motion_lava(RGB *pixels, const bklm_motion_t *m) {
    static uint16_t phase; /* wobble clock, Q8 angle units */

    if (!count) { /* first frame after boot (merges always leave one): random blobs, still */
        while (count < BKLM_LAVA_BLOBS) {
            blobs[count++] = (bklm_blob_t){
                .x    = (2 << 16) + (int32_t)(bklm_rand() % (8UL << 16)),
                .y    = (2 << 16) + (int32_t)(bklm_rand() % (12UL << 16)),
                .r    = (uint16_t)(333 + bklm_rand() % 128), /* 1.3..1.8 cells */
                .heat = (uint16_t)bklm_rand(),
                .seed = (uint8_t)bklm_rand(),
            };
        }
    }
    phase += (uint16_t)(m->dt * 73 / 10); /* 0.7 rad/s */

    const int32_t tilt = m->idle || m->speed < LED_MATRIX_MODULE_MOTION_MIN_SPEED ? 0 : m->norm;
    /* PUSH: 10 cells/s at full tilt, Q8. */
    const int32_t push_x = m->dir_x * tilt * 2560 / (127 * 255), push_y = m->dir_y * tilt * 2560 / (127 * 255);
    /* 1 - exp(-6 dt) as x / (1 + x/2), Q8: follows the ball in about 0.15 s. */
    const int32_t ease = 1536 * (int32_t)m->dt / (1000 + 3 * (int32_t)m->dt);
    const int32_t heat_step = 20 * (int32_t)m->dt; /* 0.3 a second */

    for (uint8_t i = 0; i < count; i++) {
        bklm_blob_t *b = &blobs[i];
        if (b->y < (3 << 16)) b->heat = (uint16_t)MIN(65535, b->heat + heat_step);
        if (b->y > ((BKLM_ROWS - 3) << 16)) b->heat = (uint16_t)MAX(0, b->heat - heat_step);
        /* A slow sideways wobble of 0.3 cells/s; RISE: 2 cells/s per unit of heat off 0.45. */
        const int32_t tvx = push_x + bklm_sin8((uint8_t)((phase >> 8) + b->seed)) * 77 / 127;
        const int32_t tvy = push_y + ((int32_t)b->heat - 29491) / 128;
        b->vx              = (int16_t)(b->vx + (tvx - b->vx) * ease / 256);
        b->vy              = (int16_t)(b->vy + (tvy - b->vy) * ease / 256);
        const int32_t half = (int32_t)b->r * 128; /* r / 2, Q16 */
        b->x               = BKLM_CONSTRAIN(b->x + b->vx * (int32_t)m->dt * 32 / 125, half, (BKLM_COLS << 16) - half);
        b->y               = BKLM_CONSTRAIN(b->y + b->vy * (int32_t)m->dt * 32 / 125, half, (BKLM_ROWS << 16) - half);
    }
    lava_merge();
    if (tilt) {
        bklm_motion_linger(3000);
    } else {
        lava_split(m->dt);
    }

    /* Metaballs: field = sum of r² / (d² + 0.3), about 1 at a blob's edge. */
    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            int32_t field = 0; /* Q8 */
            for (uint8_t i = 0; i < count; i++) {
                const int32_t dx = x * 256 + 128 - blobs[i].x / 256, dy = y * 256 + 128 - blobs[i].y / 256;
                field += (int32_t)blobs[i].r * blobs[i].r * 256 / (dx * dx + dy * dy + 19661);
            }
            const int32_t wax = BKLM_CONSTRAIN((field - 179) * 255 / 154, 0, 255);
            if (!wax) continue;
            const int32_t core = BKLM_CONSTRAIN((field - 384) * 255 / 512, 0, 255);
            const RGB     c    = {.r = 255, .g = (uint8_t)(50 + 150 * core / 255), .b = (uint8_t)(20 * core / 255)};
            *bklm_px(pixels, x, y) = bklm_scale(c, (uint32_t)wax * m->fade / 255);
        }
    }
    return true;
}
