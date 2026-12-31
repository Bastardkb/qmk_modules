// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "led_matrix_display.h"

/* Drawing and maths helpers shared by every animation. Panel coordinates:
 * x right, y UP (y = 0 is the bottom row), unless a helper says "from the top". */

uint32_t bklm_isqrt(uint32_t n);
uint32_t bklm_rand(void); /* xorshift32, deterministic */

/* Angles: 0..255 for a full turn, 0 = right, 64 = up (panel coordinates).
 * sin and cos return -127..127. */
int32_t bklm_sin8(uint8_t angle);
int32_t bklm_cos8(uint8_t angle);
uint8_t bklm_atan2_8(int32_t y, int32_t x);

static inline RGB *bklm_px(RGB *pixels, uint8_t x, uint8_t y) {
    return &pixels[(uint16_t)y * BKLM_COLS + x];
}

/* Cell (x, row) with rows counted from the TOP, or NULL off the panel. */
static inline RGB *bklm_top(RGB *pixels, int16_t x, int16_t row) {
    if (x < 0 || x >= BKLM_COLS || row < 0 || row >= BKLM_ROWS) return NULL;
    return bklm_px(pixels, (uint8_t)x, (uint8_t)(BKLM_ROWS - 1 - row));
}

/* Sets a cell counted from the top; nothing off the panel. */
static inline void bklm_put(RGB *pixels, int16_t x, int16_t row, RGB c) {
    RGB *p = bklm_top(pixels, x, row);
    if (p) *p = c;
}

static inline uint8_t bklm_sat8(uint32_t v) {
    return v > 255 ? 255 : (uint8_t)v;
}

/* Adds c at level/255 to a cell, saturating per channel. */
static inline void bklm_add(RGB *dst, RGB c, uint8_t level) {
    dst->r = bklm_sat8(dst->r + c.r * level / 255);
    dst->g = bklm_sat8(dst->g + c.g * level / 255);
    dst->b = bklm_sat8(dst->b + c.b * level / 255);
}

static inline RGB bklm_scale(RGB c, uint32_t level) {
    return (RGB){.r = (uint8_t)(c.r * level / 255), .g = (uint8_t)(c.g * level / 255), .b = (uint8_t)(c.b * level / 255)};
}

/* Whitish, with a hint of c. */
static inline RGB bklm_whitish(RGB c) {
    return (RGB){.r = (uint8_t)((255 + c.r) / 2), .g = (uint8_t)((255 + c.g) / 2), .b = (uint8_t)((255 + c.b) / 2)};
}

/* c moved amount/255 of the way to white. */
static inline RGB bklm_towards_white(RGB c, uint8_t amount) {
    return (RGB){.r = (uint8_t)(c.r + (255 - c.r) * amount / 255), .g = (uint8_t)(c.g + (255 - c.g) * amount / 255), .b = (uint8_t)(c.b + (255 - c.b) * amount / 255)};
}

/* Scales the whole panel to level/255, e.g. by m->fade for a style that draws
 * at full brightness. */
void bklm_dim(RGB *pixels, uint8_t level);

/* Spreads c at a fractional Q8 position over the four nearest cells, so a dot
 * moving by less than a cell still moves visibly. Wraps when wrap is set,
 * otherwise drops what falls off the panel. */
void bklm_splat(RGB *pixels, int32_t x_q8, int32_t y_q8, RGB c, uint8_t level, bool wrap);

/* Splats along a segment between Q8 points, two dots per cell, each at level/2. */
void bklm_line(RGB *pixels, int32_t x0, int32_t y0, int32_t x1, int32_t y1, RGB c, uint8_t level);

/* Hue for a cell's distance from the panel centre, a 12th of a turn per cell,
 * so the corners don't wrap back to the centre's hue. */
uint8_t bklm_centre_hue(uint8_t x, uint8_t y);

/* Black -> red -> yellow -> white as v goes 0..255. */
RGB bklm_fire(uint8_t v);

/* How many whole fixed steps of step_ms a sim runs this frame; *acc_ms keeps
 * the remainder between frames. */
uint8_t bklm_steps(uint32_t *acc_ms, uint32_t dt, uint32_t step_ms);

/* Time left of a span of *ms from start; a finished span is cleared, so it
 * cannot come back when the timer wraps. */
uint32_t bklm_time_left(uint32_t start, uint32_t *ms);
