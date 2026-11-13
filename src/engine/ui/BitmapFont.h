#pragma once

#include "engine/core/Rect.h"
#include "engine/gfx/Texture.h"

#include <string>

namespace ue {

/// Fonte bitmap monoespaciada carregada de um atlas.
///
/// O atlas é uma grade fixa de células (8x12 por glifo, 16 colunas,
/// ASCII 32..127). Cada caractere vira um quad com UV dentro da célula.
/// Não há kerning nem escala automática: o chamador decide a escala.
class BitmapFont {
public:
    bool load(const std::string& path);
    void destroy();

    [[nodiscard]] Texture& texture() { return m_texture; }
    [[nodiscard]] const Texture& texture() const { return m_texture; }

    [[nodiscard]] int cellWidth() const { return m_cellWidth; }
    [[nodiscard]] int cellHeight() const { return m_cellHeight; }

    /// UV normalizada do glifo. Caractere fora da tabela vira '?'.
    [[nodiscard]] Rect uvFor(char c) const;

private:
    Texture m_texture;
    int m_cellWidth = 8;
    int m_cellHeight = 12;
    int m_columns = 16;
    int m_firstChar = 32;
    int m_glyphCount = 96;
};

} // namespace ue
