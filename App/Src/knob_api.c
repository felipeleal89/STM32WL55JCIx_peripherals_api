/*
 * SPDX-License-Identifier: 0BSD
 */

#include "knob_api.h"

#include <string.h>

#define KNOB_DEFAULT_DEBOUNCE_MS 30U

static uint8_t knob_read_ab(const knob_t *knob)
{
    uint8_t clk = (uint8_t)(knob->io.read_pin(knob->io.user_ctx, knob->pins.clk) & 0x01U);
    uint8_t dt = (uint8_t)(knob->io.read_pin(knob->io.user_ctx, knob->pins.dt) & 0x01U);
    return (uint8_t)((clk << 1) | dt);
}

static uint8_t knob_read_sw(const knob_t *knob)
{
    return (uint8_t)(knob->io.read_pin(knob->io.user_ctx, knob->pins.sw) & 0x01U);
}

fw_status_t knob_init(knob_t *knob, const knob_pins_t *pins, const knob_cfg_t *cfg, const knob_io_t *io)
{
    knob_cfg_t local_cfg;

    if ((knob == 0) || (pins == 0) || (io == 0) || (io->read_pin == 0) || (io->get_time_ms == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    memset(knob, 0, sizeof(*knob));
    knob->pins = *pins;
    knob->io = *io;

    local_cfg.enable_pullup = true;
    local_cfg.button_active_low = true;
    local_cfg.button_debounce_ms = KNOB_DEFAULT_DEBOUNCE_MS;

    if (cfg != 0) {
        local_cfg = *cfg;
        if (local_cfg.button_debounce_ms == 0U) {
            local_cfg.button_debounce_ms = KNOB_DEFAULT_DEBOUNCE_MS;
        }
    }

    knob->cfg = local_cfg;
    knob->last_ab = knob_read_ab(knob);
    knob->last_sw_level = knob_read_sw(knob);
    knob->last_sw_change_ms = knob->io.get_time_ms(knob->io.user_ctx);
    knob->initialized = true;
    return FW_STATUS_OK;
}

fw_status_t knob_poll(knob_t *knob, knob_event_t *event_out)
{
    static const int8_t transition_table[16] = {
        0, -1, 1, 0,
        1, 0, 0, -1,
        -1, 0, 0, 1,
        0, 1, -1, 0,
    };

    uint8_t ab;
    uint8_t idx;
    uint8_t raw_sw;
    uint32_t now_ms;

    if ((knob == 0) || (event_out == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }
    if (!knob->initialized) {
        return FW_STATUS_ERR_INVALID_STATE;
    }

    memset(event_out, 0, sizeof(*event_out));

    ab = knob_read_ab(knob);
    idx = (uint8_t)((knob->last_ab << 2) | ab);
    knob->step_acc = (int8_t)(knob->step_acc + transition_table[idx]);
    knob->last_ab = ab;

    if (knob->step_acc >= 4) {
        knob->position++;
        event_out->delta = 1;
        knob->step_acc = 0;
    } else if (knob->step_acc <= -4) {
        knob->position--;
        event_out->delta = -1;
        knob->step_acc = 0;
    }

    raw_sw = knob_read_sw(knob);
    now_ms = knob->io.get_time_ms(knob->io.user_ctx);

    if (raw_sw != knob->last_sw_level) {
        if ((now_ms - knob->last_sw_change_ms) >= knob->cfg.button_debounce_ms) {
            bool is_pressed;

            knob->last_sw_level = raw_sw;
            knob->last_sw_change_ms = now_ms;

            is_pressed = knob->cfg.button_active_low ? (raw_sw == 0U) : (raw_sw != 0U);
            if (is_pressed) {
                knob->pressed_latched = true;
                event_out->pressed = true;
            } else {
                event_out->released = true;
                event_out->clicked = knob->pressed_latched;
                knob->pressed_latched = false;
            }
        }
    }

    event_out->position = knob->position;
    return FW_STATUS_OK;
}

int32_t knob_get_position(const knob_t *knob)
{
    if ((knob == 0) || (!knob->initialized)) {
        return 0;
    }
    return knob->position;
}

fw_status_t knob_set_position(knob_t *knob, int32_t position)
{
    if (knob == 0) {
        return FW_STATUS_ERR_INVALID_ARG;
    }
    if (!knob->initialized) {
        return FW_STATUS_ERR_INVALID_STATE;
    }

    knob->position = position;
    return FW_STATUS_OK;
}
