#include "asio/render/line_renderer.hpp"

#include "asio/render/canvas.hpp"
#include "render_utils.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace asio {

void LineRenderer::render(const SpectrumFrame& frame,
                          const RenderConfig& config,
                          ImageBuffer& buffer) {
    render_detail::validate_frame_and_buffer(frame, config, buffer);
    buffer.clear(config.background_color);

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

    const auto w = static_cast<std::size_t>(config.width);
    const float h = static_cast<float>(config.height);
    const float denom = static_cast<float>(std::max(1, config.width - 1));

    const float base_low_h =
        h * (0.07f + 0.06f * std::clamp(frame.low * config.amplitude, 0.0f, 1.5f) +
             0.04f * frame.punch);

    std::vector<float> bottom(w, h);
    std::vector<float> top_low(w, h);
    std::vector<float> top_mid(w, h);
    std::vector<float> top_high(w, h);

    for (int x = 0; x < config.width; ++x) {
        const float u = static_cast<float>(x) / denom;
        const float lv = render_detail::eval_open_catmull_rom(low_pts, u);
        const float mv = render_detail::eval_open_catmull_rom(mid_pts, u);
        const float hv = render_detail::eval_open_catmull_rom(high_pts, u);

        const float lh = base_low_h + h * 0.14f * lv;
        const float mh = h * (0.045f + 0.16f * mv);
        const float hh = h * (0.035f + 0.14f * hv);

        const auto idx = static_cast<std::size_t>(x);
        top_low[idx] = std::clamp(h - lh, 0.0f, h);
        top_mid[idx] = std::clamp(top_low[idx] - mh, 0.0f, h);
        top_high[idx] = std::clamp(top_mid[idx] - hh, 0.0f, h);
    }

    const Color low_crest =
        render_detail::lerp_color(config.low_color_end, Color{255, 255, 255, 255}, 0.25f);
    const Color mid_crest =
        render_detail::lerp_color(config.mid_color_end, Color{255, 255, 255, 255}, 0.25f);
    const Color high_crest =
        render_detail::lerp_color(config.high_color_end, Color{255, 255, 255, 255}, 0.25f);

    canvas::fill_stacked_band(buffer,
                              top_low,
                              bottom,
                              config.low_color,
                              config.low_color_end,
                              config.gradient_type,
                              low_crest,
                              config.line_thickness);
    canvas::fill_stacked_band(buffer,
                              top_mid,
                              top_low,
                              config.mid_color,
                              config.mid_color_end,
                              config.gradient_type,
                              mid_crest,
                              config.line_thickness);
    canvas::fill_stacked_band(buffer,
                              top_high,
                              top_mid,
                              config.high_color,
                              config.high_color_end,
                              config.gradient_type,
                              high_crest,
                              config.line_thickness);
}

} // namespace asio