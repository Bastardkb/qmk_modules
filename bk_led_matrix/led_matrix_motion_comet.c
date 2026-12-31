// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_motion.h"

/*
 * Comet: a head moved by the ball's raw counts, with a halo and a fading tail.
 * Drawn in white, then each cell is tinted with its own fixed colour. Once the ball rests, the
 * head glides back to the centre.
 */

#define BKLM_COMET_COUNTS 200 /* counts per cell; positions are kept in counts so slow rolling isn't lost to rounding */
#define BKLM_COMET_TAIL 500   /* ms a trail point lasts */
#define BKLM_COMET_REST 250   /* ms still before going home */
#define BKLM_COMET_POINTS 12  /* TAIL is 10 points at 50 ms frames, plus slack for slower ones */
#define BKLM_COMET_CX (BKLM_COLS * BKLM_COMET_COUNTS / 2)
#define BKLM_COMET_CY (BKLM_ROWS * BKLM_COMET_COUNTS / 2)

typedef struct {
    int16_t  x, y; /* counts */
    uint16_t age;  /* ms */
} bklm_comet_point_t;

/* Moves p by counts, clamped half a cell inside the panel. */
static int16_t bklm_comet_move(int16_t p, int32_t counts, uint8_t cells) {
    return (int16_t)BKLM_CONSTRAIN(p + counts, BKLM_COMET_COUNTS / 2, cells * BKLM_COMET_COUNTS - BKLM_COMET_COUNTS / 2);
}

/* Eases p towards centre at 2.5/s (linear 1 - k*dt in place of exp); snaps once the step rounds to 0. */
static int16_t bklm_comet_home(int16_t p, int16_t centre, uint32_t dt) {
    const int32_t step = (centre - p) * (int32_t)dt / 400;
    return step ? (int16_t)(p + step) : centre;
}

static int32_t bklm_comet_q8(int16_t counts) {
    return (int32_t)counts * 256 / BKLM_COMET_COUNTS;
}

bool bklm_motion_comet(RGB *pixels, const bklm_motion_t *m) {
    static int16_t            x = BKLM_COMET_CX, y = BKLM_COMET_CY;
    static bklm_comet_point_t trail[BKLM_COMET_POINTS]; /* oldest first */
    static uint8_t            n;

    if (m->still_ms < BKLM_COMET_REST) {
        x = bklm_comet_move(x, m->mx, BKLM_COLS);
        y = bklm_comet_move(y, -m->my, BKLM_ROWS); /* counts are y down */
    } else {
        x = bklm_comet_home(x, BKLM_COMET_CX, m->dt);
        y = bklm_comet_home(y, BKLM_COMET_CY, m->dt);
    }

    /* Age the trail, drop expired points (and the oldest if full), then add the head. */
    uint8_t drop = 0;
    for (uint8_t i = 0; i < n; i++) {
        trail[i].age += (uint16_t)m->dt;
        if (trail[i].age > BKLM_COMET_TAIL) drop = i + 1;
    }
    if (n - drop == BKLM_COMET_POINTS) drop++;
    n -= drop;
    memmove(trail, trail + drop, n * sizeof(trail[0]));
    trail[n++] = (bklm_comet_point_t){x, y, (uint16_t)m->dt};

    const int32_t dx = x - BKLM_COMET_CX, dy = y - BKLM_COMET_CY;
    if (dx * dx + dy * dy > 10 * 10) bklm_motion_linger(BKLM_COMET_TAIL); /* further than 0.05 cells from home */

    const RGB white = {.r = 255, .g = 255, .b = 255};
    for (uint8_t i = 1; i < n; i++) {
        const bklm_comet_point_t *a = &trail[i - 1], *b = &trail[i];
        const uint32_t left = (uint32_t)(BKLM_COMET_TAIL - b->age) * 255 / BKLM_COMET_TAIL;
        const uint32_t l2   = left * left / 255;
        bklm_line(pixels, bklm_comet_q8(a->x), bklm_comet_q8(a->y), bklm_comet_q8(b->x), bklm_comet_q8(b->y), white, (uint8_t)(l2 * m->fade / 255));
    }

    const int32_t hx = bklm_comet_q8(x), hy = bklm_comet_q8(y);
    bklm_splat(pixels, hx, hy, white, m->fade, false);
    const uint8_t halo = m->fade / 4;
    bklm_splat(pixels, hx + 256, hy, white, halo, false);
    bklm_splat(pixels, hx - 256, hy, white, halo, false);
    bklm_splat(pixels, hx, hy + 256, white, halo, false);
    bklm_splat(pixels, hx, hy - 256, white, halo, false);

    /* The hue runs from the bottom left corner to the top right, 8 a cell so it
     * doesn't come back round. */
    for (uint8_t cy = 0; cy < BKLM_ROWS; cy++) {
        for (uint8_t cx = 0; cx < BKLM_COLS; cx++) {
            RGB *p = bklm_px(pixels, cx, cy);
            *p     = bklm_scale(hsv_to_rgb((HSV){.h = (cx + cy) * 8, .s = 255, .v = 255}), p->r);
        }
    }
    return true;
}
