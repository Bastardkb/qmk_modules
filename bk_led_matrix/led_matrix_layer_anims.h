// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

/* An animation per layer, in place of the static layer stack. The keymap
 * picks one per layer (bklm_layer_anim_user); NONE keeps the layer stack. */

typedef enum {
    BKLM_LAYER_ANIM_NONE,
    BKLM_LAYER_ANIM_GEAR,      /* a spinning gear: settings, function keys */
    BKLM_LAYER_ANIM_NAVARROW,  /* a GPS navigation arrow turning to new headings: navigation */
    BKLM_LAYER_ANIM_EQUALIZER, /* bouncing equaliser bars: media */
    BKLM_LAYER_ANIM_HAND,      /* the pointing-hand cursor wandering and clicking: pointer */
    BKLM_LAYER_ANIM_DIGIT,     /* digits drifting across, "calculating" meme style: numbers */
    BKLM_LAYER_ANIM_MATH,      /* maths glyphs floating and fading, "math lady" style: symbols */
} bklm_layer_anim_t;

/* Defaults to NONE for all layers. */
uint8_t bklm_layer_anim_user(uint8_t layer);

/* Paints the held layer's animation. False on the base layer, or when the
 * layer has no animation (then the layer stack shows instead). */
bool bklm_draw_layer_anim(RGB *pixels);

/* The painters, one per led_matrix_layer_anim_*.c: c is the layer colour, now
 * the frame time, dt the ms since the last frame. All share one signature for
 * the dispatch table, so some ignore c, now or dt. */
void bklm_layer_anim_gear(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
void bklm_layer_anim_navarrow(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
void bklm_layer_anim_equalizer(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
void bklm_layer_anim_hand(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
void bklm_layer_anim_digits(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
void bklm_layer_anim_math(RGB *pixels, RGB c, uint32_t now, uint32_t dt);
