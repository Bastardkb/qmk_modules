// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Block board: the panel tiled with tetromino pieces, all dark. Each press
 * lights a random dark piece: a white flash settling into its colour, then a
 * slow fade back to off. Fast typing fills the board.
 */

#define BLOCK_PIECES 48
#define BLOCK_FADE 3000 /* ms from press to dark */
#define BLOCK_FLASH 80  /* ms */

enum { BLOCK_I, BLOCK_J, BLOCK_L, BLOCK_O, BLOCK_S, BLOCK_T, BLOCK_Z };

static const RGB colours[] = {
    [BLOCK_I] = {.r = 0, .g = 220, .b = 230},   [BLOCK_J] = {.r = 20, .g = 60, .b = 255},  [BLOCK_L] = {.r = 255, .g = 120, .b = 0},
    [BLOCK_O] = {.r = 240, .g = 220, .b = 0},   [BLOCK_S] = {.r = 30, .g = 220, .b = 40},  [BLOCK_T] = {.r = 170, .g = 30, .b = 230},
    [BLOCK_Z] = {.r = 240, .g = 20, .b = 30},
};

/* One fixed tiling, generated once with blocks.js's tiler: the piece owning
 * each cell (rows from the top), and each piece's type. No two edge-touching
 * pieces share a type. */
static const uint8_t owner[BKLM_ROWS][BKLM_COLS] = {
    { 0,  1,  1,  1,  2,  2,  3,  3,  4,  5,  6,  6},
    { 0,  0,  7,  1,  8,  2,  3,  4,  4,  5,  6,  6},
    { 0,  7,  7,  9,  8,  2,  3, 10,  4,  5,  5, 11},
    {12,  7,  9,  9,  8, 13, 14, 10, 10, 15, 11, 11},
    {12, 12, 12,  9,  8, 13, 14, 14, 10, 15, 16, 11},
    {17, 17, 17, 18, 13, 13, 14, 19, 15, 15, 16, 16},
    {17, 20, 18, 18, 21, 21, 22, 19, 23, 23, 23, 16},
    {20, 20, 18, 24, 21, 21, 22, 19, 19, 23, 25, 25},
    {26, 20, 27, 24, 24, 22, 22, 28, 29, 29, 25, 25},
    {26, 26, 27, 24, 30, 31, 31, 28, 28, 29, 29, 32},
    {33, 26, 27, 27, 30, 30, 31, 28, 34, 34, 34, 32},
    {33, 35, 36, 36, 36, 30, 31, 37, 34, 38, 32, 32},
    {33, 35, 35, 39, 36, 40, 40, 37, 41, 38, 38, 42},
    {33, 35, 39, 39, 43, 40, 40, 37, 41, 41, 38, 42},
    {44, 44, 39, 45, 43, 43, 46, 37, 41, 47, 47, 42},
    {44, 44, 45, 45, 45, 43, 46, 46, 46, 47, 47, 42},
};
static const uint8_t piece_type[BLOCK_PIECES] = {
    BLOCK_T, BLOCK_J, BLOCK_L, BLOCK_J, BLOCK_T, BLOCK_L, BLOCK_O, BLOCK_Z,
    BLOCK_I, BLOCK_T, BLOCK_S, BLOCK_T, BLOCK_J, BLOCK_J, BLOCK_T, BLOCK_J,
    BLOCK_S, BLOCK_L, BLOCK_Z, BLOCK_L, BLOCK_T, BLOCK_O, BLOCK_J, BLOCK_T,
    BLOCK_T, BLOCK_O, BLOCK_S, BLOCK_L, BLOCK_T, BLOCK_Z, BLOCK_S, BLOCK_L,
    BLOCK_J, BLOCK_I, BLOCK_L, BLOCK_T, BLOCK_J, BLOCK_I, BLOCK_S, BLOCK_Z,
    BLOCK_O, BLOCK_T, BLOCK_I, BLOCK_S, BLOCK_O, BLOCK_T, BLOCK_J, BLOCK_O,
};

/* Ms since each piece lit, capped at BLOCK_FADE (dark), so a timer wrap can
 * never relight one. */
static uint16_t age[BLOCK_PIECES];

static void light_one(void) {
    uint8_t dark = 0, oldest = 0;
    for (uint8_t i = 0; i < BLOCK_PIECES; i++) {
        if (age[i] >= BLOCK_FADE) dark++;
        if (age[i] > age[oldest]) oldest = i;
    }
    if (!dark) { /* full: relight the oldest */
        age[oldest] = 0;
        return;
    }
    uint8_t pick = (uint8_t)(bklm_rand() % dark);
    for (uint8_t i = 0; i < BLOCK_PIECES; i++) {
        if (age[i] >= BLOCK_FADE && pick-- == 0) {
            age[i] = 0;
            return;
        }
    }
}

static RGB piece_colour(uint8_t piece) {
    const RGB      c = colours[piece_type[piece]];
    const uint32_t a = age[piece];
    if (a < BLOCK_FLASH) { /* white flash settling into the colour */
        return (RGB){.r = (uint8_t)(255 - (255 - c.r) * a / BLOCK_FLASH), .g = (uint8_t)(255 - (255 - c.g) * a / BLOCK_FLASH), .b = (uint8_t)(255 - (255 - c.b) * a / BLOCK_FLASH)};
    }
    /* Stays bright, then fades fast at the end: 1 - gone^2. */
    const uint32_t gone = (a - BLOCK_FLASH) * 255 / (BLOCK_FADE - BLOCK_FLASH);
    return bklm_scale(c, 255 - gone * gone / 255);
}

void bklm_typing_blocks(RGB *pixels, const bklm_typing_t *t) {
    for (uint8_t i = 0; i < BLOCK_PIECES; i++) {
        age[i] = t->fresh ? BLOCK_FADE : (uint16_t)MIN(age[i] + t->dt, BLOCK_FADE);
    }
    for (uint8_t k = 0; k < t->keys; k++) {
        light_one();
    }
    for (uint8_t row = 0; row < BKLM_ROWS; row++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const uint8_t piece = owner[row][x];
            if (age[piece] < BLOCK_FADE) bklm_put(pixels, x, row, piece_colour(piece));
        }
    }
}
