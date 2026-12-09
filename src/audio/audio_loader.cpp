#define _POSIX_C_SOURCE 200809L

#include "asio/audio/audio_loader.hpp"

#include <array>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>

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

AudioData AudioLoader::load(const std::filesystem::path& audio_path, int target_sample_rate) {
    if (target_sample_rate <= 0) {
        throw std::invalid_argument("Sample rate must be positive");
    }
    if (!std::filesystem::exists(audio_path)) {
        throw std::runtime_error("Audio file does not exist: " + audio_path.string());
    }

    std::ostringstream cmd;
    cmd << "ffmpeg -v error"
        << " -i " << shell_escape(audio_path)
        << " -f f32le -acodec pcm_f32le -ac 1"
        << " -ar " << target_sample_rate
        << " -";

    std::FILE* pipe = popen(cmd.str().c_str(), "r");
    if (!pipe) {
        throw std::runtime_error("Failed to start ffmpeg for audio decoding");
    }

    AudioData data;
    data.sample_rate = target_sample_rate;

    std::array<float, 4096> chunk{};
    while (true) {
        const std::size_t read_count = std::fread(chunk.data(), sizeof(float), chunk.size(), pipe);
        if (read_count > 0) {
            data.samples.insert(data.samples.end(), chunk.begin(), chunk.begin() + read_count);
        }
        if (read_count < chunk.size()) {
            break;
        }
    }

    const int status = pclose(pipe);
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        throw std::runtime_error("ffmpeg failed to decode audio file: " + audio_path.string());
    }
    if (data.samples.empty()) {
        throw std::runtime_error("Decoded audio stream is empty");
    }

    return data;
}

} // namespace asio