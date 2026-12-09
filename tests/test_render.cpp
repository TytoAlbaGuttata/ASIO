#include "asio/render/canvas.hpp"
#include "asio/render/circle_renderer.hpp"
#include "asio/render/line_renderer.hpp"
#include "asio/render/post_processor.hpp"
#include "asio/render/renderer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

int find_topmost_non_bg_y(const asio::ImageBuffer& buffer, int x, asio::Color bg) {
    for (int y = 0; y < buffer.height; ++y) {
        if (buffer.get_pixel(x, y) != bg) {
            return y;
        }
    }
    return buffer.height;
}

int find_outermost_non_bg_x(const asio::ImageBuffer& buffer, int y, asio::Color bg) {
    for (int x = buffer.width - 1; x >= 0; --x) {
        if (buffer.get_pixel(x, y) != bg) {
            return x;
        }
    }
    return 0;
}

} // namespace

TEST_CASE("Canvas primitives blend and fill stacked bands accurately", "[render][canvas]") {
    const asio::Color bg{0, 0, 0, 255};
    asio::ImageBuffer buf(20, 20, bg);

    // Blend partiel (50 % sur fond noir)
    asio::canvas::blend_pixel(buf, 5, 5, asio::Color{200, 100, 50, 255}, 0.5f);
    const asio::Color blended = buf.get_pixel(5, 5);
    REQUIRE(blended.r == 100);
    REQUIRE(blended.g == 50);
    REQUIRE(blended.b == 25);

    // Remplissage d'une bande verticale entre y=6 et y=14
    std::vector<float> top(20, 6.0f);
    std::vector<float> bot(20, 14.0f);
    const asio::Color fill{0, 200, 100, 255};
    const asio::Color crest{255, 255, 255, 255};
    asio::canvas::fill_stacked_band(buf, top, bot, fill, crest, 2.0f);

    REQUIRE(buf.get_pixel(10, 2) == bg);
    REQUIRE(buf.get_pixel(10, 10) == fill);
    REQUIRE(buf.get_pixel(10, 18) == bg);
}

TEST_CASE("CircleRenderer draws solid stacked radial layers pushed outward by bass",
          "[render][circle]") {
    asio::RenderConfig config;
    config.width = 240;
    config.height = 240;
    config.background_color = asio::Color{10, 10, 15, 255};

    const auto renderer = asio::create_renderer(asio::ShapeType::Circle);
    asio::ImageBuffer buf_quiet(config.width, config.height, config.background_color);
    asio::ImageBuffer buf_boom(config.width, config.height, config.background_color);

    const asio::SpectrumFrame quiet{0.0, 0.1f, 0.4f, 0.4f, std::vector<float>(128, 0.25f), 0.0f};
    const asio::SpectrumFrame boom{0.0, 0.9f, 0.4f, 0.4f, std::vector<float>(128, 0.25f), 0.9f};

    renderer->render(quiet, config, buf_quiet);
    renderer->render(boom, config, buf_boom);

    // Centre plein et coins sur la couleur de fond
    REQUIRE(buf_boom.get_pixel(120, 120) != config.background_color);
    REQUIRE(buf_boom.get_pixel(0, 0) == config.background_color);

    // L'expansion des basses repousse les couches supérieures vers l'extérieur
    const int radius_quiet = find_outermost_non_bg_x(buf_quiet, 120, config.background_color);
    const int radius_boom = find_outermost_non_bg_x(buf_boom, 120, config.background_color);
    REQUIRE(radius_boom > radius_quiet);
}

