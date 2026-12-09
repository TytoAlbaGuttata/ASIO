#pragma once

#include <stdexcept>

namespace asio::audio_detail {

inline void validate_sample_rate(int sample_rate) {
    if (sample_rate < 40 || sample_rate > 768000) {
        throw std::invalid_argument("Audio sample rate must be between 40 and 768000 Hz");
    }
}

} // namespace asio::audio_detail
