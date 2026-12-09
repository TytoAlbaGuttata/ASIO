#define _POSIX_C_SOURCE 200809L

#include "asio/audio/audio_loader.hpp"
#include "asio/audio/spectrum_analyzer.hpp"
#include "asio/core/config_loader.hpp"
#include "asio/render/post_processor.hpp"
#include "asio/render/renderer.hpp"
#include "asio/video/video_writer.hpp"
#include "test_helpers.hpp"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

std::string probe_streams(const std::filesystem::path& media_path) {
    const std::string cmd = "ffprobe -v error -show_entries stream=codec_type -of "
                            "default=noprint_wrappers=1:nokey=1 '" +
                            media_path.string() + "'";

    std::FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        return {};
    }

    std::string output;
    std::array<char, 128> buf{};
    while (const std::size_t n = std::fread(buf.data(), 1, buf.size(), pipe)) {
        output.append(buf.data(), n);
    }
    pclose(pipe);
    return output;
}

} // namespace

TEST_CASE("Full pipeline generates valid MP4 with audio and video streams", "[integration]") {
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto wav_path = tmp_dir / "asio_e2e_input.wav";
    const auto mp4_path = tmp_dir / "asio_e2e_output.mp4";

    std::filesystem::remove(wav_path);
    std::filesystem::remove(mp4_path);

    // Génération d'un signal composite (basse + médium + aigu) de 0.6 seconde
    constexpr int kRate = 44100;
    const auto low = asio::test_helpers::make_sine(90.0f, 0.6f, kRate, 0.4f);
    const auto mid = asio::test_helpers::make_sine(1200.0f, 0.6f, kRate, 0.3f);
    const auto high = asio::test_helpers::make_sine(7500.0f, 0.6f, kRate, 0.25f);

    asio::AudioData composite;
    composite.sample_rate = kRate;
    composite.samples.resize(low.samples.size());
    for (std::size_t i = 0; i < composite.samples.size(); ++i) {
        composite.samples[i] = low.samples[i] + mid.samples[i] + high.samples[i];
    }
    asio::test_helpers::write_wav_file(wav_path, composite);

    for (const char* shape_name : {"circle", "line"}) {
        DYNAMIC_SECTION("Shape: " << shape_name) {
            const std::string cfg_json = std::string(R"({
                "video": { "width": 320, "height": 180, "fps": 24 },
                "visual": { "shape": ")") +
                                         shape_name +
                                         R"(", "glow": { "enabled": true, "radius": 4 } }
            })";

            const asio::RenderConfig config = asio::ConfigLoader::load_from_string(cfg_json);
            const asio::AudioData audio = asio::AudioLoader::load(wav_path);
            const auto frames = asio::SpectrumAnalyzer::analyze(audio, config);
            REQUIRE(frames.size() == 15);

            const auto renderer = asio::create_renderer(config.shape);
            asio::ImageBuffer buffer(config.width, config.height, config.background_color);
            asio::VideoWriter writer(mp4_path, config.width, config.height, config.fps, wav_path);

            for (const auto& frame : frames) {
                renderer->render(frame, config, buffer);
                asio::PostProcessor::apply_glow(buffer, config);
                writer.write_frame(buffer);
            }
            writer.close();

            REQUIRE(std::filesystem::exists(mp4_path));
            REQUIRE(std::filesystem::file_size(mp4_path) > 1024);

            const std::string streams = probe_streams(mp4_path);
            REQUIRE(streams.find("video") != std::string::npos);
            REQUIRE(streams.find("audio") != std::string::npos);

            std::filesystem::remove(mp4_path);
        }
    }

    std::filesystem::remove(wav_path);
}