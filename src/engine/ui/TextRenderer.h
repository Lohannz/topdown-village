#pragma once

#include "engine/core/Color.h"
#include "engine/core/Vec2.h"
#include "engine/gfx/Material.h"
#include "engine/ui/BitmapFont.h"

#include <string>

namespace ue {

class Renderer;

/// Desenha texto com a fonte bitmap do projeto.
///
/// O material usa o mesmo shader dos sprites, então o texto entra no
/// mesmo lote do renderizador. A posição é em coordenadas de tela
/// quando chamado depois de `Renderer::beginUi`.
class TextRenderer {
public:
    bool init(Renderer& renderer);
    void shutdown();

    void drawText(Renderer& renderer, const std::string& text, const Vec2& position,
                  float scale, const Color& color);

    [[nodiscard]] int cellWidth(float scale) const;
    [[nodiscard]] int lineHeight(float scale) const;
    [[nodiscard]] int measureWidth(const std::string& text, float scale) const;

private:
    BitmapFont m_font;
    Material m_material;
};

} // namespace ue
