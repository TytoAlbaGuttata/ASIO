#include "asio/render/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace asio::canvas {

void blend_pixel(ImageBuffer& buffer, int x, int y, Color color, float coverage) {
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

void draw_ring(ImageBuffer& buffer,
               float cx,
               float cy,
               float radius,
               float thickness,
               Color color) {
    if (radius <= 0.0f || thickness <= 0.0f) {
        return;
    }

    const float half_t = thickness * 0.5f;
    const float outer = radius + half_t + 1.0f;

    const int min_x = std::max(0, static_cast<int>(std::floor(cx - outer)));
    const int max_x = std::min(buffer.width - 1, static_cast<int>(std::ceil(cx + outer)));
    const int min_y = std::max(0, static_cast<int>(std::floor(cy - outer)));
    const int max_y = std::min(buffer.height - 1, static_cast<int>(std::ceil(cy + outer)));

    for (int y = min_y; y <= max_y; ++y) {
        const float dy = (static_cast<float>(y) + 0.5f) - cy;
        for (int x = min_x; x <= max_x; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dist = std::hypot(dx, dy);
            const float sdf = std::abs(dist - radius) - half_t;
            const float coverage = std::clamp(0.5f - sdf, 0.0f, 1.0f);
            if (coverage > 0.0f) {
                blend_pixel(buffer, x, y, color, coverage);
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
    if (thickness <= 0.0f) {
        return;
    }

    const float half_t = thickness * 0.5f;
    const float pad = half_t + 1.0f;

    const int min_x = std::max(0, static_cast<int>(std::floor(std::min(x0, x1) - pad)));
    const int max_x = std::min(buffer.width - 1, static_cast<int>(std::ceil(std::max(x0, x1) + pad)));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min(y0, y1) - pad)));
    const int max_y = std::min(buffer.height - 1, static_cast<int>(std::ceil(std::max(y0, y1) + pad)));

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
                blend_pixel(buffer, x, y, color, coverage);
            }
        }
    }
}

} // namespace asio::canvas