#include "asio/core/types.hpp"

#include <catch2/catch_test_macros.hpp>
#include <stdexcept>

TEST_CASE("Color::from_hex parses valid RGB and RGBA strings", "[core][color]") {
    REQUIRE(asio::Color::from_hex("#FF3366") == asio::Color{255, 51, 102, 255});
    REQUIRE(asio::Color::from_hex("#0d0d12") == asio::Color{13, 13, 18, 255});
    REQUIRE(asio::Color::from_hex("#33FF9980") == asio::Color{51, 255, 153, 128});
}

TEST_CASE("Color::from_hex throws on malformed input", "[core][color]") {
    REQUIRE_THROWS_AS(asio::Color::from_hex("FF3366"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex("#FFF"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex("#GGGGGG"), std::invalid_argument);
    REQUIRE_THROWS_AS(asio::Color::from_hex(""), std::invalid_argument);
}

TEST_CASE("ImageBuffer initializes, reads, writes and bounds-checks pixels", "[core][image]") {
    const asio::Color bg{10, 20, 30, 255};
    asio::ImageBuffer img(4, 3, bg);

    REQUIRE(img.byte_size() == 4 * 3 * 4);
    REQUIRE(img.get_pixel(2, 1) == bg);

    const asio::Color accent{255, 0, 128, 255};
    img.set_pixel(2, 1, accent);
    REQUIRE(img.get_pixel(2, 1) == accent);

    // Hors limites : aucune écriture et lecture transparente
    img.set_pixel(-1, 0, accent);
    img.set_pixel(4, 3, accent);
    REQUIRE(img.get_pixel(-1, 0) == asio::Color{0, 0, 0, 0});
    REQUIRE(img.get_pixel(4, 3) == asio::Color{0, 0, 0, 0});

    img.clear(bg);
    REQUIRE(img.get_pixel(2, 1) == bg);
}

TEST_CASE("ImageBuffer rejects negative dimensions", "[core][image]") {
    REQUIRE_THROWS_AS(asio::ImageBuffer(-1, 10), std::invalid_argument);
}