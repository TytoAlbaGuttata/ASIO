#define _POSIX_C_SOURCE 200809L

#include "asio/video/video_writer.hpp"

#include <sstream>
#include <stdexcept>
#include <sys/wait.h>
#include <utility>

namespace asio {

namespace {

std::string shell_escape(const std::filesystem::path& path) {
    const std::string raw = path.string();
    std::string escaped = "'";
    for (char c : raw) {
        if (c == '\'') {
            escaped += "'\\''";
        } else {
            escaped += c;
        }
    }
    escaped += "'";
    return escaped;
}

} // namespace

std::string VideoWriter::build_ffmpeg_command(
    const std::filesystem::path& output_path,
    int width,
    int height,
    int fps,
    const std::optional<std::filesystem::path>& audio_path) {
    if (width <= 0 || height <= 0 || width % 2 != 0 || height % 2 != 0) {
        throw std::invalid_argument("Video dimensions must be positive even integers");
    }
    if (fps <= 0) {
        throw std::invalid_argument("FPS must be positive");
    }
    if (output_path.empty()) {
        throw std::invalid_argument("Output path cannot be empty");
    }

    std::ostringstream cmd;
    cmd << "ffmpeg -y -loglevel error"
        << " -f rawvideo -vcodec rawvideo -pix_fmt rgba"
        << " -s " << width << "x" << height
        << " -r " << fps
        << " -i -";

    if (audio_path.has_value() && !audio_path->empty()) {
        cmd << " -i " << shell_escape(*audio_path)
            << " -c:a aac -b:a 192k -shortest";
    }

    // yuv420p garantit la compatibilité avec QuickTime sur macOS
    cmd << " -c:v libx264 -pix_fmt yuv420p -preset fast -crf 18 "
        << shell_escape(output_path);

    return cmd.str();
}

VideoWriter::VideoWriter(const std::filesystem::path& output_path,
                         int width,
                         int height,
                         int fps,
                         const std::optional<std::filesystem::path>& audio_path)
    : width_(width), height_(height) {
    const std::string command = build_ffmpeg_command(output_path, width, height, fps, audio_path);
    pipe_ = popen(command.c_str(), "w");
    if (!pipe_) {
        throw std::runtime_error("Failed to start ffmpeg process");
    }
}

VideoWriter::~VideoWriter() noexcept {
    if (pipe_) {
        pclose(pipe_);
        pipe_ = nullptr;
    }
}

VideoWriter::VideoWriter(VideoWriter&& other) noexcept
    : width_(other.width_),
      height_(other.height_),
      pipe_(std::exchange(other.pipe_, nullptr)) {}

VideoWriter& VideoWriter::operator=(VideoWriter&& other) noexcept {
    if (this != &other) {
        if (pipe_) {
            pclose(pipe_);
        }
        width_ = other.width_;
        height_ = other.height_;
        pipe_ = std::exchange(other.pipe_, nullptr);
    }
    return *this;
}

void VideoWriter::write_frame(const ImageBuffer& frame) {
    if (!pipe_) {
        throw std::runtime_error("VideoWriter is already closed");
    }
    if (frame.width != width_ || frame.height != height_) {
        throw std::invalid_argument("Frame dimensions do not match VideoWriter configuration");
    }

    const std::size_t written = std::fwrite(frame.data(), 1, frame.byte_size(), pipe_);
    if (written != frame.byte_size()) {
        throw std::runtime_error("Failed to write complete frame to ffmpeg pipe");
    }
}

void VideoWriter::close() {
    if (!pipe_) {
        return;
    }
    const int status = pclose(pipe_);
    pipe_ = nullptr;

    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        throw std::runtime_error("ffmpeg exited with an error while encoding video");
    }
}

} // namespace asio