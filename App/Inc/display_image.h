/*
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fw_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *panel;
    uint16_t width;
    uint16_t height;
} display_image_t;

void display_image_init(display_image_t *ctx, void *panel, uint16_t w, uint16_t h);
fw_status_t display_image_draw_full_rgb565(display_image_t *ctx, const uint16_t *img_rgb565, size_t pixels);
fw_status_t display_image_draw_rect_rgb565(display_image_t *ctx,
                                           int x,
                                           int y,
                                           int w,
                                           int h,
                                           const uint16_t *img_rgb565,
                                           size_t pixels);
fw_status_t display_image_draw_test_pattern_streaming(display_image_t *ctx, int block_rows);

#ifdef __cplusplus
}
#endif
