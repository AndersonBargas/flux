#include "canvas.h"

#include <stddef.h>

static const u8x8_display_info_t *canvas_info;

static u8x8_display_info_t canvas_display_info;

static void canvas_put_pixel(u8g2_t *g, int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)g->width || y >= (int)g->height) {
        return;
    }
    const int stride = flux_canvas_stride((int)g->width);
    uint8_t *row = g->tile_buf_ptr + (size_t)y * (size_t)stride;
    const uint8_t mask = (uint8_t)(1U << (x & 7));
    if (g->draw_color == 1U) {
        row[x >> 3] |= mask;
    } else if (g->draw_color == 0U) {
        row[x >> 3] &= (uint8_t)~mask;
    } else {
        row[x >> 3] ^= mask;
    }
}

/* U8g2 low-level horizontal/vertical line callback. */
static void canvas_hvline(u8g2_t *g, u8g2_uint_t x, u8g2_uint_t y,
                          u8g2_uint_t len, uint8_t dir)
{
    if (dir == 0U) {
        for (u8g2_uint_t i = 0; i < len; i++) {
            canvas_put_pixel(g, (int)x + (int)i, (int)y);
        }
    } else {
        for (u8g2_uint_t i = 0; i < len; i++) {
            canvas_put_pixel(g, (int)x, (int)y + (int)i);
        }
    }
}

static uint8_t canvas_display_cb(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int,
                                 void *arg_ptr)
{
    (void)arg_int;
    (void)arg_ptr;
    if (msg == U8X8_MSG_DISPLAY_SETUP_MEMORY) {
        u8x8->display_info = canvas_info;
        return 1;
    }
    return 1;
}

int flux_canvas_stride(int width)
{
    return (width + 7) / 8;
}

int flux_canvas_bytes(int width, int height)
{
    return flux_canvas_stride(width) * ((height + 7) / 8) * 8;
}

void flux_canvas_setup(u8g2_t *g, uint8_t *frame, int width, int height)
{
    const int stride = flux_canvas_stride(width);
    const int tiles = (height + 7) / 8;
    canvas_display_info = (u8x8_display_info_t){
        .chip_enable_level = 0,
        .chip_disable_level = 1,
        .post_chip_enable_wait_ns = 0,
        .pre_chip_disable_wait_ns = 0,
        .reset_pulse_width_ms = 0,
        .post_reset_wait_ms = 0,
        .sda_setup_time_ns = 0,
        .sck_pulse_width_ns = 0,
        .sck_clock_hz = 1000000UL,
        .spi_mode = 0,
        .i2c_bus_clock_100kHz = 4,
        .data_setup_time_ns = 0,
        .write_pulse_width_ns = 0,
        .tile_width = (uint8_t)stride,
        .tile_height = (uint8_t)tiles,
        .default_x_offset = 0,
        .flipmode_x_offset = 0,
        .pixel_width = (uint16_t)width,
        .pixel_height = (uint16_t)height,
    };
    canvas_info = &canvas_display_info;
    u8g2_SetupDisplay(g, canvas_display_cb, u8x8_dummy_cb, u8x8_dummy_cb,
                      u8x8_dummy_cb);
    u8g2_SetupBuffer(g, frame, (uint8_t)tiles, canvas_hvline, U8G2_R0);
    u8g2_SetFontMode(g, 1);
    u8g2_SetDrawColor(g, 1);
}
