#pragma once

#include "asio/core/types.hpp"

#include <filesystem>

namespace asio {

class ImageWriter {
  public:
    static void write(const std::filesystem::path& output_path, const ImageBuffer& image);
};

} // namespace asio