#pragma once

#include "asio/core/types.hpp"

#include <span>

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

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color,
                       Color crest_color,
                       float crest_thickness);

void fill_stacked_radial_band(ImageBuffer& buffer,
                              float cx,
                              float cy,
                              std::span<const float> inner_radii,
                              std::span<const float> outer_radii,
                              Color fill_color,
                              Color crest_color,
                              float crest_thickness);

} // namespace asio::canvas