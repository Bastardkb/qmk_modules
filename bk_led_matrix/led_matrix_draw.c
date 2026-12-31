// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_draw.h"

uint32_t bklm_isqrt(uint32_t n) {
    uint32_t root = 0;
    for (uint32_t bit = 1UL << 30; bit != 0; bit >>= 2) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
    }
    return root;
}

uint32_t bklm_rand(void) {
    static uint32_t s = 0x9E3779B9;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

static int32_t bklm_wrap(int32_t v, int32_t size) {
    v %= size;
    return v < 0 ? v + size : v;
}

/* sin over a quarter turn, 0..64 -> 0..127. */
static const int8_t bklm_sin_q[65] = {
    0,   3,   6,   9,   12,  16,  19,  22,  25,  28,  31,  34,  37,  40,  43,  46,  49,  51,  54,  57,  60,  63,
    65,  68,  71,  73,  76,  78,  81,  83,  85,  88,  90,  92,  94,  96,  98,  100, 102, 104, 106, 107, 109, 111,
    112, 113, 115, 116, 117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127, 127,
};

int32_t bklm_sin8(uint8_t a) {
    const uint8_t q = a & 63;
    switch (a >> 6) {
        case 0:
            return bklm_sin_q[q];
        case 1:
            return bklm_sin_q[64 - q];
        case 2:
            return -bklm_sin_q[q];
        default:
            return -bklm_sin_q[64 - q];
    }
}

int32_t bklm_cos8(uint8_t a) {
    return bklm_sin8((uint8_t)(a + 64));
}

/* Angle of (x, y), 0..255. atan on the first octant from a ratio, then
 * mirrored into place; plenty for steering things on a 12x16 panel. */
uint8_t bklm_atan2_8(int32_t y, int32_t x) {
    const int32_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ax == 0 && ay == 0) return 0;
    /* atan(t) for t = 0..1 in 32 steps, in angle units (32 = 45 degrees). */
    static const uint8_t atan_t[33] = {0,  1,  3,  4,  5,  6,  8,  9,  10, 11, 12, 13, 15, 16, 17, 18, 19,
                                       20, 21, 22, 23, 24, 25, 25, 26, 27, 28, 29, 29, 30, 31, 31, 32};
    uint8_t              a = ax >= ay ? atan_t[ay * 32 / ax] : (uint8_t)(64 - atan_t[ax * 32 / ay]);
    if (x < 0) a = (uint8_t)(128 - a);
    if (y < 0) a = (uint8_t)(256 - a);
    return a;
}

void bklm_splat(RGB *pixels, int32_t x_q8, int32_t y_q8, RGB c, uint8_t level, bool wrap) {
    /* Cell centres sit at integer + 0.5, so shift by half a cell first. */
    const int32_t  fx = x_q8 - 128, fy = y_q8 - 128;
    const int32_t  x0 = fx >> 8, y0 = fy >> 8; /* floor, also for negatives */
    const uint32_t ax = (uint32_t)(fx & 255), ay = (uint32_t)(fy & 255);
    const uint32_t w[4] = {(256 - ax) * (256 - ay), ax * (256 - ay), (256 - ax) * ay, ax * ay};
    for (uint8_t i = 0; i < 4; i++) {
        int32_t x = x0 + (i & 1), y = y0 + (i >> 1);
        if (wrap) {
            x = bklm_wrap(x, BKLM_COLS);
            y = bklm_wrap(y, BKLM_ROWS);
        } else if (x < 0 || x >= BKLM_COLS || y < 0 || y >= BKLM_ROWS) {
            continue;
        }
        bklm_add(bklm_px(pixels, (uint8_t)x, (uint8_t)y), c, (uint8_t)(level * w[i] >> 16));
    }
}

void bklm_line(RGB *pixels, int32_t x0, int32_t y0, int32_t x1, int32_t y1, RGB c, uint8_t level) {
    const int32_t dx = x1 - x0, dy = y1 - y0;
    const int32_t n  = MAX((2 * (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy)) + 255) / 256, 1);
    for (int32_t i = 0; i <= n; i++) {
        bklm_splat(pixels, x0 + dx * i / n, y0 + dy * i / n, c, level / 2, false);
    }
}

uint8_t bklm_centre_hue(uint8_t x, uint8_t y) {
    const int32_t dx = (2 * x + 1 - BKLM_COLS) * 128; /* Q8, cell centre to panel centre */
    const int32_t dy = (2 * y + 1 - BKLM_ROWS) * 128;
    return (uint8_t)(bklm_isqrt((uint32_t)(dx * dx + dy * dy)) / 12);
}

RGB bklm_fire(uint8_t v) {
    return (RGB){.r = bklm_sat8(v * 3), .g = v > 85 ? bklm_sat8((v - 85) * 3) : 0, .b = v > 170 ? bklm_sat8((v - 170) * 3) : 0};
}

uint8_t bklm_steps(uint32_t *acc_ms, uint32_t dt, uint32_t step_ms) {
    *acc_ms += dt;
    const uint32_t n = *acc_ms / step_ms;
    *acc_ms -= n * step_ms;
    return (uint8_t)n;
}

uint32_t bklm_time_left(uint32_t start, uint32_t *ms) {
    const uint32_t elapsed = timer_elapsed32(start);
    if (elapsed >= *ms) {
        *ms = 0;
        return 0;
    }
    return *ms - elapsed;
}

void bklm_dim(RGB *pixels, uint8_t level) {
    if (level == 255) return;
    for (uint16_t i = 0; i < BKLM_COLS * BKLM_ROWS; i++) {
        pixels[i] = (RGB){.r = pixels[i].r * level / 255, .g = pixels[i].g * level / 255, .b = pixels[i].b * level / 255};
    }
}
