#pragma once

#include "asio/core/types.hpp"

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>

namespace asio {

class VideoWriter {
public:
    VideoWriter(const std::filesystem::path& output_path,
                int width,
                int height,
                int fps,
                const std::optional<std::filesystem::path>& audio_path = std::nullopt);

    ~VideoWriter() noexcept;

    VideoWriter(const VideoWriter&) = delete;
    VideoWriter& operator=(const VideoWriter&) = delete;
    VideoWriter(VideoWriter&& other) noexcept;
    VideoWriter& operator=(VideoWriter&& other) noexcept;

    void write_frame(const ImageBuffer& frame);
    void close();

    static std::string build_ffmpeg_command(
        const std::filesystem::path& output_path,
        int width,
        int height,
        int fps,
        const std::optional<std::filesystem::path>& audio_path = std::nullopt);

private:
    int width_ = 0;
    int height_ = 0;
    std::FILE* pipe_ = nullptr;
};

} // namespace asio