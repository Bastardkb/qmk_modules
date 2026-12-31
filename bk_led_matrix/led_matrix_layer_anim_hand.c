// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"

/* The "pointer" hand cursor: index finger up, three knuckles, thumb out.
 * '#' is the hand; its outline is worked out from the shape. */
static const char bklm_hand_art[10][8] = {
    "..##...", "..##...", "..##...", "..#####", "..#####", "#.#####", "#######", ".######", "..#####", "..####.",
};

static bool bklm_hand_at(int16_t c, int16_t r) {
    return r >= 0 && r < 10 && c >= 0 && c < 7 && bklm_hand_art[r][c] == '#';
}

/* White hand outlined in the layer colour, wandering; clicks every 1.3 s. */
void bklm_layer_anim_hand(RGB *pixels, RGB c, uint32_t t, uint32_t dt) {
    const uint32_t since = t % 1300;
    const int16_t  ox    = (int16_t)(2 + (bklm_sin8((uint8_t)(t / 11)) * 2 + 127) / 127 - 1);      /* 1..3 */
    const int16_t  oy    = (int16_t)(3 + (bklm_sin8((uint8_t)(t / 7 + 40)) * 2 + 127) / 127 - 1 + (since < 140)); /* 2..4, +1 pressed */

    /* The hand: outline first (cells next to the shape), then the fill. */
    for (int16_t r = -1; r <= 10; r++) {
        for (int16_t k = -1; k <= 7; k++) {
            if (bklm_hand_at(k, r)) {
                bklm_put(pixels, ox + k, oy + r, (RGB){.r = 255, .g = 255, .b = 255});
            } else if (bklm_hand_at(k - 1, r) || bklm_hand_at(k + 1, r) || bklm_hand_at(k, r - 1) || bklm_hand_at(k, r + 1)) {
                bklm_put(pixels, ox + k, oy + r, c);
            }
        }
    }
    /* Click burst: four sparks flying out from just above the fingertip. */
    if (since < 300) {
        const int16_t d = (int16_t)(1 + since / 100), tx = ox + 2, ty = oy - 2;
        const RGB     b = bklm_scale(c, 255 - since * 200 / 300);
        bklm_put(pixels, tx - d, ty, b), bklm_put(pixels, tx + 1 + d, ty, b);
        bklm_put(pixels, tx, ty - d, b), bklm_put(pixels, tx + 1, ty - d, b);
    }
}
