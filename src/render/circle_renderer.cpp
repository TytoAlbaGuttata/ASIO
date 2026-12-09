#include "asio/render/circle_renderer.hpp"

#include "asio/render/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace asio {

void CircleRenderer::render(const SpectrumFrame& frame,
                            const RenderConfig& config,
                            ImageBuffer& target) {
    target.clear(config.background_color);

    const float cx = static_cast<float>(target.width) * 0.5f;
    const float cy = static_cast<float>(target.height) * 0.5f;
    const float min_dim = static_cast<float>(std::min(target.width, target.height));
    const float amp = std::max(0.0f, config.amplitude);

    // Anneau interne : basses fréquences
    const float low_radius = min_dim * (0.14f + 0.11f * frame.low * amp);
    const float low_thickness = config.line_thickness * (1.2f + 0.8f * frame.low);
    canvas::draw_ring(target, cx, cy, low_radius, low_thickness, config.low_color);

    // Anneau intermédiaire : médiums
    const float mid_radius = min_dim * (0.24f + 0.11f * frame.mid * amp);
    canvas::draw_ring(target, cx, cy, mid_radius, config.line_thickness, config.mid_color);

    // Anneau externe : hautes fréquences (onde radiale si les bins sont disponibles)
    const float base_high_radius = min_dim * (0.33f + 0.08f * frame.high * amp);
    if (frame.bins.empty()) {
        canvas::draw_ring(
            target, cx, cy, base_high_radius, config.line_thickness * 0.85f, config.high_color);
        return;
    }

    constexpr int kSegments = 128;
    const std::size_t max_bin = std::max<std::size_t>(1, frame.bins.size() / 2);

    float prev_x = 0.0f;
    float prev_y = 0.0f;
    float first_x = 0.0f;
    float first_y = 0.0f;

    for (int i = 0; i < kSegments; ++i) {
        const float ratio = static_cast<float>(i) / static_cast<float>(kSegments);
        const float angle = ratio * 2.0f * std::numbers::pi_v<float>;

        // Symétrie gauche/droite autour du cercle
        const float folded = (ratio <= 0.5f) ? (ratio * 2.0f) : ((1.0f - ratio) * 2.0f);
        const auto bin_idx = std::min(
            max_bin - 1,
            static_cast<std::size_t>(folded * static_cast<float>(max_bin - 1)));
        const float bin_energy = frame.bins[bin_idx];

        const float r = base_high_radius + min_dim * 0.09f * bin_energy * amp;
        const float x = cx + r * std::cos(angle);
        const float y = cy + r * std::sin(angle);

        if (i == 0) {
            first_x = x;
            first_y = y;
        } else {
            canvas::draw_line(
                target, prev_x, prev_y, x, y, config.line_thickness * 0.85f, config.high_color);
        }
        prev_x = x;
        prev_y = y;
    }

    canvas::draw_line(
        target, prev_x, prev_y, first_x, first_y, config.line_thickness * 0.85f, config.high_color);
}

} // namespace asio