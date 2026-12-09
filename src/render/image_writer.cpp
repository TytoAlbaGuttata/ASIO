#define _POSIX_C_SOURCE 200809L

#include "asio/render/image_writer.hpp"

#include "../core/shell_escape.hpp"

#include <cstdio>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <sys/wait.h>

namespace asio {

namespace {

struct PipeCloser {
    void operator()(std::FILE* pipe) const noexcept {
        if (pipe) {
            pclose(pipe);
        }
    }
};

} // namespace

void ImageWriter::write(const std::filesystem::path& output_path, const ImageBuffer& image) {
    image.validate();
    if (image.width <= 0 || image.height <= 0) {
        throw std::invalid_argument("Image dimensions must be positive");
    }
    if (output_path.empty()) {
        throw std::invalid_argument("Output image path cannot be empty");
    }

    std::ostringstream cmd;
    cmd << "ffmpeg -y -loglevel error"
        << " -f rawvideo -vcodec rawvideo -pix_fmt rgba"
        << " -s " << image.width << "x" << image.height
        << " -i - -frames:v 1 "
        << detail::shell_escape_path(output_path);

    std::unique_ptr<std::FILE, PipeCloser> pipe(popen(cmd.str().c_str(), "w"));
    if (!pipe) {
        throw std::runtime_error("Failed to start ffmpeg for image export");
    }

    const std::size_t written = std::fwrite(image.data(), 1, image.byte_size(), pipe.get());
    if (written != image.byte_size()) {
        throw std::runtime_error("Failed to write image buffer to ffmpeg pipe");
    }

    const int status = pclose(pipe.release());
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        throw std::runtime_error("ffmpeg failed to encode image: " + output_path.string());
    }
}

} // namespace asio