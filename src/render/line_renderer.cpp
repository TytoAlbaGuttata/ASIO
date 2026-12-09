#include "asio/render/line_renderer.hpp"

#include "asio/render/canvas.hpp"
#include "asio/render/circle_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace asio {

namespace {

Color scale_color(Color c, float factor) {
    auto scale = [factor](uint8_t channel) -> uint8_t {
        return static_cast<uint8_t>(
            std::clamp(static_cast<float>(channel) * factor, 0.0f, 255.0f));
    };
    return Color{scale(c.r), scale(c.g), scale(c.b), 255};
}

float catmull_rom(float p0, float p1, float p2, float p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

std::vector<float> build_smooth_wave_thickness(int width,
                                               int control_points,
                                               std::size_t seed,
                                               float base_thickness,
                                               float max_spike_height,
                                               float band_energy,
                                               const std::vector<float>& bins,
                                               std::size_t bin_start,
                                               std::size_t bin_end) {
    const int n = std::max(6, control_points);
    std::vector<float> ctrl(static_cast<std::size_t>(n), base_thickness);

    const bool has_bins = !bins.empty() && bin_end > bin_start;
    const std::size_t span = has_bins ? (bin_end - bin_start) : 1;

    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);

        // Distribution non répétitive des fréquences sur toute la largeur
        float spec = band_energy;
        if (has_bins) {
            const std::size_t stride = (span > 7) ? 7 : 1;
            const std::size_t offset = (static_cast<std::size_t>(i) * stride + seed) % span;
            spec = 0.30f * band_energy + 0.70f * bins[bin_start + offset];
        }

        // Alternance organique entre crêtes et creux de hauteurs variées
        const bool is_crest = (i % 2 == 1);
        const float macro =
            0.75f + 0.25f * std::sin(u * 3.0f * std::numbers::pi_v<float> + static_cast<float>(seed));
        const float contour = is_crest
                                  ? (0.65f + 0.35f * macro)
                                  : (0.18f + 0.22f * std::cos(u * 5.0f * std::numbers::pi_v<float>));

        const float shaped = std::pow(std::clamp(spec, 0.0f, 1.2f), 1.25f);
        ctrl[static_cast<std::size_t>(i)] =
            base_thickness + max_spike_height * shaped * contour;
    }

    // Interpolation Catmull-Rom pour des pics arrondis et continus
    std::vector<float> profile(static_cast<std::size_t>(width), base_thickness);
    const float step = static_cast<float>(n - 1) / static_cast<float>(std::max(1, width - 1));

    for (int x = 0; x < width; ++x) {
        const float pos = static_cast<float>(x) * step;
        const int idx = std::min(n - 2, static_cast<int>(pos));
        const float frac = pos - static_cast<float>(idx);

        const float p0 = ctrl[static_cast<std::size_t>(std::max(0, idx - 1))];
        const float p1 = ctrl[static_cast<std::size_t>(idx)];
        const float p2 = ctrl[static_cast<std::size_t>(std::min(n - 1, idx + 1))];
        const float p3 = ctrl[static_cast<std::size_t>(std::min(n - 1, idx + 2))];

        profile[static_cast<std::size_t>(x)] =
            std::max(base_thickness * 0.85f, catmull_rom(p0, p1, p2, p3, frac));
    }

    return profile;
}

} // namespace

void LineRenderer::render(const SpectrumFrame& frame,
                          const RenderConfig& config,
                          ImageBuffer& target) {
    target.clear(config.background_color);

    const int w = target.width;
    const float h = static_cast<float>(target.height);
    const float amp = std::max(0.0f, config.amplitude);

    const std::size_t total_bins = frame.bins.size();
    const std::size_t low_end = total_bins / 4;
    const std::size_t mid_end = (total_bins * 2) / 3;

    const float punch_lift = h * 0.095f * frame.punch * amp;

    const auto low_thick = build_smooth_wave_thickness(
        w,
        42,
        1,
        h * 0.085f + punch_lift,
        h * 0.23f * amp,
        frame.low,
        frame.bins,
        0,
        low_end);

    const auto mid_thick = build_smooth_wave_thickness(
        w,
        58,
        5,
        h * 0.075f,
        h * 0.21f * amp,
        frame.mid,
        frame.bins,
        low_end,
        mid_end);

    const auto high_thick = build_smooth_wave_thickness(
        w,
        74,
        11,
        h * 0.055f,
        h * 0.19f * amp,
        frame.high,
        frame.bins,
        mid_end,
        total_bins);

    std::vector<float> y_floor(static_cast<std::size_t>(w), h);
    std::vector<float> y_low(static_cast<std::size_t>(w));
    std::vector<float> y_mid(static_cast<std::size_t>(w));
    std::vector<float> y_high(static_cast<std::size_t>(w));

    for (int x = 0; x < w; ++x) {
        const auto idx = static_cast<std::size_t>(x);
        y_low[idx] = std::max(0.0f, y_floor[idx] - low_thick[idx]);
        y_mid[idx] = std::max(0.0f, y_low[idx] - mid_thick[idx]);
        y_high[idx] = std::max(0.0f, y_mid[idx] - high_thick[idx]);
    }

    const float crest_w = std::max(1.5f, config.line_thickness * 0.45f);

    canvas::fill_stacked_band(target,
                              y_low,
                              y_floor,
                              scale_color(config.low_color, 0.88f),
                              scale_color(config.low_color, 1.15f),
                              crest_w);
    canvas::fill_stacked_band(target,
                              y_mid,
                              y_low,
                              scale_color(config.mid_color, 0.88f),
                              scale_color(config.mid_color, 1.15f),
                              crest_w);
    canvas::fill_stacked_band(target,
                              y_high,
                              y_mid,
                              scale_color(config.high_color, 0.88f),
                              scale_color(config.high_color, 1.15f),
                              crest_w);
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