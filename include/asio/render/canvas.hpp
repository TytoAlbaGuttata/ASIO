#pragma once

#include "asio/core/types.hpp"

namespace asio::canvas {

void blend_pixel(ImageBuffer& buffer, int x, int y, Color color, float coverage);

void draw_ring(ImageBuffer& buffer,
               float cx,
               float cy,
               float radius,
               float thickness,
               Color color);

void draw_line(ImageBuffer& buffer,
               float x0,
               float y0,
               float x1,
               float y1,
               float thickness,
               Color color);

} // namespace asio::canvas