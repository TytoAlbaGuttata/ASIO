#include "asio/core/types.hpp"
#include "asio/video/video_writer.hpp"

#include <cmath>
#include <iostream>

int main() {
    asio::RenderConfig config;
    config.width = 1280;
    config.height = 720;
    config.fps = 60;

    asio::ImageBuffer buffer(config.width, config.height, config.background_color);
    asio::VideoWriter writer("test_output.mp4", config.width, config.height, config.fps);

    const int total_frames = config.fps * 2;
    for (int f = 0; f < total_frames; ++f) {
        const float t = static_cast<float>(f) / static_cast<float>(total_frames);
        const auto r = static_cast<uint8_t>(127.5f * (1.0f + std::sin(t * 6.283185f)));
        const auto b = static_cast<uint8_t>(127.5f * (1.0f + std::cos(t * 6.283185f)));

        buffer.clear(asio::Color{r, 40, b, 255});
        writer.write_frame(buffer);
    }

    writer.close();
    std::cout << "Generated test_output.mp4 (" << total_frames << " frames)\n";
    return 0;
}