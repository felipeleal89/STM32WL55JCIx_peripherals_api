/*
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fw_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t sck;
    uint16_t mosi;
    uint16_t cs;
    uint16_t dc;
    uint16_t reset;
    uint16_t backlight;
} display_pins_t;

typedef struct {
    int width;
    int height;
    int x_offset_0;
    int y_offset_0;
    int x_offset_90;
    int y_offset_90;
    int x_offset_180;
    int y_offset_180;
    int x_offset_270;
    int y_offset_270;
    int spi_clock_hz;
} display_cfg_t;

typedef fw_status_t (*display_write_cmd_fn)(void *user_ctx, uint8_t cmd);
typedef fw_status_t (*display_write_data_fn)(void *user_ctx, const uint8_t *data, size_t len);
typedef void (*display_set_reset_fn)(void *user_ctx, bool level);
typedef void (*display_set_backlight_fn)(void *user_ctx, uint8_t percent);
typedef void (*display_delay_ms_fn)(void *user_ctx, uint32_t delay_ms);

typedef struct {
    display_write_cmd_fn write_cmd;
    display_write_data_fn write_data;
    display_set_reset_fn set_reset;
    display_set_backlight_fn set_backlight;
    display_delay_ms_fn delay_ms;
    void *user_ctx;
} display_bus_t;

#define DISPLAY_ROTATION_0 0U
#define DISPLAY_ROTATION_90 1U
#define DISPLAY_ROTATION_180 2U
#define DISPLAY_ROTATION_270 3U

fw_status_t display_init(const display_bus_t *bus, const display_cfg_t *cfg);
void display_set_rotation(uint8_t rotation);
int display_get_width(void);
int display_get_height(void);
void *display_get_panel_handle(void);
void display_backlight_set(uint8_t percent);
void display_fill_color(uint16_t rgb565);
void display_draw_rect(int x, int y, int w, int h, uint16_t rgb565);
void display_draw_text_minimal(int x, int y, const char *s, uint16_t rgb565);
void display_draw_text_scaled(int x, int y, const char *s, uint16_t rgb565, uint8_t scale);
void display_self_test(void);

#ifdef __cplusplus
}
#endif
