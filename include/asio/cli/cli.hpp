#pragma once

#include "asio/core/types.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace asio {

struct CliOptions {
    std::filesystem::path input_audio;
    std::filesystem::path output_video = "output.mp4";
    std::optional<std::filesystem::path> config_path;
    std::optional<ShapeType> shape_override;
    bool disable_glow = false;
};

struct CliParseResult {
    CliOptions options;
    bool help_requested = false;
};

class CliParser {
public:
    static CliParseResult parse(int argc, const char* const* argv);
    static std::string usage();
};

} // namespace asio