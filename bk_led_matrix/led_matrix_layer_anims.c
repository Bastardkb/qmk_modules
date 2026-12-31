// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_layers.h"

/* Drawn in the layer's Argos colour, except the equaliser. Char art in the
 * painters is row 0 = top, '#' = lit; bklm_top() converts to panel rows. */

/* A new animation is one line here, its enum value, its prototype and its SRC line. */
static void (*const bklm_layer_anims[])(RGB *pixels, RGB c, uint32_t now, uint32_t dt) = {
    [BKLM_LAYER_ANIM_GEAR]      = bklm_layer_anim_gear,
    [BKLM_LAYER_ANIM_NAVARROW]  = bklm_layer_anim_navarrow,
    [BKLM_LAYER_ANIM_EQUALIZER] = bklm_layer_anim_equalizer,
    [BKLM_LAYER_ANIM_HAND]      = bklm_layer_anim_hand,
    [BKLM_LAYER_ANIM_DIGIT]     = bklm_layer_anim_digits,
    [BKLM_LAYER_ANIM_MATH]      = bklm_layer_anim_math,
};

 // TODO this will only work for the Dilemma 3x5, later add Dilemma 4x6
__attribute__((weak)) uint8_t bklm_layer_anim_user(uint8_t layer) {
    switch (PRODUCT_ID){
        case 0x1836: // dilemma 3x5 trackball
        switch(layer) {
            case 1:   return BKLM_LAYER_ANIM_GEAR;
            case 2: return BKLM_LAYER_ANIM_NAVARROW;
            case 3:      return BKLM_LAYER_ANIM_EQUALIZER;
            case 4:    return BKLM_LAYER_ANIM_HAND;
            case 5:    return BKLM_LAYER_ANIM_DIGIT;
            case 6:    return BKLM_LAYER_ANIM_MATH;
            default:               return BKLM_LAYER_ANIM_NONE;
        }
        break;
        case 0x1837: // dilemma 4x6 trackball
        // TODO
            return BKLM_LAYER_ANIM_NONE;
        break;
        default:
            return BKLM_LAYER_ANIM_NONE;
            break;
    }
    return BKLM_LAYER_ANIM_NONE;
}

bool bklm_draw_layer_anim(RGB *pixels) {
    static uint32_t last;
    const uint32_t  now = timer_read32();
    const uint32_t  dt  = MIN(now - last, 200);
    last                = now;

    const uint8_t layer = get_highest_layer(layer_state);
    if (layer == 0) return false;
    const RGB c = bklm_get_active_layer_color();

    const uint8_t anim = bklm_layer_anim_user(layer); /* from the keymap: check it */
    if (anim >= ARRAY_SIZE(bklm_layer_anims) || !bklm_layer_anims[anim]) return false;
    bklm_layer_anims[anim](pixels, c, now, dt);
    return true;
}
