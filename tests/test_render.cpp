#include "asio/render/circle_renderer.hpp"
#include "asio/render/line_renderer.hpp"
#include "asio/render/post_processor.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstddef>

namespace {

bool has_non_background_pixels(const asio::ImageBuffer& buffer, asio::Color bg) {
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            if (buffer.get_pixel(x, y) != bg) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

TEST_CASE("CircleRenderer draws reactive rings with and without FFT bins", "[render][circle]") {
    asio::RenderConfig config;
    config.width = 200;
    config.height = 200;
    config.background_color = asio::Color{10, 10, 15, 255};

    asio::ImageBuffer buffer(config.width, config.height, config.background_color);
    asio::CircleRenderer renderer;

    SECTION("With empty bins") {
        asio::SpectrumFrame frame{0.0, 0.8f, 0.5f, 0.3f, {}};
        renderer.render(frame, config, buffer);
        REQUIRE(has_non_background_pixels(buffer, config.background_color));
        // Le centre exact reste sur la couleur de fond
        REQUIRE(buffer.get_pixel(100, 100) == config.background_color);
    }

    SECTION("With populated bins") {
        asio::SpectrumFrame frame{0.0, 0.7f, 0.6f, 0.9f, std::vector<float>(64, 0.8f)};
        renderer.render(frame, config, buffer);
        REQUIRE(has_non_background_pixels(buffer, config.background_color));
    }
}

TEST_CASE("LineRenderer draws three horizontal frequency waves", "[render][line]") {
    asio::RenderConfig config;
    config.width = 240;
    config.height = 160;
    config.background_color = asio::Color{5, 5, 10, 255};

    asio::ImageBuffer buffer(config.width, config.height, config.background_color);
    asio::LineRenderer renderer;

    asio::SpectrumFrame frame{0.0, 0.9f, 0.6f, 0.4f, std::vector<float>(64, 0.7f)};
    renderer.render(frame, config, buffer);

    REQUIRE(has_non_background_pixels(buffer, config.background_color));
    // Les marges gauche et droite (10%) restent intactes
    REQUIRE(buffer.get_pixel(5, 80) == config.background_color);
    REQUIRE(buffer.get_pixel(235, 80) == config.background_color);
}

TEST_CASE("PostProcessor spreads light around drawn shapes when glow is enabled", "[render][glow]") {
    asio::RenderConfig config;
    config.width = 64;
    config.height = 64;
    config.background_color = asio::Color{0, 0, 0, 255};
    config.glow_enabled = true;
    config.glow_radius = 4;
    config.glow_intensity = 1.0f;

    asio::ImageBuffer buffer(config.width, config.height, config.background_color);
    buffer.set_pixel(32, 32, asio::Color{255, 255, 255, 255});

    // Pixel voisin noir avant le glow
    REQUIRE(buffer.get_pixel(34, 32) == config.background_color);

    asio::PostProcessor::apply_glow(buffer, config);

    // Le pixel voisin reçoit maintenant de la lumière diffusée
    const asio::Color neighbor = buffer.get_pixel(34, 32);
    REQUIRE(neighbor.r > 0);
    REQUIRE(neighbor.g > 0);
    REQUIRE(neighbor.b > 0);
}