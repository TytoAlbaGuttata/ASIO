#include "asio/core/config_loader.hpp"
#include "asio/core/types.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

TEST_CASE("Color::from_hex parses valid RGB and RGBA strings", "[core][color]") {
    REQUIRE(asio::Color::from_hex("#FF3366") == asio::Color{255, 51, 102, 255});
    REQUIRE(asio::Color::from_hex("#0d0d12") == asio::Color{13, 13, 18, 255});
    REQUIRE(asio::Color::from_hex("#33FF9980") == asio::Color{51, 255, 153, 128});
}

TEST_CASE("Color::from_hex throws on malformed input", "[core][color]") {
    REQUIRE_THROWS_AS(asio::Color::from_hex("FF3366"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex("#FFF"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex("#GGGGGG"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex(""), std::invalid_argument);
}

TEST_CASE("ImageBuffer initializes, reads, writes and bounds-checks pixels", "[core][image]") {
    const asio::Color bg{10, 20, 30, 255};
    asio::ImageBuffer img(4, 3, bg);

    REQUIRE(img.byte_size() == 4 * 3 * 4);
    REQUIRE(img.get_pixel(2, 1) == bg);

    const asio::Color accent{255, 0, 128, 255};
    img.set_pixel(2, 1, accent);
    REQUIRE(img.get_pixel(2, 1) == accent);

    img.set_pixel(-1, 0, accent);
    img.set_pixel(4, 3, accent);
    REQUIRE(img.get_pixel(-1, 0) == asio::Color{0, 0, 0, 0});
    REQUIRE(img.get_pixel(4, 3) == asio::Color{0, 0, 0, 0});

    img.clear(bg);
    REQUIRE(img.get_pixel(2, 1) == bg);
}

TEST_CASE("ImageBuffer rejects negative dimensions", "[core][image]") {
    REQUIRE_THROWS_AS(asio::ImageBuffer(-1, 10), std::invalid_argument);
}

TEST_CASE("ImageBuffer rejects overflowing dimensions and inconsistent storage", "[core][image]") {
    REQUIRE_THROWS_AS(asio::ImageBuffer(std::numeric_limits<int>::max(),
                                        std::numeric_limits<int>::max()),
                      std::length_error);

    asio::ImageBuffer buffer(2, 2);
    buffer.pixels.pop_back();
    REQUIRE_THROWS_AS(buffer.validate(), std::logic_error);
    REQUIRE_THROWS_AS(buffer.clear({}), std::logic_error);
}

TEST_CASE("ConfigLoader parses valid JSON and defaults missing fields", "[core][config]") {
    const std::string json = R"({
        "video": { "width": 1280, "height": 720, "fps": 30 },
        "audio": { "fft_size": 1024, "smoothing": 0.5, "low_max_hz": 200.0, "mid_max_hz": 3000.0 },
        "visual": {
            "shape": "line",
            "background_color": "#112233",
            "colors": { "low": "#AA0000", "mid": "#00BB00", "high": "#0000CC" },
            "line_thickness": 6.0,
            "amplitude": 1.5,
            "glow": { "enabled": false, "radius": 8, "intensity": 0.4 }
        }
    })";

    const asio::RenderConfig cfg = asio::ConfigLoader::load_from_string(json);
    REQUIRE(cfg.width == 1280);
    REQUIRE(cfg.height == 720);
    REQUIRE(cfg.fps == 30);
    REQUIRE(cfg.fft_size == 1024);
    REQUIRE_THAT(cfg.smoothing, Catch::Matchers::WithinAbs(0.5f, 1e-5f));
    REQUIRE(cfg.shape == asio::ShapeType::Line);
    REQUIRE(cfg.background_color == asio::Color{0x11, 0x22, 0x33, 255});
    REQUIRE(cfg.low_color == asio::Color{0xAA, 0x00, 0x00, 255});
    REQUIRE(cfg.mid_color == asio::Color{0x00, 0xBB, 0x00, 255});
    REQUIRE(cfg.high_color == asio::Color{0x00, 0x00, 0xCC, 255});
    REQUIRE_FALSE(cfg.glow_enabled);
    REQUIRE(cfg.glow_radius == 8);

    // Un objet vide conserve toutes les valeurs par défaut valides
    const asio::RenderConfig defaults = asio::ConfigLoader::load_from_string("{}");
    REQUIRE(defaults.width == 1920);
    REQUIRE(defaults.height == 1080);
    REQUIRE(defaults.fps == 60);
}

TEST_CASE("ConfigLoader loads from file and validates constraints", "[core][config]") {
    const auto tmp_cfg = std::filesystem::temp_directory_path() / "asio_test_cfg.json";
    {
        std::ofstream out(tmp_cfg);
        out << R"({"video":{"width":800,"height":600,"fps":24},"visual":{"shape":"circle"}})";
    }

    const asio::RenderConfig loaded = asio::ConfigLoader::load_from_file(tmp_cfg);
    REQUIRE(loaded.width == 800);
    REQUIRE(loaded.height == 600);
    REQUIRE(loaded.fps == 24);
    std::filesystem::remove(tmp_cfg);

    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_file("missing_config.json"), std::runtime_error);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"visual":{"shape":"triangle"}})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"video":{"width":1921}})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"audio":{"smoothing":1.0}})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(
        asio::ConfigLoader::load_from_string(R"({"audio":{"low_max_hz":500,"mid_max_hz":300}})"),
        std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"video":[]})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"video":{"width":1e100}})"),
                      std::invalid_argument);

    asio::RenderConfig extreme;
    extreme.amplitude = std::numeric_limits<float>::max();
    REQUIRE_THROWS_AS(asio::ConfigLoader::validate(extreme), std::invalid_argument);

    extreme = asio::RenderConfig{};
    extreme.smoothing = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_THROWS_AS(asio::ConfigLoader::validate(extreme), std::invalid_argument);

    extreme = asio::RenderConfig{};
    extreme.smoothing = 0.995f;
    REQUIRE_THROWS_AS(asio::ConfigLoader::validate(extreme), std::invalid_argument);

    extreme = asio::RenderConfig{};
    extreme.glow_radius = 1025;
    REQUIRE_THROWS_AS(asio::ConfigLoader::validate(extreme), std::invalid_argument);
}