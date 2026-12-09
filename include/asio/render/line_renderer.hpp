#pragma once

#include "asio/render/renderer.hpp"

namespace asio {

class LineRenderer final : public IRenderer {
public:
    void render(const SpectrumFrame& frame,
                const RenderConfig& config,
                ImageBuffer& target) override;
};

} // namespace asio