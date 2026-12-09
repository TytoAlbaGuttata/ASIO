#pragma once

#include "asio/core/types.hpp"

#include <filesystem>

namespace asio {

class AudioLoader {
  public:
    static AudioData load(const std::filesystem::path& audio_path, int target_sample_rate = 44100);
};

} // namespace asio