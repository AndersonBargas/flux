#pragma once

#include <stdint.h>

#include "u8g2.h"

/* U8g2 canvas that writes the XBM layout used by SolarOS mono frames:
 * row-major, (width + 7) / 8 bytes per row, bit 0 is the leftmost pixel,
 * one means black. The frame buffer must hold width * ((height + 7) / 8)
 * bytes. */
void flux_canvas_setup(u8g2_t *g, uint8_t *frame, int width, int height);
int flux_canvas_stride(int width);
int flux_canvas_bytes(int width, int height);
