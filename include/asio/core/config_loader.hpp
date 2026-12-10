#pragma once

#include "asio/core/types.hpp"

#include <filesystem>
#include <string_view>

namespace asio {

class ConfigLoader {
public:
    static std::filesystem::path resolve_config_path(const std::filesystem::path& path);
    static RenderConfig load_from_file(const std::filesystem::path& path);
    static RenderConfig load_from_string(std::string_view json_text);
    static void validate_video(int width, int height, int fps);
    static void validate(const RenderConfig& config);
};

} // namespace asio