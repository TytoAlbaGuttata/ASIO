#include "asio/core/types.hpp"

#include <charconv>
#include <limits>
#include <stdexcept>

namespace asio {

namespace {

uint8_t parse_hex_byte(std::string_view sv) {
    uint8_t value = 0;
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value, 16);
    if (ec != std::errc{} || ptr != sv.data() + sv.size()) {
        throw std::invalid_argument("Invalid hex color component");
    }
    return value;
}

} // namespace

Color Color::from_hex(std::string_view hex) {
    if (hex.empty() || hex[0] != '#') {
        throw std::invalid_argument("Hex color must start with '#'");
    }
    hex.remove_prefix(1);

    if (hex.size() != 6 && hex.size() != 8) {
        throw std::invalid_argument("Hex color must have 6 or 8 hex digits");
    }

    Color color;
    color.r = parse_hex_byte(hex.substr(0, 2));
    color.g = parse_hex_byte(hex.substr(2, 2));
    color.b = parse_hex_byte(hex.substr(4, 2));
    color.a = (hex.size() == 8) ? parse_hex_byte(hex.substr(6, 2)) : 255;
    return color;
}

ImageBuffer::ImageBuffer(int w, int h, Color fill) : width(w), height(h) {
    pixels.resize(byte_size_for_dimensions(w, h));
    clear(fill);
}

std::size_t ImageBuffer::byte_size_for_dimensions(int w, int h) {
    if (w < 0 || h < 0) {
        throw std::invalid_argument("ImageBuffer dimensions must be non-negative");
    }

    constexpr int max_dimension = 16384;
    constexpr std::size_t max_pixels = 16U * 1024U * 1024U;
    if (w > max_dimension || h > max_dimension) {
        throw std::length_error("ImageBuffer dimensions exceed the supported maximum");
    }

    const auto width = static_cast<std::size_t>(w);
    const auto height = static_cast<std::size_t>(h);
    if (height != 0 && width > max_pixels / height) {
        throw std::length_error("ImageBuffer pixel count exceeds the supported maximum");
    }

    constexpr std::size_t channels = 4;
    const auto max_bytes = std::vector<uint8_t>().max_size();
    if (height != 0 && width > max_bytes / channels / height) {
        throw std::length_error("ImageBuffer dimensions exceed the maximum buffer size");
    }
    return width * height * channels;
}

void ImageBuffer::validate() const {
    if (pixels.size() != byte_size_for_dimensions(width, height)) {
        throw std::logic_error("ImageBuffer dimensions do not match its pixel storage");
    }
}

void ImageBuffer::clear(Color color) {
    validate();
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        pixels[i] = color.r;
        pixels[i + 1] = color.g;
        pixels[i + 2] = color.b;
        pixels[i + 3] = color.a;
    }
}

void ImageBuffer::set_pixel(int x, int y, Color color) {
    validate();
    if (x < 0 || x >= width || y < 0 || y >= height) {
        return;
    }
    const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                             static_cast<std::size_t>(x)) *
                            4;
    pixels[idx] = color.r;
    pixels[idx + 1] = color.g;
    pixels[idx + 2] = color.b;
    pixels[idx + 3] = color.a;
}

Color ImageBuffer::get_pixel(int x, int y) const {
    validate();
    if (x < 0 || x >= width || y < 0 || y >= height) {
        return Color{0, 0, 0, 0};
    }
    const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                             static_cast<std::size_t>(x)) *
                            4;
    return Color{pixels[idx], pixels[idx + 1], pixels[idx + 2], pixels[idx + 3]};
}

} // namespace asio