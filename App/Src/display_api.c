/*
 * SPDX-License-Identifier: 0BSD
 */

#include "display_api.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DISPLAY_LINE_BUF_PIXELS_MAX 320U

#define DISPLAY_COLOR_BLACK 0x0000U
#define DISPLAY_COLOR_WHITE 0xFFFFU
#define DISPLAY_COLOR_RED 0xF800U
#define DISPLAY_COLOR_GREEN 0x07E0U
#define DISPLAY_COLOR_BLUE 0x001FU
#define DISPLAY_COLOR_YELLOW 0xFFE0U

#define ST7789_SWRESET 0x01U
#define ST7789_SLPOUT 0x11U
#define ST7789_COLMOD 0x3AU
#define ST7789_MADCTL 0x36U
#define ST7789_INVON 0x21U
#define ST7789_DISPON 0x29U
#define ST7789_CASET 0x2AU
#define ST7789_RASET 0x2BU
#define ST7789_RAMWR 0x2CU

#define ST7789_MADCTL_MX 0x40U
#define ST7789_MADCTL_MY 0x80U
#define ST7789_MADCTL_MV 0x20U

static uint16_t s_line_buf[DISPLAY_LINE_BUF_PIXELS_MAX];
static uint8_t s_line_buf_be[DISPLAY_LINE_BUF_PIXELS_MAX * 2U];
static uint8_t g_brightness_percent = 50U;

typedef struct {
    bool initialized;
    display_bus_t bus;
    display_cfg_t cfg;
    uint8_t rotation;
    int active_width;
    int active_height;
    int active_x_offset;
    int active_y_offset;
} display_ctx_t;

static display_ctx_t g_disp = {0};

static int max_i32(int a, int b)
{
    return (a > b) ? a : b;
}

