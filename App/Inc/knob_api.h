/*
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fw_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t clk;
    uint16_t dt;
    uint16_t sw;
} knob_pins_t;

typedef struct {
    bool enable_pullup;
    bool button_active_low;
    uint32_t button_debounce_ms;
} knob_cfg_t;

typedef struct {
    int8_t delta;
    bool pressed;
    bool released;
    bool clicked;
    int32_t position;
} knob_event_t;

typedef uint8_t (*knob_read_pin_fn)(void *user_ctx, uint16_t pin);
typedef uint32_t (*knob_get_time_ms_fn)(void *user_ctx);
typedef struct {
    knob_read_pin_fn read_pin;
    knob_get_time_ms_fn get_time_ms;
    void *user_ctx;
} knob_io_t;

typedef struct {
    knob_pins_t pins;
    knob_cfg_t cfg;
    knob_io_t io;
    int32_t position;
    int8_t step_acc;
    uint8_t last_ab;
    uint8_t last_sw_level;
    uint32_t last_sw_change_ms;
    bool pressed_latched;
    bool initialized;
} knob_t;

fw_status_t knob_init(knob_t *knob, const knob_pins_t *pins, const knob_cfg_t *cfg, const knob_io_t *io);
fw_status_t knob_poll(knob_t *knob, knob_event_t *event_out);
int32_t knob_get_position(const knob_t *knob);
fw_status_t knob_set_position(knob_t *knob, int32_t position);

#ifdef __cplusplus
}
#endif
