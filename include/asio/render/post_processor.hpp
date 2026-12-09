#pragma once

#include "asio/core/types.hpp"

namespace asio {

class PostProcessor {
  public:
    static void apply_glow(ImageBuffer& buffer, const RenderConfig& config);
};

} // namespace asio