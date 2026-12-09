#pragma once

#include "asio/core/types.hpp"

#include <vector>

namespace asio {

class SpectrumAnalyzer {
  public:
    static std::vector<SpectrumFrame> analyze(const AudioData& audio, const RenderConfig& config);
};

} // namespace asio