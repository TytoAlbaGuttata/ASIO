#pragma once

#include "asio/core/types.hpp"

#include <vector>

namespace asio {

class PostProcessor {
  public:
    void process(ImageBuffer& buffer, const RenderConfig& config);

    static void apply_glow(ImageBuffer& buffer, const RenderConfig& config);

  private:
    int cached_radius_ = -1;
    std::vector<float> kernel_;
    std::vector<float> source_rgb_;
    std::vector<float> temp_rgb_;
    std::vector<float> blurred_rgb_;
};

} // namespace asio