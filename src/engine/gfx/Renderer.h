#pragma once

#include "engine/core/Color.h"
#include "engine/core/Mat4.h"
#include "engine/core/Rect.h"
#include "engine/gfx/Camera.h"
#include "engine/gfx/Material.h"
#include "engine/gfx/Mesh.h"
#include "engine/gfx/Shader.h"
#include "engine/gfx/Texture.h"

#include <vector>

namespace ue {

/// Renderizador 2D em lote.
///
/// Todo sprite vira dois triângulos no mesmo VBO dinâmico. O lote só é
/// enviado à GPU quando muda o material (shader + textura) ou quando
/// enche. Um mapa inteiro de tiles sai em um único draw call.
class Renderer {
public:
    bool init(int maxQuads = 8192);
    void shutdown();

    void begin(const Camera& camera, float time, const Color& ambient);
    void clear(const Color& color);

    /// Passa a desenhar em coordenadas de tela (0,0 no canto superior
    /// esquerdo), por cima do mundo, sem reiniciar as estatísticas.
    /// A luz ambiente é zerada para UI não ser tingida pelo ciclo do dia.
    void beginUi(int width, int height);

    void drawSprite(const Material& material, const Rect& destination, const Rect& uv,
                    const Color& tint = Color::white());

    /// Igual a `drawSprite`, mas espelha/rotaciona o recorte da textura.
    /// `flags`: 1 = horizontal, 2 = vertical, 4 = diagonal (os mesmos
    /// bits do GID do Tiled). É o que faz um tile pintado com `X` no
    /// editor aparecer igual no jogo.
    void drawSpriteFlags(const Material& material, const Rect& destination, const Rect& uv,
                         int flags, const Color& tint = Color::white());

    /// Sprite "em pé": mantém a base em `destination` e usa altura
    /// `h / tilt`, compensando a compressão da câmera 3/4. Depois de
    /// `beginUi` não há tilt, então equivale a `drawSprite`.
    void drawSpriteUpright(const Material& material, const Rect& destination, const Rect& uv,
                           const Color& tint = Color::white());

    /// `drawSpriteUpright` com espelho/rotação.
    void drawSpriteUprightFlags(const Material& material, const Rect& destination, const Rect& uv,
                                int flags, const Color& tint = Color::white());

    /// Retângulo sólido. Útil para depuração de colisores e barras de UI.
    void drawRect(const Rect& destination, const Color& color);

    void end();

    [[nodiscard]] int drawCalls() const { return m_drawCalls; }
    [[nodiscard]] int spritesDrawn() const { return m_sprites; }
    [[nodiscard]] const Material& defaultMaterial() const { return m_default; }

    /// Material que usa o shader de sprite padrão, com a textura dada.
    /// É assim que sprites e tilesets entram no mesmo lote.
    [[nodiscard]] Material createMaterial(Texture* texture) { return Material(&m_shader, texture); }

private:
    void flush();
    void pushQuad(const Rect& destination, const Rect& uv, const Color& color);
    void pushQuadFlags(const Rect& destination, const Rect& uv, int flags, const Color& color);

    float m_time = 0.0f;
    Color m_ambient = Color::white();
    Mesh m_mesh;
    Shader m_shader;
    Texture m_white;
    Material m_default;
    Material m_current;
    /// Compressão Y da projeção atual (1 = top-down). Usada por
    /// `drawSpriteUpright` para desfazer o achatamento.
    float m_tilt = 1.0f;
    std::vector<Vertex> m_batch;
    Mat4 m_projection;
    int m_drawCalls = 0;
    int m_sprites = 0;
    bool m_open = false;
};

} // namespace ue
