#pragma once

#include "asio/core/config_loader.hpp"
#include "asio/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

namespace asio::render_detail {

inline void validate_frame_and_buffer(const SpectrumFrame& frame,
                                      const RenderConfig& config,
                                      const ImageBuffer& buffer) {
    ConfigLoader::validate(config);
    buffer.validate();
    if (buffer.width != config.width || buffer.height != config.height) {
        throw std::invalid_argument("Target buffer dimensions do not match configuration");
    }
    if (frame.bins.empty()) {
        throw std::invalid_argument("SpectrumFrame bins cannot be empty");
    }
}

inline Color lerp_color(Color a, Color b, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    const auto mix = [clamped](uint8_t c0, uint8_t c1) -> uint8_t {
        const float v = static_cast<float>(c0) +
                        (static_cast<float>(c1) - static_cast<float>(c0)) * clamped;
        return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L));
    };
    return Color{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}

inline float smoothstep(float edge0, float edge1, float x) {
    if (edge1 <= edge0) {
        return (x >= edge1) ? 1.0f : 0.0f;
    }
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float catmull_rom(float p0, float p1, float p2, float p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

inline std::vector<float> sample_band_control_points(std::span<const float> bands,
                                                     float start_ratio,
                                                     float end_ratio,
                                                     int count,
                                                     float band_energy,
                                                     float punch,
                                                     float amplitude) {
    const int n = std::max(3, count);
    std::vector<float> pts(static_cast<std::size_t>(n), 0.0f);
    const std::size_t total_bands = bands.size();

    const auto start_idx = static_cast<std::size_t>(std::clamp(
        start_ratio * static_cast<float>(total_bands), 0.0f, static_cast<float>(total_bands - 1)));
    const auto end_idx =
        static_cast<std::size_t>(std::clamp(end_ratio * static_cast<float>(total_bands),
                                            static_cast<float>(start_idx + 1),
                                            static_cast<float>(total_bands)));
    const std::size_t span_len = std::max<std::size_t>(1, end_idx - start_idx);

    constexpr float kTwoPi = 2.0f * static_cast<float>(std::numbers::pi);

    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n);
        const float pos = u * static_cast<float>(span_len - 1);
        const auto i0 = std::min(end_idx - 1, start_idx + static_cast<std::size_t>(pos));
        const auto i1 = std::min(end_idx - 1, i0 + 1);
        const float frac = pos - std::floor(pos);

        const float raw_bin = bands[i0] * (1.0f - frac) + bands[i1] * frac;
        const float harmonic = 0.85f + 0.15f * std::sin(kTwoPi * (u * 3.0f + 0.17f)) *
                                           std::cos(kTwoPi * (u * 5.0f + 0.41f));
        const float energy_mix = 0.55f * raw_bin + 0.45f * band_energy;
        pts[static_cast<std::size_t>(i)] =
            std::max(0.0f, (energy_mix + 0.35f * punch) * harmonic * amplitude);
    }

    return pts;
}

inline float eval_closed_catmull_rom(std::span<const float> pts, float u) {
    const int n = static_cast<int>(pts.size());
    if (n == 0) {
        return 0.0f;
    }
    if (n == 1) {
        return pts[0];
    }

    float wrapped = u - std::floor(u);
    if (wrapped < 0.0f) {
        wrapped += 1.0f;
    }
    const float scaled = wrapped * static_cast<float>(n);
    const int idx = static_cast<int>(std::floor(scaled)) % n;
    const float t = scaled - std::floor(scaled);

    const int i0 = (idx - 1 + n) % n;
    const int i1 = idx;
    const int i2 = (idx + 1) % n;
    const int i3 = (idx + 2) % n;

    return std::max(0.0f,
                    catmull_rom(pts[static_cast<std::size_t>(i0)],
                                pts[static_cast<std::size_t>(i1)],
                                pts[static_cast<std::size_t>(i2)],
                                pts[static_cast<std::size_t>(i3)],
                                t));
}

inline float eval_open_catmull_rom(std::span<const float> pts, float u) {
    const int n = static_cast<int>(pts.size());
    if (n == 0) {
        return 0.0f;
    }
    if (n == 1) {
        return pts[0];
    }

    const float clamped = std::clamp(u, 0.0f, 1.0f);
    const float scaled = clamped * static_cast<float>(n - 1);
    const int idx = std::min(n - 2, static_cast<int>(std::floor(scaled)));
    const float t = scaled - static_cast<float>(idx);

    const int i0 = std::max(0, idx - 1);
    const int i1 = idx;
    const int i2 = std::min(n - 1, idx + 1);
    const int i3 = std::min(n - 1, idx + 2);

    return std::max(0.0f,
                    catmull_rom(pts[static_cast<std::size_t>(i0)],
                                pts[static_cast<std::size_t>(i1)],
                                pts[static_cast<std::size_t>(i2)],
                                pts[static_cast<std::size_t>(i3)],
                                t));
}

} // namespace asio::render_detail