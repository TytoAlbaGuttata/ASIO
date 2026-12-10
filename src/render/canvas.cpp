#include "asio/render/canvas.hpp"

#include "render_utils.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace asio::canvas {

void blend_pixel(ImageBuffer& buffer, int x, int y, Color color, float alpha) noexcept {
    if (x < 0 || x >= buffer.width || y < 0 || y >= buffer.height) {
        return;
    }
    const float a = std::clamp(alpha, 0.0f, 1.0f) * (static_cast<float>(color.a) / 255.0f);
    if (a <= 0.0f) {
        return;
    }

    const Color dst = buffer.get_pixel(x, y);
    const float inv_a = 1.0f - a;
    const auto blend_chan = [a, inv_a](uint8_t src_c, uint8_t dst_c) -> uint8_t {
        const float v = static_cast<float>(src_c) * a + static_cast<float>(dst_c) * inv_a;
        return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L));
    };

    buffer.set_pixel(x,
                     y,
                     Color{blend_chan(color.r, dst.r),
                           blend_chan(color.g, dst.g),
                           blend_chan(color.b, dst.b),
                           255});
}

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color,
                       Color crest_color,
                       float crest_thickness) {
    fill_stacked_band(buffer,
                      top_y,
                      bottom_y,
                      fill_color,
                      fill_color,
                      GradientType::None,
                      crest_color,
                      crest_thickness);
}

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color_bottom,
                       Color fill_color_top,
                       GradientType gradient_type,
                       Color crest_color,
                       float crest_thickness) {
    buffer.validate();
    const auto w = static_cast<std::size_t>(buffer.width);
    if (top_y.size() != w || bottom_y.size() != w) {
        throw std::invalid_argument("Band profile arrays must match buffer width");
    }

    const float cx = static_cast<float>(buffer.width) * 0.5f;
    const float cy = static_cast<float>(buffer.height) * 0.5f;
    const float max_radial = std::max(1.0f, std::hypot(cx, cy));
    const float half_crest = std::max(0.0f, crest_thickness * 0.5f);

    for (int x = 0; x < buffer.width; ++x) {
        const float top = top_y[static_cast<std::size_t>(x)];
        const float bot = bottom_y[static_cast<std::size_t>(x)];
        if (bot <= top) {
            continue;
        }

        const int y_start = std::max(0, static_cast<int>(std::floor(top - 1.5f)));
        const int y_end = std::min(buffer.height - 1, static_cast<int>(std::ceil(bot + 1.5f)));
        const float band_height = std::max(1.0f, bot - top);

        for (int y = y_start; y <= y_end; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const float top_cov = render_detail::smoothstep(top - 0.75f, top + 0.75f, py);
            const float bot_cov = 1.0f - render_detail::smoothstep(bot - 0.75f, bot + 0.75f, py);
            const float coverage = top_cov * bot_cov;
            if (coverage <= 0.0f) {
                continue;
            }

            float grad_t = 0.0f;
            if (gradient_type == GradientType::Vertical) {
                grad_t = std::clamp((bot - py) / band_height, 0.0f, 1.0f);
            } else if (gradient_type == GradientType::Radial) {
                const float px = static_cast<float>(x) + 0.5f;
                grad_t = std::clamp(std::hypot(px - cx, py - cy) / max_radial, 0.0f, 1.0f);
            }

            Color pixel_color = render_detail::lerp_color(fill_color_bottom, fill_color_top, grad_t);
            if (half_crest > 0.0f) {
                const float dist_crest = std::abs(py - top);
                if (dist_crest <= half_crest + 0.75f) {
                    const float crest_alpha =
                        1.0f - render_detail::smoothstep(half_crest - 0.5f, half_crest + 0.75f, dist_crest);
                    pixel_color = render_detail::lerp_color(pixel_color, crest_color, crest_alpha * 0.75f);
                }
            }

            blend_pixel(buffer, x, y, pixel_color, coverage);
        }
    }
}

} // namespace asio::canvas