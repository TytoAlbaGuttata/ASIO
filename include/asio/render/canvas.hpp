#pragma once

#include "asio/core/types.hpp"

#include <span>

namespace asio::canvas {

void blend_pixel(ImageBuffer& buffer, int x, int y, Color color, float alpha) noexcept;

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color,
                       Color crest_color,
                       float crest_thickness);

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color_bottom,
                       Color fill_color_top,
                       GradientType gradient_type,
                       Color crest_color,
                       float crest_thickness);

} // namespace asio::canvas