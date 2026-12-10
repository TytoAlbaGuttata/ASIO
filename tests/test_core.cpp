#include "asio/core/config_loader.hpp"
#include "asio/core/types.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace {

struct CurrentPathGuard {
    std::filesystem::path previous;
    CurrentPathGuard() : previous(std::filesystem::current_path()) {}
    ~CurrentPathGuard() {
        std::error_code ec;
        std::filesystem::current_path(previous, ec);
    }
};

} // namespace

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
}

TEST_CASE("ConfigLoader resolves short preset names from configs directory", "[core][config]") {
    const auto sandbox = std::filesystem::temp_directory_path() / "asio_resolve_sandbox";
    const auto configs_dir = sandbox / "configs";
    std::filesystem::remove_all(sandbox);
    std::filesystem::create_directories(configs_dir);

    const auto preset_file = configs_dir / "custom_preset.json";
    {
        std::ofstream out(preset_file);
        out << R"({"video":{"width":640,"height":360,"fps":30}})";
    }

    {
        CurrentPathGuard guard;
        std::filesystem::current_path(sandbox);

        const auto resolved_no_ext = asio::ConfigLoader::resolve_config_path("custom_preset");
        REQUIRE(std::filesystem::equivalent(resolved_no_ext, preset_file));

        const auto resolved_with_ext = asio::ConfigLoader::resolve_config_path("custom_preset.json");
        REQUIRE(std::filesystem::equivalent(resolved_with_ext, preset_file));

        const auto cfg = asio::ConfigLoader::load_from_file("custom_preset");
        REQUIRE(cfg.width == 640);
        REQUIRE(cfg.height == 360);
    }

    std::filesystem::remove_all(sandbox);

    const std::string with_null("bad\0name", 8);
    REQUIRE_THROWS_AS(asio::ConfigLoader::resolve_config_path(with_null), std::invalid_argument);
}

TEST_CASE("ConfigLoader parses spikes, rotation_speed and gradients", "[core][config]") {
    SECTION("Integer spikes scales layers proportionally and radial gradient derives end colors") {
        const std::string json = R"({
            "visual": {
                "shape": "circle",
                "colors": { "low": "#800000", "mid": "#008000", "high": "#000080" },
                "spikes": 14,
                "rotation_speed": -1.25,
                "gradient": { "type": "radial" }
            }
        })";

        const asio::RenderConfig cfg = asio::ConfigLoader::load_from_string(json);
        REQUIRE(cfg.low_spikes == 14);
        REQUIRE(cfg.mid_spikes == 20);
        REQUIRE(cfg.high_spikes == 26);
        REQUIRE_THAT(cfg.rotation_speed, Catch::Matchers::WithinAbs(-1.25f, 1e-5f));
        REQUIRE(cfg.gradient_type == asio::GradientType::Radial);
        REQUIRE(cfg.low_color_end.r > cfg.low_color.r);
        REQUIRE(cfg.mid_color_end.g > cfg.mid_color.g);
        REQUIRE(cfg.high_color_end.b > cfg.high_color.b);
    }

    SECTION("Per-layer spikes and explicit vertical gradient colors_end") {
        const std::string json = R"({
            "visual": {
                "shape": "line",
                "spikes": { "low": 10, "mid": 24, "high": 48 },
                "gradient": {
                    "type": "vertical",
                    "colors_end": { "low": "#112233", "mid": "#445566", "high": "#778899" }
                }
            }
        })";

        const asio::RenderConfig cfg = asio::ConfigLoader::load_from_string(json);
        REQUIRE(cfg.low_spikes == 10);
        REQUIRE(cfg.mid_spikes == 24);
        REQUIRE(cfg.high_spikes == 48);
        REQUIRE(cfg.gradient_type == asio::GradientType::Vertical);
        REQUIRE(cfg.low_color_end == asio::Color{0x11, 0x22, 0x33, 255});
        REQUIRE(cfg.mid_color_end == asio::Color{0x44, 0x55, 0x66, 255});
        REQUIRE(cfg.high_color_end == asio::Color{0x77, 0x88, 0x99, 255});
    }

    SECTION("Invalid spikes, rotation_speed or gradient values throw") {
        REQUIRE_THROWS_AS(asio::ConfigLoader::load_from_string(R"({"visual":{"spikes":2}})"),
                          std::invalid_argument);
        REQUIRE_THROWS_AS(
            asio::ConfigLoader::load_from_string(R"({"visual":{"spikes":{"low":600}}})"),
            std::invalid_argument);
        REQUIRE_THROWS_AS(
            asio::ConfigLoader::load_from_string(R"({"visual":{"rotation_speed":150.0}})"),
            std::invalid_argument);
        REQUIRE_THROWS_AS(
            asio::ConfigLoader::load_from_string(R"({"visual":{"gradient":{"type":"diagonal"}}})"),
            std::invalid_argument);
    }
}