#include "asio/cli/cli.hpp"

#include <stdexcept>
#include <string_view>

namespace asio {

std::string CliParser::usage() {
    return "Usage: asio -i <audio_file> [-o <output.mp4>] [-c <config.json>] [--shape circle|line] [--no-glow]\n"
           "\n"
           "Options:\n"
           "  -i, --input <path>     Input audio file (.mp3, .wav, .flac)\n"
           "  -o, --output <path>    Output video file (default: output.mp4)\n"
           "  -c, --config <path>    JSON configuration file\n"
           "  -s, --shape <type>     Override visual shape (circle or line)\n"
           "      --no-glow          Disable glow post-processing\n"
           "  -h, --help             Show this help message\n";
}

CliParseResult CliParser::parse(int argc, const char* const* argv) {
    if (argc < 0 || (argc > 0 && argv == nullptr)) {
        throw std::invalid_argument("Invalid argument vector");
    }

    CliParseResult result;

    auto require_value = [&](int& index, std::string_view flag) -> std::string_view {
        if (index + 1 >= argc || argv[index + 1] == nullptr) {
            throw std::invalid_argument("Missing value for option: " + std::string(flag));
        }
        ++index;
        return argv[index];
    };

    for (int i = 1; i < argc; ++i) {
        if (argv[i] == nullptr) {
            throw std::invalid_argument("Argument vector contains a null entry");
        }
        const std::string_view arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            result.help_requested = true;
            return result;
        }
        if (arg == "-i" || arg == "--input") {
            result.options.input_audio = require_value(i, arg);
        } else if (arg == "-o" || arg == "--output") {
            result.options.output_video = require_value(i, arg);
        } else if (arg == "-c" || arg == "--config") {
            result.options.config_path = std::filesystem::path(require_value(i, arg));
        } else if (arg == "-s" || arg == "--shape") {
            const std::string_view shape = require_value(i, arg);
            if (shape == "circle") {
                result.options.shape_override = ShapeType::Circle;
            } else if (shape == "line") {
                result.options.shape_override = ShapeType::Line;
            } else {
                throw std::invalid_argument("Invalid shape: " + std::string(shape));
            }
        } else if (arg == "--no-glow") {
            result.options.disable_glow = true;
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(arg));
        }
    }

    if (result.options.input_audio.empty()) {
        throw std::invalid_argument("Input audio file is required (-i / --input)");
    }

    return result;
}

} // namespace asio