#pragma once

#include "engine/core/Rect.h"
#include "engine/gfx/Texture.h"

#include <string>

namespace ue {

/// Uma folha de sprites dividida em células de tamanho fixo.
///
/// Convenção do projeto: a imagem é enviada para a GPU de cima para baixo,
/// então a coordenada V cresce para baixo. Isso evita ter de inverter
/// sprites na CPU.
class SpriteSheet {
public:
    bool load(const std::string& path, int frameWidth, int frameHeight);
    void setTexture(Texture texture, int frameWidth, int frameHeight);

    [[nodiscard]] Texture& texture() { return m_texture; }
    [[nodiscard]] const Texture& texture() const { return m_texture; }
    [[nodiscard]] int frameWidth() const { return m_frameWidth; }
    [[nodiscard]] int frameHeight() const { return m_frameHeight; }
    [[nodiscard]] int columns() const { return m_columns; }
    [[nodiscard]] int rows() const { return m_rows; }
    [[nodiscard]] int frameCount() const { return m_columns * m_rows; }

    /// UV da célula `index`, contando da esquerda para a direita,
    /// de cima para baixo.
    [[nodiscard]] Rect uv(int index) const;

private:
    void recompute();

    Texture m_texture;
    int m_frameWidth = 16;
    int m_frameHeight = 16;
    int m_columns = 1;
    int m_rows = 1;
};

} // namespace ue
