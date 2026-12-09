#include "asio/cli/cli.hpp"
#include "asio/core/config_loader.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <stdexcept>
#include <vector>

TEST_CASE("ConfigLoader parses valid JSON configuration", "[core][config]") {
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
    REQUIRE(cfg.glow_enabled == false);
    REQUIRE(cfg.glow_radius == 8);
}

TEST_CASE("ConfigLoader rejects invalid values", "[core][config]") {
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"visual":{"shape":"triangle"}})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"video":{"width":1921}})"),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_file("missing_config.json"), std::runtime_error);
}

TEST_CASE("CliParser parses flags and validates required input", "[cli]") {
    const std::vector<const char*> args = {
        "asio", "-i", "track.mp3", "-o", "out.mp4", "-c", "configs/default.json", "-s", "line", "--no-glow"};

    const auto res = asio::CliParser::parse(static_cast<int>(args.size()), args.data());
    REQUIRE_FALSE(res.help_requested);
    REQUIRE(res.options.input_audio == "track.mp3");
    REQUIRE(res.options.output_video == "out.mp4");
    REQUIRE(res.options.config_path.has_value());
    REQUIRE(*res.options.config_path == "configs/default.json");
    REQUIRE(res.options.shape_override == asio::ShapeType::Line);
    REQUIRE(res.options.disable_glow == true);

    const std::vector<const char*> missing_input = {"asio", "-o", "out.mp4"};
    REQUIRE_THROWS_AS(
        asio::CliParser::parse(static_cast<int>(missing_input.size()), missing_input.data()),
        std::invalid_argument);
}