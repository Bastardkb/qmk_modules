/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
*  Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
*  Copyright 2026 Henrik Pejer <mrpejer@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Publicw License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "led_matrix_display.h"
#include "led_matrix_typing.h"

/* What the USB half sends the panel half (RPC_ID_LED_MATRIX_SYNC). Both halves
 * must run the same firmware: a change here needs both reflashed.
 * Everything before dx is sent at once when it changes; add new fields there. */
typedef struct __attribute__((packed)) {
    uint8_t      mode;
    uint8_t      activity;
    uint8_t      style;        /* trackball animation, picked with LED_MATRIX_ANIMATION_NEXT */
    uint8_t      typing_style; /* typing animation, picked with LED_MATRIX_TYPING_NEXT */
    uint8_t      off_s, dim_s; /* bklm_off_s, bklm_dim_s */
    uint8_t      save_seq;     /* bklm_save_seq: a change means the USB half saved */
    uint8_t      idle_cfg;     /* bklm_idle_cfg */
    uint8_t      brightness_cfg; /* bklm_brightness_cfg */
    int16_t      dx, dy;       /* motion since the last delivered message, batched instead */
    uint8_t      n_presses;    /* key presses since the last delivered message, up to 4 */
    bklm_press_t presses[4];
} bklm_sync_t;

bool process_record_bk_led_matrix(uint16_t keycode, keyrecord_t *record);
void process_records_bk_led_matrix_note_last_input(uint16_t keycode, keyrecord_t *record);

/* The bk_pointing_device mode as seen by this half: local on the USB half,
 * synced from it on the other. */
uint8_t bklm_pointer_mode(void);

/* The open radial menu of bk_radimenu; draws nothing without that module. */
void bklm_draw_radial(RGB *pixels);
