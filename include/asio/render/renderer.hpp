#pragma once

#include "asio/core/types.hpp"

namespace asio {

class IRenderer {
public:
    virtual ~IRenderer() = default;

    // Écrit directement dans `target` pour éviter de réallouer le buffer à chaque frame
    virtual void render(const SpectrumFrame& frame,
                        const RenderConfig& config,
                        ImageBuffer& target) = 0;
};

} // namespace asio