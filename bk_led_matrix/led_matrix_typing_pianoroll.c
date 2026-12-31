// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Piano roll: each press sends a 2-cell bar up the panel column of its key,
 * coloured by that column; Space is a wide white bar.
 */

#define BKLM_NOTES 48 /* 17 presses/s x 2.6 s to cross the panel */
#define BKLM_NOTE_LEN 2
#define BKLM_NOTE_SPEED 7 /* cells per second */

typedef struct {
    int16_t y;   /* Q8 cells, bottom end of the bar */
    uint8_t col; /* leftmost column */
    uint8_t w;   /* width in cells; 0 = free slot */
} bklm_note_t;

void bklm_typing_pianoroll(RGB *pixels, const bklm_typing_t *t) {
    static bklm_note_t notes[BKLM_NOTES];

    if (t->fresh) memset(notes, 0, sizeof(notes));

    for (uint8_t k = 0; k < t->keys; k++) {
        for (uint8_t i = 0; i < BKLM_NOTES; i++) {
            if (notes[i].w) continue;
            const bool space = t->presses[k].kind == BKLM_KEY_SPACE;
            notes[i]         = (bklm_note_t){.y = -BKLM_NOTE_LEN * 256, .col = space ? 3 : t->presses[k].col, .w = space ? 6 : 1};
            break;
        }
    }

    const int16_t step = (int16_t)(BKLM_NOTE_SPEED * 256 * t->dt / 1000);
    for (uint8_t i = 0; i < BKLM_NOTES; i++) {
        bklm_note_t *n = &notes[i];
        if (!n->w) continue;
        n->y += step;
        if (n->y > BKLM_ROWS * 256) {
            n->w = 0;
            continue;
        }
        const RGB     c    = n->w > 1 ? (RGB){.r = 255, .g = 255, .b = 255} : hsv_to_rgb((HSV){.h = (uint8_t)(n->col * 64 / 3), .s = 255, .v = 255});
        const int16_t y0   = (n->y + 1024) / 256 - 4; /* floor, y can be negative */
        const uint8_t frac = (uint8_t)(n->y & 255);
        /* Partial cells at both ends, so the bar glides rather than steps. */
        for (uint8_t dy = 0; dy <= BKLM_NOTE_LEN; dy++) {
            const uint8_t level = dy == 0 ? 255 - frac : dy == BKLM_NOTE_LEN ? frac : 255;
            for (uint8_t dx = 0; dx < n->w; dx++) {
                RGB *p = bklm_top(pixels, n->col + dx, BKLM_ROWS - 1 - (y0 + dy));
                if (p) bklm_add(p, c, level);
            }
        }
    }
}
