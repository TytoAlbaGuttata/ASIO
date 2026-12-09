#include "asio/render/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>

namespace asio::canvas {

namespace {

constexpr float kMaxCanvasCoordinate =
    static_cast<float>(std::numeric_limits<int>::max());

void validate_scalar(float value, const char* name) {
    if (!std::isfinite(value) || std::abs(value) > kMaxCanvasCoordinate) {
        throw std::invalid_argument(std::string("Canvas value is outside the safe range: ") +
                                    name);
    }
}

bool clipped_bounds(double left,
                    double top,
                    double right,
                    double bottom,
                    int width,
                    int height,
                    int& min_x,
                    int& min_y,
                    int& max_x,
                    int& max_y) {
    if (width <= 0 || height <= 0 || right < 0.0 || bottom < 0.0 ||
        left > static_cast<double>(width - 1) ||
        top > static_cast<double>(height - 1)) {
        return false;
    }

    const double clipped_left = std::clamp(left, 0.0, static_cast<double>(width - 1));
    const double clipped_top = std::clamp(top, 0.0, static_cast<double>(height - 1));
    const double clipped_right = std::clamp(right, 0.0, static_cast<double>(width - 1));
    const double clipped_bottom = std::clamp(bottom, 0.0, static_cast<double>(height - 1));
    min_x = static_cast<int>(std::floor(clipped_left));
    min_y = static_cast<int>(std::floor(clipped_top));
    max_x = static_cast<int>(std::ceil(clipped_right));
    max_y = static_cast<int>(std::ceil(clipped_bottom));
    return true;
}

void blend_pixel_unchecked(ImageBuffer& buffer, int x, int y, Color color, float coverage) {
    if (!std::isfinite(coverage)) {
        throw std::invalid_argument("Pixel coverage must be finite");
    }
    if (x < 0 || x >= buffer.width || y < 0 || y >= buffer.height || coverage <= 0.0f) {
        return;
    }

    const float alpha =
        (static_cast<float>(color.a) / 255.0f) * std::clamp(coverage, 0.0f, 1.0f);
    if (alpha <= 0.0f) {
        return;
    }

    const std::size_t idx =
        (static_cast<std::size_t>(y) * static_cast<std::size_t>(buffer.width) +
         static_cast<std::size_t>(x)) *
        4;
    uint8_t* dst = buffer.data() + idx;

    const float inv_alpha = 1.0f - alpha;
    dst[0] = static_cast<uint8_t>(
        std::clamp(static_cast<float>(color.r) * alpha + static_cast<float>(dst[0]) * inv_alpha,
                   0.0f,
                   255.0f));
    dst[1] = static_cast<uint8_t>(
        std::clamp(static_cast<float>(color.g) * alpha + static_cast<float>(dst[1]) * inv_alpha,
                   0.0f,
                   255.0f));
    dst[2] = static_cast<uint8_t>(
        std::clamp(static_cast<float>(color.b) * alpha + static_cast<float>(dst[2]) * inv_alpha,
                   0.0f,
                   255.0f));
    dst[3] = 255;
}

void validate_buffer(const ImageBuffer& buffer) {
    buffer.validate();
}

} // namespace

void blend_pixel(ImageBuffer& buffer, int x, int y, Color color, float coverage) {
    validate_buffer(buffer);
    blend_pixel_unchecked(buffer, x, y, color, coverage);
}

void draw_ring(ImageBuffer& buffer,
               float cx,
               float cy,
               float radius,
               float thickness,
               Color color) {
    validate_buffer(buffer);
    validate_scalar(cx, "center x");
    validate_scalar(cy, "center y");
    validate_scalar(radius, "radius");
    validate_scalar(thickness, "thickness");
    if (radius <= 0.0f || thickness <= 0.0f) {
        return;
    }

    const float half_t = thickness * 0.5f;
    const float outer = radius + half_t + 1.0f;

    int min_x = 0, min_y = 0, max_x = -1, max_y = -1;
    if (!clipped_bounds(static_cast<double>(cx) - outer,
                        static_cast<double>(cy) - outer,
                        static_cast<double>(cx) + outer,
                        static_cast<double>(cy) + outer,
                        buffer.width,
                        buffer.height,
                        min_x,
                        min_y,
                        max_x,
                        max_y)) {
        return;
    }

    for (int y = min_y; y <= max_y; ++y) {
        const float dy = (static_cast<float>(y) + 0.5f) - cy;
        for (int x = min_x; x <= max_x; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dist = std::hypot(dx, dy);
            const float sdf = std::abs(dist - radius) - half_t;
            const float coverage = std::clamp(0.5f - sdf, 0.0f, 1.0f);
            if (coverage > 0.0f) {
                blend_pixel_unchecked(buffer, x, y, color, coverage);
            }
        }
    }
}

void draw_line(ImageBuffer& buffer,
               float x0,
               float y0,
               float x1,
               float y1,
               float thickness,
               Color color) {
    validate_buffer(buffer);
    validate_scalar(x0, "line x0");
    validate_scalar(y0, "line y0");
    validate_scalar(x1, "line x1");
    validate_scalar(y1, "line y1");
    validate_scalar(thickness, "thickness");
    if (thickness <= 0.0f) {
        return;
    }

    const float half_t = thickness * 0.5f;
    const float pad = half_t + 1.0f;

    int min_x = 0, min_y = 0, max_x = -1, max_y = -1;
    if (!clipped_bounds(static_cast<double>(std::min(x0, x1)) - pad,
                        static_cast<double>(std::min(y0, y1)) - pad,
                        static_cast<double>(std::max(x0, x1)) + pad,
                        static_cast<double>(std::max(y0, y1)) + pad,
                        buffer.width,
                        buffer.height,
                        min_x,
                        min_y,
                        max_x,
                        max_y)) {
        return;
    }

    const float vx = x1 - x0;
    const float vy = y1 - y0;
    const float len_sq = vx * vx + vy * vy;

    for (int y = min_y; y <= max_y; ++y) {
        const float py = (static_cast<float>(y) + 0.5f) - y0;
        for (int x = min_x; x <= max_x; ++x) {
            const float px = (static_cast<float>(x) + 0.5f) - x0;
            const float t =
                (len_sq > 1e-6f) ? std::clamp((px * vx + py * vy) / len_sq, 0.0f, 1.0f) : 0.0f;
            const float dist = std::hypot(px - t * vx, py - t * vy);
            const float sdf = dist - half_t;
            const float coverage = std::clamp(0.5f - sdf, 0.0f, 1.0f);
            if (coverage > 0.0f) {
                blend_pixel_unchecked(buffer, x, y, color, coverage);
            }
        }
    }
}

void fill_stacked_band(ImageBuffer& buffer,
                       std::span<const float> top_y,
                       std::span<const float> bottom_y,
                       Color fill_color,
                       Color crest_color,
                       float crest_thickness) {
    validate_buffer(buffer);
    validate_scalar(crest_thickness, "crest thickness");
    if (top_y.empty() || bottom_y.empty() || buffer.width <= 0 || buffer.height <= 0) {
        return;
    }
    for (const float value : top_y) {
        validate_scalar(value, "top coordinate");
    }
    for (const float value : bottom_y) {
        validate_scalar(value, "bottom coordinate");
    }

    const int max_x = static_cast<int>(std::min(
        static_cast<std::size_t>(buffer.width), std::min(top_y.size(), bottom_y.size())));
    const float half_t = std::max(0.0f, crest_thickness * 0.5f);

    for (int x = 0; x < max_x; ++x) {
        const float bot = bottom_y[static_cast<std::size_t>(x)];
        const float top = std::min(bot, top_y[static_cast<std::size_t>(x)]);

        const double raw_y_start =
            std::floor(static_cast<double>(top) - half_t - 1.0);
        const double raw_y_end = std::ceil(static_cast<double>(bot) + 1.0);
        if (raw_y_end < 0.0 || raw_y_start > static_cast<double>(buffer.height - 1)) {
            continue;
        }
        const int y_start =
            static_cast<int>(std::max(0.0, raw_y_start));
        const int y_end = static_cast<int>(
            std::min(static_cast<double>(buffer.height - 1), raw_y_end));

        for (int y = y_start; y <= y_end; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const float cov_top = std::clamp(py - top + 0.5f, 0.0f, 1.0f);
            const float cov_bot = std::clamp(bot - py + 0.5f, 0.0f, 1.0f);
            const float fill_cov = std::min(cov_top, cov_bot);

            if (fill_cov > 0.0f) {
                blend_pixel_unchecked(buffer, x, y, fill_color, fill_cov);
            }

            if (half_t > 0.0f && (bot - top) > 0.5f) {
                const float crest_sdf = std::abs(py - top) - half_t;
                const float crest_cov = std::clamp(0.5f - crest_sdf, 0.0f, 1.0f);
                if (crest_cov > 0.0f) {
                    blend_pixel_unchecked(buffer, x, y, crest_color, crest_cov);
                }
            }
        }
    }
}

void fill_stacked_radial_band(ImageBuffer& buffer,
                              float cx,
                              float cy,
                              std::span<const float> inner_radii,
                              std::span<const float> outer_radii,
                              Color fill_color,
                              Color crest_color,
                              float crest_thickness) {
    validate_buffer(buffer);
    validate_scalar(cx, "center x");
    validate_scalar(cy, "center y");
    validate_scalar(crest_thickness, "crest thickness");
    if (outer_radii.empty() || buffer.width <= 0 || buffer.height <= 0) {
        return;
    }

    float max_r = 0.0f;
    for (float r : outer_radii) {
        validate_scalar(r, "outer radius");
        if (r < 0.0f) {
            throw std::invalid_argument("Outer radii must be non-negative");
        }
        max_r = std::max(max_r, r);
    }
    for (float r : inner_radii) {
        validate_scalar(r, "inner radius");
        if (r < 0.0f) {
            throw std::invalid_argument("Inner radii must be non-negative");
        }
    }
    if (max_r <= 0.0f) {
        return;
    }

    const float half_t = std::max(0.0f, crest_thickness * 0.5f);
    const float bound = max_r + half_t + 1.5f;

    int min_x = 0, min_y = 0, max_x = -1, max_y = -1;
    if (!clipped_bounds(static_cast<double>(cx) - bound,
                        static_cast<double>(cy) - bound,
                        static_cast<double>(cx) + bound,
                        static_cast<double>(cy) + bound,
                        buffer.width,
                        buffer.height,
                        min_x,
                        min_y,
                        max_x,
                        max_y)) {
        return;
    }

    constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
    const std::size_t n_out = outer_radii.size();
    const float scale_out = static_cast<float>(n_out) / kTwoPi;

    const bool has_inner = !inner_radii.empty();
    const std::size_t n_in = inner_radii.size();
    const float scale_in = has_inner ? (static_cast<float>(n_in) / kTwoPi) : 0.0f;

    auto sample_polar = [](std::span<const float> radii, float angle, float scale) -> float {
        const std::size_t n = radii.size();
        const float pos = angle * scale;
        const auto i0 = static_cast<std::size_t>(pos) % n;
        const std::size_t i1 = (i0 + 1) % n;
        const float frac = pos - std::floor(pos);
        return radii[i0] * (1.0f - frac) + radii[i1] * frac;
    };

    for (int y = min_y; y <= max_y; ++y) {
        const float dy = (static_cast<float>(y) + 0.5f) - cy;
        for (int x = min_x; x <= max_x; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dist = std::hypot(dx, dy);
            if (dist > bound) {
                continue;
            }

            float angle = std::atan2(dy, dx);
            if (angle < 0.0f) {
                angle += kTwoPi;
            }

            const float r_in = has_inner ? sample_polar(inner_radii, angle, scale_in) : 0.0f;
            const float r_out = std::max(r_in, sample_polar(outer_radii, angle, scale_out));

            const float cov_out = std::clamp(r_out - dist + 0.5f, 0.0f, 1.0f);
            const float cov_in = has_inner ? std::clamp(dist - r_in + 0.5f, 0.0f, 1.0f) : 1.0f;
            const float fill_cov = std::min(cov_out, cov_in);

            if (fill_cov > 0.0f) {
                blend_pixel_unchecked(buffer, x, y, fill_color, fill_cov);
            }

            if (half_t > 0.0f && (r_out - r_in) > 0.5f) {
                const float crest_sdf = std::abs(dist - r_out) - half_t;
                const float crest_cov = std::clamp(0.5f - crest_sdf, 0.0f, 1.0f);
                if (crest_cov > 0.0f) {
                    blend_pixel_unchecked(buffer, x, y, crest_color, crest_cov);
                }
            }
        }
    }
}

} // namespace asio::canvas