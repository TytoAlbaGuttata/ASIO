#define _POSIX_C_SOURCE 200809L

#include "asio/audio/audio_loader.hpp"

#include "audio_validation.hpp"
#include "../core/shell_escape.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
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

AudioData AudioLoader::load(const std::filesystem::path& audio_path, int target_sample_rate) {
    audio_detail::validate_sample_rate(target_sample_rate);
    if (audio_path.empty() || audio_path.native().find(std::filesystem::path::value_type{}) !=
                                  std::filesystem::path::string_type::npos) {
        throw std::invalid_argument("Audio path must be non-empty and contain no null character");
    }
    if (!std::filesystem::exists(audio_path)) {
        throw std::runtime_error("Audio file does not exist: " + audio_path.string());
    }

    std::ostringstream cmd;
    cmd << "ffmpeg -v error"
        << " -i " << detail::shell_escape_path(audio_path)
        << " -f f32le -acodec pcm_f32le -ac 1"
        << " -ar " << target_sample_rate
        << " -";

    std::unique_ptr<std::FILE, PipeCloser> pipe(popen(cmd.str().c_str(), "r"));
    if (!pipe) {
        throw std::runtime_error("Failed to start ffmpeg for audio decoding");
    }

    AudioData data;
    data.sample_rate = target_sample_rate;

    std::array<float, 4096> chunk{};
    while (true) {
        const std::size_t read_count =
            std::fread(chunk.data(), sizeof(float), chunk.size(), pipe.get());
        if (read_count > 0) {
            data.samples.insert(data.samples.end(), chunk.begin(), chunk.begin() + read_count);
        }
        if (read_count < chunk.size()) {
            if (std::ferror(pipe.get())) {
                throw std::runtime_error("Failed while reading decoded audio data");
            }
            break;
        }
    }

    std::FILE* raw_pipe = pipe.release();
    const int status = pclose(raw_pipe);
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        throw std::runtime_error("ffmpeg failed to decode audio file: " + audio_path.string());
    }
    if (data.samples.empty()) {
        throw std::runtime_error("Decoded audio stream is empty");
    }
    for (float& sample : data.samples) {
        if (!std::isfinite(sample)) {
            throw std::runtime_error("ffmpeg produced a non-finite audio sample");
        }
        sample = std::clamp(sample, -1.0f, 1.0f);
    }

    return data;
}

} // namespace asio