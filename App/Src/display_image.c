/*
 * SPDX-License-Identifier: 0BSD
 */

#include "display_image.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "display_api.h"

#define RGB565_BLACK 0x0000U
#define RGB565_WHITE 0xFFFFU
#define RGB565_RED 0xF800U
#define RGB565_GREEN 0x07E0U
#define RGB565_BLUE 0x001FU
#define RGB565_YELLOW 0xFFE0U
#define RGB565_CYAN 0x07FFU
#define RGB565_MAGENTA 0xF81FU

static const uint16_t s_color_bars[8] = {
    RGB565_BLACK,
    RGB565_WHITE,
    RGB565_RED,
    RGB565_GREEN,
    RGB565_BLUE,
    RGB565_YELLOW,
    RGB565_CYAN,
    RGB565_MAGENTA,
};

static bool display_image_ctx_valid(const display_image_t *ctx)
{
    return (ctx != 0) && (ctx->width > 0U) && (ctx->height > 0U);
}

void display_image_init(display_image_t *ctx, void *panel, uint16_t w, uint16_t h)
{
    if (ctx == 0) {
        return;
    }

    ctx->panel = panel;
    ctx->width = w;
    ctx->height = h;
}

fw_status_t display_image_draw_full_rgb565(display_image_t *ctx, const uint16_t *img_rgb565, size_t pixels)
{
    uint16_t y;

    if (!display_image_ctx_valid(ctx) || (img_rgb565 == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    if (pixels < ((size_t)ctx->width * (size_t)ctx->height)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    for (y = 0; y < ctx->height; y++) {
        uint16_t x;
        for (x = 0; x < ctx->width; x++) {
            uint16_t color = img_rgb565[(size_t)y * (size_t)ctx->width + (size_t)x];
            display_draw_rect((int)x, (int)y, 1, 1, color);
        }
    }

    return FW_STATUS_OK;
}

fw_status_t display_image_draw_rect_rgb565(display_image_t *ctx,
                                           int x,
                                           int y,
                                           int w,
                                           int h,
                                           const uint16_t *img_rgb565,
                                           size_t pixels)
{
    int row;
    int col;

    if (!display_image_ctx_valid(ctx) || (img_rgb565 == 0) || (w <= 0) || (h <= 0) || (x < 0) || (y < 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    if (((x + w) > (int)ctx->width) || ((y + h) > (int)ctx->height)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    if (pixels < ((size_t)w * (size_t)h)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    for (row = 0; row < h; row++) {
        for (col = 0; col < w; col++) {
            uint16_t color = img_rgb565[(size_t)row * (size_t)w + (size_t)col];
            display_draw_rect(x + col, y + row, 1, 1, color);
        }
    }

    return FW_STATUS_OK;
}

fw_status_t display_image_draw_test_pattern_streaming(display_image_t *ctx, int block_rows)
{
    int y;

    if (!display_image_ctx_valid(ctx) || (block_rows <= 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    for (y = 0; y < (int)ctx->height; y += block_rows) {
        int cur_rows = (((int)ctx->height - y) < block_rows) ? ((int)ctx->height - y) : block_rows;
        int r;

        for (r = 0; r < cur_rows; r++) {
            int x;
            for (x = 0; x < (int)ctx->width; x++) {
                int bar = (x * 8) / (int)ctx->width;
                int idx = (bar < 0) ? 0 : ((bar > 7) ? 7 : bar);
                display_draw_rect(x, y + r, 1, 1, s_color_bars[idx]);
            }
        }
    }

    return FW_STATUS_OK;
}
