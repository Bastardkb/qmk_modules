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

#pragma once

#include <stdbool.h>
#include <stdint.h>

// Argos sub-commands, sent as [ARGOS_CMD_PREFIX, argos_id_coach, sub, request...].
// The reply reuses the request: the index is echoed, then the value follows,
// big-endian. An out-of-range index replies 0.
// Layer 0 and pointer mode 0 (normal) are never timed or counted.
// After set_pip_mode(1), the keyboard pushes unsolicited, one byte each, once on
// enabling and then on every change: layer_changed [highest active layer],
// mods_changed [get_mods() bitmask] and pointer_mode_changed [active mode id].
enum argos_coach_command_id {
    argos_id_coach_get_key_presses          = 0x01,
    argos_id_coach_get_layer_time           = 0x02,
    argos_id_coach_get_pointer_mode_time    = 0x03,
    argos_id_coach_get_combo_trigger        = 0x04,
    argos_id_coach_get_macro_trigger        = 0x05,
    argos_id_coach_reset                    = 0x06,
    argos_id_coach_get_layer_trigger        = 0x07,
    argos_id_coach_get_pointer_mode_trigger = 0x08,
    argos_id_coach_get_breaks               = 0x09,
    argos_id_coach_set_pip_mode             = 0x0A,
    argos_id_coach_layer_changed            = 0x0B,
    argos_id_coach_mods_changed             = 0x0C,
    argos_id_coach_pointer_mode_changed     = 0x0D,
};

// data[0] is the sub-command. Returns true when the reply should be sent.
bool bk_coach_dispatch_command(uint8_t *data);

// Called by Argos on USB reset: the host has to send set_pip_mode(1) again.
void bk_coach_stop_pip(void);
