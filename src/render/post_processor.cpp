#include "asio/render/post_processor.hpp"

#include "asio/core/config_loader.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace asio {

namespace {

std::vector<float> make_gaussian_kernel(int radius) {
    const int size = 2 * radius + 1;
    std::vector<float> kernel(static_cast<std::size_t>(size), 0.0f);
    const float sigma = std::max(1.0f, static_cast<float>(radius) * 0.5f);
    const float two_sigma_sq = 2.0f * sigma * sigma;

    float sum = 0.0f;
    for (int i = -radius; i <= radius; ++i) {
        const float weight = std::exp(-static_cast<float>(i * i) / two_sigma_sq);
        kernel[static_cast<std::size_t>(i + radius)] = weight;
        sum += weight;
    }

    for (float& w : kernel) {
        w /= sum;
    }
    return kernel;
}

} // namespace

void PostProcessor::process(ImageBuffer& buffer, const RenderConfig& config) {
    ConfigLoader::validate(config);
    buffer.validate();
    if (buffer.width != config.width || buffer.height != config.height) {
        throw std::invalid_argument("Glow target dimensions do not match configuration");
    }
    if (!config.glow_enabled || config.glow_radius <= 0 || config.glow_intensity <= 0.0f ||
        buffer.width <= 0 || buffer.height <= 0) {
        return;
    }

    const int w = buffer.width;
    const int h = buffer.height;
    const int radius = config.glow_radius;

    if (cached_radius_ != radius) {
        kernel_ = make_gaussian_kernel(radius);
        cached_radius_ = radius;
    }

    const auto pixel_count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    const std::size_t required_floats = pixel_count * 3;
    if (source_rgb_.size() != required_floats) {
        source_rgb_.resize(required_floats);
        temp_rgb_.resize(required_floats);
        blurred_rgb_.resize(required_floats);
    }

    const uint8_t* raw = buffer.data();
    const float bg_r = static_cast<float>(config.background_color.r);
    const float bg_g = static_cast<float>(config.background_color.g);
    const float bg_b = static_cast<float>(config.background_color.b);

    // Extraction des pixels lumineux au-dessus de la couleur de fond
    for (std::size_t p = 0; p < pixel_count; ++p) {
        const std::size_t rgba_idx = p * 4;
        const std::size_t rgb_idx = p * 3;
        source_rgb_[rgb_idx] = std::max(0.0f, static_cast<float>(raw[rgba_idx]) - bg_r);
        source_rgb_[rgb_idx + 1] = std::max(0.0f, static_cast<float>(raw[rgba_idx + 1]) - bg_g);
        source_rgb_[rgb_idx + 2] = std::max(0.0f, static_cast<float>(raw[rgba_idx + 2]) - bg_b);
    }

    // Passe 1 : flou horizontal
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float acc_r = 0.0f;
            float acc_g = 0.0f;
            float acc_b = 0.0f;

            for (int k = -radius; k <= radius; ++k) {
                const int sx = std::clamp(x + k, 0, w - 1);
                const float weight = kernel_[static_cast<std::size_t>(k + radius)];
                const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                         static_cast<std::size_t>(sx)) *
                                        3;
                acc_r += source_rgb_[idx] * weight;
                acc_g += source_rgb_[idx + 1] * weight;
                acc_b += source_rgb_[idx + 2] * weight;
            }

            const std::size_t dst_idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                         static_cast<std::size_t>(x)) *
                                        3;
            temp_rgb_[dst_idx] = acc_r;
            temp_rgb_[dst_idx + 1] = acc_g;
            temp_rgb_[dst_idx + 2] = acc_b;
        }
    }

    // Passe 2 : flou vertical
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float acc_r = 0.0f;
            float acc_g = 0.0f;
            float acc_b = 0.0f;

            for (int k = -radius; k <= radius; ++k) {
                const int sy = std::clamp(y + k, 0, h - 1);
                const float weight = kernel_[static_cast<std::size_t>(k + radius)];
                const std::size_t idx =
                    (static_cast<std::size_t>(sy) * static_cast<std::size_t>(w) +
                     static_cast<std::size_t>(x)) *
                    3;
                acc_r += temp_rgb_[idx] * weight;
                acc_g += temp_rgb_[idx + 1] * weight;
                acc_b += temp_rgb_[idx + 2] * weight;
            }

            const std::size_t dst_idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                         static_cast<std::size_t>(x)) *
                                        3;
            blurred_rgb_[dst_idx] = acc_r;
            blurred_rgb_[dst_idx + 1] = acc_g;
            blurred_rgb_[dst_idx + 2] = acc_b;
        }
    }

    // Composition additive sur le buffer final
    uint8_t* out = buffer.data();
    const float intensity = config.glow_intensity;
    for (std::size_t p = 0; p < pixel_count; ++p) {
        const std::size_t rgba_idx = p * 4;
        const std::size_t rgb_idx = p * 3;
        out[rgba_idx] = static_cast<uint8_t>(std::clamp(
            static_cast<float>(out[rgba_idx]) + blurred_rgb_[rgb_idx] * intensity, 0.0f, 255.0f));
        out[rgba_idx + 1] = static_cast<uint8_t>(std::clamp(
            static_cast<float>(out[rgba_idx + 1]) + blurred_rgb_[rgb_idx + 1] * intensity, 0.0f,
            255.0f));
        out[rgba_idx + 2] = static_cast<uint8_t>(std::clamp(
            static_cast<float>(out[rgba_idx + 2]) + blurred_rgb_[rgb_idx + 2] * intensity, 0.0f,
            255.0f));
    }
}

void PostProcessor::apply_glow(ImageBuffer& buffer, const RenderConfig& config) {
    PostProcessor processor;
    processor.process(buffer, config);
}

} // namespace asio