TEST_CASE("LineRenderer draws solid stacked areas across full width pushed up by bass",
          "[render][line]") {
    asio::RenderConfig config;
    config.width = 240;
    config.height = 160;
    config.background_color = asio::Color{5, 5, 10, 255};

    const auto renderer = asio::create_renderer(asio::ShapeType::Line);
    asio::ImageBuffer buf_quiet(config.width, config.height, config.background_color);
    asio::ImageBuffer buf_boom(config.width, config.height, config.background_color);

    const asio::SpectrumFrame quiet{0.0, 0.1f, 0.4f, 0.4f, std::vector<float>(128, 0.25f), 0.0f};
    const asio::SpectrumFrame boom{0.0, 0.9f, 0.4f, 0.4f, std::vector<float>(128, 0.25f), 0.9f};

    renderer->render(quiet, config, buf_quiet);
    renderer->render(boom, config, buf_boom);

    // Aire pleine sur toute la largeur
    REQUIRE(buf_boom.get_pixel(0, 159) != config.background_color);
    REQUIRE(buf_boom.get_pixel(120, 159) != config.background_color);
    REQUIRE(buf_boom.get_pixel(239, 159) != config.background_color);

    // Une hausse des basses déplace toute la pile d'aires vers le haut
    const int top_quiet = find_topmost_non_bg_y(buf_quiet, 120, config.background_color);
    const int top_boom = find_topmost_non_bg_y(buf_boom, 120, config.background_color);
    REQUIRE(top_boom < top_quiet);
}

TEST_CASE("PostProcessor spreads light only when glow is enabled", "[render][glow]") {
    asio::RenderConfig config;
    config.width = 48;
    config.height = 48;
    config.background_color = asio::Color{0, 0, 0, 255};
    config.glow_radius = 4;
    config.glow_intensity = 1.0f;

    SECTION("Glow disabled leaves buffer untouched") {
        config.glow_enabled = false;
        asio::ImageBuffer buffer(config.width, config.height, config.background_color);
        buffer.set_pixel(24, 24, asio::Color{255, 255, 255, 255});

        asio::PostProcessor::apply_glow(buffer, config);
        REQUIRE(buffer.get_pixel(26, 24) == config.background_color);
    }

    SECTION("Glow enabled diffuses brightness to neighboring pixels") {
        config.glow_enabled = true;
        asio::ImageBuffer buffer(config.width, config.height, config.background_color);
        buffer.set_pixel(24, 24, asio::Color{255, 255, 255, 255});

        asio::PostProcessor::apply_glow(buffer, config);
        const asio::Color neighbor = buffer.get_pixel(26, 24);
        REQUIRE(neighbor.r > 0);
        REQUIRE(neighbor.g > 0);
        REQUIRE(neighbor.b > 0);
    }
}

TEST_CASE("Renderers reject malformed frames and mismatched targets", "[render][validation]") {
    asio::RenderConfig config;
    config.width = 32;
    config.height = 32;
    asio::ImageBuffer buffer(config.width, config.height);
    const auto renderer = asio::create_renderer(config.shape);
    asio::SpectrumFrame frame{0.0, 0.1f, 0.2f, 0.3f, std::vector<float>(128, 0.4f), 0.5f};

    frame.bins[0] = std::numeric_limits<float>::infinity();
    REQUIRE_THROWS_AS(renderer->render(frame, config, buffer), std::invalid_argument);

    frame.bins[0] = 0.4f;
    asio::ImageBuffer mismatched(30, 32);
    REQUIRE_THROWS_AS(renderer->render(frame, config, mismatched), std::invalid_argument);
}

TEST_CASE("Unknown renderer values explicitly select the circle renderer", "[render][factory]") {
    const auto renderer = asio::create_renderer(static_cast<asio::ShapeType>(999));
    REQUIRE(dynamic_cast<asio::CircleRenderer*>(renderer.get()) != nullptr);
}

TEST_CASE("Canvas rejects non-finite drawing coordinates", "[render][canvas]") {
    asio::ImageBuffer buffer(8, 8);
    REQUIRE_THROWS_AS(
        asio::canvas::draw_line(buffer,
                                0.0f,
                                0.0f,
                                std::numeric_limits<float>::infinity(),
                                1.0f,
                                1.0f,
                                {}),
        std::invalid_argument);
}