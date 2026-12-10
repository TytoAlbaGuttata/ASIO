#include "asio/render/circle_renderer.hpp"

#include "asio/render/canvas.hpp"
#include "asio/render/line_renderer.hpp"
#include "asio/render/renderer.hpp"
#include "render_utils.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <stdexcept>
namespace asio {

void CircleRenderer::render(const SpectrumFrame& frame,
                            const RenderConfig& config,
                            ImageBuffer& buffer) {
    render_detail::validate_frame_and_buffer(frame, config, buffer);
    buffer.clear(config.background_color);

    const float cx = static_cast<float>(config.width) * 0.5f;
    const float cy = static_cast<float>(config.height) * 0.5f;
    const float min_dim = static_cast<float>(std::min(config.width, config.height));

    const auto low_pts = render_detail::sample_band_control_points(
        frame.bins, 0.0f, 0.25f, config.low_spikes, frame.low, frame.punch, config.amplitude);
    const auto mid_pts = render_detail::sample_band_control_points(
        frame.bins, 0.20f, 0.65f, config.mid_spikes, frame.mid, frame.punch * 0.4f, config.amplitude);
    const auto high_pts = render_detail::sample_band_control_points(frame.bins,
                                                                    0.55f,
                                                                    1.0f,
                                                                    config.high_spikes,
                                                                    frame.high,
                                                                    frame.punch * 0.2f,
                                                                    config.amplitude);

    constexpr int kAngularSamples = 720;
    constexpr float kTwoPi = 2.0f * static_cast<float>(std::numbers::pi);
    const float angle_offset = static_cast<float>(frame.timestamp) * config.rotation_speed;

    const float base_low_r =
        min_dim * (0.09f + 0.06f * std::clamp(frame.low * config.amplitude, 0.0f, 1.5f) +
                   0.03f * frame.punch);

    std::array<float, kAngularSamples> r_low{};
    std::array<float, kAngularSamples> r_mid{};
    std::array<float, kAngularSamples> r_high{};
    float max_outer_r = 0.0f;

    for (int i = 0; i < kAngularSamples; ++i) {
        const float theta = (static_cast<float>(i) / static_cast<float>(kAngularSamples)) * kTwoPi;
        const float u = (theta - angle_offset) / kTwoPi;

        const float lv = render_detail::eval_closed_catmull_rom(low_pts, u);
        const float mv = render_detail::eval_closed_catmull_rom(mid_pts, u);
        const float hv = render_detail::eval_closed_catmull_rom(high_pts, u);

        const float rl = base_low_r + min_dim * 0.085f * lv;
        const float rm = rl + min_dim * (0.045f + 0.095f * mv);
        const float rh = rm + min_dim * (0.035f + 0.085f * hv);

        const auto idx = static_cast<std::size_t>(i);
        r_low[idx] = rl;
        r_mid[idx] = rm;
        r_high[idx] = rh;
        max_outer_r = std::max(max_outer_r, rh);
    }

    const float half_crest = std::max(0.0f, config.line_thickness * 0.5f);
    const float bound_r = max_outer_r + half_crest + 2.0f;

    const int x_min = std::max(0, static_cast<int>(std::floor(cx - bound_r)));
    const int x_max = std::min(config.width - 1, static_cast<int>(std::ceil(cx + bound_r)));
    const int y_min = std::max(0, static_cast<int>(std::floor(cy - bound_r)));
    const int y_max = std::min(config.height - 1, static_cast<int>(std::ceil(cy + bound_r)));

    const Color low_crest =
        render_detail::lerp_color(config.low_color_end, Color{255, 255, 255, 255}, 0.25f);
    const Color mid_crest =
        render_detail::lerp_color(config.mid_color_end, Color{255, 255, 255, 255}, 0.25f);
    const Color high_crest =
        render_detail::lerp_color(config.high_color_end, Color{255, 255, 255, 255}, 0.25f);

    const float inv_height = 1.0f / static_cast<float>(config.height);

    for (int y = y_min; y <= y_max; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        const float dy = py - cy;
        const float vert_t = std::clamp(1.0f - py * inv_height, 0.0f, 1.0f);

        for (int x = x_min; x <= x_max; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float dx = px - cx;
            const float dist = std::hypot(dx, dy);

            float theta = std::atan2(dy, dx);
            if (theta < 0.0f) {
                theta += kTwoPi;
            }
            const float f_idx = (theta / kTwoPi) * static_cast<float>(kAngularSamples);
            const int idx0 = static_cast<int>(f_idx) % kAngularSamples;
            const int idx1 = (idx0 + 1) % kAngularSamples;
            const float frac = f_idx - std::floor(f_idx);

            const auto i0 = static_cast<std::size_t>(idx0);
            const auto i1 = static_cast<std::size_t>(idx1);
            const float rl = r_low[i0] * (1.0f - frac) + r_low[i1] * frac;
            const float rm = r_mid[i0] * (1.0f - frac) + r_mid[i1] * frac;
            const float rh = r_high[i0] * (1.0f - frac) + r_high[i1] * frac;

            if (dist > rh + half_crest + 1.5f) {
                continue;
            }

            auto draw_disk = [&](float radius,
                                 float inner_r,
                                 Color c_start,
                                 Color c_end,
                                 Color crest) {
                const float cov =
                    1.0f - render_detail::smoothstep(radius - 0.75f, radius + 0.75f, dist);
                if (cov <= 0.0f) {
                    return;
                }

                float grad_t = 0.0f;
                if (config.gradient_type == GradientType::Radial) {
                    grad_t = std::clamp(
                        (dist - inner_r) / std::max(1.0f, radius - inner_r), 0.0f, 1.0f);
                } else if (config.gradient_type == GradientType::Vertical) {
                    grad_t = vert_t;
                }

                Color col = render_detail::lerp_color(c_start, c_end, grad_t);
                if (half_crest > 0.0f) {
                    const float d_edge = std::abs(dist - radius);
                    if (d_edge <= half_crest + 0.75f) {
                        const float c_alpha =
                            1.0f - render_detail::smoothstep(
                                       half_crest - 0.5f, half_crest + 0.75f, d_edge);
                        col = render_detail::lerp_color(col, crest, c_alpha * 0.75f);
                    }
                }
                canvas::blend_pixel(buffer, x, y, col, cov);
            };

            draw_disk(rh, rm, config.high_color, config.high_color_end, high_crest);
            draw_disk(rm, rl, config.mid_color, config.mid_color_end, mid_crest);
            draw_disk(rl, 0.0f, config.low_color, config.low_color_end, low_crest);
        }
    }
}

std::unique_ptr<IRenderer> create_renderer(ShapeType shape) {
    switch (shape) {
        case ShapeType::Circle:
            return std::make_unique<CircleRenderer>();
        case ShapeType::Line:
            return std::make_unique<LineRenderer>();
    }
    throw std::invalid_argument("Unsupported shape type");
}

} // namespace asio