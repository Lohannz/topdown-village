#pragma once

#include "engine/core/Rect.h"
#include "engine/gfx/Material.h"
#include "engine/gfx/SpriteSheet.h"

#include <string>
#include <vector>

namespace ue {

class Renderer;

/// Mapa em tiles, carregado de um arquivo texto simples.
///
/// Formato (`assets/maps/village.map`):
///   version 1
///   size <largura> <altura>
///   tilesize <pixels>
///   layers <n>
///   layer <nome>
///   <n linhas com largura inteiros, -1 = vazio>
///   ...
///
/// O Tiled entra no S1; o formato é intencionalmente trivial para o
/// carregador não competir com o resto do trabalho.
class Tilemap {
public:
    bool load(const std::string& mapPath, const std::string& tilesetPath, const std::string& rulesPath,
              Renderer& renderer);

    /// Desenha as camadas visíveis dentro de `visible`, descartando
    /// os tiles fora da tela antes de gerar vértices.
    void draw(Renderer& renderer, const Rect& visible) const;

    [[nodiscard]] bool solidAt(int tileX, int tileY) const;
    [[nodiscard]] bool isSolidTile(int tileId) const;

    /// Id do tile na camada indicada. Retorna -1 para vazio, camada
    /// inválida ou fora do mapa.
    [[nodiscard]] int tileAt(int tileX, int tileY, int layer) const;

    /// Troca o id do tile (use -1 para apagar). Retorna false se a
    /// coordenada ou a camada não existirem.
    bool setTile(int tileX, int tileY, int tileId, int layer);

    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }
    [[nodiscard]] int tileSize() const { return m_tileSize; }
    [[nodiscard]] int layerCount() const { return static_cast<int>(m_layers.size()); }
    [[nodiscard]] Rect worldBounds() const;

private:
    bool loadRules(const std::string& path);

    SpriteSheet m_sheet;
    Material m_material;
    int m_width = 0;
    int m_height = 0;
    int m_tileSize = 16;
    std::vector<std::vector<int>> m_layers;
    std::vector<bool> m_solidById;
};

} // namespace ue
