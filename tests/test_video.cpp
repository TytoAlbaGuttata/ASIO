#include "asio/video/video_writer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <stdexcept>

TEST_CASE("VideoWriter validates parameters and builds ffmpeg commands", "[video]") {
    const auto cmd = asio::VideoWriter::build_ffmpeg_command("out.mp4", 1920, 1080, 60);
    REQUIRE(cmd.find("-s 1920x1080") != std::string::npos);
    REQUIRE(cmd.find("-r 60") != std::string::npos);
    REQUIRE(cmd.find("-pix_fmt yuv420p") != std::string::npos);
    REQUIRE(cmd.find("'out.mp4'") != std::string::npos);

    const auto cmd_audio =
        asio::VideoWriter::build_ffmpeg_command("out.mp4", 1280, 720, 30, "my song.mp3");
    REQUIRE(cmd_audio.find("-i 'my song.mp3'") != std::string::npos);
    REQUIRE(cmd_audio.find("-shortest") != std::string::npos);

    // Dimensions impaires interdites pour H.264 yuv420p
    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("out.mp4", 1921, 1080, 60),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("out.mp4", 1920, 1080, 0),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(asio::VideoWriter::build_ffmpeg_command("", 1920, 1080, 60),
                      std::invalid_argument);
}

TEST_CASE("VideoWriter encodes a short valid mp4 file", "[video][integration]") {
    const std::filesystem::path temp_out =
        std::filesystem::temp_directory_path() / "asio_test_video.mp4";
    std::filesystem::remove(temp_out);

    {
        asio::VideoWriter writer(temp_out, 64, 64, 30);
        asio::ImageBuffer frame(64, 64, asio::Color{255, 51, 102, 255});

        for (int i = 0; i < 15; ++i) {
            writer.write_frame(frame);
        }
        writer.close();
    }

    REQUIRE(std::filesystem::exists(temp_out));
    REQUIRE(std::filesystem::file_size(temp_out) > 0);
    std::filesystem::remove(temp_out);
}