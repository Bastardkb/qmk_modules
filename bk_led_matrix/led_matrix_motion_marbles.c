// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_motion.h"

/*
 * Marble tray: rolling the ball tilts the tray that way. Seven marbles roll
 * downhill, bounce off the walls and off each other, and stay where the last
 * tilt left them, so the state is never reset.
 */

#define BKLM_MARBLES 7
#define BKLM_CELL 65536 /* one cell in Q16: Q8 loses slow marbles over 5 ms steps */
#define BKLM_RADIUS (BKLM_CELL / 2)

typedef struct {
    int32_t x, y;   /* Q16 cells */
    int32_t vx, vy; /* Q16 cells per second */
} bklm_marble_t;

/* Keeps a marble inside 0..size on one axis; a hit keeps half the speed. */
static void bklm_wall(int32_t *pos, int32_t *vel, int32_t size) {
    if (*pos < BKLM_RADIUS) {
        *pos = BKLM_RADIUS;
        *vel = MAX(*vel, -*vel) / 2;
    } else if (*pos > size - BKLM_RADIUS) {
        *pos = size - BKLM_RADIUS;
        *vel = -MAX(*vel, -*vel) / 2;
    }
}

/* Pushes an overlapping pair apart and bounces them (equal masses). */
static void bklm_collide(bklm_marble_t *a, bklm_marble_t *b) {
    /* Q12, so the squared distance fits; 4096 is one cell, two radii. */
    const int32_t dx = (b->x - a->x) / 16, dy = (b->y - a->y) / 16;
    if (dx <= -4096 || dx >= 4096 || dy <= -4096 || dy >= 4096) return;
    const int32_t d = (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy));
    if (d >= 4096 || d == 0) return;

    const int32_t nx = dx * 256 / d, ny = dy * 256 / d; /* unit normal a -> b, Q8 */
    const int32_t push = (4096 - d) * 8;               /* half the overlap, Q16 */
    a->x -= nx * push / 256;
    a->y -= ny * push / 256;
    b->x += nx * push / 256;
    b->y += ny * push / 256;

    const int32_t closing = ((a->vx - b->vx) * nx + (a->vy - b->vy) * ny) / 256;
    if (closing <= 0) return;
    const int32_t j = closing * 3 / 4; /* closing * (1 + bounce 0.5) / 2 */
    a->vx -= nx * j / 256;
    a->vy -= ny * j / 256;
    b->vx += nx * j / 256;
    b->vy += ny * j / 256;
}

bool bklm_motion_marbles(RGB *pixels, const bklm_motion_t *m) {
    /* Start in two rows, 2.6 cells apart. */
    static bklm_marble_t marbles[BKLM_MARBLES] = {
        {.x = 20 * BKLM_CELL / 10, .y = 6 * BKLM_CELL}, {.x = 46 * BKLM_CELL / 10, .y = 6 * BKLM_CELL}, {.x = 72 * BKLM_CELL / 10, .y = 6 * BKLM_CELL}, {.x = 98 * BKLM_CELL / 10, .y = 6 * BKLM_CELL},
        {.x = 20 * BKLM_CELL / 10, .y = 9 * BKLM_CELL}, {.x = 46 * BKLM_CELL / 10, .y = 9 * BKLM_CELL}, {.x = 72 * BKLM_CELL / 10, .y = 9 * BKLM_CELL},
    };
    static uint32_t acc_ms;

    /* Idle drift isn't a hand on the ball, and the core's speed only halves
     * towards 0 after a stop: below MIN_SPEED the tray is level. */
    const int32_t tilt = !m->idle && m->speed >= LED_MATRIX_MODULE_MOTION_MIN_SPEED ? m->norm : 0;
    /* Speed gained per 5 ms step: 60 cells/s per second at full tilt. */
    const int32_t ax = m->dir_x * tilt * (60 * BKLM_CELL / 200) / (127 * 255);
    const int32_t ay = m->dir_y * tilt * (60 * BKLM_CELL / 200) / (127 * 255);

    /* Fixed 5 ms steps, so fast marbles don't pass through each other. */
    for (uint8_t n = bklm_steps(&acc_ms, m->dt, 5); n > 0; n--) {
        for (uint8_t i = 0; i < BKLM_MARBLES; i++) {
            bklm_marble_t *b = &marbles[i];
            /* Friction 1.5/s: exp(-1.5 * 5 ms) is 133/134. Truncating towards 0
             * lets a free marble come to a full stop. */
            b->vx = (b->vx + ax) * 133 / 134;
            b->vy = (b->vy + ay) * 133 / 134;
            b->x += b->vx / 200;
            b->y += b->vy / 200;
            bklm_wall(&b->x, &b->vx, BKLM_COLS * BKLM_CELL);
            bklm_wall(&b->y, &b->vy, BKLM_ROWS * BKLM_CELL);
        }
        for (uint8_t i = 0; i < BKLM_MARBLES; i++) {
            for (uint8_t j = i + 1; j < BKLM_MARBLES; j++) {
                bklm_collide(&marbles[i], &marbles[j]);
            }
        }
    }

    /* Let them settle on screen: linger while tilted or while any marble
     * rolls faster than 0.2 cells/s (51 in Q8). */
    bool rolling = tilt != 0;
    for (uint8_t i = 0; i < BKLM_MARBLES; i++) {
        const int32_t vx = marbles[i].vx / 256, vy = marbles[i].vy / 256;
        if (vx * vx + vy * vy > 51 * 51) rolling = true;
    }
    if (rolling) bklm_motion_linger(1500);

    for (uint8_t i = 0; i < BKLM_MARBLES; i++) {
        const RGB c = hsv_to_rgb((HSV){.h = (uint8_t)(i * 256 / BKLM_MARBLES), .s = 204, .v = 255});
        bklm_splat(pixels, marbles[i].x / 256, marbles[i].y / 256, c, m->fade, false);
    }
    return true;
}
