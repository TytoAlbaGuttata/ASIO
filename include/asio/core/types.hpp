#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace asio {

struct Color {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    bool operator==(const Color&) const = default;

    static Color from_hex(std::string_view hex);
};

struct ImageBuffer {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // Format RGBA contigu (4 octets par pixel)

    ImageBuffer() = default;
    ImageBuffer(int w, int h, Color fill = {});

    static std::size_t byte_size_for_dimensions(int w, int h);

    void validate() const;
    void clear(Color color);
    void set_pixel(int x, int y, Color color);
    Color get_pixel(int x, int y) const;

    const uint8_t* data() const noexcept { return pixels.data(); }
    uint8_t* data() noexcept { return pixels.data(); }
    std::size_t byte_size() const noexcept { return pixels.size(); }
};

struct AudioData {
    int sample_rate = 44100;
    std::vector<float> samples; // Signal mono normalisé entre -1.0 et 1.0
};

struct SpectrumFrame {
    double timestamp = 0.0;
    float low = 0.0f;           // Énergie lissée [0.0, 1.0]
    float mid = 0.0f;           // Énergie lissée [0.0, 1.0]
    float high = 0.0f;          // Énergie lissée [0.0, 1.0]
    std::vector<float> bins;    // Spectre logarithmique normalisé [0.0, 1.0]
    float punch = 0.0f;         // Impact transitoire des basses ("boum") [0.0, 1.0]
};

enum class ShapeType {
    Circle,
    Line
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
    Color background_color = {13, 13, 18, 255};
    Color low_color = {255, 51, 102, 255};
    Color mid_color = {51, 255, 153, 255};
    Color high_color = {51, 153, 255, 255};
    float line_thickness = 4.0f;
    float amplitude = 1.0f;

    // Post-traitement
    bool glow_enabled = true;
    int glow_radius = 12;
    float glow_intensity = 0.8f;
};

} // namespace asio