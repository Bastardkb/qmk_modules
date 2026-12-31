// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix.h"
#include "led_matrix_draw.h"

#ifdef COMMUNITY_MODULE_BK_RADIMENU_ENABLE
#    include "bk_radimenu.h"

/*
 * Radial menu: one circle per ring, cut into arcs at the slot borders for up to
 * 4 slots, continuous for more. The selected slot cycles through the hues and
 * turns white when it fires. The ball reaches a circle exactly when that ring
 * becomes selected, and cycles through the hues too.
 */

#define BKLM_RADIAL_OUTER 1408 /* Q8 cells, 5.5: the outermost circle */
#define BKLM_RADIAL_INNER 742  /* 2.9: ring 0 when there are two */
#define BKLM_RADIAL_GAP 192    /* 0.75 cells either side of a slot border */
#define BKLM_RADIAL_HUE_MS 23  /* per hue step: 6 s for the whole wheel */

void bklm_draw_radial(RGB *pixels) {
    const radial_led_t menu   = bk_radimenu_led();
    const bool         fired  = menu.state == RADIAL_LED_FLASH;
    const uint8_t      hue    = (uint8_t)(timer_read32() / BKLM_RADIAL_HUE_MS);
    const RGB          select = fired ? (RGB){.r = 255, .g = 255, .b = 255} : hsv_to_rgb((HSV){.h = hue, .s = 255, .v = 255});
    const int32_t      radii[] = {menu.ring_count > 1 ? BKLM_RADIAL_INNER : BKLM_RADIAL_OUTER, BKLM_RADIAL_OUTER};

    for (uint8_t y = 0; y < BKLM_ROWS; y++) {
        for (uint8_t x = 0; x < BKLM_COLS; x++) {
            const int32_t dx = (2 * x + 1 - BKLM_COLS) * 128; /* Q8, panel centre to cell centre */
            const int32_t dy = (2 * y + 1 - BKLM_ROWS) * 128;
            const int32_t d  = (int32_t)bklm_isqrt((uint32_t)(dx * dx + dy * dy));
            for (uint8_t r = 0; r < menu.ring_count; r++) {
                if (abs(d - radii[r]) >= 128) continue;
                const uint8_t slots = menu.slot_count[r];
                /* x and y swapped: clockwise from up, like the menu. In 1/256 slots
                 * from slot 0's leading border. */
                const uint32_t shift = menu.rotation[r] ? 0 : 128;
                const uint32_t at    = bklm_atan2_8(dx, dy) * slots + shift;
                /* The angle is too coarse to place the gaps, so measure the
                 * distance to the nearest border's line. */
                const uint8_t border = (uint8_t)((int32_t)((at + 128) / 256 * 256 - shift) / slots);
                if (slots <= 4 && abs(dx * bklm_cos8(border) - dy * bklm_sin8(border)) < BKLM_RADIAL_GAP * 127) continue;
                const bool selected = r == menu.ring && at / 256 % slots == menu.slot;
                *bklm_px(pixels, x, y) = selected ? select : (RGB){.r = 80, .g = 80, .b = 80};
            }
        }
    }
    if (fired) return;

    /* Up to 100 the ball crosses the inner circle, past it the gap to the outer one. */
    const int32_t radius = radii[0] * MIN(menu.ball_reach, 100) / 100 + (radii[1] - radii[0]) * MAX(menu.ball_reach - 100, 0) / 100;
    /* Half a turn from the selected slot's hue, so the ball still shows on top of it. */
    const RGB ball = hsv_to_rgb((HSV){.h = (uint8_t)(hue + 128), .s = 255, .v = 255});
    bklm_splat(pixels, BKLM_COLS * 128 + bklm_sin8(menu.ball_angle) * radius / 127, BKLM_ROWS * 128 + bklm_cos8(menu.ball_angle) * radius / 127, ball, 255, false);
}
#else
void bklm_draw_radial(RGB *pixels) {}
#endif
