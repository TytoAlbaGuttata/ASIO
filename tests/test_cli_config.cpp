#include "asio/cli/cli.hpp"

#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <vector>

TEST_CASE("CliParser parses all flags and help option", "[cli]") {
    const std::vector<const char*> args = {"asio",
                                           "-i",
                                           "track.mp3",
                                           "-o",
                                           "out.mp4",
                                           "-c",
                                           "configs/default.json",
                                           "-s",
                                           "line",
                                           "--no-glow"};

    const auto res = asio::CliParser::parse(static_cast<int>(args.size()), args.data());
    REQUIRE_FALSE(res.help_requested);
    REQUIRE(res.options.input_audio == "track.mp3");
    REQUIRE(res.options.output_video == "out.mp4");
    REQUIRE(res.options.config_path.has_value());
    REQUIRE(*res.options.config_path == "configs/default.json");
    REQUIRE(res.options.shape_override == asio::ShapeType::Line);
    REQUIRE(res.options.disable_glow);

    const std::vector<const char*> help_args = {"asio", "--help"};
    const auto help_res =
        asio::CliParser::parse(static_cast<int>(help_args.size()), help_args.data());
    REQUIRE(help_res.help_requested);
    REQUIRE_FALSE(asio::CliParser::usage().empty());
}

TEST_CASE("CliParser rejects missing or invalid arguments", "[cli]") {
    const std::vector<const char*> missing_input = {"asio", "-o", "out.mp4"};
    REQUIRE_THROWS_AS(
        asio::CliParser::parse(static_cast<int>(missing_input.size()), missing_input.data()),
        std::invalid_argument);

    const std::vector<const char*> bad_shape = {"asio", "-i", "a.mp3", "-s", "hexagon"};
    REQUIRE_THROWS_AS(asio::CliParser::parse(static_cast<int>(bad_shape.size()), bad_shape.data()),
                      std::invalid_argument);

    const std::vector<const char*> missing_val = {"asio", "-i"};
    REQUIRE_THROWS_AS(
        asio::CliParser::parse(static_cast<int>(missing_val.size()), missing_val.data()),
        std::invalid_argument);

    const std::vector<const char*> unknown_flag = {"asio", "-i", "a.mp3", "--unknown"};
    REQUIRE_THROWS_AS(
        asio::CliParser::parse(static_cast<int>(unknown_flag.size()), unknown_flag.data()),
        std::invalid_argument);

    REQUIRE_THROWS_AS(asio::CliParser::parse(1, nullptr), std::invalid_argument);
    const char* null_argument[] = {"asio", nullptr};
    REQUIRE_THROWS_AS(asio::CliParser::parse(2, null_argument), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::CliParser::parse(-1, nullptr), std::invalid_argument);
}