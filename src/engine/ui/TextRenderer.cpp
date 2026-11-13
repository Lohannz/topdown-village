#include "engine/ui/TextRenderer.h"

#include "engine/core/Assets.h"
#include "engine/core/Log.h"
#include "engine/gfx/Renderer.h"

namespace ue {

bool TextRenderer::init(Renderer& renderer) {
    if (!m_font.load(assets::path("fonts/debug.png"))) {
        return false;
    }

    m_material = renderer.createMaterial(&m_font.texture());
    return true;
}

void TextRenderer::shutdown() {
    m_font.destroy();
}

void TextRenderer::drawText(Renderer& renderer, const std::string& text, const Vec2& position,
                            float scale, const Color& color) {
    const float advance = static_cast<float>(cellWidth(scale));
    const float height = static_cast<float>(lineHeight(scale));

    float x = position.x;
    float y = position.y;

    for (char c : text) {
        if (c == '\n') {
            x = position.x;
            y += height;
            continue;
        }
        if (c == '\r') {
            continue;
        }
        if (c == ' ') {
            x += advance;
            continue;
        }

        // Fonte monoespaciada: o glifo ocupa a célula inteira, então o
        // espaçamento é só o avanço da célula.
        renderer.drawSprite(m_material, {x, y, advance, height}, m_font.uvFor(c), color);
        x += advance;
    }
}

int TextRenderer::cellWidth(float scale) const {
    return static_cast<int>(static_cast<float>(m_font.cellWidth()) * scale);
}

int TextRenderer::lineHeight(float scale) const {
    return static_cast<int>(static_cast<float>(m_font.cellHeight()) * scale);
}

int TextRenderer::measureWidth(const std::string& text, float scale) const {
    return static_cast<int>(text.size()) * cellWidth(scale);
}

} // namespace ue
