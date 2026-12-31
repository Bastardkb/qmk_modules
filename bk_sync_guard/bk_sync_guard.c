/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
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

// WARNING: 100% vibecoded. This file was written entirely by an AI
// assistant. Review it before relying on it.

// Rejects corrupted split syncs on the secondary. QMK core sends the layer
// state and rgb_matrix_config to the secondary without a checksum, so a
// garbled packet becomes live and flashes the whole half (wrong layer colours,
// or a junk brightness). The primary sends a CRC of that state in its own RPC;
// the secondary keeps the last state that matched it.
//
// The check runs in matrix_slave_scan_user(), the only hook between the core
// applying the syncs and the frame being drawn. This module takes that user
// hook: a keymap that also defines it fails to link.
//
// Argos enables SPLIT_LAYER_STATE_ENABLE, so the layer state is always synced.

#include QMK_KEYBOARD_H
#include "crc.h"
#include "split_util.h"
#include "transactions.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 1);

#ifdef SPLIT_KEYBOARD

// Same forced resend period as the core syncs; covers a lost CRC byte.
#    ifndef FORCED_SYNC_THROTTLE_MS
#        define FORCED_SYNC_THROTTLE_MS 100
#    endif

// Everything the core syncs without a checksum that can flash the LEDs.
typedef struct {
#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SPLIT)
    rgb_config_t rgb_matrix_config;
    bool         rgb_suspend_state;
#    endif
    layer_state_t layer_state;
    layer_state_t default_layer_state;
} synced_state_t;

static void read_state(synced_state_t *state) {
    // Zero the padding: the CRC covers it.
    memset(state, 0, sizeof(*state));
#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SPLIT)
    state->rgb_matrix_config = rgb_matrix_config;
    state->rgb_suspend_state = rgb_matrix_get_suspend_state();
#    endif
    state->layer_state         = layer_state;
    state->default_layer_state = default_layer_state;
}

static void write_state(const synced_state_t *state) {
#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SPLIT)
    rgb_matrix_config = state->rgb_matrix_config;
    rgb_matrix_set_suspend_state(state->rgb_suspend_state);
#    endif
    // Assigned directly, like the core sync does.
    layer_state         = state->layer_state;
    default_layer_state = state->default_layer_state;
}

// Written by the serial thread; single bytes, so no lock needed.
static volatile uint8_t expected_crc;
static volatile bool    have_expected;

static void crc_handler(uint8_t in_size, const void *in, uint8_t out_size, void *out) {
    if (in_size == 1) {
        expected_crc  = *(const uint8_t *)in;
        have_expected = true;
    }
}

void keyboard_post_init_bk_sync_guard(void) {
    transaction_register_rpc(RPC_ID_SYNC_GUARD, crc_handler);
}

void housekeeping_task_bk_sync_guard(void) {
    if (!is_keyboard_master()) {
        return;
    }
    static uint8_t  sent_crc;
    static uint32_t last_send;
    synced_state_t  state;
    read_state(&state);
    uint8_t crc = crc8(&state, sizeof(state));
    // With the other half unplugged, each send would wait for the transport timeout.
    if ((crc != sent_crc || timer_elapsed32(last_send) >= FORCED_SYNC_THROTTLE_MS) && is_transport_connected() && transaction_rpc_send(RPC_ID_SYNC_GUARD, 1, &crc)) {
        sent_crc  = crc;
        last_send = timer_read32();
    }
}

// A genuine change is rejected until its CRC arrives too, so it shows about one
// loop late. Before the first match (boot) the core's state is left alone.
void matrix_slave_scan_user(void) {
    static synced_state_t last_good;
    static bool           have_last_good;
    synced_state_t        state;
    read_state(&state);

    if (have_expected && crc8(&state, sizeof(state)) == expected_crc) {
        last_good      = state;
        have_last_good = true;
    } else if (have_last_good) {
        write_state(&last_good);
    }
}

#endif
