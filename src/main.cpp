#include "asio/core/types.hpp"

#include <iostream>

int main() {
    asio::RenderConfig config;
    asio::ImageBuffer buffer(config.width, config.height, config.background_color);

    std::cout << "ASIO initialized (" << buffer.width << "x" << buffer.height
              << ", " << buffer.byte_size() << " bytes)\n";
    return 0;
}