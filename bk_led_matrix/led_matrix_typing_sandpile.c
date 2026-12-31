// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Sand pile: each key drops a grain onto a heap. Where the heap gets too steep
 * a grain slips downhill, one step at a time, so avalanches run visibly; grains
 * off the edge are lost. In long pauses the wind wears the peak down.
 */

#define BKLM_SAND_GRAINS 16 /* falling at once: 17 presses/s for ~0.9 s */
#define BKLM_SAND_SLOPE 2   /* max height step between neighbours */
#define BKLM_SAND_SLIP_MS 40
#define BKLM_SAND_ERODE_MS 500

typedef struct {
    uint8_t h;    /* grains in the column */
    uint8_t glow; /* top cell towards white, 0..255 */
} bklm_sand_col_t;

typedef struct {
    uint8_t  x;
    uint16_t y; /* Q8 cells */
} bklm_grain_t;

static bklm_sand_col_t cols[BKLM_COLS];
static bklm_grain_t    grains[BKLM_SAND_GRAINS];
static uint8_t         grain_count;
static uint32_t        slip_acc, erode_acc;

/* Moves one grain one step downhill; false when the heap is stable. */
static bool slip(void) {
    uint8_t order[BKLM_COLS];
    for (uint8_t i = 0; i < BKLM_COLS; i++) {
        const uint8_t j = (uint8_t)(bklm_rand() % (i + 1u)); /* inside-out Fisher-Yates */
        order[i]        = i; /* so j == i reads a set value */
        order[i]        = order[j];
        order[j]        = i;
    }
    for (uint8_t i = 0; i < BKLM_COLS; i++) {
        const uint8_t x     = order[i];
        const int8_t  first = (bklm_rand() & 1) ? -1 : 1;
        for (int8_t d = first, k = 0; k < 2; d = (int8_t)-d, k++) {
            const int8_t  n    = (int8_t)(x + d);
            const bool    off  = n < 0 || n >= BKLM_COLS;
            const uint8_t next = off ? 0 : cols[n].h;
            if (cols[x].h <= next + BKLM_SAND_SLOPE) continue;
            cols[x].h--;
            cols[x].glow = 255;
            if (!off) {
                cols[n].h++;
                cols[n].glow = 255;
            }
            return true;
        }
    }
    return false;
}

void bklm_typing_sandpile(RGB *pixels, const bklm_typing_t *t) {
    if (t->fresh) {
        memset(cols, 0, sizeof(cols));
        grain_count = 0;
        slip_acc    = 0;
        erode_acc   = 0;
    }

    for (uint8_t i = 0; i < t->keys && grain_count < BKLM_SAND_GRAINS; i++) {
        /* Three randoms summed: a rough bell over columns 3..8. */
        const uint32_t r   = bklm_rand();
        const uint32_t sum = (r & 255) + ((r >> 8) & 255) + ((r >> 16) & 255);
        grains[grain_count++] = (bklm_grain_t){.x = (uint8_t)(3 + sum / 128), .y = BKLM_ROWS * 256};
    }

    /* 18 cells/s; a grain lands on its column's top and is gone. */
    const int32_t fall = (int32_t)(18 * 256 * t->dt / 1000);
    for (uint8_t i = grain_count; i-- > 0;) {
        bklm_grain_t    *g = &grains[i];
        bklm_sand_col_t *c = &cols[g->x];
        const int32_t    y = (int32_t)g->y - fall;
        if (y > c->h * 256) {
            g->y = (uint16_t)y;
            continue;
        }
        if (c->h < BKLM_ROWS) c->h++;
        c->glow = 255;
        *g      = grains[--grain_count];
    }

    for (uint8_t n = bklm_steps(&slip_acc, t->dt, BKLM_SAND_SLIP_MS); n > 0; n--) {
        if (!slip()) {
            slip_acc = 0; /* stable: the next slip waits a full step */
            break;
        }
    }

    if (t->since_ms > 2000) {
        for (uint8_t n = bklm_steps(&erode_acc, t->dt, BKLM_SAND_ERODE_MS); n > 0; n--) {
            uint8_t top = 0;
            for (uint8_t x = 1; x < BKLM_COLS; x++) {
                if (cols[x].h > cols[top].h) top = x;
            }
            if (cols[top].h) cols[top].h--;
        }
    } else {
        erode_acc = 0;
    }

    const RGB sand = {.r = 230, .g = 180, .b = 90};
    for (uint8_t x = 0; x < BKLM_COLS; x++) {
        bklm_sand_col_t *c = &cols[x];
        c->glow            = (uint8_t)(c->glow * 250u / (250u + t->dt)); /* ~exp(-4 dt), reaches 0 */
        for (uint8_t y = 0; y < c->h; y++) {
            RGB p = bklm_scale(sand, 153 + 51 * ((x * 7u + y * 13u) % 3)); /* fixed grain texture */
            if (y == c->h - 1) p = bklm_towards_white(p, c->glow);
            *bklm_px(pixels, x, y) = p;
        }
    }
    for (uint8_t i = 0; i < grain_count; i++) {
        *bklm_px(pixels, grains[i].x, (uint8_t)(grains[i].y >> 8)) = (RGB){.r = 255, .g = 230, .b = 160};
    }
}
