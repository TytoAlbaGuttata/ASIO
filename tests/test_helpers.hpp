#pragma once

#include "asio/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace asio::test_helpers {

inline AudioData make_sine(float frequency_hz,
                           float duration_sec,
                           int sample_rate = 44100,
                           float amplitude = 0.8f) {
    AudioData data;
    data.sample_rate = sample_rate;
    const auto total = static_cast<std::size_t>(duration_sec * static_cast<float>(sample_rate));
    data.samples.resize(total);

    for (std::size_t i = 0; i < total; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(sample_rate);
        data.samples[i] =
            amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency_hz * t));
    }
    return data;
}

inline void write_wav_file(const std::filesystem::path& path, const AudioData& audio) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Failed to open WAV path for writing: " + path.string());
    }

    const uint16_t num_channels = 1;
    const uint16_t bits_per_sample = 16;
    const auto sample_rate = static_cast<uint32_t>(audio.sample_rate);
    const uint32_t byte_rate = sample_rate * num_channels * (bits_per_sample / 8);
    const uint16_t block_align = num_channels * (bits_per_sample / 8);
    const auto data_bytes = static_cast<uint32_t>(audio.samples.size() * sizeof(int16_t));
    const uint32_t riff_size = 36 + data_bytes;

    auto write_u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), sizeof(v)); };
    auto write_u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), sizeof(v)); };

    out.write("RIFF", 4);
    write_u32(riff_size);
    out.write("WAVE", 4);

    out.write("fmt ", 4);
    write_u32(16);
    write_u16(1); // PCM
    write_u16(num_channels);
    write_u32(sample_rate);
    write_u32(byte_rate);
    write_u16(block_align);
    write_u16(bits_per_sample);

    out.write("data", 4);
    write_u32(data_bytes);

    for (float s : audio.samples) {
        const float clamped = std::clamp(s, -1.0f, 1.0f);
        const auto pcm = static_cast<int16_t>(std::lround(clamped * 32767.0f));
        write_u16(static_cast<uint16_t>(pcm));
    }
}

} // namespace asio::test_helpers