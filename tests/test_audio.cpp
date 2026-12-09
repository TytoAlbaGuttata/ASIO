#include "asio/audio/audio_loader.hpp"
#include "asio/audio/spectrum_analyzer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace {

asio::AudioData generate_sine(float frequency_hz, float duration_sec, int sample_rate = 44100) {
    asio::AudioData data;
    data.sample_rate = sample_rate;
    const auto total_samples = static_cast<std::size_t>(duration_sec * static_cast<float>(sample_rate));
    data.samples.resize(total_samples);

    for (std::size_t i = 0; i < total_samples; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(sample_rate);
        data.samples[i] =
            static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency_hz * t));
    }
    return data;
}

} // namespace

TEST_CASE("SpectrumAnalyzer produces zero energy on silence", "[audio][fft]") {
    asio::AudioData silence;
    silence.sample_rate = 44100;
    silence.samples.assign(44100, 0.0f);

    asio::RenderConfig config;
    config.fps = 30;
    config.fft_size = 2048;

    const auto frames = asio::SpectrumAnalyzer::analyze(silence, config);
    REQUIRE(frames.size() == 30);

    for (const auto& frame : frames) {
        REQUIRE_THAT(frame.low, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
        REQUIRE_THAT(frame.mid, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
        REQUIRE_THAT(frame.high, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
    }
}

TEST_CASE("SpectrumAnalyzer isolates low, mid, and high frequency sine waves", "[audio][fft]") {
    asio::RenderConfig config;
    config.fps = 30;
    config.fft_size = 2048;
    config.smoothing = 0.0f;
    config.low_max_hz = 250.0f;
    config.mid_max_hz = 4000.0f;

    SECTION("100 Hz activates low band") {
        const auto frames = asio::SpectrumAnalyzer::analyze(generate_sine(100.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.low > 0.5f);
        REQUIRE(mid_frame.mid < 0.05f);
        REQUIRE(mid_frame.high < 0.05f);
    }

    SECTION("1000 Hz activates mid band") {
        const auto frames = asio::SpectrumAnalyzer::analyze(generate_sine(1000.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.mid > 0.5f);
        REQUIRE(mid_frame.low < 0.05f);
        REQUIRE(mid_frame.high < 0.05f);
    }

    SECTION("8000 Hz activates high band") {
        const auto frames = asio::SpectrumAnalyzer::analyze(generate_sine(8000.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.high > 0.5f);
        REQUIRE(mid_frame.low < 0.05f);
        REQUIRE(mid_frame.mid < 0.05f);
    }
}

TEST_CASE("Audio module validates inputs", "[audio]") {
    asio::AudioData valid = generate_sine(440.0f, 0.2f);
    asio::RenderConfig bad_fft;
    bad_fft.fft_size = 1023; // Impair interdit

    REQUIRE_THROWS_AS(asio::SpectrumAnalyzer::analyze(valid, bad_fft), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::AudioLoader::load("non_existent_audio_file.mp3"), std::runtime_error);
}