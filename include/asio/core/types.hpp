#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace asio {

struct Color {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    static Color from_hex(std::string_view hex);

    bool operator==(const Color&) const = default;
};

enum class ShapeType {
    Circle,
    Line
};

enum class GradientType {
    None,
    Radial,
    Vertical
};

struct ImageBuffer {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;

    ImageBuffer() = default;
    ImageBuffer(int w, int h, Color fill = Color{});

    static std::size_t byte_size_for_dimensions(int w, int h);

    [[nodiscard]] std::size_t byte_size() const noexcept {
        return pixels.size();
    }

    [[nodiscard]] uint8_t* data() noexcept {
        return pixels.data();
    }

    [[nodiscard]] const uint8_t* data() const noexcept {
        return pixels.data();
    }

    void validate() const;
    void clear(Color fill);
    [[nodiscard]] Color get_pixel(int x, int y) const;
    void set_pixel(int x, int y, Color c);
};

struct AudioData {
    int sample_rate = 44100;
    std::vector<float> samples;
};

struct SpectrumFrame {
    double timestamp = 0.0;
    float low = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    std::vector<float> bins;
    float punch = 0.0f;
};

struct RenderConfig {
    // Vidéo
    int width = 1920;
    int height = 1080;
    int fps = 60;

    // Audio
    int fft_size = 2048;
    float smoothing = 0.75f;
    float low_max_hz = 250.0f;
    float mid_max_hz = 4000.0f;

    // Visuel
    ShapeType shape = ShapeType::Circle;
    Color background_color{13, 13, 18, 255};
    Color low_color{255, 51, 102, 255};
    Color mid_color{51, 255, 153, 255};
    Color high_color{51, 153, 255, 255};
    GradientType gradient_type = GradientType::None;
    Color low_color_end{255, 51, 102, 255};
    Color mid_color_end{51, 255, 153, 255};
    Color high_color_end{51, 153, 255, 255};
    int low_spikes = 28;
    int mid_spikes = 40;
    int high_spikes = 52;
    float rotation_speed = 0.0f;
    float line_thickness = 4.0f;
    float amplitude = 1.0f;

    // Post-traitement
    bool glow_enabled = true;
    int glow_radius = 12;
    float glow_intensity = 0.8f;
};

} // namespace asio