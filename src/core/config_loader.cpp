#include "asio/core/config_loader.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#include <string>

namespace asio {

namespace {

ShapeType parse_shape(std::string_view name) {
    if (name == "circle") {
        return ShapeType::Circle;
    }
    if (name == "line") {
        return ShapeType::Line;
    }
    throw std::invalid_argument("Unknown shape type: " + std::string(name));
}

} // namespace

void ConfigLoader::validate(const RenderConfig& config) {
    if (config.width <= 0 || config.width % 2 != 0 || config.height <= 0 || config.height % 2 != 0) {
        throw std::invalid_argument("Video width and height must be positive even integers");
    }
    if (config.fps <= 0) {
        throw std::invalid_argument("Video FPS must be positive");
    }
    if (config.fft_size <= 0 || config.fft_size % 2 != 0) {
        throw std::invalid_argument("FFT size must be a positive even integer");
    }
    if (config.smoothing < 0.0f || config.smoothing >= 1.0f) {
        throw std::invalid_argument("Audio smoothing must be in [0.0, 1.0)");
    }
    if (config.low_max_hz <= 0.0f || config.mid_max_hz <= config.low_max_hz) {
        throw std::invalid_argument("Invalid frequency band thresholds");
    }
    if (config.line_thickness <= 0.0f) {
        throw std::invalid_argument("Line thickness must be positive");
    }
    if (config.amplitude < 0.0f) {
        throw std::invalid_argument("Amplitude must be non-negative");
    }
    if (config.glow_radius < 0 || config.glow_intensity < 0.0f) {
        throw std::invalid_argument("Glow radius and intensity must be non-negative");
    }
}

RenderConfig ConfigLoader::load_from_string(std::string_view json_text) {
    const nlohmann::json root = nlohmann::json::parse(json_text);
    RenderConfig config;

    if (root.contains("video")) {
        const auto& v = root.at("video");
        config.width = v.value("width", config.width);
        config.height = v.value("height", config.height);
        config.fps = v.value("fps", config.fps);
    }

    if (root.contains("audio")) {
        const auto& a = root.at("audio");
        config.fft_size = a.value("fft_size", config.fft_size);
        config.smoothing = a.value("smoothing", config.smoothing);
        config.low_max_hz = a.value("low_max_hz", config.low_max_hz);
        config.mid_max_hz = a.value("mid_max_hz", config.mid_max_hz);
    }

    if (root.contains("visual")) {
        const auto& vis = root.at("visual");
        if (vis.contains("shape")) {
            config.shape = parse_shape(vis.at("shape").get<std::string>());
        }
        if (vis.contains("background_color")) {
            config.background_color =
                Color::from_hex(vis.at("background_color").get<std::string>());
        }
        if (vis.contains("colors")) {
            const auto& colors = vis.at("colors");
            if (colors.contains("low")) {
                config.low_color = Color::from_hex(colors.at("low").get<std::string>());
            }
            if (colors.contains("mid")) {
                config.mid_color = Color::from_hex(colors.at("mid").get<std::string>());
            }
            if (colors.contains("high")) {
                config.high_color = Color::from_hex(colors.at("high").get<std::string>());
            }
        }
        config.line_thickness = vis.value("line_thickness", config.line_thickness);
        config.amplitude = vis.value("amplitude", config.amplitude);

        if (vis.contains("glow")) {
            const auto& glow = vis.at("glow");
            config.glow_enabled = glow.value("enabled", config.glow_enabled);
            config.glow_radius = glow.value("radius", config.glow_radius);
            config.glow_intensity = glow.value("intensity", config.glow_intensity);
        }
    }

    validate(config);
    return config;
}

RenderConfig ConfigLoader::load_from_file(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("Config file does not exist: " + path.string());
    }
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Failed to open config file: " + path.string());
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return load_from_string(buffer.str());
}

} // namespace asio