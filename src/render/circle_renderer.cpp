#include "asio/render/circle_renderer.hpp"

#include "asio/render/canvas.hpp"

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

std::vector<float> build_smooth_radial_thickness(int angular_samples,
                                                 int control_points,
                                                 std::size_t seed,
                                                 float base_thickness,
                                                 float max_spike_height,
                                                 float band_energy,
                                                 const std::vector<float>& bins,
                                                 std::size_t bin_start,
                                                 std::size_t bin_end) {
    // Nombre pair pour alterner crêtes et creux sans couture au bouclage 2*pi
    const int n = std::max(8, (control_points / 2) * 2);
    std::vector<float> ctrl(static_cast<std::size_t>(n), base_thickness);

    const bool has_bins = !bins.empty() && bin_end > bin_start;
    const std::size_t span = has_bins ? (bin_end - bin_start) : 1;
    constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

    for (int i = 0; i < n; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(n)) * kTwoPi;

        float spec = band_energy;
        if (has_bins) {
            const std::size_t stride = (span > 7) ? 7 : 1;
            const std::size_t offset = (static_cast<std::size_t>(i) * stride + seed) % span;
            spec = 0.30f * band_energy + 0.70f * bins[bin_start + offset];
        }

        const bool is_crest = (i % 2 == 1);
        const float macro =
            0.72f + 0.28f * std::sin(angle * 2.0f + static_cast<float>(seed)) *
                        std::cos(angle * 3.0f);
        const float contour = is_crest
                                  ? (0.65f + 0.35f * macro)
                                  : (0.18f + 0.20f * std::cos(angle * 3.0f + static_cast<float>(seed)));

        const float shaped = std::pow(std::clamp(spec, 0.0f, 1.2f), 1.25f);
        ctrl[static_cast<std::size_t>(i)] =
            base_thickness + max_spike_height * shaped * contour;
    }

    // Spline Catmull-Rom périodique autour du cercle complet
    std::vector<float> profile(static_cast<std::size_t>(angular_samples), base_thickness);
    const float step = static_cast<float>(n) / static_cast<float>(angular_samples);
    const auto un = static_cast<std::size_t>(n);

    for (int i = 0; i < angular_samples; ++i) {
        const float pos = static_cast<float>(i) * step;
        const auto idx = static_cast<std::size_t>(pos) % un;
        const float frac = pos - std::floor(pos);

        const float p0 = ctrl[(idx + un - 1) % un];
        const float p1 = ctrl[idx];
        const float p2 = ctrl[(idx + 1) % un];
        const float p3 = ctrl[(idx + 2) % un];

        profile[static_cast<std::size_t>(i)] =
            std::max(base_thickness * 0.85f, catmull_rom(p0, p1, p2, p3, frac));
    }

    return profile;
}

} // namespace

void CircleRenderer::render(const SpectrumFrame& frame,
                            const RenderConfig& config,
                            ImageBuffer& target) {
    target.clear(config.background_color);

    const float cx = static_cast<float>(target.width) * 0.5f;
    const float cy = static_cast<float>(target.height) * 0.5f;
    const float min_dim = static_cast<float>(std::min(target.width, target.height));
    const float amp = std::max(0.0f, config.amplitude);

    constexpr int kAngularSamples = 720;
    const std::size_t total_bins = frame.bins.size();
    const std::size_t low_end = total_bins / 4;
    const std::size_t mid_end = (total_bins * 2) / 3;

    const float punch_px = min_dim * 0.05f * frame.punch * amp;

    // 1. Disque central : basses
    const auto low_thick = build_smooth_radial_thickness(
        kAngularSamples,
        28,
        1,
        min_dim * 0.075f + punch_px,
        min_dim * 0.065f * amp,
        frame.low,
        frame.bins,
        0,
        low_end);

    // 2. Couronne intermédiaire : médiums (épaisseur renforcée pour rester bien visible)
    const auto mid_thick = build_smooth_radial_thickness(
        kAngularSamples,
        40,
        5,
        min_dim * 0.075f,
        min_dim * 0.070f * amp,
        frame.mid,
        frame.bins,
        low_end,
        mid_end);

    // 3. Couronne externe : aigus
    const auto high_thick = build_smooth_radial_thickness(
        kAngularSamples,
        52,
        11,
        min_dim * 0.055f,
        min_dim * 0.075f * amp,
        frame.high,
        frame.bins,
        mid_end,
        total_bins);

    std::vector<float> r_low(kAngularSamples);
    std::vector<float> r_mid(kAngularSamples);
    std::vector<float> r_high(kAngularSamples);

    for (int i = 0; i < kAngularSamples; ++i) {
        const auto idx = static_cast<std::size_t>(i);
        r_low[idx] = low_thick[idx];
        r_mid[idx] = r_low[idx] + mid_thick[idx];
        r_high[idx] = r_mid[idx] + high_thick[idx];
    }

    const float crest_w = std::max(1.5f, config.line_thickness * 0.45f);

    canvas::fill_stacked_radial_band(target,
                                     cx,
                                     cy,
                                     {},
                                     r_low,
                                     scale_color(config.low_color, 0.88f),
                                     scale_color(config.low_color, 1.15f),
                                     crest_w);

    canvas::fill_stacked_radial_band(target,
                                     cx,
                                     cy,
                                     r_low,
                                     r_mid,
                                     scale_color(config.mid_color, 0.88f),
                                     scale_color(config.mid_color, 1.15f),
                                     crest_w);

    canvas::fill_stacked_radial_band(target,
                                     cx,
                                     cy,
                                     r_mid,
                                     r_high,
                                     scale_color(config.high_color, 0.88f),
                                     scale_color(config.high_color, 1.15f),
                                     crest_w);
}

} // namespace asio