static int clampi(int value, int lo, int hi)
{
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

static uint8_t clamp_percent(uint8_t percent)
{
    return (percent > 100U) ? 100U : percent;
}

static uint16_t scale_rgb565(uint16_t color, uint8_t percent)
{
    uint16_t r5 = (uint16_t)((color >> 11) & 0x1FU);
    uint16_t g6 = (uint16_t)((color >> 5) & 0x3FU);
    uint16_t b5 = (uint16_t)(color & 0x1FU);

    r5 = (uint16_t)((r5 * percent) / 100U);
    g6 = (uint16_t)((g6 * percent) / 100U);
    b5 = (uint16_t)((b5 * percent) / 100U);

    return (uint16_t)((r5 << 11) | (g6 << 5) | b5);
}

static fw_status_t write_cmd(uint8_t cmd)
{
    return g_disp.bus.write_cmd(g_disp.bus.user_ctx, cmd);
}

static fw_status_t write_data(const uint8_t *data, size_t len)
{
    return g_disp.bus.write_data(g_disp.bus.user_ctx, data, len);
}

static fw_status_t write_u8_cmd(uint8_t cmd, uint8_t value)
{
    fw_status_t st = write_cmd(cmd);
    if (st != FW_STATUS_OK) {
        return st;
    }
    return write_data(&value, 1U);
}

static void fill_line_buf(uint16_t color, size_t pixels)
{
    size_t i;
    for (i = 0; i < pixels; i++) {
        s_line_buf[i] = color;
    }
}

static void line_to_be(const uint16_t *src, uint8_t *dst, size_t pixels)
{
    size_t i;
    for (i = 0; i < pixels; i++) {
        dst[(2U * i)] = (uint8_t)(src[i] >> 8);
        dst[(2U * i) + 1U] = (uint8_t)(src[i] & 0xFFU);
    }
}

static void calc_viewport_for_rotation(uint8_t rotation, int *width, int *height, int *x_offset, int *y_offset)
{
    uint8_t rot = (uint8_t)(rotation % 4U);

    switch (rot) {
        case DISPLAY_ROTATION_0:
            *width = g_disp.cfg.width;
            *height = g_disp.cfg.height;
            *x_offset = g_disp.cfg.x_offset_0;
            *y_offset = g_disp.cfg.y_offset_0;
            break;
        case DISPLAY_ROTATION_90:
            *width = g_disp.cfg.height;
            *height = g_disp.cfg.width;
            *x_offset = g_disp.cfg.x_offset_90;
            *y_offset = g_disp.cfg.y_offset_90;
            break;
        case DISPLAY_ROTATION_180:
            *width = g_disp.cfg.width;
            *height = g_disp.cfg.height;
            *x_offset = g_disp.cfg.x_offset_180;
            *y_offset = g_disp.cfg.y_offset_180;
            break;
        case DISPLAY_ROTATION_270:
            *width = g_disp.cfg.height;
            *height = g_disp.cfg.width;
            *x_offset = g_disp.cfg.x_offset_270;
            *y_offset = g_disp.cfg.y_offset_270;
            break;
        default:
            *width = g_disp.cfg.width;
            *height = g_disp.cfg.height;
            *x_offset = g_disp.cfg.x_offset_0;
            *y_offset = g_disp.cfg.y_offset_0;
            break;
    }
}

static fw_status_t set_addr_window(int x0, int y0, int x1, int y1)
{
    uint8_t buf[4];
    fw_status_t st;

    st = write_cmd(ST7789_CASET);
    if (st != FW_STATUS_OK) {
        return st;
    }
    buf[0] = (uint8_t)(x0 >> 8);
    buf[1] = (uint8_t)(x0 & 0xFF);
    buf[2] = (uint8_t)(x1 >> 8);
    buf[3] = (uint8_t)(x1 & 0xFF);
    st = write_data(buf, sizeof(buf));
    if (st != FW_STATUS_OK) {
        return st;
    }

    st = write_cmd(ST7789_RASET);
    if (st != FW_STATUS_OK) {
        return st;
    }
    buf[0] = (uint8_t)(y0 >> 8);
    buf[1] = (uint8_t)(y0 & 0xFF);
    buf[2] = (uint8_t)(y1 >> 8);
    buf[3] = (uint8_t)(y1 & 0xFF);
    st = write_data(buf, sizeof(buf));
    if (st != FW_STATUS_OK) {
        return st;
    }

    return write_cmd(ST7789_RAMWR);
}

static const uint8_t *glyph_for_char(char c)
{
    static const uint8_t space[5] = {0x00, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00};
    static const uint8_t dot[5] = {0x00, 0x60, 0x60, 0x00, 0x00};
    static const uint8_t pct[5] = {0x62, 0x64, 0x08, 0x13, 0x23};
    static const uint8_t dash[5] = {0x08, 0x08, 0x08, 0x08, 0x08};

    static const uint8_t n0[5] = {0x3E, 0x51, 0x49, 0x45, 0x3E};
    static const uint8_t n1[5] = {0x00, 0x42, 0x7F, 0x40, 0x00};
    static const uint8_t n2[5] = {0x62, 0x51, 0x49, 0x49, 0x46};
    static const uint8_t n3[5] = {0x22, 0x49, 0x49, 0x49, 0x36};
    static const uint8_t n4[5] = {0x18, 0x14, 0x12, 0x7F, 0x10};
    static const uint8_t n5[5] = {0x2F, 0x49, 0x49, 0x49, 0x31};
    static const uint8_t n6[5] = {0x3E, 0x49, 0x49, 0x49, 0x32};
    static const uint8_t n7[5] = {0x01, 0x01, 0x79, 0x05, 0x03};
    static const uint8_t n8[5] = {0x36, 0x49, 0x49, 0x49, 0x36};
    static const uint8_t n9[5] = {0x26, 0x49, 0x49, 0x49, 0x3E};

    static const uint8_t C_[5] = {0x3E, 0x41, 0x41, 0x41, 0x22};
    static const uint8_t A_[5] = {0x7E, 0x09, 0x09, 0x09, 0x7E};
    static const uint8_t B_[5] = {0x7F, 0x49, 0x49, 0x49, 0x36};
    static const uint8_t H_[5] = {0x7F, 0x08, 0x08, 0x08, 0x7F};
    static const uint8_t L_[5] = {0x7F, 0x40, 0x40, 0x40, 0x40};
    static const uint8_t M_[5] = {0x7F, 0x02, 0x0C, 0x02, 0x7F};
    static const uint8_t P_[5] = {0x7F, 0x09, 0x09, 0x09, 0x06};
    static const uint8_t R_[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
    static const uint8_t T_[5] = {0x01, 0x01, 0x7F, 0x01, 0x01};
    static const uint8_t E_[5] = {0x7F, 0x49, 0x49, 0x49, 0x41};
    static const uint8_t U_[5] = {0x3F, 0x40, 0x40, 0x40, 0x3F};
    static const uint8_t X_[5] = {0x63, 0x14, 0x08, 0x14, 0x63};

    switch (c) {
        case ' ': return space;
        case ':': return colon;
        case '.': return dot;
        case '%': return pct;
        case '-': return dash;
        case '0': return n0;
        case '1': return n1;
        case '2': return n2;
        case '3': return n3;
        case '4': return n4;
        case '5': return n5;
        case '6': return n6;
        case '7': return n7;
        case '8': return n8;
        case '9': return n9;
        case 'A': return A_;
        case 'B': return B_;
        case 'C': return C_;
        case 'H': return H_;
        case 'L': return L_;
        case 'M': return M_;
        case 'P': return P_;
        case 'R': return R_;
        case 'T': return T_;
        case 'U': return U_;
        case 'X': return X_;
        case 'E': return E_;
        default: return space;
    }
}

fw_status_t display_init(const display_bus_t *bus, const display_cfg_t *cfg)
{
    fw_status_t st;
    uint8_t madctl = 0x00U;

    if ((bus == 0) || (cfg == 0) || (bus->write_cmd == 0) || (bus->write_data == 0) ||
        (bus->delay_ms == 0) || (cfg->width <= 0) || (cfg->height <= 0) || (cfg->spi_clock_hz <= 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    if (max_i32(cfg->width, cfg->height) > (int)DISPLAY_LINE_BUF_PIXELS_MAX) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    g_disp.bus = *bus;
    g_disp.cfg = *cfg;
    g_disp.initialized = true;

    if (g_disp.bus.set_reset != 0) {
        g_disp.bus.set_reset(g_disp.bus.user_ctx, false);
        g_disp.bus.delay_ms(g_disp.bus.user_ctx, 20U);
        g_disp.bus.set_reset(g_disp.bus.user_ctx, true);
        g_disp.bus.delay_ms(g_disp.bus.user_ctx, 20U);
    }

    st = write_cmd(ST7789_SWRESET);
    if (st != FW_STATUS_OK) return st;
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 120U);

    st = write_cmd(ST7789_SLPOUT);
    if (st != FW_STATUS_OK) return st;
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 120U);

    st = write_u8_cmd(ST7789_COLMOD, 0x55U);
    if (st != FW_STATUS_OK) return st;

    st = write_u8_cmd(ST7789_MADCTL, madctl);
    if (st != FW_STATUS_OK) return st;

    st = write_cmd(ST7789_INVON);
    if (st != FW_STATUS_OK) return st;

    st = write_cmd(ST7789_DISPON);
    if (st != FW_STATUS_OK) return st;
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 20U);

    display_set_rotation(DISPLAY_ROTATION_0);
    display_backlight_set(80U);
    return FW_STATUS_OK;
}

void display_set_rotation(uint8_t rotation)
{
    uint8_t rot;
    uint8_t madctl;

    if (!g_disp.initialized) {
        return;
    }

    rot = (uint8_t)(rotation % 4U);
    g_disp.rotation = rot;

    switch (rot) {
        case DISPLAY_ROTATION_0: madctl = 0x00U; break;
        case DISPLAY_ROTATION_90: madctl = (uint8_t)(ST7789_MADCTL_MV | ST7789_MADCTL_MX); break;
        case DISPLAY_ROTATION_180: madctl = (uint8_t)(ST7789_MADCTL_MX | ST7789_MADCTL_MY); break;
        case DISPLAY_ROTATION_270: madctl = (uint8_t)(ST7789_MADCTL_MV | ST7789_MADCTL_MY); break;
        default: madctl = 0x00U; break;
    }

    (void)write_u8_cmd(ST7789_MADCTL, madctl);
    calc_viewport_for_rotation(rot,
                               &g_disp.active_width,
                               &g_disp.active_height,
                               &g_disp.active_x_offset,
                               &g_disp.active_y_offset);
}

int display_get_width(void)
{
    return g_disp.initialized ? g_disp.active_width : 0;
}

int display_get_height(void)
{
    return g_disp.initialized ? g_disp.active_height : 0;
}

void *display_get_panel_handle(void)
{
    return g_disp.initialized ? (void *)&g_disp : (void *)0;
}

void display_backlight_set(uint8_t percent)
{
    if ((!g_disp.initialized) || (g_disp.bus.set_backlight == 0)) {
        return;
    }
    g_brightness_percent = clamp_percent(percent);
    g_disp.bus.set_backlight(g_disp.bus.user_ctx, g_brightness_percent);
}

void display_draw_rect(int x, int y, int w, int h, uint16_t rgb565)
{
    int x0;
    int y0;
    int x1;
    int y1;
    int draw_w;
    int row;

    if ((!g_disp.initialized) || (w <= 0) || (h <= 0)) {
        return;
    }

    x0 = clampi(x, 0, g_disp.active_width);
    y0 = clampi(y, 0, g_disp.active_height);
    x1 = clampi(x + w, 0, g_disp.active_width);
    y1 = clampi(y + h, 0, g_disp.active_height);

    if ((x1 <= x0) || (y1 <= y0)) {
        return;
    }

    draw_w = x1 - x0;
    fill_line_buf(scale_rgb565(rgb565, g_brightness_percent), (size_t)draw_w);
    line_to_be(s_line_buf, s_line_buf_be, (size_t)draw_w);

    for (row = y0; row < y1; row++) {
        if (set_addr_window(x0 + g_disp.active_x_offset,
                            row + g_disp.active_y_offset,
                            (x1 - 1) + g_disp.active_x_offset,
                            row + g_disp.active_y_offset) != FW_STATUS_OK) {
            return;
        }
        if (write_data(s_line_buf_be, (size_t)draw_w * 2U) != FW_STATUS_OK) {
            return;
        }
    }
}

void display_fill_color(uint16_t rgb565)
{
    display_draw_rect(0, 0, g_disp.active_width, g_disp.active_height, rgb565);
}

void display_draw_text_minimal(int x, int y, const char *s, uint16_t rgb565)
{
    int cursor_x = x;
    int cursor_y = y;

    if ((!g_disp.initialized) || (s == 0)) {
        return;
    }

    while (*s != '\0') {
        const uint8_t *glyph = glyph_for_char(*s);
        int col;

        for (col = 0; col < 5; col++) {
            uint8_t col_bits = glyph[col];
            int row;
            for (row = 0; row < 7; row++) {
                if ((col_bits & (1U << row)) != 0U) {
                    display_draw_rect(cursor_x + col, cursor_y + row, 1, 1, rgb565);
                }
            }
        }

        cursor_x += 6;
        s++;
    }
}

void display_draw_text_scaled(int x, int y, const char *s, uint16_t rgb565, uint8_t scale)
{
    int cursor_x = x;
    int cursor_y = y;

    if ((!g_disp.initialized) || (s == 0) || (scale == 0U)) {
        return;
    }

    while (*s != '\0') {
        const uint8_t *glyph = glyph_for_char(*s);
        int col;

        for (col = 0; col < 5; col++) {
            uint8_t col_bits = glyph[col];
            int row;
            for (row = 0; row < 7; row++) {
                if ((col_bits & (1U << row)) != 0U) {
                    display_draw_rect(cursor_x + (col * (int)scale),
                                      cursor_y + (row * (int)scale),
                                      (int)scale,
                                      (int)scale,
                                      rgb565);
                }
            }
        }

        cursor_x += (6 * (int)scale);
        s++;
    }
}

void display_self_test(void)
{
    if (!g_disp.initialized) {
        return;
    }

    display_backlight_set(100U);

    display_fill_color(DISPLAY_COLOR_RED);
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 180U);
    display_fill_color(DISPLAY_COLOR_GREEN);
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 180U);
    display_fill_color(DISPLAY_COLOR_BLUE);
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 180U);
    display_fill_color(DISPLAY_COLOR_WHITE);
    g_disp.bus.delay_ms(g_disp.bus.user_ctx, 180U);
    display_fill_color(DISPLAY_COLOR_BLACK);

    display_draw_rect(20,
                      30,
                      max_i32(30, g_disp.active_width / 3),
                      max_i32(30, g_disp.active_height / 4),
                      DISPLAY_COLOR_YELLOW);
    display_draw_text_minimal(12, 12, "TEMP", DISPLAY_COLOR_WHITE);
    display_draw_text_minimal(12, 24, "RH", DISPLAY_COLOR_WHITE);
}
