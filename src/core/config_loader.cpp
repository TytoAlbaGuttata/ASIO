#include "asio/core/config_loader.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#include <string>
#include <cstdlib>

namespace asio {

namespace {

using Json = nlohmann::json;

constexpr int kMaxFps = 1000;
constexpr int kMaxFftSize = 1 << 20;
constexpr int kMaxGlowRadius = 1024;
constexpr float kMaxLineThickness = static_cast<float>(std::numeric_limits<int>::max()) / 4.0f;
constexpr float kMaxGlowIntensity = std::numeric_limits<float>::max() / 256.0f;
constexpr float kMaxSmoothing = 0.99f;
constexpr float kMinFrequencyHz = 20.0f;
constexpr float kMaxFrequencyHz = 20000.0f;

void require_object(const Json& value, const char* name) {
    if (!value.is_object()) {
        throw std::invalid_argument(std::string("Configuration section must be an object: ") +
                                    name);
    }
}

int read_int(const Json& object, const char* key, int fallback) {
    if (!object.contains(key)) {
        return fallback;
    }
    const Json& value = object.at(key);
    if (!value.is_number_integer()) {
        throw std::invalid_argument(std::string("Configuration value must be an integer: ") + key);
    }

    const long double number = value.get<long double>();
    if (number < static_cast<long double>(std::numeric_limits<int>::min()) ||
        number > static_cast<long double>(std::numeric_limits<int>::max())) {
        throw std::invalid_argument(std::string("Configuration integer is out of range: ") + key);
    }
    return static_cast<int>(number);
}

float read_float(const Json& object, const char* key, float fallback) {
    if (!object.contains(key)) {
        return fallback;
    }
    const Json& value = object.at(key);
    if (!value.is_number()) {
        throw std::invalid_argument(std::string("Configuration value must be numeric: ") + key);
    }

    const double number = value.get<double>();
    if (!std::isfinite(number) ||
        number < -static_cast<double>(std::numeric_limits<float>::max()) ||
        number > static_cast<double>(std::numeric_limits<float>::max())) {
        throw std::invalid_argument(std::string("Configuration number is out of range: ") + key);
    }
    return static_cast<float>(number);
}

bool read_bool(const Json& object, const char* key, bool fallback) {
    if (!object.contains(key)) {
        return fallback;
    }
    const Json& value = object.at(key);
    if (!value.is_boolean()) {
        throw std::invalid_argument(std::string("Configuration value must be boolean: ") + key);
    }
    return value.get<bool>();
}

std::string read_string(const Json& object, const char* key) {
    const Json& value = object.at(key);
    if (!value.is_string()) {
        throw std::invalid_argument(std::string("Configuration value must be a string: ") + key);
    }
    return value.get<std::string>();
}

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

void ConfigLoader::validate_video(int width, int height, int fps) {
    if (width <= 0 || width % 2 != 0 || height <= 0 || height % 2 != 0) {
        throw std::invalid_argument("Video dimensions must be positive even integers");
    }
    try {
        ImageBuffer::byte_size_for_dimensions(width, height);
    } catch (const std::length_error&) {
        throw std::invalid_argument("Video dimensions exceed the supported maximum");
    }
    if (fps <= 0 || fps > kMaxFps) {
        throw std::invalid_argument("Video FPS must be between 1 and 1000");
    }
}

void ConfigLoader::validate(const RenderConfig& config) {
    validate_video(config.width, config.height, config.fps);
    if (config.fft_size <= 0 || config.fft_size % 2 != 0 || config.fft_size > kMaxFftSize) {
        throw std::invalid_argument(
            "FFT size must be a positive even integer no greater than 1048576");
    }
    if (!std::isfinite(config.smoothing) || config.smoothing < 0.0f ||
        config.smoothing > kMaxSmoothing) {
        throw std::invalid_argument("Audio smoothing must be in [0.0, 0.99]");
    }
    if (!std::isfinite(config.low_max_hz) || !std::isfinite(config.mid_max_hz) ||
        config.low_max_hz < kMinFrequencyHz || config.mid_max_hz <= config.low_max_hz ||
        config.mid_max_hz > kMaxFrequencyHz) {
        throw std::invalid_argument("Invalid frequency band thresholds");
    }
    if (!std::isfinite(config.line_thickness) || config.line_thickness <= 0.0f ||
        config.line_thickness > kMaxLineThickness) {
        throw std::invalid_argument("Line thickness is outside the safe rendering range");
    }
    const float max_amplitude = static_cast<float>(std::numeric_limits<int>::max()) /
                                (4.0f * static_cast<float>(std::max(config.width, config.height)));
    if (!std::isfinite(config.amplitude) || config.amplitude < 0.0f ||
        config.amplitude > max_amplitude) {
        throw std::invalid_argument("Amplitude is outside the safe rendering range");
    }
    if (config.glow_radius < 0 || config.glow_radius > kMaxGlowRadius ||
        !std::isfinite(config.glow_intensity) || config.glow_intensity < 0.0f ||
        config.glow_intensity > kMaxGlowIntensity) {
        throw std::invalid_argument("Glow radius or intensity is outside its valid range");
    }
    switch (config.shape) {
    case ShapeType::Circle:
    case ShapeType::Line:
        break;
    default:
        throw std::invalid_argument("Unknown shape type");
    }
}

RenderConfig ConfigLoader::load_from_string(std::string_view json_text) {
    Json root;
    try {
        root = Json::parse(json_text);
    } catch (const Json::exception& error) {
        throw std::invalid_argument(std::string("Invalid configuration JSON: ") + error.what());
    }
    require_object(root, "root");

    RenderConfig config;

    if (root.contains("video")) {
        const auto& v = root.at("video");
        require_object(v, "video");
        config.width = read_int(v, "width", config.width);
        config.height = read_int(v, "height", config.height);
        config.fps = read_int(v, "fps", config.fps);
    }

    if (root.contains("audio")) {
        const auto& a = root.at("audio");
        require_object(a, "audio");
        config.fft_size = read_int(a, "fft_size", config.fft_size);
        config.smoothing = read_float(a, "smoothing", config.smoothing);
        config.low_max_hz = read_float(a, "low_max_hz", config.low_max_hz);
        config.mid_max_hz = read_float(a, "mid_max_hz", config.mid_max_hz);
    }

    if (root.contains("visual")) {
        const auto& vis = root.at("visual");
        require_object(vis, "visual");
        if (vis.contains("shape")) {
            config.shape = parse_shape(read_string(vis, "shape"));
        }
        if (vis.contains("background_color")) {
            config.background_color = Color::from_hex(read_string(vis, "background_color"));
        }
        if (vis.contains("colors")) {
            const auto& colors = vis.at("colors");
            require_object(colors, "visual.colors");
            if (colors.contains("low")) {
                config.low_color = Color::from_hex(read_string(colors, "low"));
            }
            if (colors.contains("mid")) {
                config.mid_color = Color::from_hex(read_string(colors, "mid"));
            }
            if (colors.contains("high")) {
                config.high_color = Color::from_hex(read_string(colors, "high"));
            }
        }
        config.line_thickness = read_float(vis, "line_thickness", config.line_thickness);
        config.amplitude = read_float(vis, "amplitude", config.amplitude);

        if (vis.contains("glow")) {
            const auto& glow = vis.at("glow");
            require_object(glow, "visual.glow");
            config.glow_enabled = read_bool(glow, "enabled", config.glow_enabled);
            config.glow_radius = read_int(glow, "radius", config.glow_radius);
            config.glow_intensity = read_float(glow, "intensity", config.glow_intensity);
        }
    }

    validate(config);
    return config;
}

std::filesystem::path ConfigLoader::resolve_config_path(const std::filesystem::path& path) {
    if (path.native().find(std::filesystem::path::value_type{}) !=
        std::filesystem::path::string_type::npos) {
        throw std::invalid_argument("Config path contains a null character");
    }
    if (path.empty()) {
        throw std::runtime_error("Config file does not exist: ");
    }
    if (std::filesystem::exists(path)) {
        return path;
    }

    if (!path.has_parent_path()) {
        std::string filename = path.filename().string();
        if (path.extension() != ".json") {
            filename += ".json";
        }

        const std::filesystem::path local_candidate = std::filesystem::path("configs") / filename;
        if (std::filesystem::exists(local_candidate)) {
            return local_candidate;
        }

        if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0') {
            const std::filesystem::path user_candidate =
                std::filesystem::path(home) / ".config" / "asio" / filename;
            if (std::filesystem::exists(user_candidate)) {
                return user_candidate;
            }
        }

#ifdef ASIO_INSTALL_DATADIR
        const std::filesystem::path system_candidate =
            std::filesystem::path(ASIO_INSTALL_DATADIR) / "configs" / filename;
        if (std::filesystem::exists(system_candidate)) {
            return system_candidate;
        }
#endif
    }

    throw std::runtime_error("Config file does not exist: " + path.string());
}

RenderConfig ConfigLoader::load_from_file(const std::filesystem::path& path) {
    const std::filesystem::path resolved = resolve_config_path(path);
    std::ifstream file(resolved);
    if (!file) {
        throw std::runtime_error("Failed to open config file: " + resolved.string());
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (file.bad()) {
        throw std::runtime_error("Failed to read config file: " + resolved.string());
    }
    return load_from_string(buffer.str());
}

} // namespace asio