#include "asio/video/video_writer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <stdexcept>
#include <utility>

TEST_CASE("VideoWriter validates parameters and builds synchronized ffmpeg commands", "[video]") {
    const auto cmd = asio::VideoWriter::build_ffmpeg_command("out.mp4", 1920, 1080, 60);
    REQUIRE(cmd.find("-s 1920x1080") != std::string::npos);
    REQUIRE(cmd.find("-r 60") != std::string::npos);
    REQUIRE(cmd.find("-pix_fmt yuv420p") != std::string::npos);
    REQUIRE(cmd.find("'out.mp4'") != std::string::npos);

    const auto cmd_audio =
        asio::VideoWriter::build_ffmpeg_command("out.mp4", 1280, 720, 30, "my song.mp3");
    REQUIRE(cmd_audio.find("-i 'my song.mp3'") != std::string::npos);
    REQUIRE(cmd_audio.find("aresample=async=1:first_pts=0") != std::string::npos);
    REQUIRE(cmd_audio.find("-shortest") != std::string::npos);

    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("out.mp4", 1921, 1080, 60),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("out.mp4", 1920, 1080, 0),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("", 1920, 1080, 60),
                      std::invalid_argument);
}

TEST_CASE("VideoWriter encodes frames and supports move semantics", "[video]") {
    const std::filesystem::path temp_out =
        std::filesystem::temp_directory_path() / "asio_test_video.mp4";
    std::filesystem::remove(temp_out);

    {
        asio::VideoWriter initial(temp_out, 64, 64, 30);
        asio::VideoWriter writer = std::move(initial);

        asio::ImageBuffer frame(64, 64, asio::Color{255, 51, 102, 255});
        for (int i = 0; i < 10; ++i) {
            writer.write_frame(frame);
        }

        // Dimensions incompatibles rejetées
        asio::ImageBuffer wrong_size(32, 32);
        REQUIRE_THROWS_AS(writer.write_frame(wrong_size), std::invalid_argument);

        writer.close();
        REQUIRE_THROWS_AS(writer.write_frame(frame), std::runtime_error);
    }

    REQUIRE(std::filesystem::exists(temp_out));
    REQUIRE(std::filesystem::file_size(temp_out) > 0);
    std::filesystem::remove(temp_out);
}