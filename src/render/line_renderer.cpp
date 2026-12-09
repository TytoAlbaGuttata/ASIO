#include "asio/render/line_renderer.hpp"

#include "asio/render/canvas.hpp"
#include "asio/render/circle_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace asio {

namespace {

void draw_band_wave(ImageBuffer& target,
                    const SpectrumFrame& frame,
                    float energy,
                    float baseline_y,
                    float max_deflection,
                    std::size_t bin_start,
                    std::size_t bin_end,
                    float thickness,
                    Color color) {
    constexpr int kPoints = 160;
    const float margin_x = static_cast<float>(target.width) * 0.1f;
    const float span_x = static_cast<float>(target.width) - 2.0f * margin_x;

    float prev_x = 0.0f;
    float prev_y = 0.0f;

    for (int i = 0; i < kPoints; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kPoints - 1);
        const float x = margin_x + t * span_x;

        // Enveloppe qui atténue doucement les extrémités
        const float envelope = std::sin(t * std::numbers::pi_v<float>);

        float local_mod = 1.0f;
        if (!frame.bins.empty() && bin_end > bin_start) {
            const std::size_t span = bin_end - bin_start;
            const std::size_t idx = std::min(
                frame.bins.size() - 1,
                bin_start + static_cast<std::size_t>(t * static_cast<float>(span - 1)));
            local_mod = 0.4f + 1.2f * frame.bins[idx];
        }

        const float wave = std::sin(t * 6.0f * std::numbers::pi_v<float>);
        const float y = baseline_y - wave * envelope * max_deflection * energy * local_mod;

        if (i > 0) {
            canvas::draw_line(target, prev_x, prev_y, x, y, thickness, color);
        }
        prev_x = x;
        prev_y = y;
    }
}

} // namespace

void LineRenderer::render(const SpectrumFrame& frame,
                          const RenderConfig& config,
                          ImageBuffer& target) {
    target.clear(config.background_color);

    const float h = static_cast<float>(target.height);
    const float amp = std::max(0.0f, config.amplitude);
    const float max_deflection = h * 0.16f * amp;

    const std::size_t total_bins = frame.bins.size();
    const std::size_t low_end = total_bins / 8;
    const std::size_t mid_end = total_bins / 2;

    draw_band_wave(target,
                   frame,
                   frame.high,
                   h * 0.30f,
                   max_deflection,
                   mid_end,
                   total_bins,
                   config.line_thickness * 0.85f,
                   config.high_color);

    draw_band_wave(target,
                   frame,
                   frame.mid,
                   h * 0.50f,
                   max_deflection,
                   low_end,
                   mid_end,
                   config.line_thickness,
                   config.mid_color);

    draw_band_wave(target,
                   frame,
                   frame.low,
                   h * 0.70f,
                   max_deflection * 1.15f,
                   0,
                   low_end,
                   config.line_thickness * 1.2f,
                   config.low_color);
}

std::unique_ptr<IRenderer> create_renderer(ShapeType shape) {
    switch (shape) {
        case ShapeType::Circle:
            return std::make_unique<CircleRenderer>();
        case ShapeType::Line:
            return std::make_unique<LineRenderer>();
    }
    return std::make_unique<CircleRenderer>();
}

} // namespace asio