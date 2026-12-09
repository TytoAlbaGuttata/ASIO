#pragma once

#include "asio/core/config_loader.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace asio::render_detail {

inline Color scale_color(Color color, float factor) {
    const auto scale = [factor](uint8_t channel) -> uint8_t {
        return static_cast<uint8_t>(
            std::clamp(static_cast<float>(channel) * factor, 0.0f, 255.0f));
    };
    return Color{scale(color.r), scale(color.g), scale(color.b), 255};
}

inline float catmull_rom(float p0, float p1, float p2, float p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

inline float sample_spectrum(float band_energy,
                             const std::vector<float>& bins,
                             std::size_t bin_start,
                             std::size_t bin_end,
                             int control_index,
                             std::size_t seed) {
    if (bins.empty() || bin_end <= bin_start) {
        return band_energy;
    }

    const std::size_t span = bin_end - bin_start;
    const std::size_t stride = (span > 7) ? 7 : 1;
    const std::size_t offset =
        (static_cast<std::size_t>(control_index) * stride + seed) % span;
    return 0.30f * band_energy + 0.70f * bins[bin_start + offset];
}

inline void validate_render_input(const SpectrumFrame& frame,
                                  const RenderConfig& config,
                                  const ImageBuffer& target) {
    ConfigLoader::validate(config);
    target.validate();
    if (target.width != config.width || target.height != config.height) {
        throw std::invalid_argument("Render target dimensions do not match configuration");
    }
    if (!std::isfinite(frame.timestamp) || frame.timestamp < 0.0) {
        throw std::invalid_argument("Spectrum frame timestamp must be finite and non-negative");
    }

    const auto validate_level = [](float value, const char* name) {
        if (!std::isfinite(value) || value < 0.0f || value > 1.0f) {
            throw std::invalid_argument(std::string("Spectrum frame value is outside [0, 1]: ") +
                                        name);
        }
    };
    validate_level(frame.low, "low");
    validate_level(frame.mid, "mid");
    validate_level(frame.high, "high");
    validate_level(frame.punch, "punch");
    for (const float bin : frame.bins) {
        validate_level(bin, "bin");
    }
}

} // namespace asio::render_detail
