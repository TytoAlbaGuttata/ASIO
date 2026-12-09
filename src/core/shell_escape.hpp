#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>

namespace asio::detail {

inline std::string shell_escape_path(const std::filesystem::path& path) {
    const std::string raw = path.string();
    if (raw.find('\0') != std::string::npos) {
        throw std::invalid_argument("Path contains a null character");
    }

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

} // namespace asio::detail
