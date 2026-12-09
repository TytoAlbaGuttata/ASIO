#pragma once

#include "asio/core/types.hpp"

#include <memory>

namespace asio {

class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual void render(const SpectrumFrame& frame,
                        const RenderConfig& config,
                        ImageBuffer& target) = 0;
};

std::unique_ptr<IRenderer> create_renderer(ShapeType shape);

} // namespace asio