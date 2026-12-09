#include "asio/audio/audio_loader.hpp"
#include "asio/audio/spectrum_analyzer.hpp"
#include "test_helpers.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <filesystem>
#include <limits>
#include <stdexcept>

TEST_CASE("SpectrumAnalyzer produces zero energy and centered frame timestamps on silence",
          "[audio][fft]") {
    asio::AudioData silence;
    silence.sample_rate = 44100;
    silence.samples.assign(44100, 0.0f);

    asio::RenderConfig config;
    config.fps = 30;
    config.fft_size = 2048;

    const auto frames = asio::SpectrumAnalyzer::analyze(silence, config);
    REQUIRE(frames.size() == 30);

    for (std::size_t i = 0; i < frames.size(); ++i) {
        const double expected_ts = (static_cast<double>(i) + 0.5) / 30.0;
        REQUIRE_THAT(frames[i].timestamp, Catch::Matchers::WithinAbs(expected_ts, 1e-6));
        REQUIRE(frames[i].bins.size() == 128);
        REQUIRE_THAT(frames[i].low, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
        REQUIRE_THAT(frames[i].mid, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
        REQUIRE_THAT(frames[i].high, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
        REQUIRE_THAT(frames[i].punch, Catch::Matchers::WithinAbs(0.0f, 1e-5f));
    }
}

TEST_CASE("SpectrumAnalyzer isolates low, mid, and high frequency bands", "[audio][fft]") {
    asio::RenderConfig config;
    config.fps = 30;
    config.fft_size = 2048;
    config.smoothing = 0.0f;
    config.low_max_hz = 250.0f;
    config.mid_max_hz = 4000.0f;

    SECTION("100 Hz activates low band") {
        const auto frames =
            asio::SpectrumAnalyzer::analyze(asio::test_helpers::make_sine(100.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.low > 0.6f);
        REQUIRE(mid_frame.mid < 0.05f);
        REQUIRE(mid_frame.high < 0.05f);
    }

    SECTION("1000 Hz activates mid band") {
        const auto frames =
            asio::SpectrumAnalyzer::analyze(asio::test_helpers::make_sine(1000.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.mid > 0.6f);
        REQUIRE(mid_frame.low < 0.05f);
        REQUIRE(mid_frame.high < 0.05f);
    }

    SECTION("8000 Hz activates high band") {
        const auto frames =
            asio::SpectrumAnalyzer::analyze(asio::test_helpers::make_sine(8000.0f, 0.5f), config);
        const auto& mid_frame = frames[frames.size() / 2];
        REQUIRE(mid_frame.high > 0.6f);
        REQUIRE(mid_frame.low < 0.05f);
        REQUIRE(mid_frame.mid < 0.05f);
    }
}

TEST_CASE("SpectrumAnalyzer detects transient bass punch on sudden kick impact", "[audio][fft]") {
    constexpr int kRate = 44100;
    asio::AudioData signal;
    signal.sample_rate = kRate;
    // 0.5 s de silence suivis de 0.5 s de basse à 80 Hz
    signal.samples.assign(kRate, 0.0f);
    const auto kick = asio::test_helpers::make_sine(80.0f, 0.5f, kRate, 0.95f);
    std::copy(kick.samples.begin(), kick.samples.end(), signal.samples.begin() + (kRate / 2));

    asio::RenderConfig config;
    config.fps = 30;
    config.fft_size = 2048;

    const auto frames = asio::SpectrumAnalyzer::analyze(signal, config);
    REQUIRE(frames.size() == 30);

    // Avant l'impact (frame 5) : aucun punch
    REQUIRE_THAT(frames[5].punch, Catch::Matchers::WithinAbs(0.0f, 1e-4f));

    // Juste après l'impact (frames 16-18) : pic de punch détecté
    float peak_punch = 0.0f;
    for (std::size_t f = 15; f <= 19; ++f) {
        peak_punch = std::max(peak_punch, frames[f].punch);
    }
    REQUIRE(peak_punch > 0.5f);
}

TEST_CASE("SpectrumAnalyzer rejects inconsistent frequency ranges and non-finite samples",
          "[audio][fft]") {
    asio::RenderConfig config;
    config.mid_max_hz = 12000.0f;
    asio::AudioData audio;
    audio.sample_rate = 16000;
    audio.samples.assign(16000, 0.0f);

    REQUIRE_THROWS_AS(asio::SpectrumAnalyzer::analyze(audio, config), std::invalid_argument);

    config.mid_max_hz = 4000.0f;
    audio.samples[0] = 1.1f;
    REQUIRE_THROWS_AS(asio::SpectrumAnalyzer::analyze(audio, config), std::invalid_argument);

    audio.samples[0] = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_THROWS_AS(asio::SpectrumAnalyzer::analyze(audio, config), std::invalid_argument);
}

TEST_CASE("AudioLoader decodes valid WAV files and rejects invalid inputs", "[audio][loader]") {
    const auto tmp_wav = std::filesystem::temp_directory_path() / "asio_unit_tone.wav";
    std::filesystem::remove(tmp_wav);

    const auto original = asio::test_helpers::make_sine(440.0f, 0.25f, 44100, 0.7f);
    asio::test_helpers::write_wav_file(tmp_wav, original);

    const asio::AudioData loaded = asio::AudioLoader::load(tmp_wav, 44100);
    std::filesystem::remove(tmp_wav);

    REQUIRE(loaded.sample_rate == 44100);
    REQUIRE(loaded.samples.size() == original.samples.size());

    REQUIRE_THROWS_AS(asio::AudioLoader::load("non_existent_audio_file.mp3"), std::runtime_error);
    REQUIRE_THROWS_AS(asio::AudioLoader::load(tmp_wav, 0), std::invalid_argument);
}